// A cuantos FPS va el juego con menos overclock, medido en la propia consola: con ZL + ZR + cruceta arriba durante 2 s va probando
// varios relojes (unos 3 minutos y medio) mientras se conduce o se esta parado, y al acabar los suelta. Los cambia el programa de
// relojes que ya tenga la consola (sys-clk, Horizon OC). Cada prueba se repite tres veces en distinto orden, para que el sitio por
// el que se pasa pese parecido en todas. El marcador parpadea con cada cambio, y tres veces al terminar. Repetir el gesto lo corta.
// El resultado queda en logs/medida.txt.
// Con la cruceta abajo en vez de arriba: los relojes quietos (procesador a 1224, que asi manda el) y va quitando de una en una las
// mejoras de kAjustes, para saber cuanto ahorra cada una. Mejor parado, con el coche quieto en un sitio cargado.
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <iterator>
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
struct Ajuste { const char *nombre, *quitado; };  // sin nombre: todo puesto (dos veces: la diferencia entre las dos es el error de la medida)
constexpr Ajuste kAjustes[] = {{nullptr, nullptr}, {"crew_lejos_rapido", "0"}, {"crew_materiales_recuerda", "0"}, {"crew_anticipar_materiales", "false"},
                               {nullptr, nullptr}, {"crew_cargas_en_linea", "0"}, {"crew_anticipar_texturas", "false"}, {"*", ""}};
constexpr Punto kQuieto = {12240, 6144, 16000};
constexpr int kNPuntos = int(std::size(kPuntos)), kNAjustes = int(std::size(kAjustes)), kNMax = std::max(kNPuntos, kNAjustes), kRondas = 3;
bool g_ajustes = false;  // que se mide: los relojes o los ajustes
int kN = kNPuntos;
std::string g_habia[kNAjustes];
constexpr double kAsienta = 2, kMide = 5;  // segundos
struct Suma { double s = 0, libre = 0; int n = 0; float real[3] = {}; } g_suma[kNMax];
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
// Pone lo que toca medir en ese paso: unos relojes o un ajuste quitado (y los demas, como estaban)
void Quita(int cual) {
  for (int i = 0; i < kNAjustes; ++i) {
    const Ajuste& a = kAjustes[i];
    if (!a.nombre || a.nombre[0] == '*') continue;
    const bool fuera = cual >= 0 && (cual == i || (kAjustes[cual].nombre && kAjustes[cual].nombre[0] == '*'));
    rex::cvar::SetFlagByName(a.nombre, fuera ? a.quitado : g_habia[i]);
  }
}
bool PonPaso() {
  const int i = Orden(g_paso);
  if (!g_ajustes) return Pon(kPuntos[i]);
  REXLOG_WARN("[relojes] paso {}: {}", g_paso, !kAjustes[i].nombre ? "todo puesto" : kAjustes[i].nombre[0] == '*' ? "todo quitado" : kAjustes[i].nombre);
  return Quita(i), true;
}
void Acaba(const char* titulo) {
  if (g_ajustes) Quita(-1);
  Pon({0, 0, 0});
  g_paso = -1;
  crew_distancia_fija.store(false);
  g_adios = 90;
  std::string t = titulo;
  for (int i = 0; i < kN; ++i) {
    const Suma& s = g_suma[i];
    if (!s.n) continue;
    char l[220];
    if (g_ajustes) {
      std::snprintf(l, sizeof l, "  %-28s (%6.1f / %5.1f / %6.1f): %5.2f FPS, %5.2f ms por cuadro, le sobran %4.1f ms, %d cuadros\n",
                    !kAjustes[i].nombre ? "todo puesto" : kAjustes[i].nombre[0] == '*' ? "todo quitado" : kAjustes[i].nombre, s.real[0], s.real[1], s.real[2],
                    s.n / s.s, 1000 * s.s / s.n, s.libre / 1000 / s.n, s.n);
      t += l;
      continue;
    }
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
  if (!(e[5] & 3)) {
    desde = {}, hecho = false;
    return;
  }
  const int cual = e[5] & 1 ? 1 : 2;
  e[5] &= 0xF0;
  const auto ya = Reloj::now();
  if (desde == Reloj::time_point{}) desde = ya;
  if (!hecho && ya - desde > std::chrono::seconds(2)) hecho = true, g_pide.store(cual);
}

// En cada cuadro presentado
void thecrew::RelojesCuadro() {
  if (g_adios > 0) crew_sin_marcador.store(--g_adios / 15 % 2 != 0);
  const int pide = g_pide.exchange(0);
  if (g_paso < 0 && !pide) return;
  const auto ya = Reloj::now();
  const double dt = std::chrono::duration<double>(ya - g_antes).count();
  const uint64_t pausa = crew_pausa_us.load(std::memory_order_relaxed), libre = pausa - g_pausa_antes;
  g_antes = ya, g_pausa_antes = pausa;
  if (g_paso < 0) {
    std::fill(std::begin(g_suma), std::end(g_suma), Suma{});
    g_ajustes = pide == 2, kN = g_ajustes ? kNAjustes : kNPuntos;
    g_paso = 0, g_en_paso = 0;
    crew_distancia_fija.store(true);
    if (g_ajustes) {
      for (int i = 0; i < kNAjustes; ++i) g_habia[i] = kAjustes[i].nombre ? rex::cvar::GetFlagByName(kAjustes[i].nombre) : std::string();
      Pon(kQuieto);  // si la consola no deja, se mide igual con los que haya
      return PonPaso(), thecrew::Avisa("--- ajustes: empieza la medida ---\n");
    }
    if (PonPaso()) return thecrew::Avisa("--- relojes: empieza la medida ---\n");
    return Acaba("--- relojes: la consola no deja cambiarlos (hace falta sys-clk u Horizon OC) ---\n");
  }
  if (pide) return Acaba(g_ajustes ? "--- ajustes: cortado; hasta aqui, quitando: ---\n" : "--- relojes: cortado; hasta aqui: ---\n");
  g_en_paso += dt;
  crew_sin_marcador.store(g_en_paso < 0.5);
  Suma& s = g_suma[Orden(g_paso)];
  if (g_en_paso > kAsienta && dt < 0.25) s.s += dt, s.libre += double(libre), ++s.n;  // una carga no cuenta
  if (g_en_paso < kAsienta + (g_ajustes ? 7 : kMide)) return;
  uint32_t hz[3] = {};
  RexSwitchClocksRead(hz);
  for (int i = 0; i < 3; ++i) s.real[i] = float(hz[i]) / 1e6f;
  g_en_paso = 0;
  if (++g_paso == kN * kRondas) return Acaba(g_ajustes ? "--- ajustes: lo que va quitando cada vez ---\n" : "--- relojes: CPU / GPU / memoria en MHz (entre parentesis, los que habia de verdad): ---\n");
  PonPaso();
}

void thecrew::RelojesSuelta() {
  if (g_paso >= 0) Pon({0, 0, 0});
}
