// Los menus (Scaleform) convierten cada forma en triangulos. Un punto que no acaba en ninguno se queda con el color sin asignar
// (0xFFFF): pasa siempre que la forma, o un trozo, queda con ancho cero en una animacion. Al colorear los puntos el juego busca ese
// numero en la lista de colores sin mirar cuantos hay y lee medio mega mas alla: si ahi hay ceros no pasa nada, y si no toma lo que
// haya por una imagen y se cierra (en la consola, al abrirse la ficha del taller).
#include <atomic>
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
    }
    if (REXCVAR_GET(thecrew_formas_sin_color)) return;
  }
  __imp__sub_8304FAA0(ctx, base);
}
