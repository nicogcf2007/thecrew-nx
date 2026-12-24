// El marcador, el mapa y los menus son peliculas de Flash (Scaleform) y rasterizan las letras al tamano exacto de su visor:
// 1120x624, la resolucion del juego. Con el visor de 1292x720 las letras salen con mas puntos, para el motor, que dibuja las
// peliculas a esa resolucion (crew_hud_nitido); la colocacion no cambia porque el juego la normaliza con el tamano del visor.
#include <cstdint>

#include <rex/cvar.h>
#include <rex/logging.h>

#include "thecrew_init.h"

REXCVAR_DEFINE_BOOL(thecrew_hud_nitido, true, "The Crew", "Letras del marcador y de los menus hechas para 720 lineas en vez de 624");

namespace {
// Viewport de Scaleform: BufferWidth, BufferHeight, Left, Top, Width, Height, ScissorLeft, Top, Width, Height, Flags, Scale, Aspect
constexpr uint32_t kAncho = 1120, kAlto = 624, kAnchoNitido = 1292, kAltoNitido = 720, kPalabras = 13;

uint32_t Escala(uint32_t v, uint32_t de, uint32_t a) {
  const int64_t n = int64_t(int32_t(v)) * a;
  return uint32_t(int32_t((n + (n < 0 ? -int64_t(de / 2) : int64_t(de / 2))) / de));
}

// Cambia las posiciones y tamanos del visor de una altura a la otra
void Pasa(uint8_t* base, uint32_t visor, bool nitido) {
  const uint32_t de = nitido ? kAlto : kAltoNitido, a = nitido ? kAltoNitido : kAlto;
  for (uint32_t i = 2; i < 10; ++i) REX_STORE_U32(visor + 4 * i, Escala(REX_LOAD_U32(visor + 4 * i), de, a));
  REX_STORE_U32(visor, nitido ? kAnchoNitido : kAncho);
  REX_STORE_U32(visor + 4, nitido ? kAltoNitido : kAlto);
}
}  // namespace

// MovieImpl::SetViewport(this, const Viewport*)
extern "C" REX_FUNC(sub_82FA99A8) {
  const uint32_t visor = ctx.r4.u32;
  if (!REXCVAR_GET(thecrew_hud_nitido) || REX_LOAD_U32(visor) != kAncho || REX_LOAD_U32(visor + 4) != kAlto) return __imp__sub_82FA99A8(ctx, base);
  static bool dicho = false;
  if (!dicho) {
    dicho = true;
    REXLOG_INFO("[hud] peliculas a {}x{} en vez de {}x{}", kAnchoNitido, kAltoNitido, kAncho, kAlto);
  }
  const uint32_t pila = ctx.r1.u32;
  const uint32_t copia = pila - 256;  // por debajo de los 128 bytes que puede usar quien llama
  for (uint32_t i = 0; i < kPalabras; ++i) REX_STORE_U32(copia + 4 * i, REX_LOAD_U32(visor + 4 * i));
  Pasa(base, copia, true);
  ctx.r1.u32 = pila - 512;
  ctx.r4.u64 = copia;
  __imp__sub_82FA99A8(ctx, base);
  ctx.r1.u32 = pila;
}

// MovieImpl::GetViewport(this, Viewport*): el juego sigue viendo el que puso
extern "C" REX_FUNC(sub_82F9EEC0) {
  const uint32_t visor = ctx.r4.u32;
  __imp__sub_82F9EEC0(ctx, base);
  if (REX_LOAD_U32(visor) == kAnchoNitido && REX_LOAD_U32(visor + 4) == kAltoNitido) Pasa(base, visor, false);
}
