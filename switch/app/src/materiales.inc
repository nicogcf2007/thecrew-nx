// Buscar un material por su clave (sub_839121B0; lo mete herramientas/engancha.py en el C++ generado en lugar de su busqueda binaria, sub_8260FA90):
// una tabla ordenada de 16 bytes por entrada, la clave en los 8 primeros. Cada busqueda eran una docena de saltos por memoria fria y se repiten las
// mismas claves en cada cuadro: se recuerda en que puesto salio cada una y se comprueba en la propia tabla. Si no coincide, la busqueda del juego.
#pragma once
#include <atomic>
#include <rex/cvar.h>
#include <rex/logging.h>
REXCVAR_DEFINE_INT32(crew_materiales_recuerda, 1, "The Crew",
                     "Recordar en que puesto de su tabla esta cada material (0: buscarlo cada vez, como el juego; 2: pruebas, las dos y se comparan)");
namespace {
inline void CrewBuscaMaterial(PPCContext& ctx, uint8_t* base) {
  static std::atomic<uint32_t> puestos[2048];
  const int32_t modo = REXCVAR_GET(crew_materiales_recuerda);
  const uint32_t tabla = ctx.r3.u32, bytes = ctx.r4.u32 - tabla;
  if (!modo || int32_t(bytes) <= 0) return __imp__sub_8260FA90(ctx, base);
  const uint64_t clave = REX_LOAD_U64(ctx.r5.u32);
  std::atomic<uint32_t>& puesto = puestos[(clave * 0x9E3779B97F4A7C15ull) >> 53];
  const uint32_t i = puesto.load(std::memory_order_relaxed), donde = tabla + i * 16;
  // El primero que no es menor que la clave: en una tabla ordenada, el que la tiene y va detras de uno menor
  const bool vale = i < bytes >> 4 && REX_LOAD_U64(donde) == clave && (i == 0 || REX_LOAD_U64(donde - 16) < clave);
  if (vale && modo == 1) [[likely]] {
    ctx.r3.u64 += uint64_t(i) * 16;
    return;
  }
  __imp__sub_8260FA90(ctx, base);
  puesto.store((ctx.r3.u32 - tabla) >> 4, std::memory_order_relaxed);
  if (modo == 2) {
    static std::atomic<uint64_t> n{0}, iguales{0}, fallos{0};
    if (vale) (ctx.r3.u32 == donde ? iguales : fallos).fetch_add(1, std::memory_order_relaxed);
    if (const uint64_t k = n.fetch_add(1, std::memory_order_relaxed) + 1; k % 50000 == 0)
      REXLOG_INFO("[materiales] {} busquedas en una tabla de {}: {} recordadas e iguales, {} distintas", k, bytes >> 4, iguales.load(), fallos.load());
  }
}
}  // namespace
