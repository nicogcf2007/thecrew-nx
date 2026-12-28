// Guardar la partida sin parar el juego. El juego la guarda en cada respuesta del servidor que cambia algo (22 funciones, 8263BC88...8263C740,
// que llaman a 8263B930): al empezar una habilidad, en el premio, al comprar, con cada multa. Todo en el hilo principal: monta un arbol con la
// partida entera (82A57F20 -> 8353D2F0), lo escribe como texto (83550EE0) y lo suelta: de 210 a 650 ms en la consola (pruebas 17 y 18), y
// deferred_save solo se llevaba a otro hilo la tarjeta. Aqui:
//  1. 8263B930 solo lo apunta, y se guarda una vez un momento despues (Cuadro). Durante una habilidad espera al premio, que lo guarda todo.
//  2. El texto y soltar el arbol los hace el hilo de archivos del juego, GameFileMngThread, por su propia cola (8353F1C0, que el juego trae
//     y no usa). El arbol no apunta a la partida viva y su memoria es la del juego para varios hilos (CMTSafeAllocator).
//  3. El inventario (ItemList) es el 75 % del arbol y tambien se monta alli, a partir de una copia de sus objetos hecha en el hilo principal.
// Las llamadas a 8263B930 pasan por aqui con herramientas/engancha.py; las demas funciones se llaman por tabla.
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstring>
#include <map>
#include <thread>

#include <rex/cvar.h>
#include <rex/filesystem/deferred_save.h>
#include <rex/logging.h>

#include "prueba.h"
#include "thecrew_init.h"

#if defined(__SWITCH__)
#include "src/core/threading_switch.h"
extern "C" {
#include <switch/kernel/svc.h>
}
#endif

REXCVAR_DEFINE_BOOL(thecrew_guarda_aparte, true, "The Crew", "La partida se prepara y se escribe en otro hilo, sin parar el juego");

extern "C" {
REX_FUNC(__imp__sub_8263B930);  // guardar: r3 sesion, r4 aunque este en pausa el guardado
REX_FUNC(__imp__sub_83470A98);  // ajustes: +0x44 guardado en pausa
REX_FUNC(__imp__sub_8234B950);  // cada cuadro, hilo principal: recoge lo acabado por el hilo de archivos
REX_FUNC(__imp__sub_82912490);  // un campo que es un objeto, al arbol: r3 campo (+4 nombre, +0xC desplazamiento), r4 su dueno, r5 nudo
REX_FUNC(__imp__sub_83550EE0);  // arbol a archivo: r4 usuario, r5 ruta, r6 -> arbol
REX_FUNC(__imp__sub_8353F1C0);  // lo mismo, a la cola: r3 gestor, r4 usuario, r5 ruta (la copia), r6 -> arbol, r7 -> aviso (o 0)
REX_FUNC(__imp__sub_8353D2F0);  // campos de un objeto, al arbol: r3 lista de campos, r4 objeto, r5 nudo
REX_FUNC(__imp__sub_8241AFD0);  // soltar un arbol: r3 -> arbol
REX_FUNC(__imp__sub_82A61ED0);  // lista de campos del inventario
REX_FUNC(__imp__sub_82A5CE28);  // de que clase es el inventario
REX_FUNC(__imp__sub_822DAC90);  // reservar: r3 bytes, r4 alineacion
REX_FUNC(__imp__sub_822DA858);  // soltar
REX_FUNC(__imp__sub_82C2E030);  // abrir la partida al entrar
}

namespace {
using Reloj = std::chrono::steady_clock;
constexpr uint32_t kApp = 0x83AFE088, kGestorArchivos = 0x83BD4738, kItemList = 0x82071D40;
constexpr uint32_t kCamposItem = 0x83B05D60;  // los de una pieza (824F9A20); acaban antes de +0x38
constexpr uint32_t kCamposModelo = 0x828949F0, kCamposVestido = 0x828946F8, kCamposHueco = 0x828946D0, kCamposInventario = 0x82A61ED0;
constexpr auto kJunta = std::chrono::milliseconds(500);   // lo que espera uno por si vienen mas (premio, pieza y mision llegan seguidos)
constexpr auto kPrueba = std::chrono::seconds(120);       // lo mas que espera al premio de una habilidad

double Ms(Reloj::time_point a) { return std::chrono::duration<double, std::milli>(Reloj::now() - a).count(); }

// Lo apuntado. Lo tocan el hilo principal y, solo para leer, el que cierra el programa
std::atomic<bool> g_pide{false}, g_cierra{false};
uint32_t g_sesion = 0, g_juntas = 0;
Reloj::time_point g_desde{}, g_quieto{};  // desde cuando se pide; desde cuando no hay motivo para esperar

// El guardado en marcha: uno a la vez. Lo prepara el hilo principal y, desde que g_trabajo es true, es del hilo de archivos
std::atomic<bool> g_trabajo{false};
bool g_prepara = false;
uint32_t g_hueco = 0;             // en la memoria del juego: el puntero al arbol
uint32_t g_hijo = 0;              // nudo ItemList, vacio, que falta por llenar con la copia
double g_ms_copia = 0, g_ms_principal = 0;
uint32_t g_van_juntas = 0;

uint32_t Reserva(const PPCContext& ctx, uint8_t* base, uint32_t bytes) {
  PPCContext x = ctx;
  x.r3.u64 = bytes;
  x.r4.u64 = 16;
  __imp__sub_822DAC90(x, base);
  return x.r3.u32;
}

// Copia del inventario: +4 modelos -> vestidos (+0x10) -> huecos (+0x10) -> piezas (+0xC), y cinco tablas de piezas sueltas desde +0x10. Son
// objetos sencillos, sin textos ni punteros a otra cosa que las listas, que aqui pasan a apuntar a las copias.
class Inventario {
 public:
  uint32_t dir = 0, piezas = 0;

  bool Copia(const PPCContext& ctx, uint8_t* base, uint32_t de) {
    ctx_ = &ctx;
    base_ = base;
    if (REX_LOAD_U32(REX_LOAD_U32(de) + 8) != kCamposInventario) return false;
    for (int vez = 0; vez < 6; ++vez) {
      if (!cabe_) {
        cabe_ = 256 * 1024;
      } else if (falta_) {
        PPCContext x = ctx;
        x.r3.u64 = dir;
        __imp__sub_822DA858(x, base);
        dir = 0;
        cabe_ *= 2;
      }
      if (!dir) dir = Reserva(ctx, base, cabe_);
      if (!dir) return cabe_ = 0, false;
      usado_ = piezas = 0;
      falta_ = raro_ = false;
      const uint32_t a = Trozo(de, 0x74);
      Lista(a + 4, [&](uint32_t modelo) {
        const uint32_t m = Objeto(modelo, 0x18, kCamposModelo);
        Lista(m + 0x10, [&](uint32_t vestido) {
          const uint32_t v = Objeto(vestido, 0x18, kCamposVestido);
          Lista(v + 0x10, [&](uint32_t hueco) {
            const uint32_t h = Objeto(hueco, 0x14, kCamposHueco);
            Lista(h + 0xC, [&](uint32_t p) { return Pieza(p); });
            return h;
          });
          return v;
        });
        return m;
      });
      for (uint32_t t = 0x10; t <= 0x60; t += 0x14) Tabla(a + t);
      if (raro_) return false;
      if (!falta_) return true;
    }
    return false;
  }

 private:
  const PPCContext* ctx_ = nullptr;
  uint8_t* base_ = nullptr;
  uint32_t cabe_ = 0, usado_ = 0;
  bool falta_ = false, raro_ = false;
  std::map<uint32_t, bool> vale_;  // por clase (su tabla de funciones): si sus campos son los de una pieza

  uint32_t Pide(uint32_t n) {
    n = (n + 15) & ~15u;
    if (n > cabe_ - usado_) return falta_ = true, 0;
    usado_ += n;
    return dir + usado_ - n;
  }
  uint32_t Trozo(uint32_t de, uint32_t n) {
    const uint32_t a = Pide(n);
    if (a) std::memcpy(base_ + a, base_ + de, n);
    return a;
  }
  uint32_t Objeto(uint32_t de, uint32_t n, uint32_t campos) {
    uint8_t* const base = base_;
    if (REX_LOAD_U32(REX_LOAD_U32(de) + 8) != campos) raro_ = true;
    return raro_ || falta_ ? 0 : Trozo(de, n);
  }
  template <typename F>
  void Lista(uint32_t v, F&& cada) {  // en la copia: puntero a los punteros y, en los 18 bits altos, cuantos
    if (raro_ || falta_) return;
    uint8_t* const base = base_;
    const uint32_t de = REX_LOAD_U32(v), n = REX_LOAD_U32(v + 4) >> 14;
    if (!n) return;
    const uint32_t a = Pide(n * 4);
    if (!a) return;
    REX_STORE_U32(v, a);
    for (uint32_t i = 0; i < n && !raro_ && !falta_; ++i) {
      const uint32_t p = REX_LOAD_U32(de + i * 4);
      REX_STORE_U32(a + i * 4, p ? cada(p) : 0);
    }
  }
  uint32_t Pieza(uint32_t de) {
    uint8_t* const base = base_;
    const uint32_t clase = REX_LOAD_U32(de);
    const auto i = vale_.find(clase);
    if (!(i != vale_.end() ? i->second : (vale_[clase] = Vale(de, clase)))) raro_ = true;
    if (raro_ || falta_) return 0;
    ++piezas;
    return Trozo(de, 0x38);
  }
  bool Vale(uint32_t de, uint32_t clase) {
    uint8_t* const base = base_;
    PPCContext ctx = *ctx_;
    ctx.r3.u64 = de;
    REX_CALL_INDIRECT_FUNC(REX_LOAD_U32(clase + 4));  // de paso, en el hilo principal: la primera vez monta sus listas
    ctx = *ctx_;
    ctx.r3.u64 = de;
    REX_CALL_INDIRECT_FUNC(REX_LOAD_U32(clase + 8));
    const uint32_t suya = ctx.r3.u32, n = REX_LOAD_U32(kCamposItem + 4) >> 14;
    bool igual = n && REX_LOAD_U32(suya + 4) >> 14 == n;
    for (uint32_t i = 0; igual && i < n; ++i) {
      const uint32_t a = REX_LOAD_U32(REX_LOAD_U32(suya) + i * 4), b = REX_LOAD_U32(REX_LOAD_U32(kCamposItem) + i * 4);
      igual = a == b || (REX_LOAD_U32(a) == REX_LOAD_U32(b) && REX_LOAD_U32(a + 4) == REX_LOAD_U32(b + 4) && REX_LOAD_U32(a + 0xC) == REX_LOAD_U32(b + 0xC));
    }
    if (!igual) REXLOG_WARN("[partida] clase de pieza {:08X} con otros campos: el inventario se prepara en el hilo principal", clase);
    return igual;
  }
  // std::map: +4 cabeza (izquierda: el primero). Nudo: izquierda, arriba, derecha, +0x10 clave, +0x18 pieza, +0x21 es la cabeza. La copia es
  // un arbol en fila, cada uno a la derecha del anterior, que se recorre igual
  void Tabla(uint32_t t) {
    if (raro_ || falta_) return;
    uint8_t* const base = base_;
    const uint32_t cabeza = REX_LOAD_U32(t + 4);
    if (!cabeza) return;
    const uint32_t c = Trozo(cabeza, 0x28);
    if (!c) return;
    REX_STORE_U32(t + 4, c);
    uint32_t antes = c, n = REX_LOAD_U32(cabeza);
    for (uint32_t i = 0; !REX_LOAD_U8(n + 0x21); ++i) {
      if (i > 200000) return void(raro_ = true);
      const uint32_t a = Trozo(n, 0x28);
      if (!a) return;
      const uint32_t p = REX_LOAD_U32(n + 0x18);
      REX_STORE_U32(a + 0x18, p ? Pieza(p) : 0);
      if (raro_ || falta_) return;
      REX_STORE_U32(a, c);
      REX_STORE_U32(a + 4, antes);
      REX_STORE_U32(a + 8, c);
      REX_STORE_U32(antes == c ? c : antes + 8, a);
      if (antes == c) REX_STORE_U32(c + 4, a);
      antes = a;
      // El siguiente, por orden
      uint32_t s = REX_LOAD_U32(n + 8);
      if (!REX_LOAD_U8(s + 0x21)) {
        while (!REX_LOAD_U8(REX_LOAD_U32(s) + 0x21)) s = REX_LOAD_U32(s);
      } else {
        for (s = REX_LOAD_U32(n + 4); !REX_LOAD_U8(s + 0x21) && REX_LOAD_U32(s + 8) == n; s = REX_LOAD_U32(s + 4)) n = s;
      }
      n = s;
    }
    REX_STORE_U32(c + 8, antes);
  }
};
Inventario g_inventario;

// Lo que falta del inventario en el arbol
void Llena(const PPCContext& ctx, uint8_t* base) {
  if (!g_hijo) return;
  PPCContext x = ctx;
  x.r3.u64 = g_inventario.dir;
  __imp__sub_82A61ED0(x, base);
  const uint32_t campos = x.r3.u32;
  x = ctx;
  x.r3.u64 = campos;
  x.r4.u64 = g_inventario.dir;
  x.r5.u64 = g_hijo;
  __imp__sub_8353D2F0(x, base);
  g_hijo = 0;
}

bool Espera(int ms) {
  const auto t = Reloj::now();
  while (g_trabajo.load(std::memory_order_acquire)) {
    if (Ms(t) > ms) return false;
    std::this_thread::sleep_for(std::chrono::milliseconds(2));
  }
  return true;
}

uint32_t Sesion(uint8_t* base) {
  const uint32_t app = REX_LOAD_U32(kApp), sesion = app ? REX_LOAD_U32(app + 0x1514) : 0;
  return sesion && REX_LOAD_U32(sesion + 0x474) ? sesion : 0;
}

bool Jugando() { return thecrew::EnEstado("GameState") && !thecrew::EnEstado("BackToLogin") && !thecrew::EnEstado("Quit"); }

void Cuadro(const PPCContext& ctx, uint8_t* base) {
  if (!g_pide.load(std::memory_order_relaxed) || g_trabajo.load(std::memory_order_acquire)) return;
  static uint32_t s_cuadro = 0;
  if (!g_cierra) {
    if (++s_cuadro % 8) return;  // preguntar por el estado recorre la memoria del juego: no en cada cuadro
    if (Jugando()) {
      const auto ahora = Reloj::now();
      if (thecrew::EnEstado("SkillDrive") && ahora - g_desde < kPrueba) return void(g_quieto = ahora);
      if (ahora - g_quieto < kJunta) return;
    }
  }
  const double espera = Ms(g_desde);
  if (Sesion(base) != g_sesion) {
    REXLOG_WARN("[partida] la sesion se cerro antes de guardar lo apuntado hace {:.0f} ms", espera);
    g_pide = false;
    return;
  }
  const auto t = Reloj::now();
  g_van_juntas = g_juntas;
  g_ms_copia = 0;
  g_hijo = 0;
  PPCContext x = ctx;
  x.r3.u64 = g_sesion;
  x.r4.u64 = 1;
  g_prepara = true;
  __imp__sub_8263B930(x, base);
  g_prepara = false;
  g_ms_principal = Ms(t);
  REXLOG_INFO("[partida] guardar: {:.1f} ms del hilo principal ({:.1f} en copiar {} piezas), {} peticiones, la primera hace {:.0f} ms", g_ms_principal,
              g_ms_copia, g_inventario.piezas, g_van_juntas, espera);
  g_juntas = 0;
  g_pide.store(false, std::memory_order_release);
}
}  // namespace

namespace thecrew {
// Al cerrar: lo apuntado y lo que este a medias, a la tarjeta (de ahi en adelante es cosa de deferred_save)
bool AcabaPartida(int ms) {
  const auto t = Reloj::now();
  g_cierra = true;
  while (g_pide.load(std::memory_order_acquire) || g_trabajo.load(std::memory_order_acquire)) {
    if (Ms(t) > ms) return false;
    std::this_thread::sleep_for(std::chrono::milliseconds(5));
  }
  return true;
}
}  // namespace thecrew

extern "C" REX_FUNC(sub_8263B930) {
  if (!REXCVAR_GET(thecrew_guarda_aparte)) return __imp__sub_8263B930(ctx, base);
  if (!Jugando() || ctx.r3.u32 != Sesion(base)) {  // al salir de la partida: en el acto, y detras de lo que haya en marcha
    if (!Espera(8000)) REXLOG_WARN("[partida] el guardado anterior no acaba");
    if (g_pide) ctx.r4.u64 = 1;
    g_pide = false;
    g_juntas = 0;
    return __imp__sub_8263B930(ctx, base);
  }
  if (!(ctx.r4.u32 & 0xFF)) {
    PPCContext x = ctx;
    __imp__sub_83470A98(x, base);
    if (REX_LOAD_U8(x.r3.u32 + 0x44)) return;
  }
  ++g_juntas;
  g_sesion = ctx.r3.u32;
  if (g_pide) return;
  g_desde = g_quieto = Reloj::now();
  g_pide.store(true, std::memory_order_release);
}

extern "C" REX_FUNC(sub_8234B950) {
  __imp__sub_8234B950(ctx, base);
  Cuadro(ctx, base);
}

extern "C" REX_FUNC(sub_82912490) {
  const uint32_t campo = ctx.r3.u32, nudo = ctx.r5.u32;
  if (!g_prepara || REX_LOAD_U32(campo + 4) != kItemList || REX_LOAD_U32(campo + 0xC) != 0x2E8) return __imp__sub_82912490(ctx, base);
  const auto t = Reloj::now();
  const bool copiado = g_inventario.Copia(ctx, base, ctx.r4.u32 + 0x2E8);
  g_ms_copia = Ms(t);
  if (!copiado) {
    g_inventario.piezas = 0;
    return __imp__sub_82912490(ctx, base);
  }
  const PPCContext entra = ctx;
  ctx.r3.u64 = g_inventario.dir;
  __imp__sub_82A5CE28(ctx, base);  // la primera vez monta la lista de clases: aqui y no en el otro hilo
  ctx = entra;
  ctx.r3.u64 = nudo;
  ctx.r4.u64 = campo + 4;
  REX_CALL_INDIRECT_FUNC(REX_LOAD_U32(REX_LOAD_U32(nudo) + 0x30));  // un nudo nuevo con ese nombre, como 82B1BB58
  g_hijo = ctx.r3.u32;
}

extern "C" REX_FUNC(sub_83550EE0) {
  if (g_hueco && ctx.r6.u32 == g_hueco) {
    // Hilo de archivos. Va por delante del resto del juego (hilos.cpp), que esta bien para leer pero no para esto
    const auto t = Reloj::now();
#if defined(__SWITCH__)
    s32 prioridad = 0x3B;
    svcGetThreadPriority(&prioridad, CUR_THREAD_HANDLE);
    RexSwitchSetCurrentThreadPriorityOk(0x3B);
#endif
    Llena(ctx, base);
    const double arbol = Ms(t);
    PPCContext x = ctx;
    __imp__sub_83550EE0(x, base);
    const bool bien = x.r3.u32 & 0xFF;
    const double texto = Ms(t) - arbol;
    x = ctx;
    x.r3.u64 = g_hueco;
    __imp__sub_8241AFD0(x, base);
    REX_STORE_U32(g_hueco, 0);
#if defined(__SWITCH__)
    RexSwitchSetCurrentThreadPriorityOk(prioridad);
#endif
    if (bien) {
      REXLOG_INFO("[partida] escrita aparte en {:.0f} ms (inventario {:.0f}, texto {:.0f}, soltar {:.0f})", Ms(t), arbol, texto, Ms(t) - arbol - texto);
    } else {
      REXLOG_ERROR("[partida] NO se pudo escribir");
    }
    g_trabajo.store(false, std::memory_order_release);
    return void(ctx.r3.u64 = bien);
  }
  if (!g_prepara) return __imp__sub_83550EE0(ctx, base);
  // Hilo principal: a la cola
  const PPCContext entra = ctx;
  if (!g_hueco) g_hueco = Reserva(ctx, base, 16);
  const uint32_t gestor = REX_LOAD_U32(kGestorArchivos), arbol = REX_LOAD_U32(ctx.r6.u32);
  if (g_hueco && gestor && arbol) {
    REX_STORE_U32(g_hueco, arbol);
    REX_STORE_U32(entra.r6.u32, 0);  // quien lo monto ya no lo suelta
    g_trabajo.store(true, std::memory_order_release);
    ctx.r3.u64 = gestor;
    ctx.r6.u64 = g_hueco;
    ctx.r7.u64 = 0;
    __imp__sub_8353F1C0(ctx, base);
    if (ctx.r3.s32 != -1) return void(ctx.r3.u64 = 1);
    REXLOG_WARN("[partida] la cola de archivos esta llena: se escribe en el hilo principal");
    g_trabajo.store(false, std::memory_order_release);
    REX_STORE_U32(entra.r6.u32, arbol);
    REX_STORE_U32(g_hueco, 0);
    ctx = entra;
  }
  Llena(ctx, base);
  return __imp__sub_83550EE0(ctx, base);
}

extern "C" REX_FUNC(sub_82C2E030) {
  // Aqui el juego decide si hay partida o empieza una nueva: con lo ultimo ya escrito, y en la tarjeta (online.cpp la busca alli)
  if (!Espera(30000)) REXLOG_ERROR("[partida] se abre la partida con un guardado sin acabar");
  if (!rex::filesystem::deferred_save::Finish(8000)) REXLOG_ERROR("[partida] se abre la partida y lo ultimo no ha llegado a la tarjeta");
  __imp__sub_82C2E030(ctx, base);
}
