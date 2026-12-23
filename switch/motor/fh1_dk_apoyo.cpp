// FH1-nx: what the deko3d renderer (src/renderer) takes from nfsmw-nx's runtime, which the app does not have (the
// replay NRO's tools/switch/replay/source/apoyo.cpp, for the game).

#include <string>

#include <rex/logging.h>

#include "fh1_informe_diferido.h"

namespace fh1::nativo {

// nfsmw-nx wrote its periodic report lines from a thread of its own; the merged SDK's file log already has a writer
// thread (sa2-nx's log_file_writer), so they go to the log directly.
void InformeDiferido(std::string linea) {
  REXLOG_INFO("{}", linea);
}

}  // namespace fh1::nativo

// nfsmw-nx's 30 fps guard (it lowered the frame limit when the game could not hold 60): FH1 runs at 30 already.
namespace fh1::guardia30 {
void Latir(double) {}
}  // namespace fh1::guardia30

// The Crew NX: ajustes que en fh1-nx definian los enganches de Forza Horizon
#include <atomic>
#include <rex/cvar.h>
#include "live/readback_wait.h"
REXCVAR_DEFINE_BOOL(pinyon_shift_fh1_shadows, true, "FH1", "Solo Forza Horizon");
namespace forza::readback_wait {
std::atomic<uint64_t> g_active_color_range{0};
std::atomic<uint64_t> g_active_depth_range{0};
}  // namespace forza::readback_wait

void Fh1NotificarDibujosFotograma(unsigned int) {}  // contador en pantalla de Forza Horizon
