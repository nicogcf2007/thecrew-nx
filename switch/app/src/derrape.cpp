// El chirrido de los coches de la calle. El evento Traffic_Wheels hace sonar «Traffic_Brake_Squeal» con
// el volumen igual al freno (de 0 a 1), y la IA del trafico conduce a toquecitos de freno de hasta 0,28
// varias veces por segundo: coches que circulan tan tranquilos chirrian como si derraparan. Aqui el
// sonido solo ve los frenazos de verdad. Rivales y policia usan otros eventos y no se tocan.
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <map>
#include <mutex>
#include <utility>

#include <rex/cvar.h>
#include <rex/logging.h>

#include "thecrew_init.h"

REXCVAR_DEFINE_BOOL(thecrew_derrape_notas, false, "The Crew", "Pruebas: anotar lo que resbalan las ruedas de cada coche para el sonido");

REXCVAR_DEFINE_BOOL(thecrew_trafico_suave, true, "The Crew", "Los coches de la calle solo chirrian cuando frenan de verdad (false: con cada toque de freno, como el juego)");

namespace {
float Real(uint8_t* base, uint32_t d) {
  union { uint32_t u; float f; } x{REX_LOAD_U32(d)};
  return x.f;
}
std::mutex g_m;
}  // namespace

namespace {
// Cada variable de sonido de cada coche: la mayor desde la ultima vez que se anoto
void Anota(uint8_t* base, uint32_t evento, uint32_t s, uint32_t cual, float x, const char* que) {
  if (!REXCVAR_GET(thecrew_derrape_notas)) return;
  static std::map<std::pair<uint32_t, uint32_t>, std::pair<uint32_t, float>> v;
  std::lock_guard<std::mutex> l(g_m);
  auto& [n, mayor] = v[{s, cual}];
  mayor = std::max(mayor, std::fabs(x));
  const uint32_t fis = REX_LOAD_U32(REX_LOAD_U32(s + 0x1EC) + 0x84);
  if (cual == 2) mayor = std::fabs(x);  // la velocidad de ahora
  if (cual == 0x23) {  // el freno: cada vez que cambia de tramo
    static std::map<uint32_t, int> antes;
    const int tramo = x < 0.05f ? 0 : x < 0.5f ? 1 : x < 1.5f ? 2 : 3;
    int& t = antes[s];
    if (t != tramo) REXLOG_INFO("[freno] {:08X} fisica {:08X} de {} a {}: {:.2f} (freno {:.2f}, de mano {:.2f}) a {:.1f} m/s", s, fis, t, tramo, x, Real(base, fis + 0xAC), Real(base, fis + 0xB0), v[{s, 2u}].second);
    t = tramo;
  }
  if (n++ % 40) return;
  const uint32_t f = REX_LOAD_U32(REX_LOAD_U32(s + 0x1EC) + 0x84);
  REXLOG_INFO("[derrape] {} {:08X} fisica {:08X} variable {:X} ahora {:.3f} mayor {:.3f} evento {:08X}", que, s, f, cual, x, mayor, evento);
  mayor = 0;
}
}  // namespace

namespace {
double Ahora() { return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); }

struct Coche {
  uint32_t s = 0;
  float freno = 0;       // el freno suavizado
  double frenada = 0;    // cuando se calculo
  double completo = -9;  // cuando pidio las revoluciones: el trafico corriente no las usa nunca
};
Coche g_coches[256];
Coche& Busca(uint32_t s) {
  Coche& c = g_coches[(s ^ s >> 8) >> 4 & 255];
  if (c.s != s) c = Coche{s};
  return c;
}

// Lo que oye el evento del trafico: 2 velocidad, 3 resbalon de lado (m/s, a tope con 10), 0x23 freno
float Suave(uint32_t s, uint32_t cual, float x) {
  if (cual != 3 && cual != 5 && cual != 0x23) return x;
  Coche& c = Busca(s);
  const double t = Ahora();
  if (cual == 5) c.completo = t;
  if (cual == 5 || t - c.completo < 2) return x;
  if (cual == 3) return std::copysign(std::max(0.f, std::fabs(x) - 1), x);
  const float f = std::min(x, 1.f), dt = float(std::min(t - c.frenada, 1.0));
  c.frenada = t;
  c.freno += (f - c.freno) * (1 - std::exp(-dt / (f > c.freno ? 0.5f : 0.15f)));
  return std::clamp((c.freno - 0.35f) / 0.45f, 0.f, 1.f);
}
}  // namespace

// Variable de sonido de una rueda o del coche (evento, sonido del coche, cual) -> f1
extern "C" REX_FUNC(__imp__sub_82B70BA0);
extern "C" REX_FUNC(sub_82B70BA0) {
  const uint32_t s = ctx.r4.u32, cual = ctx.r5.u32, evento = ctx.r3.u32;
  __imp__sub_82B70BA0(ctx, base);
  Anota(base, evento, s, cual, float(ctx.f1.f64), "rueda");
}
extern "C" REX_FUNC(__imp__sub_82E5D2B8);
extern "C" REX_FUNC(sub_82E5D2B8) {
  const uint32_t s = ctx.r4.u32, cual = ctx.r5.u32, evento = ctx.r3.u32;
  __imp__sub_82E5D2B8(ctx, base);
  const float x = float(ctx.f1.f64);
  if (REXCVAR_GET(thecrew_trafico_suave)) {
    ctx.f1.f64 = Suave(s, cual, x);
    if (cual == 0x23) Anota(base, evento, s, 0x123, float(ctx.f1.f64), "suave");
  }
  Anota(base, evento, s, cual, x, "coche");
}
