// Lo que el juego ensena por su cuenta y solo sirve con los servidores. Los menus de misiones: herramientas/menus_sin_red.py.
#include <cstdint>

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
