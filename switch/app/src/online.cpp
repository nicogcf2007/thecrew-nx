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
