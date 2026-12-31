// La sirena y las luces de los coches de policia que conduce el jugador (los de Calling All Units, de la version de PC). El juego de la 360 ya sabe hacerlo con sus
// patrullas: un byte del coche enciende el sonido (+0x358, condicion 12 de los sonidos), un mensaje a sus piezas enciende las luces animadas (82790890) y una luz
// que cuelga del coche va cambiando de color (82387C78 y 8278A830). A los del jugador no se lo ponia nadie.
// Se enciende y se apaga pulsando la palanca izquierda. En los demas coches la palanca es el claxon, mientras se mantiene: el byte +0x357 (condicion 11 de los
// sonidos), que en esta version del juego solo lo ponen los demas coches.
#include <algorithm>
#include <atomic>
#include <bit>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <iterator>

#include <rex/cvar.h>
#include <rex/logging.h>

#include "thecrew_init.h"

REXCVAR_DEFINE_BOOL(thecrew_sirena, true, "The Crew", "Los coches de policia del jugador: pulsar la palanca izquierda enciende y apaga la sirena y las luces");
REXCVAR_DEFINE_DOUBLE(thecrew_sirena_luz, 1.0, "The Crew", "Fuerza de la luz que la sirena echa alrededor (0: ninguna)");

extern "C" REX_FUNC(sub_824EE3A8);  // crea(fabrica, id*, ?, transformacion de donde, 0, texto) -> entidad
extern "C" REX_FUNC(sub_82387908);  // referencia(donde, entidad): se queda a cero sola si la entidad desaparece
extern "C" REX_FUNC(sub_829AFAF0);  // cuelga(transformacion, entidad)
extern "C" REX_FUNC(sub_8238C7E8);  // entidad -> su luz
extern "C" REX_FUNC(sub_824805D0);  // reparte(quien, mensaje, piezas)
extern "C" REX_FUNC(sub_8299C728);
extern "C" REX_FUNC(sub_8299C660);
extern "C" REX_FUNC(sub_8299C7F0);  // las tres: la transformacion ha cambiado
extern "C" REX_FUNC(__imp__sub_822DAC90);  // reservar(bytes, alineacion)

namespace {
constexpr uint32_t kModelos[] = {0x794A10D, 0x794A1AD, 0x794B27B, 0x794B419, 0x794B546, 0x794B635, 0x794B751, 0x794B8B3, 0x794BA55, 0x794BE8C, 0x794BFB9,
                                 0x794C400, 0x794C502, 0x794C5C6, 0x794C709, 0x794C762, 0x794C8DE, 0x794C988, 0x794CAE4, 0x794CC0F, 0x794CCF1, 0x7E202C0};
constexpr uint32_t kLuz = 0x7842B6E;  // Car_LightBar_Police_SRT8
// Los colores de sus patrullas (LightBarGradient): cuando, y rojo, verde y azul; da dos vueltas por segundo
constexpr float kColores[][4] = {{0.f, .788f, .204f, .204f},   {.128f, .788f, .204f, .204f}, {.17f, .204f, .204f, .788f},  {.357f, .204f, .204f, .788f}, {.406f, .588f, .588f, .588f},
                                 {.592f, .588f, .588f, .588f}, {.635f, .2f, .2f, .784f},     {.834f, .204f, .204f, .788f}, {.881f, .788f, .204f, .204f}, {1.f, .784f, .204f, .204f}};

uint32_t g_coche = 0, g_ref = 0;  // el coche con la sirena; y la referencia a su luz
bool g_puesta = false;
std::atomic<bool> g_pide{false}, g_pulsada{false};
bool g_policia = false;

void Pon(uint8_t* base, uint32_t d, float f) { REX_STORE_U32(d, std::bit_cast<uint32_t>(f)); }

template <class F, class... A>
uint32_t Llama(const PPCContext& ctx, uint8_t* base, F* f, A... a) {
  PPCContext x = ctx;
  x.r1.u64 = ctx.r1.u32 - 0x300;
  REX_STORE_U32(x.r1.u32, ctx.r1.u32);
  PPCRegister* r[] = {&x.r3, &x.r4, &x.r5, &x.r6, &x.r7, &x.r8};
  int i = 0;
  ((r[i++]->u64 = static_cast<uint64_t>(a)), ...);
  f(x, base);
  return x.r3.u32;
}

// La luz que cuelga del coche: se crea la primera vez y luego solo se enciende y se apaga
uint32_t Luz(const PPCContext& ctx, uint8_t* base, uint32_t coche, bool crea) {
  if (!g_ref) {
    if (!crea) return 0;
    g_ref = Llama(ctx, base, __imp__sub_822DAC90, 0x50, 0x10);
    if (!g_ref) return 0;
    for (uint32_t i = 0; i < 0x50; i += 4) REX_STORE_U32(g_ref + i, 0);
    REX_STORE_U64(g_ref, ~0ull);
  }
  uint32_t luz = REX_LOAD_U32(g_ref + 8);
  if (!luz && crea) {
    const uint32_t fabrica = REX_LOAD_U32(REX_LOAD_U32(0x83AFE088) + 0x14CC), id = g_ref + 0x40;
    REX_STORE_U64(id, kLuz);
    luz = Llama(ctx, base, sub_824EE3A8, fabrica, id, 0x83A92A30, coche + 8, 0, 0x82012B68);
    if (!luz) return 0;
    Llama(ctx, base, sub_82387908, g_ref, luz);
    if (const uint32_t t = REX_LOAD_U32(luz + 0x120)) {
      Llama(ctx, base, sub_829AFAF0, t, coche);
      for (uint32_t i = 0; i < 16; ++i) Pon(base, t + 0x80 + 4 * i, i % 5 ? (i == 14 ? 2.6f : 0.f) : 1.f);  // sin girar, por encima del techo
      REX_STORE_U32(t + 0x20, REX_LOAD_U32(t + 0x20) | 4);
      for (auto* f : {sub_8299C728, sub_8299C660, sub_8299C7F0}) Llama(ctx, base, f, t, 1);
    }
    REXLOG_INFO("[sirena] luz {:X} en el coche {:X}", luz, coche);
  }
  return luz ? Llama(ctx, base, sub_8238C7E8, luz) : 0;
}

// A los materiales animados de sus piezas (la barra del techo y los focos): de serie salen siempre encendidos
void Luces(const PPCContext& ctx, uint8_t* base, uint32_t coche, bool si) {
  const uint32_t piezas = REX_LOAD_U32(coche + 0x4F4), aviso = ctx.r1.u32 - 0x100;
  if (!piezas) return;
  REX_STORE_U8(aviso, si);
  Llama(ctx, base, sub_824805D0, piezas, aviso, piezas + 0x7C);
}

void Enciende(const PPCContext& ctx, uint8_t* base, uint32_t coche, bool si) {
  g_puesta = si;
  REX_STORE_U8(coche + 0x358, si);
  Luces(ctx, base, coche, si);
  if (REXCVAR_GET(thecrew_sirena_luz) > 0)
    if (const uint32_t l = Luz(ctx, base, coche, si)) {
      REX_STORE_U8(l + 0x274, si);
      Pon(base, l + 0x290, float(REXCVAR_GET(thecrew_sirena_luz)));
      Pon(base, l + 0x2BC, 0.f), Pon(base, l + 0x2C0, 0.f);
    }
  REXLOG_INFO("[sirena] {}", si ? "encendida" : "apagada");
}
}  // namespace

// Lo que se lee del mando (prueba.cpp): cuenta nada mas pulsar la palanca (al soltarla parecia tardar un segundo, prueba 21), y no si ya estaba pulsada la otra (camara libre)
void crew_sirena_mando(const uint8_t* e) {
  static bool baja = false;
  const bool izq = e[5] & 0x40, der = e[5] & 0x80;
  if (izq && !baja && !der) g_pide.store(true);
  baja = izq;
  g_pulsada.store(izq && !der);
}
// Cada cuadro, en el hilo principal (libre.cpp, 827234E0: solo conduciendo)
void crew_sirena_cuadro(const PPCContext& ctx, uint8_t* base) {
  if (!REXCVAR_GET(thecrew_sirena)) return;
  const bool pide = g_pide.exchange(false);
  const uint32_t app = REX_LOAD_U32(0x83AFE088), jugadores = app ? uint32_t(REX_LOAD_U32(app + 0x14D0)) : 0, coche = jugadores ? uint32_t(REX_LOAD_U32(jugadores + 0x30C)) : 0;
  const uint32_t piezas = coche ? uint32_t(REX_LOAD_U32(coche + 0x4F4)) : 0;
  if (!coche) return;
  if (coche != g_coche) g_coche = coche, g_puesta = false, g_ref = 0;  // otro coche (o ninguno): la luz del de antes se va con el
  if (!piezas) return;
  const uint64_t modelo = REX_LOAD_U64(piezas + 0x218);
  g_policia = std::find(std::begin(kModelos), std::end(kModelos), modelo) != std::end(kModelos);
  if (!g_policia) return;
  if (pide) Enciende(ctx, base, coche, !g_puesta);
  else if (static uint32_t s_vez = 0; ++s_vez % 16 == 0) Luces(ctx, base, coche, g_puesta);  // las piezas llegan mas tarde que el coche, y cambian al tunearlo
  if (!g_puesta) return;
  REX_STORE_U8(coche + 0x358, 1);
  if (REXCVAR_GET(thecrew_sirena_luz) <= 0) return;
  const uint32_t l = Luz(ctx, base, coche, false);
  if (!l) return;
  const float fase = float(std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count() % 500) / 500.f;
  size_t i = 1;
  while (i + 1 < std::size(kColores) && kColores[i][0] < fase) ++i;
  const float *a = kColores[i - 1], *b = kColores[i], q = std::clamp((fase - a[0]) / (b[0] - a[0]), 0.f, 1.f);
  for (uint32_t k = 0; k < 3; ++k) Pon(base, l + 0x27C + 4 * k, a[k + 1] + (b[k + 1] - a[k + 1]) * q);
  Pon(base, l + 0x288, 1.f);
}
// Que sonidos tocan: la condicion 12 (+0x1B0) es la sirena del coche (+0x208), y deja el si o el no en +0x180. El juego borra la del jugador cada cuadro
extern "C" REX_FUNC(__imp__sub_82E54C90);
extern "C" REX_FUNC(sub_82E54C90) {
  if (g_puesta && REX_LOAD_U32(ctx.r3.u32 + 0x1B0) == 12 && REX_LOAD_U32(ctx.r3.u32 + 0x208) == g_coche) {
    REX_STORE_U8(ctx.r3.u32 + 0x180, 1);
    return;
  }
  if (!g_policia && REX_LOAD_U32(ctx.r3.u32 + 0x1B0) == 11 && g_coche && REX_LOAD_U32(ctx.r3.u32 + 0x208) == g_coche && REXCVAR_GET(thecrew_sirena)) {
    const bool suena = g_pulsada.load();
    if (static bool s_antes = false; s_antes != suena) {
      s_antes = suena;
      REXLOG_INFO("[claxon] {}", suena ? "suena" : "calla");
    }
    REX_STORE_U8(ctx.r3.u32 + 0x180, suena);
    return;
  }
  __imp__sub_82E54C90(ctx, base);
}
