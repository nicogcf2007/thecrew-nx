// Vista desde dentro del coche. El juego la trae (CameraInterior, la numero 6 del gestor de camaras) pero en la 360 el boton
// de cambiar de camara se la salta a proposito. Aqui entra en la vuelta como una mas.
#include <cstdint>

#include <rex/cvar.h>
#include <rex/logging.h>

#include "thecrew_init.h"

REXCVAR_DEFINE_BOOL(thecrew_camara_interior, true, "The Crew", "El boton de cambiar de camara pasa tambien por la vista interior");
REXCVAR_DEFINE_BOOL(thecrew_camara_notas, false, "The Crew", "Pruebas: anotar las camaras cada vez que se cambia");

// SiguienteCamara(gestor, int* cual): +0x48 las 10 camaras, +0x50 la actual, +0x54 a la que se va, +0x5C el numero de la actual.
// Cada camara: +8 activa, +0xFD elegible, +0xC orden. La siguiente es otra con el mismo orden y numero mayor; si no, la de
// orden inmediatamente mayor; si no, la de orden menor.
extern "C" REX_FUNC(sub_8270F468) {
  const uint32_t gestor = ctx.r3.u32, salida = ctx.r4.u32;
  const uint32_t lista = REX_LOAD_U32(gestor + 0x48);
  if (REXCVAR_GET(thecrew_camara_notas)) {
    for (uint32_t i = 0; i < 10; ++i) {
      const uint32_t c = REX_LOAD_U32(lista + 4 * i);
      if (c) REXLOG_INFO("[camara] {}: tabla {:08X} activa {} elegible {} orden {}", i, REX_LOAD_U32(c), REX_LOAD_U8(c + 8), REX_LOAD_U8(c + 0xFD), REX_LOAD_U32(c + 0xC));
    }
  }
  if (!REXCVAR_GET(thecrew_camara_interior)) return __imp__sub_8270F468(ctx, base);
  uint32_t actual = REX_LOAD_U32(gestor + 0x54);
  if (!actual) actual = REX_LOAD_U32(gestor + 0x50);
  const uint32_t orden = actual ? REX_LOAD_U32(actual + 0xC) : 0, numero = REX_LOAD_U32(gestor + 0x5C);
  uint32_t mismo = 0, mayor = 0, menor = 0, orden_mayor = 1000, orden_menor = 1000;
  for (uint32_t i = 1; i < 10; ++i) {
    const uint32_t c = REX_LOAD_U32(lista + 4 * i);
    if (!c || !REX_LOAD_U8(c + 8) || !REX_LOAD_U8(c + 0xFD)) continue;
    const uint32_t o = REX_LOAD_U32(c + 0xC);
    if (!mismo && i > numero && o == orden) mismo = i;
    if (o > orden && o < orden_mayor) mayor = i, orden_mayor = o;
    if (o < orden_menor) menor = i, orden_menor = o;
  }
  const uint32_t cual = mismo ? mismo : mayor ? mayor : menor;
  if (REXCVAR_GET(thecrew_camara_notas)) REXLOG_INFO("[camara] de la {} (orden {}) a la {}", numero, orden, cual);
  if (cual) REX_STORE_U32(salida, cual);
  ctx.r3.u64 = cual != 0;
}
