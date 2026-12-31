// Prueba automatica: un mando virtual entra en la partida y conduce, y un hilo apunta estado y FPS.
#include "prueba.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include <rex/cvar.h>
#include <rex/logging.h>
#include <rex/memory/utils.h>
#include <rex/ppc/context.h>
#include <rex/ppc/func.h>
#include <rex/runtime.h>
#include <rex/system/xmemory.h>
#include <rex/system/xthread.h>

#if defined(__SWITCH__)
extern "C" {
#include <switch/arm/counter.h>
#include <switch/display/native_window.h>
#include <switch/runtime/devices/console.h>
}
extern "C" unsigned RexSwitchProcessCoreMask(void);  // threading_switch.h
extern "C" int RexSwitchSetCoreLayout(int layout);
extern "C" void RexSwitchSetLockSpin(unsigned microseconds);
extern "C" void RexSwitchStackUse(char* out, size_t out_len, unsigned count);  // switch_perf.cpp
extern "C" char* fake_heap_end;
#include <malloc.h>
#include <unistd.h>
#include "fh1_dk_graphics.h"  // Deko3dActivo: con motor grafico la pantalla es suya
#endif

// Lecturas de archivos del juego: numero, bytes, microsegundos y la mas larga desde la llamada anterior (host_path_file.cpp)
extern "C" void RexIoLecturas(uint64_t salida[4]);
extern "C" void RexIoArchivos(char* salida, size_t tam);
extern "C" void RexIoAlmacen(uint64_t salida[4]);  // leidas de RAM, bytes, bytes cargados, archivos enteros

REXCVAR_DEFINE_INT32(thecrew_frena_ms, 0, "The Crew",
                     "Solo para pruebas en el PC: milisegundos que duerme cada cuadro, para ir a los FPS de la consola")
    .lifecycle(rex::cvar::Lifecycle::kInitOnly);

REXCVAR_DEFINE_INT32(thecrew_giro, 9000, "The Crew",
                     "Giro del volante cuando conduce sola; 0: siempre recto, para que choque antes")
    .lifecycle(rex::cvar::Lifecycle::kInitOnly);

REXCVAR_DEFINE_INT32(thecrew_acelera, 255, "The Crew", "Acelerador cuando conduce sola (0-255); 0: coche parado")
    .lifecycle(rex::cvar::Lifecycle::kInitOnly);

REXCVAR_DEFINE_BOOL(thecrew_compara_nucleos, false, "The Crew",
                    "Si la consola concede 4 nucleos: mientras se conduce, prueba los tres repartos (5 s cada vez, 12 rondas) "
                    "y se queda con el que da mas FPS. En la prueba 6 gano repartir todos los hilos (19,1 FPS frente a 17,6): es lo fijo")
    .lifecycle(rex::cvar::Lifecycle::kInitOnly);

REXCVAR_DEFINE_BOOL(thecrew_compara_candados, false, "The Crew",
                    "Mientras se conduce, prueba tres formas de esperar un candado ocupado (mirarlo 15, 30 o 60 us antes de dormir; "
                    "5 s cada vez, 12 rondas) y se queda con la que da mas FPS. En la prueba 10: 0 us 14,8 FPS, 5 us 16,3, 15 us 17,9")
    .lifecycle(rex::cvar::Lifecycle::kInitOnly);

REXCVAR_DEFINE_STRING(thecrew_dibuja_en, "", "The Crew",
                      "Solo para pruebas en el PC: no dibuja nada hasta que el estado del juego contenga este texto (CarCrash)")
    .lifecycle(rex::cvar::Lifecycle::kInitOnly);
#if defined(__SWITCH__)
extern std::atomic<bool> crew_muestrea_pilas;  // switch_perf.cpp: solo mientras conduce sola
extern std::atomic<unsigned> crew_captura_ms;   // idem: captura corta de los tres hilos que marcan el ritmo
extern std::atomic<unsigned long long> crew_ultimo_cuadro;  // switch_perf.cpp: que hace cada hilo en los cuadros largos
extern std::atomic<unsigned> crew_cuadro_largo_ms;
extern "C" void RexSwitchPerfHitch(unsigned long start, unsigned long end);
REXCVAR_DEFINE_INT32(thecrew_tirones_ms, 250, "The Crew",
                     "Switch: cuando un cuadro tarda mas que esto, mira que hace cada hilo hasta que sale y lo apunta en "
                     "logs/rex/rex_profile.log (during the hitches). 0: no")
    .lifecycle(rex::cvar::Lifecycle::kInitOnly);
#endif
#if defined(_WIN32) && !defined(__SWITCH__)
extern std::atomic<uint32_t> crew_muestra_cuadro;  // muestra.cpp
#endif
std::atomic<bool> crew_sin_dibujar{false};  // lo mira el motor en cada dibujo

REXCVAR_DEFINE_INT32(thecrew_captura_s, 0, "The Crew",
                     "Switch: segundos que apunta que hacen los hilos principales: una vez tras 60 s conduciendo y otra "
                     "40 s despues de cerrar el mapa (0: nunca)")
    .lifecycle(rex::cvar::Lifecycle::kInitOnly);

REXCVAR_DEFINE_INT32(thecrew_ia_negro_ms, 60, "The Crew",
                     "Mientras se recoloca el coche con la pantalla en negro, milisegundos por cuadro para preparar las rutas "
                     "de la IA (el juego da un par, y en la consola eran 45 s de negro). 0: lo del juego");
extern "C" REX_FUNC(__imp__sub_833AC9C0);

extern "C" REX_FUNC(__imp__sub_838B6730);
extern "C" REX_FUNC(__imp__sub_83164230);

void crew_sirena_mando(const uint8_t* e);  // sirena.cpp
namespace {
using Reloj = std::chrono::steady_clock;
struct Estado {
  uint32_t id;
  const char* nombre;
};
constexpr Estado kEstados[] = {
#include "estados.inc"
};
const char* Nombre(uint32_t id) {
  auto* p = std::lower_bound(std::begin(kEstados), std::end(kEstados), id,
                             [](const Estado& e, uint32_t v) { return e.id < v; });
  return p != std::end(kEstados) && p->id == id ? p->nombre : nullptr;
}

std::atomic<uint32_t> cuadros{0};
std::atomic<uint32_t> lecturas{0};
std::atomic<bool> activa{false}, conduce{false}, pausa{false}, para{false}, pide_salir{false};
const uint8_t* base_juego = nullptr;
Reloj::time_point inicio;
std::thread hilo;

// Preguntar al sistema por una pagina no es gratis (en Windows, cerca de 1 ms): la que ya se vio vale medio segundo
bool Existe(uint32_t a) {
  struct Vista { uint32_t pagina = 0; Reloj::time_point hasta{}; };
  thread_local Vista vistas[64];
  const uint32_t pagina = a >> 12;
  Vista& v = vistas[(pagina ^ pagina >> 6) & 63];
  const auto ya = Reloj::now();
  if (v.pagina == pagina && ya < v.hasta) return true;
  if (!rex::memory::IsHostReadable(base_juego + a)) return false;
  v = {pagina, ya + std::chrono::milliseconds(500)};
  return true;
}
// Lectura segura de la memoria del juego: 0 si la pagina no existe
uint32_t U(uint32_t a) {
  if (a < 0x10000 || (a & 3) || !Existe(a)) return 0;
  const uint8_t* p = base_juego + a;
  uint32_t v;
  __builtin_memcpy(&v, p, 4);
  return __builtin_bswap32(v);
}
// "SvcGameFSM" como texto simple en a
bool EsServicioEstados(uint32_t a) {
  return U(a) == 0x53766347u && U(a + 4) == 0x616D6546u && (U(a + 8) >> 8) == 0x534D00u;
}
// Maquina de estados general del juego: servicio SvcGameFSM, campo +0x3C (herramientas/estado.py)
uint32_t Fsm() {
  static uint32_t hueco = 0;
  const uint32_t app = U(0x83AFE088);
  if (!app) return 0;
  if (hueco && EsServicioEstados(U(app + hueco) + 12)) return U(U(app + hueco) + 0x3C);
  for (uint32_t i = 0x1400; i < 0x1700; i += 4) {
    const uint32_t p = U(app + i);
    if (p > 0x40000000u && EsServicioEstados(p + 12)) {
      hueco = i;
      return U(p + 0x3C);
    }
  }
  return 0;
}
// Busca en el mapa de nodos (std::map) de una maquina de estados
uint32_t Nodo(uint32_t fsm, uint32_t id) {
  uint32_t n = U(U(fsm + 8) + 4);
  for (int i = 0; i < 40 && n; ++i) {
    if ((U(n + 0x14) >> 16 & 0xFF) != 0) return 0;  // nodo vacio (+0x15)
    const uint32_t k = U(n + 0xC);
    if (k == id) return U(n + 0x10);
    n = id < k ? U(n) : U(n + 8);
  }
  return 0;
}
std::string Ruta() {
  std::string r;
  uint32_t g = Fsm();
  for (int i = 0; i < 9 && g; ++i) {
    const uint32_t c = U(g + 0x20);
    if (c == 0 || c == 0xFFFFFFFFu) break;
    if (!r.empty()) r += '>';
    if (const char* n = Nombre(c)) {
      r += n;
    } else {
      char t[12];
      std::snprintf(t, sizeof t, "%08X", c);
      r += t;
    }
    const uint32_t o = Nodo(g, c);
    g = o ? U(o + 0x14) : 0;
  }
  return r;
}

// Recolocar el coche (tras un choque o al reintentar): SvcScenaricUtils (+0x159C) guarda las peticiones en +0xE4 (0x140
// bytes cada una, paso en +0xB0). El paso 3 deja la pantalla en negro hasta que el mundo (SvcWorld+0x156), los trabajos
// de la IA ([83B90D00]+0x10C) y la fisica (+0xD4 pasa de 0) estan listos: apunta cual tarda.
std::mutex avisos_m;
std::string avisos;
std::atomic<bool> en_negro{false};  // recolocando, en el paso 3
void SigueRecolocar() {
  static bool antes = false;
  static uint32_t c_ini = 0, pasos[10] = {}, sin_mundo = 0, sin_ia = 0, sin_resto = 0;
  static Reloj::time_point t_ini;
  const uint32_t app = U(0x83AFE088), svc = app ? U(app + 0x159C) : 0;
  const bool hay = svc && (U(svc + 0xE8) >> 14) != 0;
  if (hay) {
    if (!antes) {
      c_ini = cuadros.load();
      t_ini = Reloj::now();
      std::fill(std::begin(pasos), std::end(pasos), 0u);
      sin_mundo = sin_ia = sin_resto = 0;
    }
    const uint32_t p = U(svc + 0xE4), paso = U(p + 0xB0);
    en_negro.store(paso == 3);
    if (paso < 10) ++pasos[paso];
    if (paso == 3) {
      const uint32_t mundo = U(app + 0x14C8), ia = U(0x83B90D00);
      if (!((U(mundo + 0x154) >> 8) & 0xFF)) {
        ++sin_mundo;
      } else if (ia && (U(ia + 0x10C) >> 14)) {
        ++sin_ia;
      } else {
        ++sin_resto;
      }
    }
  } else if (antes) {
    en_negro.store(false);
    const double seg = std::chrono::duration<double>(Reloj::now() - t_ini).count();
    if (seg > 0.5) {
      char t[320];
      int n = std::snprintf(t, sizeof t, "--- recolocar: %.1f s, %u cuadros; por paso", seg, cuadros.load() - c_ini);
      for (uint32_t x : pasos) n += std::snprintf(t + n, sizeof t - n, " %u", x);
      std::snprintf(t + n, sizeof t - n, "; en el 3 espero mundo %u, ia %u, otro %u ---\n", sin_mundo, sin_ia, sin_resto);
      const std::lock_guard<std::mutex> g(avisos_m);
      avisos += t;
    }
  }
  antes = hay;
}

void Bucle(std::filesystem::path carpeta, int minutos, bool cede, std::function<void()> fin) {
  std::error_code ec;
  std::filesystem::create_directories(carpeta, ec);
  FILE* f = std::fopen((carpeta / "medida.txt").string().c_str(), "wb");
#if defined(__SWITCH__)
  // Sin motor grafico la pantalla esta libre: consola de texto de libnx
  const bool texto = !fh1nx::Deko3dActivo();
  if (texto) consoleInit(nullptr);
#endif
  auto escribe = [&](const std::string& t) {
    if (f) {
      std::fputs(t.c_str(), f);
      std::fflush(f);
    }
    REXLOG_INFO("[prueba] {}", t.substr(0, t.find_last_not_of('\n') + 1));
#if defined(__SWITCH__)
    if (texto) {
      std::fputs(t.c_str(), stdout);
      consoleUpdate(nullptr);
    }
#endif
  };
  escribe("The Crew: medida cada 5 s. En cada linea, lecturas de la tarjeta: cuantas, MB, ms sumados y la mas larga.\n\n");
  std::string estado_ultimo;
  auto estado_desde = Reloj::now();
  auto t0 = Reloj::now();
  uint32_t c0 = 0;
  double conduciendo = 0, suma = 0, minimo = 1e9;
  Reloj::time_point mundo_desde{};
  // Comparacion de repartos de prioridad mientras conduce sola: 20 s con cada uno, sin contar los 5 primeros
  bool reparto_b = false, compara = minutos > 0;
  int lineas_fase = 0;
  double fase_s[2] = {}, fase_c[2] = {};
  // Lo mismo con los nucleos, ya con el mando en manos del jugador: 5 s cada reparto y cambiando el orden en cada ronda, para
  // que la zona por la que se conduce pese igual en los tres. 0: el cuarto nucleo para el sistema; 1: solo sonido; 2: todos
  constexpr int kNucRondas = 12;
  int nuc_paso = -1;
  bool nuc_puesto = false;
  double nuc_s[3] = {}, nuc_c[3] = {};
  auto nuc_reparto = [](int paso) { return (2 + paso / 3 + (paso % 3) * (paso / 3 % 2 ? 2 : 1)) % 3; };
#if defined(__SWITCH__)
  const bool candados = REXCVAR_GET(thecrew_compara_candados);  // el mismo turno, para los candados
  if (candados || (RexSwitchProcessCoreMask() == 0xF && REXCVAR_GET(thecrew_compara_nucleos))) nuc_paso = 0;
  auto nucleos = [&](int n) {
    if (candados) {
      constexpr unsigned kEspera[] = {15, 30, 60};
      RexSwitchSetLockSpin(kEspera[n]);
      return;
    }
    const int k = RexSwitchSetCoreLayout(n);
    escribe("--- nucleos: reparto " + std::to_string(n) + " (" + std::to_string(k) + " hilos cambiados) ---\n");
  };
  escribe("Nucleos concedidos: " + std::to_string(__builtin_popcount(RexSwitchProcessCoreMask())) + "\n");
#else
  constexpr bool candados = false;
  auto nucleos = [](int) {};
#endif
#if defined(__SWITCH__)
  int capturas = 0;
  double cap_drive = 0;
  bool mapa_visto = false;
#endif
  while (!para.load()) {
    for (int i = 0; i < 50 && !para.load() && !pide_salir.load(); ++i) {
      std::this_thread::sleep_for(std::chrono::milliseconds(100));
      // Cada cambio de estado con su hora, para saber cuanto tarda en abrir y cerrar el mapa, reaparecer, etc.
      if (std::string e = Ruta(); e != estado_ultimo) {
        const auto ya = Reloj::now();
        char x[500];
        std::snprintf(x, sizeof x, "  %6.1f s cuadro %u, tras %.1f s: %s\n", std::chrono::duration<double>(ya - inicio).count(),
                      cuadros.load(), std::chrono::duration<double>(ya - estado_desde).count(), e.substr(0, 400).c_str());
        estado_ultimo = std::move(e);
        estado_desde = ya;
        escribe(x);
      }
    }
    const auto t1 = Reloj::now();
    const double s = std::chrono::duration<double>(t1 - t0).count();
    const uint32_t c1 = cuadros.load(), dc = c1 - c0;
    const double fps = dc / s;
    t0 = t1;
    c0 = c1;
    const std::string r = Ruta();
    const bool en_pausa = r.find("Pause") != std::string::npos;
    const bool mundo = !en_pausa && (r.find("Drive") != std::string::npos || r.find("Freeride") != std::string::npos);
    pausa.store(en_pausa);
    if (mundo && conduce.load()) {
      conduciendo += s;
      suma += dc;
      minimo = std::min(minimo, fps);
    }
    conduce.store(mundo);
    if (mundo && mundo_desde == Reloj::time_point{}) mundo_desde = t1;
    uint64_t io[4];
    RexIoLecturas(io);
    char t[900], archivos[240];
    RexIoArchivos(archivos, sizeof archivos);
    uint64_t alm[4];
    RexIoAlmacen(alm);
    static uint64_t alm_antes = 0;
    const uint64_t de_ram = alm[0] - alm_antes;
    alm_antes = alm[0];
    std::snprintf(t, sizeof t, "%5.0f s %5.1f FPS cuadro %u mando %u lee %llu/%.1f/%.0f/%.0f ram %llu/%llu MB %s | %s\n",
                  std::chrono::duration<double>(t1 - inicio).count(), fps, c1, lecturas.load(),
                  (unsigned long long)io[0], double(io[1]) / 1048576.0, double(io[2]) / 1000.0, double(io[3]) / 1000.0,
                  (unsigned long long)de_ram, (unsigned long long)(alm[2] >> 20),
                  r.empty() ? "arrancando" : r.substr(0, 400).c_str(), archivos);
    escribe(t);
#if defined(__SWITCH__)
    // Memoria: lo que queda por estrenar y, cada minuto, los huecos de malloc y las pilas mas hondas
    if (static int vez = 0; ++vez % 12 == 3) {
      char pilas[400] = "";
      RexSwitchStackUse(pilas, sizeof pilas, 6);
      const struct mallinfo mi = mallinfo();
      char x[560];
      std::snprintf(x, sizeof x, "--- memoria: %lld MB sin estrenar, %zu MB en huecos; pilas: %s ---\n",
                    (long long)(fake_heap_end - static_cast<char*>(sbrk(0))) >> 20, size_t(mi.fordblks) >> 20, pilas);
      escribe(x);
    }
#endif
    {
      const std::lock_guard<std::mutex> g(avisos_m);
      if (!avisos.empty()) escribe(avisos);
      avisos.clear();
    }
    if (compara && activa.load() && mundo && r.find("Drive") != std::string::npos) {
      if (reparto_b && dc == 0) {
        compara = reparto_b = false;
        thecrew::RepartoB(false);
        escribe("--- reparto B: 5 s sin cuadros, vuelta al A ---\n");
      } else {
        if (++lineas_fase > 1) {
          fase_s[reparto_b] += s;
          fase_c[reparto_b] += dc;
        }
        if (lineas_fase == 4) {
          lineas_fase = 0;
          reparto_b = !reparto_b;
          thecrew::RepartoB(reparto_b);
          escribe(reparto_b ? "--- reparto B ---\n" : "--- reparto A ---\n");
        }
      }
    }
#if defined(__SWITCH__)
    if (const int cap = REXCVAR_GET(thecrew_captura_s); cap > 0 && !activa.load() && capturas < 2) {
      if (r.find("Navigate") != std::string::npos) {
        mapa_visto = capturas > 0;
        cap_drive = 0;
      } else if (mundo && r.find("Drive") != std::string::npos) {
        cap_drive += s;
      }
      if (capturas ? mapa_visto && cap_drive >= 40 : cap_drive >= 60) {
        ++capturas;
        cap_drive = 0;
        crew_captura_ms.store(unsigned(cap) * 1000);
        escribe("--- captura " + std::to_string(capturas) + ": " + std::to_string(cap) + " s ---\n");
      }
    }
#endif
    if (nuc_paso >= 0 && !activa.load()) {
      const bool sirve = mundo && r.find("Drive") != std::string::npos;
      if (nuc_puesto && sirve) {  // los 5 s que acaban de pasar fueron enteros con este reparto
        nuc_s[nuc_reparto(nuc_paso)] += s;
        nuc_c[nuc_reparto(nuc_paso)] += dc;
        ++nuc_paso;
      }
      nuc_puesto = false;
      if (nuc_paso == 3 * kNucRondas) {
        nuc_paso = -1;
        double f3[3];
        for (int k = 0; k < 3; ++k) f3[k] = nuc_c[k] / nuc_s[k];
        const int mejor = int(std::max_element(f3, f3 + 3) - f3);
        char x[160];
        std::snprintf(x, sizeof x, candados ? "--- candados: 15 us %.2f FPS, 30 us %.2f, 60 us %.2f: se queda el %d ---\n"
                                            : "--- nucleos: 0 (sistema) %.2f FPS, 1 (solo sonido) %.2f, 2 (todos) %.2f: se queda el %d ---\n",
                      f3[0], f3[1], f3[2], mejor);
        escribe(x);
        nucleos(mejor);
      } else if (sirve) {
        nucleos(nuc_reparto(nuc_paso));
        nuc_puesto = true;
      }
    }
    if (pide_salir.load()) {
      escribe("--- + y -: cerrar ---\n");
      break;
    }
    if (mundo_desde != Reloj::time_point{} && std::chrono::duration<double>(t1 - mundo_desde).count() >= minutos * 60.0) {
      if (!cede) break;
      if (activa.exchange(false)) {
        if (compara && fase_s[0] > 0 && fase_s[1] > 0) {
          const double a = fase_c[0] / fase_s[0], b = fase_c[1] / fase_s[1];
          reparto_b = b > a * 1.02;
          thecrew::RepartoB(reparto_b);
          char x[120];
          std::snprintf(x, sizeof x, "--- reparto A %.2f FPS, B %.2f FPS: se queda el %c ---\n", a, b, reparto_b ? 'B' : 'A');
          escribe(x);
        }
#if defined(__SWITCH__)
        crew_muestrea_pilas.store(false);
#endif
        escribe("--- el mando es tuyo ---\n");
      }
    }
  }
  char t[200];
  if (conduciendo > 0) {
    std::snprintf(t, sizeof t, "\nRESULTADO: %.0f s en el mundo, media %.1f FPS, minimo %.1f\n", conduciendo,
                  suma / conduciendo, minimo);
  } else {
    std::snprintf(t, sizeof t, "\nRESULTADO: no llego al mundo\n");
  }
  escribe(t);
  if (f) std::fclose(f);
  activa.store(false);
  if (!para.load() && fin) {
    std::this_thread::sleep_for(std::chrono::seconds(pide_salir.load() ? 0 : 5));
    fin();
  }
}
}  // namespace

namespace thecrew {
// Recorrer la maquina de estados son unas cien lecturas comprobadas, y cada una pregunta al sistema por la pagina: varios ms. Quien pregunta en cada
// cuadro (garaje.cpp) recibe la ruta de hace 100 ms como mucho
bool EnEstado(const char* texto) {
  thread_local std::string ruta;
  thread_local Reloj::time_point mirada{};
  if (const auto ya = Reloj::now(); mirada == Reloj::time_point{} || ya - mirada > std::chrono::milliseconds(100)) ruta = Ruta(), mirada = Reloj::now();
  return ruta.find(texto) != std::string::npos;
}

void Avisa(const std::string& t) {
  const std::lock_guard<std::mutex> g(avisos_m);
  avisos += t;
}
void IniciaPrueba(rex::Runtime* runtime, std::filesystem::path carpeta, int minutos, bool cede,
                  std::function<void()> fin) {
  base_juego = runtime->memory()->virtual_membase();
  inicio = Reloj::now();
  activa.store(minutos != 0);  // -1: pasa los menus sola y da el mando al llegar al mundo
  hilo = std::thread(Bucle, std::move(carpeta), minutos, cede, std::move(fin));
}
void TerminaPrueba() {
  para.store(true);
  if (hilo.joinable()) hilo.join();
}
}  // namespace thecrew

#if defined(__SWITCH__)
static std::atomic<bool> cerrando{false};
// Al cerrar no sale ningun cuadro mas y pareceria uno larguisimo: que el muestreador deje de parar hilos
void thecrew::OlvidaTirones() {
  cerrando.store(true);
  crew_cuadro_largo_ms.store(0);
}
#endif

// Presentacion de cada cuadro
extern "C" REX_FUNC(sub_83164230) {
  cuadros.fetch_add(1, std::memory_order_relaxed);
#if defined(_WIN32) && !defined(__SWITCH__)
  crew_muestra_cuadro.fetch_add(1, std::memory_order_relaxed);
#endif
#if defined(__SWITCH__)
  static const unsigned largo = unsigned(std::max(REXCVAR_GET(thecrew_tirones_ms), 0));
  if (largo && !cerrando.load(std::memory_order_relaxed)) {
    const uint64_t ahora = armGetSystemTick(), antes = crew_ultimo_cuadro.exchange(ahora, std::memory_order_relaxed);
    const uint64_t minimo = uint64_t(largo) * armGetSystemTickFreq() / 1000;
    if (!antes) crew_cuadro_largo_ms.store(largo, std::memory_order_relaxed);
    else if (ahora - antes > minimo) RexSwitchPerfHitch(antes + minimo, ahora);
  }
#endif
  if (base_juego) SigueRecolocar();
  thecrew::RelojesCuadro();
  static std::string dibuja_en = REXCVAR_GET(thecrew_dibuja_en);
  if (!dibuja_en.empty() && base_juego) {
    const bool ya = Ruta().find(dibuja_en) != std::string::npos;
    crew_sin_dibujar.store(!ya);
    if (ya) {
      REXLOG_INFO("[prueba] {}: empieza a dibujar en el cuadro {}", dibuja_en, cuadros.load());
      dibuja_en.clear();
    }
  }
  static const int freno = REXCVAR_GET(thecrew_frena_ms);
  if (freno > 0) std::this_thread::sleep_for(std::chrono::milliseconds(freno));
  __imp__sub_83164230(ctx, base);
}

// ITAIPathfinding: atiende la cola de rutas hasta la hora r4 (cuentas del reloj; cuentas por segundo en 83AB94E0)
extern "C" REX_FUNC(sub_833AC9C0) {
  if (en_negro.load(std::memory_order_relaxed)) {
    const uint64_t por_segundo = uint64_t(U(0x83AB94E0)) << 32 | U(0x83AB94E4);
    ctx.r4.u64 += por_segundo * uint64_t(std::clamp(REXCVAR_GET(thecrew_ia_negro_ms), 0, 500)) / 1000;
  }
  __imp__sub_833AC9C0(ctx, base);
}

#if defined(_WIN32)
// Pruebas en el PC: CREW_MANDO=archivo. Cada vez que el archivo aparece se lee, se borra y se pulsa lo que dice, una orden
// por linea: "botones(hex) segundos [gatillo_izq gatillo_der lx ly rx ry]"
static void MandoVivo(uint8_t* e, PPCContext& ctx) {
  static const char* archivo = std::getenv("CREW_MANDO");
  if (!archivo) return;
  struct Orden { unsigned b = 0; double s = 0; int lt = 0, rt = 0, lx = 0, ly = 0, rx = 0, ry = 0; };
  static std::vector<Orden> cola;
  static Reloj::time_point desde;
  static uint32_t paquete = 0;
  if (FILE* f = std::fopen(archivo, "rb")) {
    char l[200];
    const bool vacia = cola.empty();
    while (std::fgets(l, sizeof l, f)) {
      Orden o;
      if (l[0] == '!') { cola.clear(); desde = Reloj::now(); continue; }  // tira lo que quede por hacer
      if (std::sscanf(l, "%x %lf %d %d %d %d %d %d", &o.b, &o.s, &o.lt, &o.rt, &o.lx, &o.ly, &o.rx, &o.ry) >= 2) cola.push_back(o);
    }
    std::fclose(f);
    std::remove(archivo);
    if (vacia) desde = Reloj::now();
  }
  while (!cola.empty() && std::chrono::duration<double>(Reloj::now() - desde).count() >= cola.front().s) {
    cola.erase(cola.begin());
    desde = Reloj::now();
  }
  const Orden o = cola.empty() ? Orden{} : cola.front();
  auto w = [&](int i, int v) { e[i] = uint8_t(v >> 8); e[i + 1] = uint8_t(v); };
  ++paquete;
  w(0, int(paquete >> 16)); w(2, int(paquete)); w(4, int(o.b));
  e[6] = uint8_t(o.lt); e[7] = uint8_t(o.rt);
  w(8, o.lx); w(10, o.ly); w(12, o.rx); w(14, o.ry);
  ctx.r3.u64 = 0;
}
#endif

void LibreMando(uint8_t* estado);  // camara libre (libre.cpp)
void MotoMando(const uint8_t* estado);  // manejo.cpp

// XInputGetState(usuario, estado): con la prueba activa, el mando virtual
extern "C" REX_FUNC(sub_838B6730) {
  const uint32_t usuario = ctx.r3.u32, estado = ctx.r4.u32;
  __imp__sub_838B6730(ctx, base);
  static const bool principal = [] {
    auto* hilo = rex::system::XThread::GetCurrentThread();
    REXLOG_INFO("[prueba] el mando lo lee '{}'", hilo ? std::string(hilo->name()) : std::string());
    if (hilo && hilo->name().starts_with("Main")) thecrew::ApuntaPrincipal();
    return true;
  }();
  (void)principal;
  if (usuario == 0 && estado && ctx.r3.u32 == 0) {
    // START (+) y BACK (-) a la vez durante 3 s: salir
    static std::atomic<int64_t> desde{0};
    const int64_t ahora = std::chrono::duration_cast<std::chrono::milliseconds>(Reloj::now() - inicio).count() + 1;
    if ((base[estado + 5] & 0x30) == 0x30) {
      int64_t d = 0;
      if (!desde.compare_exchange_strong(d, ahora) && ahora - d >= 3000) pide_salir.store(true);
    } else {
      desde.store(0);
    }
  }
#if defined(_WIN32)
  if (usuario == 0 && estado) MandoVivo(base + estado, ctx);
#endif
  if (usuario == 0 && estado && ctx.r3.u32 == 0) thecrew::RelojesMando(base + estado), crew_sirena_mando(base + estado), LibreMando(base + estado), MotoMando(base + estado);
  if (!activa.load(std::memory_order_relaxed) || usuario != 0 || !estado) return;
  const uint32_t p = lecturas.fetch_add(1, std::memory_order_relaxed) + 1;
  const double s = std::chrono::duration<double>(Reloj::now() - inicio).count();
  uint16_t botones = 0;
  uint8_t acelera = 0;
  int16_t giro = 0;
  if (conduce.load(std::memory_order_relaxed)) {
    static const uint8_t acelerador = uint8_t(std::clamp(REXCVAR_GET(thecrew_acelera), 0, 255));
    acelera = acelerador;
    static const int g = std::clamp(REXCVAR_GET(thecrew_giro), 0, 32767);
    giro = int16_t(g * ((int(s) / 4) % 3 - 1));  // izquierda, recto y derecha suaves
  } else if (pausa.load(std::memory_order_relaxed)) {
    if (s - 2.0 * int(s / 2.0) < 0.3) botones = 0x2000;  // B: salir de la pausa
  } else if (s > 15) {
    // Start y A alternados, 0,6 s cada 3 s
    const double m = s - 6.0 * int(s / 6.0);
    if (m < 0.6) {
      botones = 0x0010;
    } else if (m >= 3.0 && m < 3.6) {
      botones = 0x1000;
    }
  }
  uint8_t* e = base + estado;
  auto w16 = [&](int o, uint16_t v) {
    e[o] = uint8_t(v >> 8);
    e[o + 1] = uint8_t(v);
  };
  w16(0, uint16_t(p >> 16));
  w16(2, uint16_t(p));
  w16(4, botones);
  e[6] = 0;
  e[7] = acelera;
  w16(8, uint16_t(giro));
  w16(10, 0);
  w16(12, 0);
  w16(14, 0);
  ctx.r3.u64 = 0;
}
