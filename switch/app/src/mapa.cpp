// Al cerrar el mapa el juego vuelve a la carretera pasando por RefreshMemory: en la 360 tiraba el marcador entero (18
// peliculas: minimapa, velocimetro...) para juntar memoria libre y lo montaba otra vez, casi 60 cuadros sin marcador y con
// tirones. Aqui sobra memoria: si el marcador sigue entero y listo, se queda como esta.
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <string>

#include <fmt/format.h>

#include <rex/chrono/clock.h>
#include <rex/cvar.h>
#include <rex/logging.h>

#include "thecrew_init.h"

REXCVAR_DEFINE_DOUBLE(thecrew_mapa_prisa, 4.0, "The Crew", "Cuantas veces mas deprisa baja la camara al cerrar el mapa (1: como en la 360)");
REXCVAR_DEFINE_INT32(thecrew_carga_ms, 30, "The Crew", "Milisegundos por cuadro para montar la carretera mientras el juego espera a que este (0: los 0,5 de la 360)");
REXCVAR_DEFINE_BOOL(thecrew_mapa_notas, false, "The Crew", "Pruebas: anotar a que espera el juego al cerrar el mapa");
REXCVAR_DEFINE_BOOL(thecrew_marcador_se_queda, true, "The Crew", "No rehacer el marcador (HUD) cada vez que se cierra el mapa");

namespace {
constexpr uint32_t kJuego = 0x83B00000u - 8056;  // puntero al objeto del juego

std::atomic<int64_t> g_espera_carga{0};  // cuando dijo el juego por ultima vez que aun espera la carretera (0: no espera)
int64_t AhoraMs() {
  return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
}

// El marcador (juego+5360 -> +64) y si todas sus piezas estan creadas y listas
uint32_t MarcadorListo(PPCContext& ctx, uint8_t* base) {
  const uint32_t juego = REX_LOAD_U32(kJuego);
  const uint32_t interfaz = juego ? REX_LOAD_U32(juego + 5360) : 0;
  const uint32_t marcador = interfaz ? REX_LOAD_U32(interfaz + 64) : 0;
  const uint32_t peliculas = juego ? REX_LOAD_U32(juego + 5352) : 0;
  if (!marcador || !peliculas || !REX_LOAD_U8(peliculas + 2157)) {  // +2157: biblioteca comun cargada
    REXLOG_INFO("[mapa] marcador {:08X}, peliculas {:08X}: sin biblioteca", marcador, peliculas);
    return 0;
  }
  // Las 21 piezas, como 8292BD90: cada una sobra (+0x4C) o esta lista (+0x48)
  std::string piezas;
  bool lista = REX_LOAD_U32(marcador + 72 + 4 * 2) || REX_LOAD_U32(marcador + 72 + 4 * 3);
  if (!lista) piezas = " ni la 2 ni la 3";
  if (REX_LOAD_U8(marcador + 0xB8)) lista = false, piezas += " +B8";
  for (uint32_t i = 0; i < 21; ++i) {
    const uint32_t x = REX_LOAD_U32(marcador + 72 + 4 * i);
    if (!x) continue;
    const auto llama = [&](uint32_t d) {
      ctx.r3.u64 = x;
      REX_CALL_INDIRECT_FUNC(REX_LOAD_U32(REX_LOAD_U32(x) + d));
      return (ctx.r3.u32 & 0xFF) != 0;
    };
    if (llama(0x4C) || llama(0x48)) continue;
    // Las 5 (barra de habilidad), 9 y 12 se cargan aparte, cuando hacen falta (8292C358, al salir de RefreshMemory): recien montadas
    // sobran y el juego no las espera. Con el marcador ya montado siguen cargando o se han soltado: tampoco hay que esperarlas.
    if ((i == 5 || i == 9 || i == 12) && REX_LOAD_U8(x + 0x1D)) continue;
    lista = false;
    piezas += fmt::format(" {}:{:08X}", i, REX_LOAD_U32(x));
  }
  if (!lista) REXLOG_INFO("[mapa] piezas sin preparar:{}", piezas);
  return lista ? marcador : 0;
}
}  // namespace

// RefreshMemory: ya esta todo? (tabla 82081AD0) Pregunta por las 21 piezas, tambien por esas tres
std::atomic<bool> g_marcador_entero{false};
extern "C" REX_FUNC(__imp__sub_82B2D970);
extern "C" REX_FUNC(sub_82B2D970) {
  if (!g_marcador_entero.load(std::memory_order_relaxed)) return __imp__sub_82B2D970(ctx, base);
  ctx.r3.u64 = 1;
}

// Entrada del estado RefreshMemory (tabla 82081AD0; +20/+21/+22: limpiando, biblioteca pedida, piezas creadas)
extern "C" REX_FUNC(sub_82B31770) {
  g_marcador_entero = false;
  if (!REXCVAR_GET(thecrew_marcador_se_queda)) return __imp__sub_82B31770(ctx, base);
  const PPCContext antes = ctx;
  const uint32_t estado = ctx.r3.u32;
  const uint32_t marcador = MarcadorListo(ctx, base);
  ctx = antes;
  g_marcador_entero = marcador != 0;
  if (!marcador) {
    REXLOG_INFO("[mapa] el marcador no esta entero: se monta como siempre");
    return __imp__sub_82B31770(ctx, base);
  }
  REXLOG_INFO("[mapa] el marcador se queda");
  // Lo mismo que hace el juego, menos destruir el marcador (8292E218) y su biblioteca (8239BF28)
  ctx.r1.u32 = antes.r1.u32 - 128;
  REX_STORE_U8(estado + 20, 1);
  REX_STORE_U32(estado + 16, 0x41200000);  // 10.0 s de limite
  const uint32_t juego = REX_LOAD_U32(kJuego);
  ctx.r3.u64 = juego + 13712;
  __imp__sub_822CF690(ctx, base);
  __imp__sub_82611780(ctx, base);
  ctx.r4.u64 = 1;
  __imp__sub_82A8EBF0(ctx, base);
  ctx.r3.u64 = REX_LOAD_U32(juego + 5340);
  ctx.r4.u64 = 1;
  __imp__sub_824CFCB8(ctx, base);
  REX_STORE_U8(estado + 20, 0);
  REX_STORE_U8(estado + 21, 1);
  REX_STORE_U8(estado + 22, 1);
  ctx.r1 = antes.r1;
}

// Camara del mapa (826AE5C8, cada cuadro). Al cerrar (+2261) baja hasta el coche: +2404 segundos de viaje, +2304 llevados.
extern "C" REX_FUNC(sub_826AE5C8) {
  const uint32_t mapa = ctx.r3.u32;
  const float prisa = float(REXCVAR_GET(thecrew_mapa_prisa));
  if (prisa > 1.0f && REX_LOAD_U8(mapa + 2261) && !REX_LOAD_U32(mapa + 2272)) {
    const uint32_t reloj = REX_LOAD_U32(REX_LOAD_U32(kJuego) + 5264);
    PPCRegister dt{}, van{}, total{};
    dt.u32 = REX_LOAD_U32(reloj + 104);
    van.u32 = REX_LOAD_U32(mapa + 2304);
    total.u32 = REX_LOAD_U32(mapa + 2404);
    if (van.f32 < total.f32) {
      van.f32 = std::min(total.f32, van.f32 + dt.f32 * (prisa - 1.0f));
      REX_STORE_U32(mapa + 2304, van.u32);
    }
    // Con la camara ya abajo se desvanece el mapa (+1456: +220 segundos llevados, +224 los que dura)
    const uint32_t velo = REX_LOAD_U32(mapa + 1456);
    PPCRegister va{}, dura{};
    if (velo && REX_LOAD_U8(mapa + 2265)) {
      va.u32 = REX_LOAD_U32(velo + 220);
      dura.u32 = REX_LOAD_U32(velo + 224);
      if (va.f32 < dura.f32) {
        va.f32 = std::min(dura.f32, va.f32 + dt.f32 * (prisa - 1.0f));
        REX_STORE_U32(velo + 220, va.u32);
      }
    }
    if (REXCVAR_GET(thecrew_mapa_notas)) REXLOG_INFO("[mapa] camara {:.2f} de {:.2f} s, listo {}, velo {:.2f} de {:.2f}", van.f32, total.f32, REX_LOAD_U8(mapa + 2257), va.f32, dura.f32);
  }
  __imp__sub_826AE5C8(ctx, base);
}

// Limite de tiempo (en ticks del reloj del juego) para montar trozos de carretera en este cuadro. Mientras el juego no hace
// otra cosa que esperarlos (825A0278), 0,5 ms por cuadro son decenas de cuadros de espera: entonces se sube.
extern "C" uint64_t crew_limite_carga(uint64_t limite) {
  using rex::chrono::Clock;
  const int32_t ms = REXCVAR_GET(thecrew_carga_ms);
  const int64_t espera = g_espera_carga.load(std::memory_order_relaxed);
  if (ms <= 0 || !espera || AhoraMs() - espera > 250) return limite;
  return std::max(limite, uint64_t(ms) * Clock::guest_tick_frequency() / 1000);
}

// PrologueLoading: ya se puede seguir? (tabla 82027C80; +88/+89: pedido y coche cargado)
extern "C" REX_FUNC(sub_825A0278) {
  const uint32_t estado = ctx.r3.u32;
  __imp__sub_825A0278(ctx, base);
  g_espera_carga.store((ctx.r3.u32 & 0xFF) ? 0 : AhoraMs(), std::memory_order_relaxed);
  if (!REXCVAR_GET(thecrew_mapa_notas)) return;
  const PPCContext despues = ctx;
  const uint32_t juego = REX_LOAD_U32(kJuego);
  ctx.r1.u32 -= 256;
  ctx.r3.u64 = REX_LOAD_U32(juego + 5532);
  ctx.r4.u64 = REX_LOAD_U32(REX_LOAD_U32(juego + 5328) + 780);
  ctx.r5.u64 = 0;
  __imp__sub_82357E88(ctx, base);
  const uint32_t zonas = ctx.r3.u32 & 0xFF;
  ctx.r3.u64 = REX_LOAD_U32(juego + 5320);
  __imp__sub_8256E7D8(ctx, base);
  const uint32_t otro = ctx.r3.u32 & 0xFF;
  // Los 4 sectores y las 9 celdas alrededor del coche (lo que mira 8256E5A8)
  std::string trozos;
  const uint32_t mundo = REX_LOAD_U32(juego + 5320), nota = ctx.r1.u32 + 112;
  ctx.r3.u64 = mundo;
  ctx.r4.u64 = mundo + 344;
  ctx.r5.u64 = nota;
  for (int i = 0; i < 8; ++i) REX_STORE_U8(nota + i, 255);
  __imp__sub_82567528(ctx, base);
  for (int i = 0; i < 4; ++i) {
    if (REX_LOAD_U16(nota + 2 * i) == 0xFFFF) continue;
    ctx.r3.u64 = mundo;
    ctx.r4.u64 = nota + 2 * i;
    __imp__sub_8256B580(ctx, base);
    const uint32_t s = ctx.r3.u32;
    uint32_t hecho = 9;
    if (s && REX_LOAD_U32(s) == 2 && REX_LOAD_U32(REX_LOAD_U32(s + 4) + 64)) {
      ctx.r3.u64 = REX_LOAD_U32(REX_LOAD_U32(s + 4) + 64);
      __imp__sub_833D6AF0(ctx, base);
      hecho = ctx.r3.u32 & 0xFF;
    }
    trozos += fmt::format(" S{}:{}", s ? int(REX_LOAD_U32(s)) : -1, hecho);
  }
  trozos += fmt::format(" prisa {}{}", REX_LOAD_U8(mundo + 340), REX_LOAD_U8(mundo + 341));
  for (int i = 0; i < 10; ++i) {  // celdas: +1316 lista de 9, +1332 la del centro
    const uint32_t c = REX_LOAD_U32(mundo + (i < 9 ? 1316 + 4 * i : 1332));
    const uint32_t d = c ? REX_LOAD_U32(c + 4) : 0, e = d ? REX_LOAD_U32(d + 64) : 0;
    trozos += e ? fmt::format(" {}:{}/{}", REX_LOAD_U32(c), REX_LOAD_U32(e + 2836) ? 1 : 0, REX_LOAD_U32(e + 2432)) : fmt::format(" {}:-", c ? int(REX_LOAD_U32(c)) : -1);
  }
  ctx = despues;
  REXLOG_INFO("[mapa] carga: pedido {} coche {} zonas {} sistema {} -> {}{}", REX_LOAD_U8(estado + 88), REX_LOAD_U8(estado + 89), zonas, otro, ctx.r3.u32 & 0xFF, trozos);
}
