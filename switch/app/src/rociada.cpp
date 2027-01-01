// El agua que levantan las ruedas con el suelo mojado, que la 360 no tiene y la version de PC si. Aqui se apunta donde pisa cada rueda y lo deprisa que va; las
// gotas las hace el motor (kVsRociada, fh1_dk_lluvia.cpp).
#include "rociada.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <iterator>
#include <mutex>

#include <rex/cvar.h>
#include <rex/logging.h>

#include "thecrew_init.h"

REXCVAR_DEFINE_INT32(thecrew_rociada, 100, "The Crew", "Agua que levantan las ruedas con el suelo mojado, en % (0: nada)");

std::atomic<float> crew_rociada_mojado{0};

namespace {
struct Rueda {
  uint32_t cual = 0;
  double cuando = -1, sitio[3] = {}, marcha[3] = {};
  double lento = 1;  // con cuadros muy largos el juego va a camara lenta: cuanto
} g_ruedas[64];
struct Camara { double cuando = -1; float sitio[3] = {}; } g_camaras[8];
uint32_t g_camara = 0;
std::mutex g_cierra;

double Ahora() {
  static const auto cero = std::chrono::steady_clock::now();
  return std::chrono::duration<double>(std::chrono::steady_clock::now() - cero).count();
}
bool Seco() { return crew_rociada_mojado.load(std::memory_order_relaxed) < .05f || REXCVAR_GET(thecrew_rociada) <= 0; }
}  // namespace

void crew_rociada_rueda(uint32_t rueda, const float* sitio) {
  if (Seco()) return;
  static bool dicho = false;
  if (!dicho) {
    dicho = true;
    REXLOG_INFO("[rociada] suelo mojado: una rueda pisa en {:.1f} {:.1f} {:.1f}", sitio[0], sitio[1], sitio[2]);
  }
  const double ahora = Ahora();
  std::lock_guard<std::mutex> l(g_cierra);
  Rueda* mia = nullptr;
  Rueda* vieja = g_ruedas;
  for (Rueda& r : g_ruedas) {
    if (r.cual == rueda) { mia = &r; break; }
    if (r.cuando < vieja->cuando) vieja = &r;
  }
  if (!mia) mia = vieja, *mia = {}, mia->cual = rueda;
  const double dt = ahora - mia->cuando;
  double v[3], rapidez = 0;
  if (mia->cuando >= 0 && dt < .005) return;  // otro paso del mismo cuadro
  for (int i = 0; i < 3; ++i) v[i] = (sitio[i] - mia->sitio[i]) / dt, rapidez += v[i] * v[i];
  // Lo que se aparta del paso anterior se reparte: los cuadros no duran todos igual. Un salto (recolocar, otro coche) empieza de cero
  const bool vale = mia->cuando >= 0 && dt < 1 && rapidez < 150. * 150.;
  for (int i = 0; i < 3; ++i) mia->marcha[i] = vale ? mia->marcha[i] + (v[i] - mia->marcha[i]) * .3 : 0, mia->sitio[i] = sitio[i];
  mia->cuando = ahora;
  if (vale) mia->lento += (std::max(dt / .045, 1.) - mia->lento) * .3;
}

void crew_rociada_camara(const float* sitio) {
  if (Seco()) return;
  std::lock_guard<std::mutex> l(g_cierra);
  Camara& c = g_camaras[g_camara++ % std::size(g_camaras)];
  c.cuando = Ahora(), std::copy_n(sitio, 3, c.sitio);
}

uint32_t crew_rociada_lee(const float* c, crew::Rociada (&sale)[crew::kRociadaRuedas]) {
  if (Seco()) return 0;
  const double ahora = Ahora();
  std::lock_guard<std::mutex> l(g_cierra);
  // Lo que se dibuja es de hace uno o mas cuadros: las ruedas se llevan a donde estaban entonces
  double cuando = ahora, menos = 1;
  for (const Camara& k : g_camaras) {
    if (k.cuando < 0) continue;
    const double s = std::abs(k.sitio[0] - c[3]) + std::abs(k.sitio[1] - c[7]) + std::abs(k.sitio[2] - c[11]);
    if (s < menos) menos = s, cuando = k.cuando;
  }
  struct Cerca { double lejos; crew::Rociada r; } todas[std::size(g_ruedas)];
  uint32_t n = 0;
  for (const Rueda& r : g_ruedas) {
    if (r.cuando < 0 || ahora - r.cuando > .7) continue;
    const double v = std::sqrt(r.marcha[0] * r.marcha[0] + r.marcha[1] * r.marcha[1]) * r.lento;
    const float fuerza = float(std::clamp((v - 5) / 28, 0., 1.)) * crew_rociada_mojado.load(std::memory_order_relaxed);
    if (fuerza < .02f) continue;
    const double t = std::clamp(cuando - r.cuando, -.5, .5);
    Cerca& q = todas[n];
    q.lejos = 0;
    for (int i = 0; i < 3; ++i) {
      double d = r.sitio[i] + r.marcha[i] * t - c[4 * i + 3];
      if (i < 2) d -= 256 * std::round(d / 256);  // la fisica cuenta desde un origen cercano, que va de 256 en 256 m
      q.r.sitio[i] = float(d), q.r.marcha[i] = float(r.marcha[i] * r.lento), q.lejos += d * d;
    }
    if (q.lejos > 70. * 70.) continue;
    q.r.sitio[3] = fuerza, q.r.marcha[3] = float((r.cual / 176) % 97);
    ++n;
  }
  const uint32_t da = std::min(n, crew::kRociadaRuedas);
  std::partial_sort(todas, todas + da, todas + n, [](const Cerca& a, const Cerca& b) { return a.lejos < b.lejos; });
  for (uint32_t i = 0; i < da; ++i) sale[i] = todas[i].r;
  static bool dicho = false;
  if (da && !dicho) {
    dicho = true;
    REXLOG_INFO("[rociada] la primera: {} ruedas, a {:.1f} m", n, std::sqrt(todas[0].lejos));
  }
  return da;
}
