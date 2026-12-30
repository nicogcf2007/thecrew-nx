// El monton de memoria del juego (el RtlHeap de la 360: 0x40000000, en 83BFD3C0). Al romper una valla, al cerrar el mapa o al soltar un trozo de mundo se
// iban ahi decenas de milisegundos del hilo principal, y por dos cosas (pruebas/118-tirones-motos/informe.md):
//
// 1. Con mas de 64 KB libres en total (siempre: hay 5 MB), cada bloque libre de 64 KB se devolvia al sistema, y al volver a hacer falta se pedia otra vez y se
//    ponia a cero. Para pedirlo (822C9AE8) buscaba la cabecera del ultimo bloque antes del hueco pasando por todos los que hay desde el hueco anterior: hasta
//    8.000 seguidos, cada uno un viaje a la memoria. Aqui devolver no ahorra nada (el SDK solo lo apunta en una tabla), asi que el monton se queda lo libre
//    hasta thecrew_monton_libre MB: es su propio umbral (+2C, DeCommitTotalFreeThreshold), en unidades de 16 bytes.
//
// 2. Los bloques libres de 2 KB o mas van en una lista ordenada por tamano, y para meter uno se recorria desde el principio. Al soltar miles seguidos (la pelicula
//    del mapa, un trozo de mundo) son miles de pasos por cada uno: 90 de los 230 Mc del cuadro en que se cierra el mapa. Aqui se empieza por un bloque ya conocido
//    de tamano parecido (una pista por cada dieciseisavo de octava). El sitio donde queda es el mismo.
//
// 3. Lo de menos de 512 bytes va aparte, en hojas de 16 KB que se piden y se sueltan una a una segun se llenan y se vacian. Para dar una, el SDK recorre su tabla de
//    paginas desde el final: 3 a 5 Mc cada vez, y al romper una valla se piden de una a cuatro. Aqui las hojas sueltas se guardan para la siguiente (hasta
//    thecrew_monton_hojas).
//
// Lo primero pasa por 822CBEB8 (soltar) y lo tercero por 822EA9E0 y 822EAA30 (pedir y soltar una hoja). Se llaman directamente: van en ENVUELVE (herramientas/engancha.py).
#include <algorithm>
#include <atomic>
#include <bit>
#include <cstdint>
#include <mutex>
#include <vector>

#include <rex/cvar.h>
#include <rex/logging.h>

#include "thecrew_init.h"

REXCVAR_DEFINE_INT32(thecrew_monton, 1, "The Crew", "Soltar memoria sin recorrer toda la lista de bloques libres (0: como en la 360; 2: pruebas, las dos busquedas y se comparan)");
REXCVAR_DEFINE_INT32(thecrew_monton_libre, 64, "The Crew", "Megas libres que se queda el monton del juego antes de devolverlos al sistema (0: como en la 360, 64 KB)");

REXCVAR_DEFINE_INT32(thecrew_monton_hojas, 256, "The Crew", "Hojas de 16 KB sueltas que se guardan para no volver a pedirlas (0: como en la 360)");

extern "C" REX_FUNC(__cuerpo__sub_822EA9E0);  // hoja(sitio, bytes, alineacion, proteccion, uint32_t* de donde) -> memoria
extern "C" REX_FUNC(__cuerpo__sub_822EAA30);  // suelta(hoja)
extern "C" REX_FUNC(__cuerpo__sub_822CBEB8);  // soltar(monton, opciones, memoria)
extern "C" REX_FUNC(__imp__sub_822C9D78);     // junta un bloque con los libres de al lado (monton, bloque, uint32_t* tamano, si ya estaba en la lista) -> bloque
extern "C" REX_FUNC(__imp__sub_822CAC88);     // devuelve sus paginas (monton, bloque, tamano)
extern "C" REX_FUNC(__imp__sub_822CA180);     // mete uno de mas de 0xF000 por partes (monton, bloque, tamano)
extern "C" REX_FUNC(__imp__RtlEnterCriticalSection);
extern "C" REX_FUNC(__imp__RtlLeaveCriticalSection);

namespace {
// Un bloque: +0 tamano y +2 el del anterior (de 16 en 16 bytes), +4 tramo, +5 marcas (1: ocupado, 8: suelto, 10: ultimo antes de un hueco); libre, +8 y +C son
// el siguiente y el anterior de su lista. Las listas del monton: +180, la de 0x80 o mas; +180 + 8 n, la de los de n justos, con un bit por lista en +160
constexpr uint32_t kGrandes = 0x180, kLimite = 0x80, kMayor = 0xF000;

uint32_t g_monton = 0;
uint32_t g_pista[144];
struct { uint32_t ini, fin; } g_tramos[64];
uint32_t g_cuantos = 0;
std::atomic<uint32_t> g_veces{0}, g_mal{0};

int Clase(uint32_t s) {
  const int e = 31 - std::countl_zero(s);
  return (e - 7) * 16 + int(s >> (e - 4) & 15);
}
bool Dentro(uint8_t* base, uint32_t m, uint32_t x) {
  for (;;) {
    for (uint32_t i = 0; i < g_cuantos; ++i)
      if (x >= g_tramos[i].ini && x < g_tramos[i].fin) return true;
    const uint32_t t = g_cuantos < 64 ? uint32_t(REX_LOAD_U32(m + 0x60 + 4 * g_cuantos)) : 0;
    if (!t) return false;
    g_tramos[g_cuantos++] = {REX_LOAD_U32(t + 0x28), REX_LOAD_U32(t + 0x2C)};
  }
}
// Si lo apuntado sigue siendo un bloque libre de esa clase: sus dos vecinos de la lista tienen que apuntar a el. Uno que se quito, o que se junto con otro, ya no
bool Vale(uint8_t* base, uint32_t m, uint32_t n, int clase) {
  const uint32_t s = REX_LOAD_U16(n - 8), sig = REX_LOAD_U32(n), ant = REX_LOAD_U32(n + 4);
  if (REX_LOAD_U8(n - 3) & 1 || s < kLimite || s > kMayor || Clase(s) != clase) return false;
  const auto nodo = [&](uint32_t x) { return x == m + kGrandes || ((x & 15) == 8 && Dentro(base, m, x)); };
  return nodo(sig) && nodo(ant) && REX_LOAD_U32(sig + 4) == n && REX_LOAD_U32(ant) == n;
}
// El primero de la lista que mide S o mas (o la propia lista)
uint32_t Desde(uint8_t* base, uint32_t cabeza, uint32_t p, uint32_t s) {
  while (p != cabeza && REX_LOAD_U16(p - 8) < s) p = REX_LOAD_U32(p);
  return p;
}
uint32_t Sitio(uint8_t* base, uint32_t m, uint32_t s) {
  const uint32_t cabeza = m + kGrandes;
  for (int i = Clase(s); i >= 0; --i) {
    uint32_t& n = g_pista[i];
    if (!n) continue;
    if (!Vale(base, m, n, i)) n = 0;
    else if (REX_LOAD_U16(n - 8) < s) return Desde(base, cabeza, n, s);
  }
  return Desde(base, cabeza, REX_LOAD_U32(cabeza), s);
}
}  // namespace

extern "C" REX_FUNC(__imp__sub_822CBEB8) {
  const uint32_t m = ctx.r3.u32, memoria = ctx.r5.u32;
  static const int modo = REXCVAR_GET(thecrew_monton);
  // de otro monton (o con las comprobaciones de los de pruebas), y lo que va suelto, fuera del monton: como siempre
  if (!memoria || m != REX_LOAD_U32(0x83BFD3C0) || REX_LOAD_U32(m + 0x14) & 0x40000) return __cuerpo__sub_822CBEB8(ctx, base);
  if (g_monton != m) {
    g_monton = m;
    if (const int mb = REXCVAR_GET(thecrew_monton_libre); mb > 0) REX_STORE_U32(m + 0x2C, std::max<uint32_t>(REX_LOAD_U32(m + 0x2C), uint32_t(std::min(mb, 1024)) << 16));
    REXLOG_INFO("[monton] {:08X}: se queda hasta {} KB libres, modo {}", m, REX_LOAD_U32(m + 0x2C) >> 6, modo);
  }
  const uint32_t bloque = memoria - 16;
  if (!modo || REX_LOAD_U8(bloque + 5) & 8) return __cuerpo__sub_822CBEB8(ctx, base);

  const uint32_t r1 = ctx.r1.u32, pila = (r1 - 0x90) & ~15u;
  const uint64_t lr = ctx.lr;
  const bool cierra = !((REX_LOAD_U32(m + 0x18) | ctx.r4.u32) & 1);
  REX_STORE_U32(pila, r1);
  ctx.r1.u64 = pila;
  if (cierra) ctx.r3.u64 = REX_LOAD_U32(m + 0x580), __imp__RtlEnterCriticalSection(ctx, base);
  REX_STORE_U32(pila + 0x50, REX_LOAD_U16(bloque));
  ctx.r3.u64 = m, ctx.r4.u64 = bloque, ctx.r5.u64 = pila + 0x50, ctx.r6.u64 = 0;
  __imp__sub_822C9D78(ctx, base);
  const uint32_t b = ctx.r3.u32, s = REX_LOAD_U32(pila + 0x50), libre = REX_LOAD_U32(m + 0x30);
  if (s >= kLimite && s >= REX_LOAD_U32(m + 0x28) && libre + s >= REX_LOAD_U32(m + 0x2C)) {
    ctx.r3.u64 = m, ctx.r4.u64 = b, ctx.r5.u64 = s;
    __imp__sub_822CAC88(ctx, base);
  } else if (s > kMayor) {
    ctx.r3.u64 = m, ctx.r4.u64 = b, ctx.r5.u64 = s;
    __imp__sub_822CA180(ctx, base);
  } else {
    REX_STORE_U8(b + 5, REX_LOAD_U8(b + 5) & 0x10);
    uint32_t p = m + kGrandes;
    if (s >= kLimite) {
      p = Sitio(base, m, s);
      if (modo == 2) {
        const bool mal = p != Desde(base, m + kGrandes, REX_LOAD_U32(m + kGrandes), s);
        const uint32_t v = ++g_veces, k = g_mal += mal;
        if (mal ? k < 20 : v % 20000 == 0) REXLOG_INFO("[monton] {} sitios comparados, {} distintos", v, k);
      }
      g_pista[Clase(s)] = b + 8;
    } else if (p += 8 * s; REX_LOAD_U32(p) == p) {
      const uint32_t bits = m + 0x160 + 4 * (s >> 5);
      REX_STORE_U32(bits, REX_LOAD_U32(bits) | 1u << (s & 31));
    }
    const uint32_t antes = REX_LOAD_U32(p + 4);
    REX_STORE_U32(b + 8, p), REX_STORE_U32(b + 12, antes);
    REX_STORE_U32(antes, b + 8), REX_STORE_U32(p + 4, b + 8);
    REX_STORE_U32(m + 0x30, libre + s);
  }
  if (cierra) ctx.r3.u64 = REX_LOAD_U32(m + 0x580), __imp__RtlLeaveCriticalSection(ctx, base);
  ctx.r1.u64 = r1, ctx.lr = lr;
  ctx.r3.u64 = 1;
}
extern "C" REX_FUNC(sub_822CBEB8) { __imp__sub_822CBEB8(ctx, base); }

namespace {
std::mutex g_cierra;
std::vector<uint32_t> g_hojas;
uint32_t g_pedidas = 0, g_guardadas = 0, g_dadas = 0;
}  // namespace
extern "C" REX_FUNC(__imp__sub_822EA9E0) {
  static const uint32_t tope = uint32_t(std::max(REXCVAR_GET(thecrew_monton_hojas), 0));
  if (!tope || ctx.r4.u32 != 0x4000 || ctx.r5.u32 != 0x4000) return __cuerpo__sub_822EA9E0(ctx, base);
  const std::lock_guard<std::mutex> l(g_cierra);
  if (++g_dadas % 256 == 0) REXLOG_INFO("[monton] hojas: {} dadas, {} pedidas al sistema, {} guardadas, {} sueltas", g_dadas, g_pedidas, g_guardadas, g_hojas.size());
  if (g_hojas.empty()) {
    ++g_pedidas;
    return __cuerpo__sub_822EA9E0(ctx, base);
  }
  REX_STORE_U32(ctx.r7.u32, 0);
  ctx.r3.u64 = g_hojas.back();
  g_hojas.pop_back();
}
extern "C" REX_FUNC(__imp__sub_822EAA30) {
  static const uint32_t tope = uint32_t(std::max(REXCVAR_GET(thecrew_monton_hojas), 0));
  const std::lock_guard<std::mutex> l(g_cierra);
  if (g_hojas.size() >= tope) return __cuerpo__sub_822EAA30(ctx, base);
  g_hojas.push_back(ctx.r3.u32), ++g_guardadas;
}
extern "C" REX_FUNC(sub_822EA9E0) { __imp__sub_822EA9E0(ctx, base); }
extern "C" REX_FUNC(sub_822EAA30) { __imp__sub_822EAA30(ctx, base); }
