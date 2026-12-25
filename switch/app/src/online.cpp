// Lo que el juego ensena por su cuenta y solo sirve con los servidores. Los menus de misiones: herramientas/menus_sin_red.py.
#include <cstdint>
#include <filesystem>
#include <string_view>
#include <system_error>

#include <rex/cvar.h>
#include <rex/logging.h>

#include "thecrew_init.h"

REXCVAR_DEFINE_BOOL(thecrew_sin_panel_online, true, "The Crew",
                    "Al cargar la partida no se abre solo el panel de Uplay, noticias y clasificaciones sobre el mapa");

// Estado de la sesion en linea. El mapa lo mira en el ultimo paso de su entrada (828F19B8) para abrir ese panel: si no es 1 sigue
extern "C" REX_FUNC(sub_824CEA00) {
  const bool panel = uint32_t(ctx.lr) == 0x828F19BC;
  __imp__sub_824CEA00(ctx, base);
  if (panel && ctx.r3.u32 == 1 && REXCVAR_GET(thecrew_sin_panel_online)) {
    REXLOG_INFO("[online] el panel de Uplay no se abre");
    ctx.r3.u64 = 0;
  }
}

// La tarjeta de la pieza ganada al acabar una habilidad o una mision. +0x678: hay pieza, +0x688: cual, +0x679: repetida (se vende),
// +0x760: era una habilidad. Si no hay pieza no se ensena, que saldria con el texto de relleno («NIVEL 99»).
REXCVAR_DEFINE_BOOL(thecrew_sin_pieza_vacia, true, "The Crew", "No ensenar la tarjeta de una pieza que no se ha ganado (el NIVEL 99)");
extern "C" REX_FUNC(__imp__sub_82C06F70);
extern "C" REX_FUNC(sub_82C06F70) {
  const uint32_t panel = ctx.r3.u32;
  const uint8_t hay = REX_LOAD_U8(panel + 0x678), camino = REX_LOAD_U8(panel + 0x679);
  const uint64_t cual = REX_LOAD_U64(panel + 0x688);
  const uint32_t habilidad = REX_LOAD_U32(panel + 0x760);
  const bool vacia = !hay || cual == ~0ull;
  if (!vacia || !(camino || habilidad) || !REXCVAR_GET(thecrew_sin_pieza_vacia)) return __imp__sub_82C06F70(ctx, base);
  REXLOG_INFO("[online] tarjeta de pieza vacia: no se ensena (hay {} cual {:016X} repetida {} habilidad {:08X})", hay, cual, camino, habilidad);
  REX_STORE_U8(panel + 0x679, 0);
  REX_STORE_U32(panel + 0x760, 0);
  __imp__sub_82C06F70(ctx, base);
  REX_STORE_U8(panel + 0x679, camino);
  REX_STORE_U32(panel + 0x760, habilidad);
}

// Entrar sin conexion lee cache:\The Crew\1.gameSave (parches.py, cargar). Si no esta, el juego lo toma por un disco estropeado y se queda
// en el menu para siempre. Aqui se contesta que no se pudo abrir: sigue como jugador nuevo y la escribe el mismo al primer guardado.
extern std::filesystem::path crew_partida;  // main.cpp
extern "C" REX_FUNC(__imp__sub_822DCC50);
extern "C" REX_FUNC(sub_822DCC50) {
  std::error_code e;
  if (ctx.r4.u32 == 0x82CC2FB0 && !std::filesystem::exists(crew_partida, e)) {
    REXLOG_INFO("[online] no hay partida: empieza una nueva");
    ctx.r3.u64 = 0;
    return;
  }
  __imp__sub_822DCC50(ctx, base);
}

// La pantalla final de misiones, eventos y habilidades (gui/9FF76F58F8ADF3D6) lleva la clasificacion de los servidores: RANGO, TOTAL DE
// PUNTOS y los filtros de amigos y mundo, siempre vacios. La propia pelicula sabe colocarse sin ella (_root.DisplayLeaderboards), como al
// acabar una habilidad: se le pone «no» donde dice «si», se quita el hueco que las misiones le guardan y se anula updateFilter, que la
// vuelve a abrir con la derecha.
REXCVAR_DEFINE_BOOL(thecrew_sin_clasificacion, true, "The Crew", "La pantalla final de una mision, sin la clasificacion en linea");
namespace {
using namespace std::string_view_literals;
struct Cambio {
  uint32_t sitio;  // contando desde «GFX»
  std::string_view antes, despues;
};
constexpr uint32_t kResultados = 0x573DB;  // lo que ocupa la pelicula
constexpr Cambio kSinClasificacion[] = {
    {0x30E50, "\1"sv, "\0"sv},        // misiones: DisplayLeaderboards = true
    {0x31187, "\1"sv, "\0"sv},        // pvp
    {0x31314, "\1"sv, "\0"sv},        // eventos
    {0x221F9, "\x49"sv, "\x0B"sv},    // updateFilter: CurrentStep == "end_screen" -> una resta, que nunca es verdad
    {0x31863, "\x96\2\0\x08\x96\x1C\x96\2\0\x08\x98\x1C\x47"sv,  // leader_heigth = (lo que ocupan sus lineas) -> -10, lo que se deja entre dos
     "\x96\5\0\x07\xF6\xFF\xFF\xFF\x99\2\0\x1B\0"sv},
};
}  // namespace

// La lectura de la cabecera de una pelicula: r4 es el archivo en memoria (+0xC donde empieza, +0x10 lo que ocupa)
extern "C" REX_FUNC(__imp__sub_82FD80F0);
extern "C" REX_FUNC(sub_82FD80F0) {
  const uint32_t archivo = ctx.r4.u32;
  if (REX_LOAD_U32(archivo) == 0x8200F630 && REX_LOAD_U32(archivo + 0x10) == kResultados && REXCVAR_GET(thecrew_sin_clasificacion)) {
    const uint32_t p = REX_LOAD_U32(archivo + 0xC);
    bool igual = true;
    for (const Cambio& c : kSinClasificacion)
      for (uint32_t i = 0; i < c.antes.size(); ++i) igual &= REX_LOAD_U8(p + c.sitio + i) == uint8_t(c.antes[i]);
    if (igual)
      for (const Cambio& c : kSinClasificacion)
        for (uint32_t i = 0; i < c.despues.size(); ++i) REX_STORE_U8(p + c.sitio + i, uint8_t(c.despues[i]));
    REXLOG_INFO("[online] pantalla final: {}", igual ? "sin la clasificacion en linea" : "distinta o ya cambiada, no se toca");
  }
  __imp__sub_82FD80F0(ctx, base);
}
