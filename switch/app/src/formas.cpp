// Los menus (Scaleform) convierten cada forma en triangulos. Un punto que no acaba en ninguno se queda con el color sin asignar
// (0xFFFF): pasa siempre que la forma, o un trozo, queda con ancho cero en una animacion. Al colorear los puntos el juego busca ese
// numero en la lista de colores sin mirar cuantos hay y lee medio mega mas alla: si ahi hay ceros no pasa nada, y si no toma lo que
// haya por una imagen y se cierra (en la consola, al abrirse la ficha del taller).
#include <atomic>
#include <bit>
#include <cstdint>

#include <rex/cvar.h>
#include <rex/logging.h>

#include "thecrew_init.h"

REXCVAR_DEFINE_BOOL(thecrew_formas_sin_color, true, "The Crew", "Los puntos sin color de los menus no buscan su color fuera de la lista");

REXCVAR_DEFINE_INT32(thecrew_prueba_sin_color, 0, "The Crew", "Pruebas: uno de cada tantos colores se busca como si el punto no tuviera");

// Lista::Color(this, numero desde 1, {color, imagen}*); en this + 20, cuantos colores hay (un byte)
extern "C" REX_FUNC(sub_8304FAA0) {
  const uint32_t lista = REX_LOAD_U32(ctx.r3.u32 + 16), cuantos = REX_LOAD_U8(ctx.r3.u32 + 20);
  if (const int32_t cada = REXCVAR_GET(thecrew_prueba_sin_color); cada > 0) {
    static std::atomic<uint32_t> van{0};
    if (++van % uint32_t(cada) == 0) ctx.r4.u64 = 0xFFFF;
  }
  const uint32_t numero = ctx.r4.u32;
  if (numero - 1 >= cuantos) {
    static std::atomic<uint32_t> veces{0};
    const uint32_t n = ++veces;
    if (n <= 20 || n % 1000 == 0) {
      REXLOG_INFO("[formas] color {:X} de {} en {:08X}: fuera de la lista ({})", numero, cuantos, lista, n);
      // De que forma era: los puntos que saco el triangulador (r23 en quien colorea, 83018D98)
      const uint32_t tria = ctx.r23.u32;
      if (n <= 3 && tria >= 0x40000000 && tria < 0x7F000000 && REX_LOAD_U32(tria) == 0x820DF7B0) {
        const uint32_t puntos = REX_LOAD_U32(tria + 416), bloques = REX_LOAD_U32(tria + 428);
        for (uint32_t i = 0; i < puntos && i < 48; ++i) {
          const uint32_t v = REX_LOAD_U32(bloques + 4 * (i >> 4)) + 20 * (i & 15);
          REXLOG_INFO("[formas] punto {} de {}: {:.9g} {:.9g} siguiente {:X} colores {:X} {:X} bandera {:X} malla {:X}", i, puntos, std::bit_cast<float>(REX_LOAD_U32(v)),
                      std::bit_cast<float>(REX_LOAD_U32(v + 4)), REX_LOAD_U32(v + 8), REX_LOAD_U16(v + 12), REX_LOAD_U16(v + 14), REX_LOAD_U16(v + 16), REX_LOAD_U16(v + 18));
        }
      }
    }
    if (REXCVAR_GET(thecrew_formas_sin_color)) return;
  }
  __imp__sub_8304FAA0(ctx, base);
}
