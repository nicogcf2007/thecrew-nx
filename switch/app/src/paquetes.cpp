// Los coches y piezas de pago que ya vienen en los discos (packs: CITEntityGiftPack, 47). La consola preguntaba a la tienda de Xbox cuales eran del
// jugador; esa tienda ya no existe. La entrega es la del propio juego: 824DA488 mira que le falta al jugador de un pack y lo apunta como
// pendiente ([app+0x1518]+0x60), y el concesionario da por suyos los coches de los packs pendientes (823DD8B8).
#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <rex/cvar.h>
#include <rex/logging.h>

#include "prueba.h"
#include "thecrew_init.h"

REXCVAR_DEFINE_BOOL(thecrew_packs, false, "The Crew", "Los coches y piezas de los packs que vienen en los discos cuentan como comprados");
// 2523014 es el camion gigante (Giant_Truck_A1): esta entero en los discos, pero el juego no lo vende ni viene en ningun pack
REXCVAR_DEFINE_STRING(thecrew_coches_extra, "", "The Crew", "Coches que se entregan junto a los packs: sus ids (STARTER_KIT) en hexadecimal, separados por comas");

extern "C" REX_FUNC(__imp__sub_824DA488);  // entrega(servicio de packs, pack)
extern "C" REX_FUNC(sub_82A22F48);         // gestor, id -> pack
extern "C" REX_FUNC(sub_82A48318);         // id -> clase de pieza
extern "C" REX_FUNC(sub_82A59098);         // inventario, clase, id, modelo, version -> pieza nueva
extern "C" REX_FUNC(sub_82A56810);         // inventario, pieza, origen: guardarla
extern "C" REX_FUNC(sub_8261B9D8);         // datos, id del coche, a que modelo, a que version
extern "C" REX_FUNC(sub_82A4DDA0);         // jugador, modelo, version -> ya lo tiene
extern "C" REX_FUNC(sub_823CD060);         // lista de coches entregados -> uno mas
extern "C" REX_FUNC(sub_823C05D8);         // lista de mascaras de piezas -> una mas
extern "C" REX_FUNC(sub_834717F8);         // el servidor: coche nuevo con sus piezas
extern "C" REX_FUNC(sub_82A4C6B0);         // jugador, modelo -> su coche
extern "C" REX_FUNC(sub_82A61FD8);         // jugador, lista de coches entregados, origen: guardarlos
extern "C" REX_FUNC(sub_8263B930);         // sesion, 0: guardar la partida
extern "C" REX_FUNC(__imp__sub_83471080);

extern "C" REX_FUNC(sub_827D3328);  // modelos, id -> el suyo
REXCVAR_DECLARE(uint32_t, user_language);
static constexpr uint32_t kCamion = 0x2523014, kModeloCamion = 0x2316B5B, kNombreCamion = 0x7F0C0001;

extern "C" REX_FUNC(sub_82925890);  // donde, mapa, id: busca en un mapa de piezas
extern "C" REX_FUNC(sub_824E4628);  // donde, mapa, id: busca un pack entre los entregados

// Las piezas van en cinco mapas del inventario: pinturas +0x10, llantas +0x24, pegatinas +0x38, interiores +0x4C y matriculas +0x60
static bool Tiene(const PPCContext& ctx, uint8_t* base, uint32_t pila, uint32_t inventario, uint32_t id) {
  for (const uint32_t mapa : {0x10u, 0x24u, 0x38u, 0x4Cu, 0x60u}) {
    PPCContext x = ctx;
    x.r1.u64 = pila, x.r3.u64 = pila + 0x1C0, x.r4.u64 = inventario + mapa, x.r5.u64 = id;
    sub_82925890(x, base);
    if (REX_LOAD_U32(pila + 0x1C0) != REX_LOAD_U32(inventario + mapa + 4)) return true;
  }
  return false;
}

// El servidor de mentira: los coches que se dan se montan en la respuesta de los regalos del juego (peticion en servicio+0x75C8, respuesta en su +0x8C;
// lista de coches en +0x38, hasta 20). Vale fuera de una peticion: el objeto existe siempre
struct Reparto {
  const PPCContext& antes;
  uint8_t* base;
  const uint32_t app = REX_LOAD_U32(0x83AFE088), svc = REX_LOAD_U32(app + 0x1510), datos = REX_LOAD_U32(app + 0x14F8);
  const uint32_t pila = antes.r1.u32 - 0x400, id = pila + 0x100, clase = id + 8, modelo = id + 0x10, version = id + 0x18, fallo = id + 0x20, opciones = id + 0x40;
  const uint32_t fabrica = svc + 0x8290 + 0x910;
  Reparto(const PPCContext& c, uint8_t* b) : antes(c), base(b) {
    REX_STORE_U32(pila, antes.r1.u32);
    for (uint32_t i = 0; i < 7; ++i) REX_STORE_U64(opciones + 8 * i, ~0ull);  // sin elegir pintura ni acabados: los de serie
  }
  template <class F, class... A>
  uint32_t llama(F* f, A... a) const {
    PPCContext x = antes;
    x.r1.u64 = pila;
    PPCRegister* r[] = {&x.r3, &x.r4, &x.r5, &x.r6, &x.r7, &x.r8, &x.r9};
    int i = 0;
    ((r[i++]->u64 = static_cast<uint64_t>(a)), ...);
    f(x, base);
    return x.r3.u32;
  }
  void vacia(uint32_t objeto) const {
    PPCContext ctx = antes;
    ctx.r1.u64 = pila, ctx.r3.u64 = objeto;
    REX_CALL_INDIRECT_FUNC(REX_LOAD_U32(REX_LOAD_U32(objeto) + 0x18));
  }
  bool letiene(uint32_t jugador, uint64_t cual) const {
    REX_STORE_U64(id, cual), REX_STORE_U64(modelo, ~0ull), REX_STORE_U64(version, ~0ull);
    const bool conocido = llama(sub_8261B9D8, datos, id, modelo, version) & 0xFF;
    if (cual == kCamion) {  // la tabla no conoce su modelo: sin mirarlo aparte se daba otro en cada partida
      REX_STORE_U64(modelo, kModeloCamion);
      return llama(sub_82A4C6B0, jugador, modelo) != 0;
    }
    return !conocido || (llama(sub_82A4DDA0, jugador, modelo, version) & 0xFF);
  }
  bool monta(uint32_t respuesta, uint64_t cual) const {
    const uint32_t nuevo = llama(sub_823CD060, respuesta + 0x38);
    if (!nuevo) return false;
    REX_STORE_U64(fallo, ~0ull);
    vacia(fabrica + 0x10), vacia(fabrica + 0x344);
    for (int m = 0; m < 0x78; ++m) llama(sub_823C05D8, fabrica + 0x344);
    const uint32_t mal = llama(sub_834717F8, fabrica, cual, opciones, fabrica, fallo, nuevo, 0);
    if (mal) REX_STORE_U32(respuesta + 0x40, REX_LOAD_U32(respuesta + 0x40) - 1);
    REXLOG_INFO("[packs] coche {:X} (modelo {:X}, version {:X}){}", cual, REX_LOAD_U64(modelo), REX_LOAD_U64(version), mal ? fmt::format(": no se pudo ({:X}, {:X})", mal, REX_LOAD_U64(fallo)) : "");
    return !mal;
  }
};

// Los coches extra se dan al empezar a conducir, sin pasar por la pantalla de regalos: iban en la entrega de un pack prestado (el ultimo, el del McLaren
// 12C), de 20 en 20, y cada visita al concesionario ensenaba otra vez ese pack como nuevo. Uno cada pocos cuadros: montarlo son 1,3 ms en la consola
static std::vector<uint64_t> g_extra;
static uint32_t g_dados = 0;
static void DaExtra(const PPCContext& ctx, uint8_t* base, uint32_t jugador) {
  static uint32_t s_cuadro = 0;
  if (g_extra.empty() || ++s_cuadro % 4 || !thecrew::EnEstado("Freeride")) return;
  const Reparto r{ctx, base};
  const uint32_t respuesta = r.svc ? REX_LOAD_U32(r.svc + 0x75C8 + 0x8C) : 0;
  if (!respuesta || !r.datos) return;
  while (!g_extra.empty()) {  // los que ya tiene no cuestan nada
    const uint64_t cual = g_extra.back();
    g_extra.pop_back();
    if (r.letiene(jugador, cual)) continue;
    r.vacia(respuesta);
    if (r.monta(respuesta, cual)) r.llama(sub_82A61FD8, jugador, respuesta + 0x38, 2), ++g_dados;
    r.vacia(respuesta);
    break;
  }
  if (!g_extra.empty()) return;
  REXLOG_INFO("[packs] {} coches extra nuevos", g_dados);
  if (std::exchange(g_dados, 0u)) r.llama(sub_8263B930, REX_LOAD_U32(r.app + 0x1514), 0);
}

// Lo llama el panel del jugador en cada cuadro (peliculas.cpp). Una vez por partida cargada
void crew_retos_mapa(const PPCContext& ctx, uint8_t* base);  // retos.cpp
void CrewPacks(const PPCContext& ctx, uint8_t* base) {
  crew_retos_mapa(ctx, base);
  static uint32_t s_jugador = 0;
  const uint32_t app = REX_LOAD_U32(0x83AFE088), servicio = REX_LOAD_U32(app + 0x1518), gestor = REX_LOAD_U32(app + 0x16A0);
  const uint32_t sesion = REX_LOAD_U32(app + 0x1514), jugador = sesion ? REX_LOAD_U32(sesion + 0x474) : 0;
  if (!REXCVAR_GET(thecrew_packs)) return;
  if (!jugador) return g_extra.clear(), void(s_jugador = 0);
  if (jugador == s_jugador) return DaExtra(ctx, base, jugador);
  // Con packs pendientes al iniciar sesion el juego abre su pantalla de regalos y espera para siempre a que el servidor los entregue: conduciendo ya no
  static uint32_t s_cuadro = 0;
  if (++s_cuadro % 32 || !servicio || !gestor || !thecrew::EnEstado("Freeride")) return;
  s_jugador = jugador;
  // Tabla hash con su lista: siguiente +0, clave +8, pack +0x18. Tipos: 0 creditos, 1 pase de temporada, 2 pack del mes, 3 pack de coche, 4 premio de Uplay
  const uint32_t lista = REX_LOAD_U32(gestor + 0x134);
  uint32_t vistos = 0, dados = 0;
  const uint32_t pila = ctx.r1.u32 - 0x200, entregados = jugador + 0x4E4;  // los que ya se entregaron (en la partida, DLCSet)
  REX_STORE_U32(pila, ctx.r1.u32);
  if (const uint32_t modelos = REX_LOAD_U32(app + 0x16FC)) {
    PPCContext x = ctx;
    REX_STORE_U64(pila + 0x1C0, kModeloCamion);
    x.r1.u64 = pila, x.r3.u64 = modelos, x.r4.u64 = pila + 0x1C0;
    sub_827D3328(x, base);
    if (x.r3.u32 && REX_LOAD_U32(x.r3.u32 + 0x144) == ~0u) REX_STORE_U32(x.r3.u32 + 0x144, kNombreCamion);
  }
  for (uint32_t n = REX_LOAD_U32(lista); n && n != lista && vistos < 256; n = REX_LOAD_U32(n), ++vistos) {
    const uint32_t pack = REX_LOAD_U32(n + 0x18);
    if (!pack || REX_LOAD_U32(pack) != 0x82073B28 || REX_LOAD_U32(pack + 0x130) == 0) continue;
    PPCContext x = ctx;
    x.r1.u64 = pila, x.r3.u64 = pila + 0x1C0, x.r4.u64 = entregados, x.r5.u64 = pack + 0x10;
    sub_824E4628(x, base);
    if (REX_LOAD_U32(pila + 0x1C0) != REX_LOAD_U32(entregados + 4)) continue;
    x = ctx;
    x.r3.u64 = servicio, x.r4.u64 = pack;
    __imp__sub_824DA488(x, base);
    ++dados;
  }
  g_extra.clear(), g_dados = 0;
  const std::string extra = REXCVAR_GET(thecrew_coches_extra);
  for (const char* c = extra.c_str(); *c;) {
    char* fin;
    if (const uint64_t cual = std::strtoull(c, &fin, 16)) g_extra.push_back(cual);
    c = fin == c ? c + 1 : fin;
  }
  std::reverse(g_extra.begin(), g_extra.end());  // se dan desde el final
  REXLOG_INFO("[packs] {} en los discos, {} por entregar; {} coches extra que mirar", vistos, dados, g_extra.size());
}

// Al entrar, el juego esconde los coches y piezas de los packs que la tienda no da por comprados (+0x18 de cada coche, +0x1C6 de cada preparacion):
// los ya entregados estarian en la partida pero no en el garaje. r3 jugador, r4 lista de packs sin comprar
extern "C" REX_FUNC(__imp__sub_82A58058);
extern "C" REX_FUNC(sub_82A58058) {
  if (!REXCVAR_GET(thecrew_packs)) return __imp__sub_82A58058(ctx, base);
  REXLOG_INFO("[packs] {} sin comprar segun la tienda: no se esconden", REX_LOAD_U32(ctx.r4.u32 + 4) >> 14);
}

// El servidor apunta las piezas de carroceria entregadas en 0x78 mapas de 64 bits: de la 7680 en adelante (coches de Wild Run) rechazaba el coche
// entero. Esas van sin apuntar, como nuevas: el coche (r5, si hay) se la pone igual en su hueco (r6), y la de antes queda detras
extern "C" REX_FUNC(sub_83471080) {
  const uint32_t pieza = ctx.r7.u32 & 0xFFFF, hueco = ctx.r6.u32;
  if (pieza < 0x78 * 64 || pieza == 0xFFFF || hueco < 0xB || hueco > 0x18) return __imp__sub_83471080(ctx, base);
  REX_STORE_U8(ctx.r8.u32, 0);
  if (ctx.r5.u32 && !(ctx.r9.u32 & 0xFF)) {
    const uint32_t sitio = REX_LOAD_U32(ctx.r5.u32 + 4 * (hueco + 0x24));
    REX_STORE_U16(sitio + 0xA, REX_LOAD_U16(sitio + 8));
    REX_STORE_U16(sitio + 8, pieza);
  }
  ctx.r3.u64 = 0;
}

// Al recoger los regalos el juego pide hasta 10 packs (peticion +0x30: cuantos +8, punteros +0x14, id en +8) y espera la respuesta: codigo +8 (0 bien),
// creditos +0x34 y coches +0x38 (hasta 20, como los de la compra). Las piezas se guardan aqui como las guarda 82A5A5B8. marcha: la peticion en marcha
void CrewRegalos(const PPCContext& antes, uint8_t* base, uint32_t marcha) {
  const Reparto r{antes, base};
  const uint32_t gestor = REX_LOAD_U32(r.app + 0x16A0), sesion = REX_LOAD_U32(r.app + 0x1514), jugador = sesion ? REX_LOAD_U32(sesion + 0x474) : 0;
  const uint32_t peticion = REX_LOAD_U32(marcha + 0x88), respuesta = REX_LOAD_U32(marcha + 0x8C);
  if (!REXCVAR_GET(thecrew_packs) || !gestor || !r.datos || !jugador || !peticion || !respuesta) return;
  const uint32_t inventario = jugador + 0x2E8, cualquiera = 0x83A92A30;  // -1
  r.vacia(respuesta);
  REX_STORE_U16(respuesta + 8, 0);
  REX_STORE_U32(respuesta + 0x34, REX_LOAD_U32(jugador + 0x7C));
  uint32_t piezas = 0, coches = 0, sin = 0;
  const uint32_t cuantos = REX_LOAD_U32(peticion + 0x38);
  for (uint32_t i = 0; i < cuantos && i < 10; ++i) {
    const uint32_t e = REX_LOAD_U32(peticion + 0x44 + 4 * i);
    if (!e) continue;
    REX_STORE_U64(r.id, REX_LOAD_U64(e + 8));
    const uint32_t pack = r.llama(sub_82A22F48, gestor, r.id);
    if (!pack) continue;
    for (const uint32_t lista : {0x13Cu, 0x144u, 0x14Cu, 0x154u, 0x15Cu, 0x164u}) {
      for (uint32_t k = 0, n = REX_LOAD_U32(pack + lista + 4) >> 14; k < n; ++k) {
        REX_STORE_U64(r.id, REX_LOAD_U64(REX_LOAD_U32(pack + lista) + 8 * k));
        if (Tiene(antes, base, r.pila, inventario, r.id)) continue;
        REX_STORE_U32(r.clase, 0);
        r.llama(sub_82A48318, r.id, r.clase);
        const uint32_t pieza = r.llama(sub_82A59098, inventario, REX_LOAD_U32(r.clase), r.id, cualquiera, cualquiera);
        if (!pieza) { ++sin; continue; }
        REX_STORE_U8(pieza + 0x20, 1);
        r.llama(sub_82A56810, inventario, pieza, 4);
        ++piezas;
      }
    }
    for (uint32_t k = 0, n = REX_LOAD_U32(pack + 0x138) >> 14; k < n; ++k) {
      const uint64_t cual = REX_LOAD_U64(REX_LOAD_U32(pack + 0x134) + 8 * k);
      if (!r.letiene(jugador, cual)) coches += r.monta(respuesta, cual);
    }
  }
  REXLOG_INFO("[packs] {} packs pedidos: {} piezas y {} coches nuevos, {} piezas que no se pudieron dar", cuantos, piezas, coches, sin);
}

// Las misiones de los DLC (faccion, 16) tambien estan en los discos, apagadas: la mision con +0x350 a 0 y su marca del mapa escondida (+4). Los
// servidores las encendian. Con ellas encendidas, el juego decide cuales estan abiertas como con las demas (8263B4A0: habilidades 33 a 37)
REXCVAR_DEFINE_BOOL(thecrew_misiones_dlc, false, "The Crew", "Las misiones de los DLC que vienen en los discos salen en el mapa");
// +0x2F8 es la preparacion que pide (0 de serie, 1 calle, 2 todoterreno, 3 circuito, 4 rally, 5 rendimiento, 6 la que lleve; en PC, 7 Monster, 8 Drift y 9 Drag) y +0x310 el nivel desde el que se abre
REXCVAR_DEFINE_BOOL(thecrew_misiones_libres, false, "The Crew", "Las misiones de faccion y de los DLC se corren con cualquier coche y desde el nivel 1");
extern "C" REX_FUNC(sub_82667118);  // marcas, id -> la suya
extern "C" REX_FUNC(sub_8263B4A0);  // sesion, jugador, id de la recien hecha (-1): que misiones estan abiertas
static constexpr uint32_t kClaseMision = 0x3A8;  // 0, 2 y 3 historia y habilidades, 1 PvP, 4 a 6 faccion

static uint32_t g_prestada = 0, g_clase = 0;  // mision de faccion que cuenta como de historia, y su clase
static void Devuelve(uint8_t* base) {
  if (const uint32_t m = std::exchange(g_prestada, 0u)) REX_STORE_U32(m + kClaseMision, g_clase);
}
uint32_t CrewClase(uint8_t* base, uint32_t mision) { return mision && mision == g_prestada ? g_clase : REX_LOAD_U32(mision + kClaseMision); }

void CrewMisiones(const PPCContext& ctx, uint8_t* base) {
  if (g_prestada && thecrew::EnEstado("Freeride")) Devuelve(base);
  static uint32_t s_jugador = 0, s_cuadro = 0;
  const uint32_t app = REX_LOAD_U32(0x83AFE088), sesion = REX_LOAD_U32(app + 0x1514), jugador = sesion ? REX_LOAD_U32(sesion + 0x474) : 0;
  if (jugador == s_jugador || !REXCVAR_GET(thecrew_misiones_dlc)) return;
  if (!jugador) return void(s_jugador = 0);
  const uint32_t misiones = REX_LOAD_U32(app + 0x14D0), marcas = REX_LOAD_U32(app + 0x152C);
  if (++s_cuadro % 32 || !misiones || !marcas || !thecrew::EnEstado("Freeride")) return;
  s_jugador = jugador;
  const uint32_t lista = REX_LOAD_U32(misiones + 0x390), hay = REX_LOAD_U32(misiones + 0x394) >> 14;
  uint32_t puestas = 0, libres = 0;
  for (uint32_t i = 0; i < hay; ++i) {
    const uint32_t m = REX_LOAD_U32(lista + 4 * i);
    if (!m || REX_LOAD_U32(m + kClaseMision) != 4) continue;
    if (REX_LOAD_U32(m + 0x2F8) > 6) REX_STORE_U32(m + 0x2F8, 6);  // Monster, Drift y Drag: aqui son coches de serie con otro nombre (pc_todo.py). Con el 1, ni ellos valian
    if (REXCVAR_GET(thecrew_misiones_libres)) REX_STORE_U32(m + 0x2F8, 6), REX_STORE_U32(m + 0x310, 1), ++libres;
    if (REX_LOAD_U8(m + 0x350)) continue;
    PPCContext x = ctx;
    x.r3.u64 = marcas, x.r4.u64 = m + 8;
    sub_82667118(x, base);
    if (!x.r3.u32) continue;
    REX_STORE_U8(m + 0x350, 1);
    REX_STORE_U8(x.r3.u32 + 4, 0);
    ++puestas;
  }
  if (puestas || libres) {
    PPCContext x = ctx;
    x.r3.u64 = sesion, x.r4.u64 = jugador, x.r5.u64 = 0x83A92A30;  // -1
    sub_8263B4A0(x, base);
  }
  REXLOG_INFO("[misiones] {} en los discos, {} de DLC encendidas, {} sin requisitos", hay, puestas, libres);
}

// Fin de una mision (r3): el resultado de las de faccion iba al servidor de facciones, que no existe: ni premio, ni medalla, ni volver a conducir (su
// pantalla final, 8246C660, espera la respuesta). Desde el final hasta que se vuelve a conducir cuentan como las de historia, que se contestan aqui
// (parches.py y piezas.cpp)
REXCVAR_DEFINE_BOOL(thecrew_misiones_faccion, true, "The Crew", "Las misiones de faccion dan su premio y su medalla sin servidores");
extern "C" REX_FUNC(__imp__sub_829D51D8);
extern "C" REX_FUNC(sub_829D51D8) {
  const uint32_t mision = ctx.r3.u32, clase = CrewClase(base, mision);
  REXLOG_INFO("[misiones] fin de {:X}, clase {}", REX_LOAD_U64(mision + 8), clase);
  if (clase >= 4 && clase <= 6 && REXCVAR_GET(thecrew_misiones_faccion)) {
    Devuelve(base);
    g_prestada = mision, g_clase = clase;
    REX_STORE_U32(mision + kClaseMision, 2);
  }
  __imp__sub_829D51D8(ctx, base);
}

// Pantalla de premio: "Sig. medalla en N p.". El juego no lo ensena en las de faccion (82BFD118 mira la clase); contando como de historia saldria con
// los puntos en negativo. Con la clase verdadera solo apaga el texto y no da CurrentMedalRarity, que la animacion espera (sin el no hay cuadro de
// premio y la mision no termina): se llama dos veces, la normal y otra con la clase verdadera que solo lo esconde
extern "C" REX_FUNC(__imp__sub_82C06CF8);
extern "C" REX_FUNC(sub_82C06CF8) {
  const uint32_t mision = g_prestada, pantalla = ctx.r3.u32;
  __imp__sub_82C06CF8(ctx, base);
  if (!mision) return;
  REX_STORE_U32(mision + kClaseMision, g_clase);
  ctx.r3.u64 = pantalla;
  __imp__sub_82C06CF8(ctx, base);
  if (mision == g_prestada) REX_STORE_U32(mision + kClaseMision, 2);
}

// La introduccion de una mision pasa a la parrilla de salida cuando el coche del jugador queda colocado (nodo 82ECB3C0; gestor app+0x159C, 8235FAE0). Si
// el coche sigue congelado (componente +0x14 distinto de 0) o su sitio no se carga, no pasa nunca y las camaras dan vueltas para siempre. Solo se ha visto
// con trucos de prueba (cortar el final de una mision, saltar justo antes de empezarla), pero pasado este tiempo se sigue igualmente
REXCVAR_DEFINE_INT32(thecrew_intro_max, 90, "The Crew", "Segundos que puede durar la introduccion de una mision antes de seguir sola (0: sin limite)");
extern "C" REX_FUNC(sub_82517568);  // la introduccion ha terminado (83A615C8)
void CrewIntroduccion(const PPCContext& ctx, uint8_t* base) {  // en cada cuadro de una mision
  using Reloj = std::chrono::steady_clock;
  static uint32_t s_cuadro = 0;
  static Reloj::time_point s_desde{};
  const int maximo = REXCVAR_GET(thecrew_intro_max);
  if (++s_cuadro % 16 || maximo <= 0) return;
  if (!thecrew::EnEstado("PlayIntroMovie")) return void(s_desde = {});
  const auto ya = Reloj::now();
  if (s_desde == Reloj::time_point{}) s_desde = ya;
  if (ya - s_desde < std::chrono::seconds(maximo)) return;
  s_desde = ya;  // si no bastara, otra vez pasado el mismo tiempo
  REXLOG_WARN("[misiones] la introduccion no acaba en {} s: se sigue sin ella", maximo);
  PPCContext x = ctx;
  sub_82517568(x, base);
}

// Texto de un identificador (r4). El camion gigante no tiene nombre (+0x144 de su modelo a -1) y saldria "BUNDLE NOT LOADED or TEXT NOT FOUND":
// se le pone un identificador propio (CrewPacks) que se contesta aqui
extern "C" REX_FUNC(sub_822DAC90);  // bytes, 0 -> memoria
extern "C" REX_FUNC(__cuerpo__sub_833F4B90);
extern "C" REX_FUNC(__imp__sub_833F4B90) {
  if (REX_LOAD_U32(ctx.r4.u32) != kNombreCamion) return __cuerpo__sub_833F4B90(ctx, base);
  static uint32_t s_cadena = 0;
  if (!s_cadena) {
    const uint32_t idioma = REXCVAR_GET(user_language);  // de la consola 360: 3 aleman, 4 frances, 5 espanol, 6 italiano, 9 portugues
    const std::u16string_view t = idioma == 5 ? u"Cami\u00F3n gigante" : idioma == 4 ? u"Camion g\u00E9ant" : idioma == 6 ? u"Camion gigante"
                                  : idioma == 3 ? u"Riesenlaster" : idioma == 9 ? u"Caminh\u00E3o gigante" : u"Giant Truck";
    PPCContext x = ctx;
    x.r3.u64 = 0x60, x.r4.u64 = 0;
    sub_822DAC90(x, base);
    const uint32_t c = x.r3.u32;  // texto +0, letras +0x10, caben +0x14
    for (uint32_t i = 0; i < 0x60; i += 4) REX_STORE_U32(c + i, 0);
    for (uint32_t i = 0; i < t.size(); ++i) REX_STORE_U16(c + 0x20 + 2 * i, t[i]);
    REX_STORE_U32(c, c + 0x20), REX_STORE_U32(c + 0x10, uint32_t(t.size())), REX_STORE_U32(c + 0x14, 0x1F);
    s_cadena = c;
  }
  ctx.r3.u64 = s_cadena;
}
extern "C" REX_FUNC(sub_833F4B90) { __imp__sub_833F4B90(ctx, base); }
