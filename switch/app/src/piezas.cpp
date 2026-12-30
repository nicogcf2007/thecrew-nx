// Las piezas que se ganan al completar una habilidad. El servidor contestaba con la pieza en la respuesta (+0x30: lista de hasta 3
// identificadores) y el juego la guardaba en el inventario (82A59A00) y ensenaba la tarjeta. Sin servidor la lista llega vacia. Los
// datos de que pieza da cada habilidad si estan en el disco, y el juego los lee para ensenarla en el panel de medallas: 82936E90
// (r3 -> habilidad, r4 medalla de 1 a 4, r5 -> pieza, r6 -> ya la tienes). Aqui se rellena la respuesta con esa misma pieza.
// Lo mismo con la experiencia y el dinero: el juego los calcula antes de enviar la habilidad (823FBB68: los de la zona, ZoneXp_By_Skill y
// ZoneDollar_By_Skill, por sus factores) y el servidor los devolvia con el extra de la medalla (skill_medal_bonus, en la tabla de progresion).
#include <algorithm>
#include <atomic>
#include <bit>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <utility>

#include <rex/cvar.h>
#include <rex/logging.h>

#include "thecrew_init.h"

REXCVAR_DEFINE_BOOL(thecrew_piezas, true, "The Crew", "Al completar una habilidad, entregar la pieza que toca segun la medalla (antes la mandaba el servidor)");

REXCVAR_DEFINE_BOOL(thecrew_premio_habilidad, true, "The Crew", "Al completar una habilidad, sumar su experiencia y su dinero (antes los mandaba el servidor)");

void CrewRegalos(const PPCContext& ctx, uint8_t* base, uint32_t marcha);  // paquetes.cpp
uint32_t CrewClase(uint8_t* base, uint32_t mision);

extern "C" REX_FUNC(__imp__sub_834756C0);
extern "C" REX_FUNC(__imp__sub_823FBB68);
extern "C" REX_FUNC(__imp__sub_82A59B38);
extern "C" REX_FUNC(sub_825CDE50);  // habilidad en curso
extern "C" REX_FUNC(sub_823F95B8);  // sus puntos -> medalla
extern "C" REX_FUNC(sub_82936E90);  // habilidad y medalla -> pieza
extern "C" REX_FUNC(sub_823C0998);  // un elemento mas en la lista
extern "C" REX_FUNC(sub_82390DD8);  // identificador -> mision
extern "C" REX_FUNC(sub_82667118);  // identificador -> ficha de la mision (+0x84 tipo: 0x2B con medallas, +0x8C premio)
extern "C" REX_FUNC(sub_8295CB60);          // ficha -> lleva medallas?
extern "C" REX_FUNC(sub_829C8170);  // mision y puntos -> medalla (0 ninguna, 1 bronce... 4 platino)
extern "C" REX_FUNC(sub_823F15E0);  // comprobar que es una mision
extern "C" REX_FUNC(sub_8249A6B0);  // comprobar que es un premio
extern "C" REX_FUNC(sub_8237E738);  // identificador -> entidad del disco
extern "C" REX_FUNC(sub_8237E780);  // soltarla
extern "C" REX_FUNC(sub_8293F180);  // comprobar que es una regla de premio
extern "C" REX_FUNC(sub_82C46780);  // regla -> lista de plantillas y niveles
extern "C" REX_FUNC(sub_8293F7E8);  // soltar la lista
extern "C" REX_FUNC(sub_8261D0A0);  // plantilla, nivel y rareza -> pieza
extern "C" REX_FUNC(sub_8292DCA0);  // ya la tienes?

namespace {
constexpr uint32_t kApp = 0x83AFE088, kPeticionHabilidad = 0x7958, kPeticionRegalos = 0x75C8, kRespuestaMision = 0x820157EC;  // en el servicio (+0x1510): peticion +0x88, respuesta +0x8C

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

// Los puntos con los que acaba una mision -> su medalla. -1: esa mision no lleva medallas (82A56B80 lo mira igual)
int MedallaDeMision(PPCContext& ctx, uint8_t* base, uint32_t hueco, uint32_t puntos) {
  const uint32_t app = REX_LOAD_U32(kApp);
  ctx.r3.u64 = REX_LOAD_U32(app + 0x152C), ctx.r4.u64 = hueco;
  sub_82667118(ctx, base);
  if (!ctx.r3.u32) return -1;
  sub_8295CB60(ctx, base);  // lleva medallas? Las 82 de historia, 17 de faccion y 6 mas, segun el tipo y la categoria de la ficha
  if (!ctx.r3.u8) return -1;
  ctx.r3.u64 = REX_LOAD_U32(app + 0x14CC), ctx.r4.u64 = hueco;
  sub_82390DD8(ctx, base);
  sub_823F15E0(ctx, base);
  if (!ctx.r3.u32) return -1;
  REXLOG_INFO("[piezas] medallas de la mision: {} / {} / {} / {}", REX_LOAD_U32(ctx.r3.u32 + 0x370), REX_LOAD_U32(ctx.r3.u32 + 0x36C), REX_LOAD_U32(ctx.r3.u32 + 0x368), REX_LOAD_U32(ctx.r3.u32 + 0x364));
  ctx.r4.u64 = puntos;
  sub_829C8170(ctx, base);
  return ctx.r3.s32;
}

// Plantilla de la pieza de una mision y su nivel. Es 829370A0, que parte de lo que se ve en el mapa y no de la mision: la regla de premio
// (la de la ficha o la primera de la mision) da una lista {plantilla, nivel}.
bool PlantillaDeMision(PPCContext& ctx, uint8_t* base, uint32_t hueco, uint64_t& plantilla, uint32_t& nivel) {
  const uint32_t app = REX_LOAD_U32(kApp), marco = ctx.r1.u32, regla = marco + 0x58, entidad = marco + 0x50, lista = marco + 0x60;
  REX_STORE_U64(regla, ~0ull);
  ctx.r3.u64 = REX_LOAD_U32(app + 0x152C), ctx.r4.u64 = hueco;
  sub_82667118(ctx, base);
  if (const uint32_t ficha = ctx.r3.u32) {
    ctx.r3.u64 = REX_LOAD_U32(ficha + 0x8C);
    sub_8249A6B0(ctx, base);
    if (ctx.r3.u32) REX_STORE_U64(regla, REX_LOAD_U64(ctx.r3.u32 + 8));
  }
  if (REX_LOAD_U64(regla) == ~0ull) {
    ctx.r3.u64 = REX_LOAD_U32(app + 0x14CC), ctx.r4.u64 = hueco;
    sub_82390DD8(ctx, base);
    sub_823F15E0(ctx, base);
    if (ctx.r3.u32 && REX_LOAD_U32(ctx.r3.u32 + 0x378) >> 14) REX_STORE_U64(regla, REX_LOAD_U64(REX_LOAD_U32(ctx.r3.u32 + 0x374)));
  }
  if (REX_LOAD_U64(regla) == ~0ull) return false;
  ctx.r3.u64 = entidad, ctx.r4.u64 = regla, ctx.r5.u64 = 0;
  sub_8237E738(ctx, base);
  bool hay = false;
  if (REX_LOAD_U32(entidad)) {
    ctx.r3.u64 = REX_LOAD_U32(entidad);
    sub_8293F180(ctx, base);
    if (ctx.r3.u32) {
      REX_STORE_U32(lista, marco + 0x70);  // sitio para 32 en la pila
      REX_STORE_U32(lista + 4, 0x2020);
      ctx.r4.u64 = lista;
      sub_82C46780(ctx, base);
      if (REX_LOAD_U32(lista + 4) >> 14) {
        const uint32_t e = REX_LOAD_U32(lista);
        plantilla = REX_LOAD_U64(e), nivel = REX_LOAD_U32(e + 8), hay = true;
      }
      ctx.r3.u64 = lista;
      sub_8293F7E8(ctx, base);
    }
  }
  ctx.r3.u64 = entidad;
  sub_8237E780(ctx, base);
  return hay;
}

// La pieza de una mision: la misma cuenta, con otra lista en la respuesta (+0x3C) y otros campos de venta (+0x84 y +0x88)
uint64_t PiezaDeMision(PPCContext& ctx, uint8_t* base, uint64_t mision, uint32_t puntos, int& medalla, uint32_t& nivel, bool& tiene) {
  const uint32_t app = REX_LOAD_U32(kApp), pila = ctx.r1.u32, hueco = pila - 0x60;
  const uint32_t jugador = REX_LOAD_U32(REX_LOAD_U32(app + 0x1514) + 0x474);
  uint64_t pieza = ~0ull, plantilla = ~0ull;
  ctx.r1.u32 = pila - 0x400;
  REX_STORE_U32(ctx.r1.u32, pila);
  REX_STORE_U64(hueco, mision);
  medalla = MedallaDeMision(ctx, base, hueco, puntos);
  if (jugador && medalla && PlantillaDeMision(ctx, base, hueco, plantilla, nivel)) {
    const uint32_t rareza = REX_LOAD_U32(0x83A62CB8 + 4 * (medalla >= 3 ? 2 : medalla == 2 ? 1 : 0));  // bronce, plata y oro
    REX_STORE_U64(hueco + 8, plantilla);
    REX_STORE_U64(hueco + 24, ~0ull);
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

// Lo que ensena la pantalla final (82C0E438): experiencia +0x70 y dinero +0x74, +0x78 y +0x7C. Los ponia el servidor; vacios, salian ceros aunque el
// premio se diera. La cuenta es la de recompensas() en parches.py: por segundo[nivel] x factor x medalla, mas el dinero de regalo de la mision.
// Las de faccion pagan segun lo que duran (+0x300: 0 corta, 1 media, 2 larga) y el nivel del jugador, no el de la mision: es lo que anuncia su ficha
constexpr uint32_t kFactor = 0x51C, kFactorFaccion = 0x534;  // experiencia y, detras, dinero
bool DeFaccion(uint8_t* base, uint32_t mision) {
  const uint32_t clase = CrewClase(base, mision);
  return clase >= 4 && clase <= 6 && REX_LOAD_U32(mision + 0x300) <= 2;
}
void Ensena(PPCContext& ctx, uint8_t* base, uint32_t peticion, uint32_t respuesta, int medalla) {
  const uint32_t app = REX_LOAD_U32(kApp), tabla = REX_LOAD_U32(app + kProgresion), jugador = REX_LOAD_U32(REX_LOAD_U32(app + 0x1514) + 0x474);
  ctx.r3.u64 = REX_LOAD_U32(app + 0x14CC), ctx.r4.u64 = peticion + 0x30;
  sub_82390DD8(ctx, base);
  sub_823F15E0(ctx, base);
  const uint32_t mision = ctx.r3.u32;
  if (!mision || !tabla || !jugador || !REX_LOAD_U8(mision + 0x32C)) return;
  const bool faccion = DeFaccion(base, mision);
  const uint32_t factor = tabla + (faccion ? kFactorFaccion + 12 * REX_LOAD_U32(mision + 0x300) : kFactor);
  const uint32_t maximo = REX_LOAD_U32(mision + 0x320), suyo = REX_LOAD_U32(jugador + 0x20), nivel = maximo && !faccion ? std::min(suyo, maximo) : suyo;
  const auto f = [&](uint32_t donde) { return std::bit_cast<float>(REX_LOAD_U32(donde)); };
  const uint32_t m = 4 * (medalla > 1 ? medalla - 1 : 0);
  const auto exp = static_cast<uint32_t>(f(tabla + 0x1F8 + 4 * nivel) * f(factor) * f(tabla + 0x594 + m));
  const auto dinero = static_cast<uint32_t>(f(tabla + 0x2C0 + 4 * nivel) * f(factor + 4) * f(tabla + 0x5A4 + m)) + REX_LOAD_U32(mision + 0x394);
  REX_STORE_U32(respuesta + 0x70, suyo < REX_LOAD_U32(tabla + kNivelMaximo) ? exp : 0);
  for (const uint32_t c : {0x74u, 0x78u, 0x7Cu}) REX_STORE_U32(respuesta + c, dinero);
  REXLOG_INFO("[piezas] se ensenan {} de experiencia y {} de dinero", exp, dinero);
}

// Mision acabada (respuesta 820157EC). Peticion: +0x30 cual, +0x38 puntos
void EntregaMision(PPCContext& ctx, uint8_t* base, uint32_t peticion, uint32_t respuesta) {
  const uint32_t lista = respuesta + 0x3C, puntos = REX_LOAD_U32(peticion + 0x38);
  if (REX_LOAD_U32(lista + 8)) return;
  const uint64_t mision = REX_LOAD_U64(peticion + 0x30);
  uint32_t nivel = 0;
  int medalla = -1;
  bool tiene = false;
  const uint64_t pieza = PiezaDeMision(ctx, base, mision, puntos, medalla, nivel, tiene);
  Ensena(ctx, base, peticion, respuesta, medalla);
  if (pieza && pieza != ~0ull && !tiene) {
    ctx.r3.u64 = lista;
    sub_823C0998(ctx, base);
    if (const uint32_t e = REX_LOAD_U32(lista + 8) == 1 ? REX_LOAD_U32(lista + 0x14) : 0) {
      REX_STORE_U64(e + 8, pieza);
      REX_STORE_U32(respuesta + 0x88, REX_LOAD_U32(respuesta + 0x84));
    }
  }
  REXLOG_INFO("[piezas] mision {:016X}: {} puntos, medalla {}, pieza {:016X} de nivel {}{}", mision, puntos, medalla, pieza, nivel, tiene ? ", ya la tenias" : "");
}
}  // namespace

void CrewIntroduccion(const PPCContext& ctx, uint8_t* base);  // paquetes.cpp
void crew_retos_cuadro(PPCContext& ctx, uint8_t* base);  // retos.cpp
int crew_retos_puntos();
extern "C" REX_FUNC(__imp__sub_82475FF0);  // la mision, cada cuadro; +0x568 fase
#if !defined(_WIN32)
extern "C" REX_FUNC(sub_82475FF0) {
  __imp__sub_82475FF0(ctx, base);
  CrewIntroduccion(ctx, base);
  crew_retos_cuadro(ctx, base);
}
#else
// Pruebas en el PC: con un archivo "gana" que lleve los puntos, la mision en marcha acaba ganada con ellos
extern "C" REX_FUNC(sub_8246C988);          // darla por ganada
extern "C" REX_FUNC(sub_82D62778);          // entidad, a que otra, 0 y con que velocidad
// Con un archivo "llega" que lleve las direcciones del jugador y de otra entidad (la meta), salta alli, como en el paso TeleportEntity.
// En una mision o conduciendo sin mision (libre.cpp)
void crew_prueba_llega(PPCContext& ctx, uint8_t* base) {
  static uint32_t jugador = 0, meta = 0;
  static float a[3], rumbo[2];  // con tres numeros detras, a ese sitio; y se le vuelve a llevar unas cuantas veces, hasta que el suelo este cargado
  static int leidos = 0, quedan = 0;
  static uint32_t copia[0xC0];  // "JUGADOR guarda": apunta donde esta y hacia donde mira; "JUGADOR vuelve": lo deja como entonces
  if (FILE* x = std::fopen("llega", "rb")) {
    int veces = 10;
    char que[20] = "";
    if (std::fscanf(x, "%x %19s", &jugador, que) == 2 && (!std::strcmp(que, "guarda") || !std::strcmp(que, "vuelve"))) {
      std::fclose(x), std::remove("llega");
      if (que[0] == 'g') for (uint32_t i = 0; i < 0xC0; ++i) copia[i] = REX_LOAD_U32(jugador + 4 * i);
      if (que[0] == 'v') leidos = 6, quedan = 1;
      REXLOG_INFO("[piezas] prueba: {} el sitio del jugador {:08X}", que, jugador);
      if (que[0] == 'g') return;
    } else {
    std::rewind(x);
    rumbo[0] = rumbo[1] = 0;  // y con dos mas detras de las veces, mirando hacia ahi
    leidos = std::min(5, std::fscanf(x, "%x %x %f %f %f %d %f %f", &jugador, &meta, a, a + 1, a + 2, &veces, rumbo, rumbo + 1));
    std::fclose(x);
    std::remove("llega");
    quedan = leidos == 5 ? veces : leidos >= 2 ? 1 : 0;
    REXLOG_INFO("[piezas] prueba: el jugador {:08X} salta a {:08X} ({:.0f} {:.0f} {:.0f})", jugador, meta, a[0], a[1], a[2]);
    }
  }
  if (!quedan) return;
  --quedan;
  const PPCContext antes = ctx;
  if (leidos == 6) {
    meta = (ctx.r1.u32 - 0x2000) & ~15u;
    for (uint32_t i = 0; i < 0xC0; ++i) REX_STORE_U32(meta + 4 * i, i >= 0x60 && i < 0x98 ? copia[i] : uint32_t(REX_LOAD_U32(jugador + 4 * i)));
    ctx.r1.u64 = meta - 0x400;
  }
  if (leidos == 5) {  // la meta: una copia del jugador, con otro sitio
    meta = (ctx.r1.u32 - 0x2000) & ~15u;
    for (uint32_t o = 0; o < 0x300; o += 4) REX_STORE_U32(meta + o, REX_LOAD_U32(jugador + o));
    const auto real = [&](uint32_t o) { return std::bit_cast<float>(REX_LOAD_U32(o)); };
    const float v[3] = {real(meta + 0x1F4), real(meta + 0x1F8), real(meta + 0x1FC)};
    int sitios = 0;
    for (uint32_t o = meta + 0x180; o < meta + 0x260; o += 4) {
      if (!(std::abs(real(o) - v[0]) < 5) || !(std::abs(real(o + 4) - v[1]) < 5) || !(std::abs(real(o + 8) - v[2]) < 5)) continue;
      for (int i = 0; i < 3; ++i) REX_STORE_U32(o + 4 * i, std::bit_cast<uint32_t>(a[i]));
      ++sitios, o += 8;
    }
    if (const float n = std::hypot(rumbo[0], rumbo[1]); n > 0.1f) {
      const float x = rumbo[0] / n, y = rumbo[1] / n, g = std::atan2(-x, y) / 2;
      const float ejes[12] = {y, -x, 0, 0, x, y, 0, 0, 0, 0, 1, 0}, giro[4] = {0, 0, std::sin(g), std::cos(g)};
      for (int i = 0; i < 12; ++i) REX_STORE_U32(meta + 0x180 + 4 * i, std::bit_cast<uint32_t>(ejes[i]));
      for (int i = 0; i < 4; ++i) REX_STORE_U32(meta + 0x1E0 + 4 * i, std::bit_cast<uint32_t>(giro[i]));
    }
    REXLOG_INFO("[piezas] prueba: de {:.0f} {:.0f} {:.0f}, {} sitios", v[0], v[1], v[2], sitios);
    ctx.r1.u64 = meta - 0x400;
  }
  ctx.r3.u64 = jugador, ctx.r4.u64 = meta, ctx.r6.u64 = 0, ctx.f1.f64 = 10;
  sub_82D62778(ctx, base);
  ctx = antes;
}
static uint32_t g_puntos_prueba = 0;
extern "C" REX_FUNC(sub_82475FF0) {
  const uint32_t mision = ctx.r3.u32;
  __imp__sub_82475FF0(ctx, base);
  CrewIntroduccion(ctx, base);
  crew_retos_cuadro(ctx, base);
  static uint32_t vez = 0, antes_fase = 0;
  const uint32_t fase = REX_LOAD_U32(mision + 0x568);
  if (fase != antes_fase) REXLOG_INFO("[piezas] prueba: mision {:08X} fase {:X} -> {:X}, marcas {:08X}", mision, antes_fase, fase, REX_LOAD_U32(mision + 0x59C));
  antes_fase = fase;
  if (++vez % 8) return;
  crew_prueba_llega(ctx, base);
  if (fase != 4 && fase != 5) return;
  FILE* x = std::fopen("gana", "rb");
  if (!x) return;
  if (std::fscanf(x, "%u", &g_puntos_prueba) != 1) g_puntos_prueba = 1000;
  std::fclose(x);
  std::remove("gana");
  REXLOG_INFO("[piezas] prueba: mision ganada con {} puntos (fase {})", g_puntos_prueba, fase);
  const PPCContext antes = ctx;
  ctx.r3.u64 = mision, ctx.r4.u64 = 0;
  sub_8246C988(ctx, base);
  ctx = antes;
}
#endif

#if defined(_WIN32)
// Pruebas: por donde va la preparacion de una mision (+0x26C, de 0 a 0x17)
extern "C" REX_FUNC(__imp__sub_82E343E0);
extern "C" REX_FUNC(sub_82E343E0) {
  const uint32_t yo = ctx.r3.u32;
  __imp__sub_82E343E0(ctx, base);
  REXLOG_INFO("[piezas] prueba: preparar {:08X} empieza, paso {}, mision {:08X}, meta {:08X}{:08X}", yo, REX_LOAD_U32(yo + 0x26C), REX_LOAD_U32(yo + 0x290), REX_LOAD_U32(yo + 0x278), REX_LOAD_U32(yo + 0x27C));
}
extern "C" REX_FUNC(__imp__sub_82E33108);
extern "C" REX_FUNC(sub_82E33108) {
  const uint32_t yo = ctx.r3.u32;
  REXLOG_INFO("[piezas] prueba: preparar {:08X} acaba en el paso {}", yo, REX_LOAD_U32(yo + 0x26C));
  __imp__sub_82E33108(ctx, base);
}
extern "C" REX_FUNC(__imp__sub_82E35778);
extern "C" REX_FUNC(sub_82E35778) {
  const uint32_t yo = ctx.r3.u32, a = REX_LOAD_U32(yo + 0x26C);
  __imp__sub_82E35778(ctx, base);
  if (const uint32_t b = REX_LOAD_U32(yo + 0x26C); a != b) REXLOG_INFO("[piezas] prueba: preparar {:08X} paso {} -> {}", yo, a, b);
}
#endif

// Comprar piezas sueltas en el tuneador (NPCService_R_BuyItem). La respuesta generica del parche deja puesto su codigo de error: al volver al
// menu el juego decia «Los servicios de The Crew no estan disponibles», echaba al jugador a la portada y la compra se perdia, con cualquier
// coche. Las piezas las guarda el juego de su propia peticion (82A59AB8); de la respuesta solo mira el error (+8) y los saldos que quedan (+0xC
// dolares, +0x10 creditos, +0x14 fichas). Lo gastado lo lleva el jugador junto a cada saldo y 82630BB8 lo pone a cero justo antes de enviar.
REXCVAR_DEFINE_BOOL(thecrew_compra_piezas, true, "The Crew", "Comprar piezas en el tuneador (antes contestaba el servidor)");
extern "C" REX_FUNC(__imp__sub_82630BB8);
namespace {
constexpr uint32_t kCompraPieza = 0x82015B94;  // la clase de la peticion
constexpr uint32_t kSaldos[3][2] = {{0x68, 0x70}, {0x7C, 0x80}, {0x84, 0x88}};  // en el jugador: lo que tiene y lo gastado sin enviar
uint32_t g_queda[3];
bool g_enviado = false;
uint32_t Jugador(uint8_t* base) {
  const uint32_t app = REX_LOAD_U32(kApp), sesion = app ? REX_LOAD_U32(app + 0x1514) : 0;
  return sesion ? REX_LOAD_U32(sesion + 0x474) : 0;
}
void CompraPiezas(uint8_t* base, uint32_t respuesta) {
  const uint32_t jugador = Jugador(base);
  if (!jugador) return;
  for (int i = 0; i < 3; ++i) REX_STORE_U32(respuesta + 0xC + 4 * i, g_enviado ? g_queda[i] : REX_LOAD_U32(jugador + kSaldos[i][0]));
  REX_STORE_U32(respuesta + 8, 0);
  REXLOG_INFO("[piezas] compra en el tuneador: quedan {} dolares, {} creditos y {} fichas", REX_LOAD_U32(respuesta + 0xC), REX_LOAD_U32(respuesta + 0x10),
              REX_LOAD_U32(respuesta + 0x14));
}
}  // namespace
// Enviar lo comprado (r3 el servicio, +0x7A84 cuantas peticiones hay)
extern "C" REX_FUNC(sub_82630BB8) {
  if (const uint32_t jugador = REX_LOAD_U32(ctx.r3.u32 + 0x7A84) ? Jugador(base) : 0) {
    for (int i = 0; i < 3; ++i) {
      const uint32_t tiene = REX_LOAD_U32(jugador + kSaldos[i][0]), gasta = REX_LOAD_U32(jugador + kSaldos[i][1]);
      g_queda[i] = tiene > gasta ? tiene - gasta : 0;
    }
    g_enviado = true;
  }
  __imp__sub_82630BB8(ctx, base);
}

// Lo que contesta cada servicio local (parches.py): r4 -> la peticion en marcha
extern "C" REX_FUNC(sub_834756C0) {
  const uint32_t marcha = ctx.r4.u32;
  if (const int puntos = crew_retos_puntos(); puntos >= 0)
    if (const uint32_t p = REX_LOAD_U32(marcha + 0x88), r = REX_LOAD_U32(marcha + 0x8C); p && r && REX_LOAD_U32(r) == kRespuestaMision) REX_STORE_U32(p + 0x38, uint32_t(puntos));
#if defined(_WIN32)
  if (const uint32_t p = REX_LOAD_U32(marcha + 0x88), r = REX_LOAD_U32(marcha + 0x8C); g_puntos_prueba && p && r && REX_LOAD_U32(r) == kRespuestaMision) {
    REX_STORE_U32(p + 0x38, std::exchange(g_puntos_prueba, 0u));
  }
#endif
  __imp__sub_834756C0(ctx, base);
  const uint32_t servicio = REX_LOAD_U32(REX_LOAD_U32(kApp) + 0x1510);
  if (servicio && marcha == servicio + kPeticionRegalos) return CrewRegalos(ctx, base, marcha);
  if (const uint32_t p = REX_LOAD_U32(marcha + 0x88), r = REX_LOAD_U32(marcha + 0x8C); p && r && REX_LOAD_U32(p) == kCompraPieza && REXCVAR_GET(thecrew_compra_piezas))
    return CompraPiezas(base, r);
  if (!REXCVAR_GET(thecrew_piezas)) return;
  const uint32_t peticion = REX_LOAD_U32(marcha + 0x88), respuesta = REX_LOAD_U32(marcha + 0x8C);
  const bool habilidad = servicio && marcha == servicio + kPeticionHabilidad;
  if (!habilidad && (!peticion || !respuesta || REX_LOAD_U32(respuesta) != kRespuestaMision)) return;
  const PPCContext antes = ctx;
  habilidad ? Entrega(ctx, base, peticion, respuesta) : EntregaMision(ctx, base, peticion, respuesta);
  ctx = antes;
}

// Reparto de los premios de una mision (rutina de parches.py, desde 82A56B80): r26 -> respuesta+0x10 (+0x10 cual), r27 puntos. La rutina
// tomaba los puntos por la medalla y usaba sus dos ultimos bits (de 1 a 1,15 veces el premio, al azar). Se le da la medalla: 0 bronce... 3 platino.
extern "C" REX_FUNC(__imp__arreglo_recompensas);
extern "C" REX_FUNC(arreglo_recompensas) {
  const PPCContext antes = ctx;
  const uint32_t puntos = ctx.r27.u32, pila = ctx.r1.u32, hueco = pila - 0x60;
  ctx.r1.u32 = pila - 0x200;
  REX_STORE_U32(ctx.r1.u32, pila);
  REX_STORE_U64(hueco, REX_LOAD_U64(ctx.r26.u32 + 0x10));
  const int medalla = MedallaDeMision(ctx, base, hueco, puntos);
  ctx = antes;
  ctx.r27.u64 = medalla > 1 ? medalla - 1 : 0;
  const uint32_t mision = ctx.r3.u32, tabla = REX_LOAD_U32(REX_LOAD_U32(kApp) + kProgresion);
  if (tabla && mision && DeFaccion(base, mision)) {  // la rutina no conoce los factores de faccion: se le ponen en el sitio de los de siempre
    const uint32_t suyo = tabla + kFactorFaccion + 12 * REX_LOAD_U32(mision + 0x300), nivel = REX_LOAD_U32(mision + 0x320);
    const uint64_t antes_factor = REX_LOAD_U64(tabla + kFactor);
    REX_STORE_U64(tabla + kFactor, REX_LOAD_U64(suyo));
    REX_STORE_U32(mision + 0x320, 0);
    __imp__arreglo_recompensas(ctx, base);
    REX_STORE_U64(tabla + kFactor, antes_factor);
    REX_STORE_U32(mision + 0x320, nivel);
  } else {
    __imp__arreglo_recompensas(ctx, base);
  }
  ctx.r27 = antes.r27;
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
