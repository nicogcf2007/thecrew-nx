// Los bloques de parametros de un material (sub_8393DF70; lo mete herramientas/engancha.py en el C++ generado): el juego pide a la memoria el bloque
// siguiente al empezar cada uno, que en la 360 bastaba; aqui se pide ademas el que va detras. Solo adelanta la lectura: no cambia ningun valor.
#pragma once
#include <rex/cvar.h>
REXCVAR_DEFINE_BOOL(crew_anticipar_materiales, true, "The Crew", "Pedir a la memoria con dos de adelanto los bloques de parametros de cada material");
namespace {
// lista: &bloques[k]
[[gnu::always_inline]] inline void CrewAnticipaBloque(uint32_t lista, uint32_t k, uint32_t cuantos, uint8_t* base) {
  if (cuantos > 2 && k < cuantos - 2 && REXCVAR_GET(crew_anticipar_materiales)) {
    const uint32_t bloque = REX_LOAD_U32(lista + 8);
    REX_PREFETCH(bloque, 0);
  }
}
}  // namespace
