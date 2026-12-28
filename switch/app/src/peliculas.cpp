// Las peliculas de los menus (Flash) que se trababan al abrirse. Al cerrarlas el juego las destruia y al volver a abrirlas las montaba enteras
// otra vez, con todo su ActionScript, en un solo cuadro (0,8-1 s en la consola). El juego ya sabe tener peliculas que se esconden en vez de
// destruirse (+0x17C; asi va el menu de pausa) y crearlas al terminar de cargarlas. Aqui el telefono y el panel del jugador (el del stick
// derecho) son dos de ellas: se cargan con el marcador, detras de la pantalla de carga, y luego solo se ensenan y se esconden. El telefono se
// coloca solo en ClosePhone y OpenPhone; el panel vuelve a su primer cuadro, que es como su propia pelicula se repite cuando se prueba suelta.
#include <algorithm>
#include <chrono>
#include <cstdint>
#include <mutex>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

#include <fmt/format.h>
#include <rex/cvar.h>
#include <rex/logging.h>

#include "prueba.h"
#include "thecrew_init.h"

REXCVAR_DEFINE_BOOL(thecrew_telefono_listo, true, "The Crew", "El telefono se deja preparado al cargar y se esconde en vez de destruirse: se abre sin tirones");

REXCVAR_DEFINE_BOOL(thecrew_panel_listo, true, "The Crew", "El panel del jugador (stick derecho) se deja preparado al cargar y se esconde en vez de destruirse");
REXCVAR_DEFINE_INT32(thecrew_tarjetas_amigos, 1, "The Crew", "Personas para las que la barra del stick derecho prepara tarjeta: sin conexion solo esta el jugador (0: las 10 del juego)");

REXCVAR_DECLARE(bool, thecrew_sin_pestanas_online);  // online.cpp
REXCVAR_DEFINE_INT32(thecrew_peliculas_ms, 40, "The Crew", "Anotar que pelicula de los menus tarda mas de estos ms en crearse, ensenarse, avanzar o hacer algo (0: nunca; 1: ademas, todas las que se crean o destruyen)");

extern "C" REX_FUNC(__imp__sub_823A4060);  // crea(gestor de peliculas, ficha) -> pelicula
extern "C" REX_FUNC(__imp__sub_8239EB88);  // destruye(gestor, pelicula)
extern "C" REX_FUNC(__imp__sub_8236F668);  // ensena o esconde(pelicula, si, quieta)
extern "C" REX_FUNC(__imp__sub_82367520);  // llama(pelicula, "ruta.funcion", resultado, valores, cuantos)
extern "C" REX_FUNC(__imp__sub_823675E0);  // cambia(pelicula, valor, ruta)
extern "C" REX_FUNC(__imp__sub_82AB3300);  // el telefono: +0x74 su pelicula mientras esta abierto, +0x13F0 la ficha para crearla
extern "C" REX_FUNC(__imp__sub_82ABE180);

namespace {
// Una pelicula que se guarda: de que objeto es, cual es y su +0x58 (se lo dan al cargarla)
struct Guardada {
  uint32_t duenno = 0, pelicula = 0, nombre = 0;
  bool templada = false;  // ya hizo su primer avance, el caro
};
Guardada g_telefono, g_panel;

uint32_t Llama(PPCFunc* f, const PPCContext& ctx, uint8_t* base, uint32_t r3, uint32_t r4, uint32_t r5 = 0, uint32_t r6 = 0, uint32_t r7 = 0) {
  PPCContext x = ctx;
  x.r3.u64 = r3, x.r4.u64 = r4, x.r5.u64 = r5, x.r6.u64 = r6, x.r7.u64 = r7;
  f(x, base);
  return x.r3.u32;
}
uint32_t Gestor(uint8_t* base) { return REX_LOAD_U32(REX_LOAD_U32(0x83AFE088) + 0x14E8); }
bool g_falta = false;  // el telefono, por preparar
// La pelicula sigue siendo del gestor: +0x238 las cargadas, +0x2C0 las que estan cargando (de 0x28, la pelicula en +0x20)
bool Vive(uint8_t* base, const Guardada& s) {
  const uint32_t g = Gestor(base), p = s.pelicula;
  if (!g || !p) return false;
  const uint32_t a = REX_LOAD_U32(g + 0x238), n = REX_LOAD_U32(g + 0x23C) >> 14;
  for (uint32_t i = 0; i < n; ++i)
    if (REX_LOAD_U32(a + 4 * i) == p) return !s.nombre || REX_LOAD_U32(p + 0x58) == s.nombre;
  const uint32_t b = REX_LOAD_U32(g + 0x2C0), m = REX_LOAD_U32(g + 0x2C4) >> 14;
  for (uint32_t i = 0; i < m; ++i)
    if (REX_LOAD_U32(b + 0x28 * i + 0x20) == p) return !s.nombre || REX_LOAD_U32(p + 0x58) == s.nombre;
  return false;
}
void Esconde(PPCContext& ctx, uint8_t* base, Guardada& s) {
  const uint32_t p = s.pelicula;
  s.nombre = REX_LOAD_U32(p + 0x58);
  REX_STORE_U8(p + 0x68, 0);
  REX_STORE_U8(p + 0x17C, 1);
  Llama(__imp__sub_8236F668, ctx, base, p, 0);
  REX_STORE_U8(p + 0x4C, 0);
}
// Al cargar: creada ya, pero sin ensenar. ficha: lo que el juego le pasa al gestor para crearla
void Prepara(PPCContext& ctx, uint8_t* base, Guardada& s, uint32_t duenno, uint32_t ficha, const char* que) {
  const uint32_t p = Llama(__imp__sub_823A4060, ctx, base, Gestor(base), ficha);
  if (p) REX_STORE_U8(p + 0x17C, 1);
  s = {duenno, p};
  REXLOG_INFO("[pelicula] {}: se prepara {:08X}", que, p);
}
// _root.gotoAndPlay(1): la pelicula vuelve a empezar, sin montarla otra vez
void AlPrincipio(PPCContext& ctx, uint8_t* base, uint32_t p) {
  constexpr char kQue[] = "_root.gotoAndPlay";
  PPCContext x = ctx;
  const uint32_t t = ctx.r1.u32 - 0x400;
  x.r1.u32 = t - 0x200;
  for (uint32_t i = 0; i < sizeof kQue; ++i) REX_STORE_U8(t + i, uint8_t(kQue[i]));
  for (uint32_t i = 0; i < 0x18; i += 4) REX_STORE_U32(t + 0x40 + i, 0);
  REX_STORE_U8(t + 0x4C, 5);  // un numero (GFxValue)
  REX_STORE_U64(t + 0x50, 0x3FF0000000000000ull);
  Llama(__imp__sub_82367520, x, base, p, t, 0, t + 0x40, 1);
}
// La pestana de esa ruta, escondida
void SinVer(PPCContext& ctx, uint8_t* base, uint32_t p, std::string_view ruta) {
  PPCContext x = ctx;
  const uint32_t valor = ctx.r1.u32 - 0x40, camino = ctx.r1.u32 - 0x100;
  x.r1.u32 = ctx.r1.u32 - 0x200;
  for (uint32_t i = 0; i < 0x18; i += 4) REX_STORE_U32(valor + i, 0);
  REX_STORE_U8(valor + 0xC, 2);  // si o no, y es no
  for (uint32_t i = 0; i < ruta.size(); ++i) REX_STORE_U8(camino + i, uint8_t(ruta[i]));
  REX_STORE_U8(camino + uint32_t(ruta.size()), 0);
  Llama(__imp__sub_823675E0, x, base, p, valor, camino);
}
}  // namespace

// El telefono se prepara con el marcador, y detras el panel. El marcador se crea al arrancar, antes del primer logotipo: montarlos entonces
// paraba ese video 0,9 y 0,75 s (pruebas 22 a 25). Se apunta aqui y se hace al entrar en la partida, detras de la pantalla de carga
extern "C" REX_FUNC(sub_82AB3300) {
  __imp__sub_82AB3300(ctx, base);
  if (REXCVAR_GET(thecrew_telefono_listo) && ctx.r3.u32 && Gestor(base)) g_telefono = {ctx.r3.u32}, g_falta = true;
}

// Abrir (el telefono 82AB6F88, el panel 82AAEF38): la guardada, si sigue ahi
extern "C" REX_FUNC(sub_823A4060) {
  const uint32_t telefono = ctx.r4.u32 - 0x13F0, panel = ctx.r4.u32 - 0x1268;
  if (REXCVAR_GET(thecrew_telefono_listo) && telefono == g_telefono.duenno && Vive(base, g_telefono)) {
    ctx.r3.u64 = g_telefono.pelicula;
    return;
  }
  if (REXCVAR_GET(thecrew_panel_listo) && panel == g_panel.duenno && Vive(base, g_panel)) {
    if (g_panel.templada) AlPrincipio(ctx, base, g_panel.pelicula);
    g_panel.templada = true;
    ctx.r3.u64 = g_panel.pelicula;
    return;
  }
  __imp__sub_823A4060(ctx, base);
  const uint32_t p = ctx.r3.u32;
  if (!p) return;
  Guardada* s = nullptr;
  if (REXCVAR_GET(thecrew_telefono_listo) && REX_LOAD_U32(telefono) == 0x82079D14) g_telefono = {telefono, p}, s = &g_telefono;
  else if (REXCVAR_GET(thecrew_panel_listo) && REX_LOAD_U32(panel) == 0x82079C38) g_panel = {panel, p, 0, true}, s = &g_panel;
  if (!s) return;
  REX_STORE_U8(p + 0x17C, 1);
  REXLOG_INFO("[pelicula] {}: nueva {:08X}", s == &g_panel ? "panel" : "telefono", p);
}

// Cerrar (el telefono 82AAE2F8, el panel 82A83868): esconderla en vez de destruirla
extern "C" REX_FUNC(sub_8239EB88) {
  const uint32_t p = ctx.r4.u32;
  if (p && REXCVAR_GET(thecrew_telefono_listo) && p == g_telefono.pelicula && Vive(base, g_telefono)) return Esconde(ctx, base, g_telefono);
  if (p && REXCVAR_GET(thecrew_panel_listo) && p == g_panel.pelicula && Vive(base, g_panel)) return Esconde(ctx, base, g_panel);
  __imp__sub_8239EB88(ctx, base);
}

// En cada cuadro del panel, abierto o no (+0x64: su pelicula mientras lo esta). Se prepara cuando ya hay marcador, y su primer avance se hace en
// cuanto termina de cargarse, no al abrirlo
extern "C" REX_FUNC(__cuerpo__sub_82AB2780);
void CrewPacks(const PPCContext& ctx, uint8_t* base);  // paquetes.cpp
void CrewMisiones(const PPCContext& ctx, uint8_t* base);
extern "C" REX_FUNC(__imp__sub_82AB2780) {
  const uint32_t t = ctx.r3.u32;
  static uint32_t s_cuadro = 0;
  if (g_falta && ++s_cuadro % 8 == 0 && thecrew::EnEstado("GameState")) {
    g_falta = false;
    if (g_telefono.duenno && !g_telefono.pelicula) {
      PPCContext x = ctx;
      Prepara(x, base, g_telefono, g_telefono.duenno, g_telefono.duenno + 0x13F0, "telefono");
    }
  }
  if (REXCVAR_GET(thecrew_panel_listo) && REX_LOAD_U32(t) == 0x82079C38 && !REX_LOAD_U32(t + 0x64) && g_telefono.pelicula) {
    if (t != g_panel.duenno || !Vive(base, g_panel)) {
      if (Vive(base, g_telefono)) {
        PPCContext x = ctx;
        Prepara(x, base, g_panel, t, t + 0x1268, "panel");
      }
    } else if (!g_panel.templada) {
      const uint32_t p = g_panel.pelicula, v = REX_LOAD_U32(p + 0x50);
      if (REX_LOAD_U8(p + 1) && v) {
        PPCContext x = ctx;
        x.f1.f64 = 0;
        g_panel.templada = true;
        Llama(REX_LOOKUP_FUNC(base, REX_LOAD_U32(REX_LOAD_U32(v) + 0x60)), x, base, v, 0, 0, 1);
      }
    }
  }
  if (REX_LOAD_U32(t) == 0x82079C38 && g_telefono.pelicula) CrewPacks(ctx, base), CrewMisiones(ctx, base);
  __cuerpo__sub_82AB2780(ctx, base);
  // Las pestanas dan la vuelta y se ven cuatro (cart_1 a cart_4, y cart_5 entrando): sin las que solo sirven en linea quedan tres y se repetian
  const uint32_t p = REX_LOAD_U32(t) == 0x82079C38 ? REX_LOAD_U32(t + 0x64) : 0;
  if (!REXCVAR_GET(thecrew_sin_pestanas_online) || !p || !(REX_LOAD_U32(p + 4) & 2)) return;
  ctx.r3.u64 = t;
  SinVer(ctx, base, p, "_root.master.main_menu.root_menu.carts.cart_4._visible");
  SinVer(ctx, base, p, "_root.master.main_menu.root_menu.carts.cart_5._visible");
}
extern "C" REX_FUNC(sub_82AB2780) { __imp__sub_82AB2780(ctx, base); }

// El marcador se va: las guardadas tambien
extern "C" REX_FUNC(sub_82ABE180) {
  const uint32_t t = ctx.r3.u32;
  if (t == g_telefono.duenno && g_telefono.pelicula) {
    if (REX_LOAD_U32(t + 0x74) != g_telefono.pelicula && Vive(base, g_telefono)) Llama(__imp__sub_8239EB88, ctx, base, Gestor(base), g_telefono.pelicula);
    g_telefono = {};
    if (g_panel.pelicula && REX_LOAD_U32(g_panel.duenno + 0x64) != g_panel.pelicula && Vive(base, g_panel)) Llama(__imp__sub_8239EB88, ctx, base, Gestor(base), g_panel.pelicula);
    g_panel = {};
  } else if (t == g_telefono.duenno) {
    g_telefono = {};
    g_falta = false;
  }
  __imp__sub_82ABE180(ctx, base);
}

// La barra del stick derecho: al abrirse crea el doble de tarjetas de las que caben en la sesion (+0x784 de su gestor, 10), con sus listas y sus
// botones, y al cerrarse las destruye. Sin conexion solo se usa la del propio jugador, que es la que abre su panel, y crear las 20 eran 0,8 s
// parados en la consola. El resto del codigo mira siempre cuantas hay.
extern "C" REX_FUNC(__cuerpo__sub_82417ED8);
extern "C" REX_FUNC(__imp__sub_82417ED8) {
  const uint32_t tarjetas = ctx.r3.u32, sesion = REX_LOAD_U32(REX_LOAD_U32(0x83AFE088) + 0x1600);
  const uint32_t quiere = uint32_t(REXCVAR_GET(thecrew_tarjetas_amigos)), caben = sesion ? REX_LOAD_U32(sesion + 0x784) : 0;
  if (!quiere || quiere >= caben) return __cuerpo__sub_82417ED8(ctx, base);
  REX_STORE_U32(sesion + 0x784, quiere);
  __cuerpo__sub_82417ED8(ctx, base);
  REX_STORE_U32(sesion + 0x784, caben);
}
extern "C" REX_FUNC(sub_82417ED8) { __imp__sub_82417ED8(ctx, base); }

// Cuanto tarda cada pelicula en cada cosa. Estas funciones pasan siempre por aqui (ENVUELVE, en herramientas/engancha.py)
extern "C" REX_FUNC(__cuerpo__sub_823A4060);
extern "C" REX_FUNC(__cuerpo__sub_8239EB88);
extern "C" REX_FUNC(__cuerpo__sub_8236F668);
extern "C" REX_FUNC(__cuerpo__sub_82374118);  // avanza(pelicula, segundos en f1)
extern "C" REX_FUNC(__cuerpo__sub_82367520);  
namespace {
std::mutex g_cerrojo;
std::unordered_map<uint32_t, uint64_t> g_archivo;  // de que archivo es cada pelicula (el nombre en gui.dat)
uint64_t Archivo(uint32_t p) {
  std::lock_guard<std::mutex> l(g_cerrojo);
  const auto i = g_archivo.find(p);
  return i == g_archivo.end() ? 0 : i->second;
}
std::string Texto(uint8_t* base, uint32_t p) {
  std::string s;
  for (uint8_t c; p && s.size() < 90 && (c = REX_LOAD_U8(p)); ++p) s += char(c);
  return s;
}
class Crono {
 public:
  Crono() : desde_(std::chrono::steady_clock::now()) {}
  bool Tarda() {
    ms_ = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - desde_).count();
    const int limite = REXCVAR_GET(thecrew_peliculas_ms);
    return limite > 0 && ms_ >= limite;
  }
  double ms_ = 0;

 private:
  std::chrono::steady_clock::time_point desde_;
};
}  // namespace
extern "C" REX_FUNC(__imp__sub_823A4060) {
  const uint64_t archivo = REX_LOAD_U64(ctx.r4.u32);
  Crono c;
  __cuerpo__sub_823A4060(ctx, base);
  { std::lock_guard<std::mutex> l(g_cerrojo); g_archivo[ctx.r3.u32] = archivo; }
  if (c.Tarda() || REXCVAR_GET(thecrew_peliculas_ms) == 1) REXLOG_INFO("[pelicula] {:016X} {:08X}: creada en {:.0f} ms", archivo, ctx.r3.u32, c.ms_);
}
extern "C" REX_FUNC(__imp__sub_8239EB88) {
  const uint32_t p = ctx.r4.u32;
  const uint64_t archivo = Archivo(p);
  Crono c;
  __cuerpo__sub_8239EB88(ctx, base);
  if (c.Tarda() || REXCVAR_GET(thecrew_peliculas_ms) == 1) REXLOG_INFO("[pelicula] {:016X} {:08X}: destruida en {:.0f} ms", archivo, p, c.ms_);
}
extern "C" REX_FUNC(__imp__sub_8236F668) {
  const uint32_t p = ctx.r3.u32, si = ctx.r4.u8;
  Crono c;
  __cuerpo__sub_8236F668(ctx, base);
  if (c.Tarda() || REXCVAR_GET(thecrew_peliculas_ms) == 1) REXLOG_INFO("[pelicula] {:016X} {:08X}: {} en {:.0f} ms", Archivo(p), p, si ? "ensenada" : "escondida", c.ms_);
}
// Lo que se llevan los avances de cada pelicula: es trabajo de cada cuadro, casi todo del hilo principal
struct Gasto {
  double ms = 0;
  uint32_t veces = 0, sin_ver = 0;
};
std::unordered_map<uint64_t, Gasto> g_gasto;
void Apunta(uint64_t archivo, double ms, bool se_ve) {
  static auto s_desde = std::chrono::steady_clock::now();
  std::string linea;
  {
    std::lock_guard<std::mutex> l(g_cerrojo);
    Gasto& g = g_gasto[archivo];
    g.ms += ms, ++g.veces, g.sin_ver += !se_ve;
    const auto ahora = std::chrono::steady_clock::now();
    const double s = std::chrono::duration<double>(ahora - s_desde).count();
    if (s < 30) return;
    std::vector<std::pair<uint64_t, Gasto>> v(g_gasto.begin(), g_gasto.end());
    std::sort(v.begin(), v.end(), [](const auto& a, const auto& b) { return a.second.ms > b.second.ms; });
    double todo = 0;
    for (const auto& x : v) todo += x.second.ms;
    linea = fmt::format("{:.1f} ms por segundo en {} peliculas:", todo / s, v.size());
    if (v.size() > 10) v.resize(10);
    for (const auto& [a, x] : v) linea += fmt::format(" {:016X} {:.1f} ({:.0f} veces/s de {:.2f} ms{});", a, x.ms / s, x.veces / s, x.ms / x.veces, x.sin_ver ? fmt::format(", {} sin verse", x.sin_ver) : "");
    g_gasto.clear();
    s_desde = ahora;
  }
  REXLOG_INFO("[pelicula] avances: {}", linea);
}
extern "C" REX_FUNC(__imp__sub_82374118) {
  const uint32_t p = ctx.r3.u32;
  Crono c;
  __cuerpo__sub_82374118(ctx, base);
  const bool tarda = c.Tarda();
  if (tarda) REXLOG_INFO("[pelicula] {:016X} {:08X}: un avance de {:.0f} ms", Archivo(p), p, c.ms_);
  if (REXCVAR_GET(thecrew_peliculas_ms) > 0) Apunta(Archivo(p), c.ms_, REX_LOAD_U32(p + 4) & 2);
}
extern "C" REX_FUNC(__imp__sub_82367520) {
  const uint32_t p = ctx.r3.u32, que = ctx.r4.u32;
  Crono c;
  __cuerpo__sub_82367520(ctx, base);
  if (c.Tarda()) REXLOG_INFO("[pelicula] {:016X} {:08X}: {} en {:.0f} ms", Archivo(p), p, Texto(base, que), c.ms_);
}
// Las llamadas por tabla
extern "C" REX_FUNC(sub_8236F668) { __imp__sub_8236F668(ctx, base); }
extern "C" REX_FUNC(sub_82374118) { __imp__sub_82374118(ctx, base); }
extern "C" REX_FUNC(sub_82367520) { __imp__sub_82367520(ctx, base); }
