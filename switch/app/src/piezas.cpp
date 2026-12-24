// Las piezas que se ganan al completar una habilidad. El servidor contestaba con la pieza en la respuesta (+0x30: lista de hasta 3
// identificadores) y el juego la guardaba en el inventario (82A59A00) y ensenaba la tarjeta. Sin servidor la lista llega vacia. Los
// datos de que pieza da cada habilidad si estan en el disco, y el juego los lee para ensenarla en el panel de medallas: 82936E90
// (r3 -> habilidad, r4 medalla de 1 a 4, r5 -> pieza, r6 -> ya la tienes). Aqui se rellena la respuesta con esa misma pieza.
// Lo mismo con la experiencia y el dinero: el juego los calcula antes de enviar la habilidad (823FBB68: los de la zona, ZoneXp_By_Skill y
// ZoneDollar_By_Skill, por sus factores) y el servidor los devolvia con el extra de la medalla (skill_medal_bonus, en la tabla de progresion).
#include <atomic>
#include <bit>
#include <cstdint>

#include <rex/cvar.h>
#include <rex/logging.h>

#include "thecrew_init.h"

REXCVAR_DEFINE_BOOL(thecrew_piezas, true, "The Crew", "Al completar una habilidad, entregar la pieza que toca segun la medalla (antes la mandaba el servidor)");

REXCVAR_DEFINE_BOOL(thecrew_premio_habilidad, true, "The Crew", "Al completar una habilidad, sumar su experiencia y su dinero (antes los mandaba el servidor)");

extern "C" REX_FUNC(__imp__sub_834756C0);
extern "C" REX_FUNC(__imp__sub_823FBB68);
extern "C" REX_FUNC(__imp__sub_82A59B38);
extern "C" REX_FUNC(sub_825CDE50);  // habilidad en curso
extern "C" REX_FUNC(sub_823F95B8);  // sus puntos -> medalla
extern "C" REX_FUNC(sub_82936E90);  // habilidad y medalla -> pieza
extern "C" REX_FUNC(sub_823C0998);  // un elemento mas en la lista
extern "C" REX_FUNC(sub_82390DD8);  // identificador -> mision
extern "C" REX_FUNC(sub_829370A0);  // mision -> plantilla de su pieza y nivel (solo lo usaba el servidor)
extern "C" REX_FUNC(sub_8261D0A0);  // plantilla, nivel y rareza -> pieza
extern "C" REX_FUNC(sub_8292DCA0);  // ya la tienes?

namespace {
constexpr uint32_t kApp = 0x83AFE088, kPeticionHabilidad = 0x7958, kRespuestaMision = 0x820157EC;  // en el servicio (+0x1510): peticion +0x88, respuesta +0x8C

constexpr uint32_t kProgresion = 0x15F8, kExpNivel = 0x128, kNivelMaximo = 0x128;  // exp. para pasar del nivel n: +0x128 + 4n
std::atomic<uint32_t> g_exp{0}, g_dinero{0};  // lo que vale la ultima habilidad enviada

// Experiencia y dinero ganados: los ensena el panel (82C0E4F8) y los suma sub_82A59B38 al guardar
void Premia(uint8_t* base, uint32_t respuesta, uint32_t medalla) {
  uint32_t exp = g_exp.exchange(0), dinero = g_dinero.exchange(0);
  const uint32_t tabla = REX_LOAD_U32(REX_LOAD_U32(kApp) + kProgresion);
  if (!REXCVAR_GET(thecrew_premio_habilidad) || !tabla || medalla < 1 || medalla > 4) return;
  const auto extra = [&](uint32_t donde) { return std::bit_cast<float>(REX_LOAD_U32(tabla + donde + 4 * (medalla - 1))); };
  exp = static_cast<uint32_t>(exp * extra(0x5B4)), dinero = static_cast<uint32_t>(dinero * extra(0x5C4));
  REX_STORE_U32(respuesta + 0x50, exp);
  REX_STORE_U32(respuesta + 0x60, exp);
  REX_STORE_U32(respuesta + 0x64, dinero);
  REX_STORE_U32(respuesta + 0x68, dinero);
  REXLOG_INFO("[piezas] medalla {}: {} de experiencia y {} de dinero", medalla, exp, dinero);
}

void Entrega(PPCContext& ctx, uint8_t* base, uint32_t peticion, uint32_t respuesta) {
  const uint32_t app = REX_LOAD_U32(kApp), pila = ctx.r1.u32, hueco = pila - 0x60;
  const uint64_t habilidad = REX_LOAD_U64(peticion + 0x38);
  const uint32_t puntos = REX_LOAD_U32(peticion + 0x40), lista = respuesta + 0x30, gestor = REX_LOAD_U32(app + 0x1520);
  if (!gestor || REX_LOAD_U32(lista + 8)) return;
  ctx.r1.u32 = pila - 0x200;
  REX_STORE_U32(ctx.r1.u32, pila);
  uint32_t medalla = 0;
  ctx.r3.u64 = gestor;
  sub_825CDE50(ctx, base);
  if (ctx.r3.u32) {
    ctx.r4.u64 = puntos;
    sub_823F95B8(ctx, base);
    medalla = ctx.r3.u32;
  }
  Premia(base, respuesta, medalla);
  uint64_t pieza = ~0ull;
  uint8_t tiene = 0;
  bool hay = false;
  if (medalla >= 1 && medalla <= 4) {
    REX_STORE_U64(hueco, habilidad);
    REX_STORE_U64(hueco + 8, ~0ull);
    REX_STORE_U8(hueco + 16, 0);
    ctx.r3.u64 = hueco, ctx.r4.u64 = medalla, ctx.r5.u64 = hueco + 8, ctx.r6.u64 = hueco + 16;
    sub_82936E90(ctx, base);
    hay = ctx.r3.u8 != 0;
    pieza = REX_LOAD_U64(hueco + 8), tiene = REX_LOAD_U8(hueco + 16);
  }
  bool dada = false;
  if (hay && pieza != ~0ull && pieza && !tiene) {
    ctx.r3.u64 = lista;
    sub_823C0998(ctx, base);  // no fiarse de lo que devuelve: nadie en el juego lo usa y la optimizacion lo quita (REX_DEAD_DEF)
    if (const uint32_t e = REX_LOAD_U32(lista + 8) == 1 ? REX_LOAD_U32(lista + 0x14) : 0) {
      REX_STORE_U64(e + 8, pieza);
      REX_STORE_U32(respuesta + 0x74, REX_LOAD_U32(respuesta + 0x70));  // iguales: pieza nueva; distintos: repetida y vendida
      dada = true;
    }
  }
  ctx.r1.u32 = pila;
  REXLOG_INFO("[piezas] habilidad {:016X}: {} puntos, medalla {}, pieza {:016X}{}", habilidad, puntos, medalla, pieza,
              dada ? ", entregada" : tiene ? ", ya la tenias" : ", ninguna");
}

// La pieza de una mision: la misma cuenta, con otra lista en la respuesta (+0x3C) y otros campos de venta (+0x84 y +0x88)
uint64_t PiezaDeMision(PPCContext& ctx, uint8_t* base, uint64_t mision, uint32_t medalla, uint32_t& nivel, bool& tiene) {
  const uint32_t app = REX_LOAD_U32(kApp), pila = ctx.r1.u32, hueco = pila - 0x60;
  const uint32_t jugador = REX_LOAD_U32(REX_LOAD_U32(app + 0x1514) + 0x474);
  uint64_t pieza = ~0ull;
  ctx.r1.u32 = pila - 0x200;
  REX_STORE_U32(ctx.r1.u32, pila);
  REX_STORE_U64(hueco, mision);
  REX_STORE_U64(hueco + 8, ~0ull);  // plantilla: identificador y nivel seguidos
  REX_STORE_U32(hueco + 16, 0);
  REX_STORE_U64(hueco + 24, ~0ull);
  ctx.r3.u64 = REX_LOAD_U32(app + 0x14CC), ctx.r4.u64 = hueco;
  sub_82390DD8(ctx, base);
  if (ctx.r3.u32) {
    ctx.r4.u64 = hueco + 8, ctx.r5.u64 = hueco + 16;
    sub_829370A0(ctx, base);
  }
  nivel = REX_LOAD_U32(hueco + 16);
  if (jugador && REX_LOAD_U64(hueco + 8) != ~0ull) {
    const uint32_t rareza = REX_LOAD_U32(0x83A62CB8 + 4 * (medalla >= 3 ? 2 : medalla == 2 ? 1 : 0));  // bronce, plata y oro
    ctx.r3.u64 = REX_LOAD_U32(app + 0x14F8), ctx.r4.u64 = hueco + 8, ctx.r5.u64 = nivel, ctx.r6.u64 = rareza, ctx.r7.u64 = hueco + 24;
    sub_8261D0A0(ctx, base);
    pieza = REX_LOAD_U64(hueco + 24);
    if (pieza != ~0ull) {
      ctx.r3.u64 = hueco + 24, ctx.r4.u64 = hueco + 8, ctx.r5.u64 = jugador + 0x90, ctx.r6.u64 = jugador + 0x98;
      sub_8292DCA0(ctx, base);
      tiene = ctx.r3.u8 != 0;
    }
  }
  ctx.r1.u32 = pila;
  return pieza;
}

// Mision acabada (respuesta 820157EC). Peticion: +0x30 cual, +0x38 medalla. Solo unas pocas tienen pieza en el disco
void EntregaMision(PPCContext& ctx, uint8_t* base, uint32_t peticion, uint32_t respuesta) {
  const uint32_t lista = respuesta + 0x3C, medalla = REX_LOAD_U32(peticion + 0x38);
  if (REX_LOAD_U32(lista + 8)) return;
  const uint64_t mision = REX_LOAD_U64(peticion + 0x30);
  uint32_t nivel = 0;
  bool tiene = false;
  const uint64_t pieza = PiezaDeMision(ctx, base, mision, medalla, nivel, tiene);
  if (pieza && pieza != ~0ull && !tiene) {
    ctx.r3.u64 = lista;
    sub_823C0998(ctx, base);
    if (const uint32_t e = REX_LOAD_U32(lista + 8) == 1 ? REX_LOAD_U32(lista + 0x14) : 0) {
      REX_STORE_U64(e + 8, pieza);
      REX_STORE_U32(respuesta + 0x88, REX_LOAD_U32(respuesta + 0x84));
    }
  }
  REXLOG_INFO("[piezas] mision {:016X}, medalla {}: pieza {:016X} de nivel {}{}", mision, medalla, pieza, nivel, tiene ? ", ya la tenias" : "");
}
}  // namespace

// Lo que contesta cada servicio local (parches.py): r4 -> la peticion en marcha
extern "C" REX_FUNC(sub_834756C0) {
  const uint32_t marcha = ctx.r4.u32;
  __imp__sub_834756C0(ctx, base);
  if (!REXCVAR_GET(thecrew_piezas)) return;
  const uint32_t servicio = REX_LOAD_U32(REX_LOAD_U32(kApp) + 0x1510), peticion = REX_LOAD_U32(marcha + 0x88), respuesta = REX_LOAD_U32(marcha + 0x8C);
  const bool habilidad = servicio && marcha == servicio + kPeticionHabilidad;
  if (!habilidad && (!peticion || !respuesta || REX_LOAD_U32(respuesta) != kRespuestaMision)) return;
  const PPCContext antes = ctx;
  habilidad ? Entrega(ctx, base, peticion, respuesta) : EntregaMision(ctx, base, peticion, respuesta);
  ctx = antes;
}

// Lo que vale la habilidad que se va a enviar: r4 -> experiencia, r5 -> dinero
extern "C" REX_FUNC(sub_823FBB68) {
  const uint32_t exp = ctx.r4.u32, dinero = ctx.r5.u32;
  __imp__sub_823FBB68(ctx, base);
  g_exp = REX_LOAD_U32(exp), g_dinero = REX_LOAD_U32(dinero);
}

// Guardar la respuesta en el jugador (r3); r4 -> respuesta, donde el parche ha puesto el nivel, la experiencia, el dinero y los puntos que
// ya tenia. Se le suma lo ganado, subiendo de nivel como en las misiones: un punto de mejora por nivel.
extern "C" REX_FUNC(sub_82A59B38) {
  const uint32_t r = ctx.r4.u32, exp = REX_LOAD_U32(r + 0x60), dinero = REX_LOAD_U32(r + 0x68);
  const uint32_t tabla = REX_LOAD_U32(REX_LOAD_U32(kApp) + kProgresion);
  if ((exp || dinero) && tabla && REXCVAR_GET(thecrew_premio_habilidad)) {
    uint32_t nivel = REX_LOAD_U32(r + 0x20), tiene = REX_LOAD_U32(r + 0x24) + exp, puntos = REX_LOAD_U32(r + 0x2C);
    const uint32_t antes = nivel, maximo = REX_LOAD_U32(tabla + kNivelMaximo);
    while (nivel < maximo) {
      const uint32_t pide = REX_LOAD_U32(tabla + kExpNivel + 4 * nivel);
      if (!pide || tiene < pide) break;
      tiene -= pide, ++nivel, ++puntos;
    }
    if (nivel >= maximo) tiene = 0;
    REX_STORE_U32(r + 0x20, nivel);
    REX_STORE_U32(r + 0x24, tiene);
    REX_STORE_U32(r + 0x28, REX_LOAD_U32(r + 0x28) + dinero);
    REX_STORE_U32(r + 0x2C, puntos);
    REXLOG_INFO("[piezas] nivel {} -> {}, experiencia {}, dinero {}, puntos {}", antes, nivel, tiene, REX_LOAD_U32(r + 0x28), puntos);
  }
  __imp__sub_82A59B38(ctx, base);
}
