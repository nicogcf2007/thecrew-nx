// A cuantos FPS va el juego con menos overclock, medido en la propia consola: con ZL + ZR + cruceta arriba durante 2 s va probando
// varios relojes (unos 3 minutos y medio) mientras se conduce o se esta parado, y al acabar los suelta. Los cambia el programa de
// relojes que ya tenga la consola (sys-clk, Horizon OC). Cada prueba se repite tres veces en distinto orden, para que el sitio por
// el que se pasa pese parecido en todas. El marcador parpadea con cada cambio, y tres veces al terminar. Repetir el gesto lo corta.
// El resultado queda en logs/medida.txt.
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <string>

#include <rex/cvar.h>
#include <rex/logging.h>

#include "prueba.h"

REXCVAR_DEFINE_BOOL(thecrew_mide_relojes, true, "The Crew", "ZL + ZR + cruceta arriba 2 s al conducir: mide los FPS con varios relojes de la consola");

extern std::atomic<bool> crew_sin_marcador;    // libre.cpp
extern std::atomic<bool> crew_distancia_fija;  // distancias.cpp: la distancia de dibujo, quieta en su minimo
std::atomic<uint64_t> crew_pausa_us{0};        // espera.cpp: lo que ha dormido el hilo principal esperando al siguiente cuadro

#if defined(__SWITCH__)
extern "C" int RexSwitchClocksForce(const uint32_t* hz);  // switch_sysclk.cpp
extern "C" int RexSwitchClocksRead(uint32_t* hz);
#else
static uint32_t g_puestos[3];
static int RexSwitchClocksForce(const uint32_t* hz) { return std::copy(hz, hz + 3, g_puestos), 1; }
static int RexSwitchClocksRead(uint32_t* hz) { return std::copy(g_puestos, g_puestos + 3, hz), 1; }
#endif

namespace {
using Reloj = std::chrono::steady_clock;
struct Punto { uint32_t cpu, gpu, mem; };  // en decimas de MHz
constexpr Punto kPuntos[] = {{17850, 6144, 16000}, {17850, 4608, 16000}, {17850, 6144, 13312}, {17850, 4608, 13312}, {15810, 4608, 13312},
                             {14280, 4608, 13312}, {12240, 4608, 13312}, {10200, 4608, 13312}, {14280, 6144, 16000}, {10200, 6144, 16000}};
constexpr int kN = int(std::size(kPuntos)), kRondas = 3;
constexpr double kAsienta = 2, kMide = 5;  // segundos
struct Suma { double s = 0, libre = 0; int n = 0; float real[3] = {}; } g_suma[kN];
std::atomic<int> g_pide{0};
int g_paso = -1;        // -1: no se esta midiendo
double g_en_paso = 0;   // segundos desde el ultimo cambio
int g_adios = 0;        // cuadros que quedan del parpadeo final
Reloj::time_point g_antes;
uint64_t g_pausa_antes = 0;

int Orden(int paso) {  // ida, vuelta y otra ida empezando por la mitad
  const int r = paso / kN, i = paso % kN;
  return r == 1 ? kN - 1 - i : r == 2 ? (i + kN / 2) % kN : i;
}
bool Pon(const Punto& p) {
  REXLOG_WARN("[relojes] paso {}: se piden {:.1f} / {:.1f} / {:.1f} MHz", g_paso, p.cpu / 10.0, p.gpu / 10.0, p.mem / 10.0);  // un aviso se guarda al momento
  const uint32_t hz[3] = {p.cpu * 100000, p.gpu * 100000, p.mem * 100000};
  return RexSwitchClocksForce(hz) != 0;
}
void Acaba(const char* titulo) {
  Pon({0, 0, 0});
  g_paso = -1;
  crew_distancia_fija.store(false);
  g_adios = 90;
  std::string t = titulo;
  for (int i = 0; i < kN; ++i) {
    const Suma& s = g_suma[i];
    if (!s.n) continue;
    char l[220];
    std::snprintf(l, sizeof l, "  %6.1f / %5.1f / %6.1f (%6.1f / %5.1f / %6.1f): %5.2f FPS, %4.1f ms por cuadro, le sobran %4.1f ms, %d cuadros\n", kPuntos[i].cpu / 10.0,
                  kPuntos[i].gpu / 10.0, kPuntos[i].mem / 10.0, s.real[0], s.real[1], s.real[2], s.n / s.s, 1000 * s.s / s.n, s.libre / 1000 / s.n, s.n);
    t += l;
  }
  thecrew::Avisa(t);
}
}  // namespace

// El mando 1, como lo da XInput. Con los dos gatillos a fondo la cruceta no le llega al juego
void thecrew::RelojesMando(uint8_t* e) {
  if (!REXCVAR_GET(thecrew_mide_relojes) || e[6] < 200 || e[7] < 200) return;
  static Reloj::time_point desde;
  static bool hecho = false;
  if (!(e[5] & 1)) {
    desde = {}, hecho = false;
    return;
  }
  e[5] &= 0xF0;
  const auto ya = Reloj::now();
  if (desde == Reloj::time_point{}) desde = ya;
  if (!hecho && ya - desde > std::chrono::seconds(2)) hecho = true, g_pide.store(1);
}

// En cada cuadro presentado
void thecrew::RelojesCuadro() {
  if (g_adios > 0) crew_sin_marcador.store(--g_adios / 15 % 2 != 0);
  const bool pide = g_pide.exchange(0) != 0;
  if (g_paso < 0 && !pide) return;
  const auto ya = Reloj::now();
  const double dt = std::chrono::duration<double>(ya - g_antes).count();
  const uint64_t pausa = crew_pausa_us.load(std::memory_order_relaxed), libre = pausa - g_pausa_antes;
  g_antes = ya, g_pausa_antes = pausa;
  if (g_paso < 0) {
    std::fill(std::begin(g_suma), std::end(g_suma), Suma{});
    g_paso = 0, g_en_paso = 0;
    crew_distancia_fija.store(true);
    if (Pon(kPuntos[Orden(0)])) return thecrew::Avisa("--- relojes: empieza la medida ---\n");
    return Acaba("--- relojes: la consola no deja cambiarlos (hace falta sys-clk u Horizon OC) ---\n");
  }
  if (pide) return Acaba("--- relojes: cortado; hasta aqui: ---\n");
  g_en_paso += dt;
  crew_sin_marcador.store(g_en_paso < 0.5);
  Suma& s = g_suma[Orden(g_paso)];
  if (g_en_paso > kAsienta && dt < 0.25) s.s += dt, s.libre += double(libre), ++s.n;  // una carga no cuenta
  if (g_en_paso < kAsienta + kMide) return;
  uint32_t hz[3] = {};
  RexSwitchClocksRead(hz);
  for (int i = 0; i < 3; ++i) s.real[i] = float(hz[i]) / 1e6f;
  g_en_paso = 0;
  if (++g_paso == kN * kRondas) return Acaba("--- relojes: CPU / GPU / memoria en MHz (entre parentesis, los que habia de verdad): ---\n");
  Pon(kPuntos[Orden(g_paso)]);
}

void thecrew::RelojesSuelta() {
  if (g_paso >= 0) Pon({0, 0, 0});
}
