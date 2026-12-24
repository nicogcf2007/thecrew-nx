// The Crew (Xbox 360) para Nintendo Switch: aplicacion sobre el SDK de fh1-nx (switch/fh1sdk).
#include <filesystem>
#include <memory>
#include <string>
#include <string_view>
#include <system_error>

#include <rex/cvar.h>
#include <rex/filesystem.h>
#include <rex/filesystem/devices/host_path_device.h>
#include <rex/filesystem/vfs.h>
#include <rex/logging.h>
#include <rex/rex_app.h>

#include "thecrew_init.h"

#include "ajustes_incluidos.h"  // de config/switch.toml y config/jugador.toml (CMake)
#include "prueba.h"
#if defined(__SWITCH__) || defined(CREW_DKGL)
#include "fh1_ajustes_graficos.h"
#include "fh1_dk_graphics.h"
#endif
#if defined(__SWITCH__)
#include "fh1_dk_nucleo.h"
#include <switch.h>
#endif

REXCVAR_DECLARE(std::string, user_data_root);
REXCVAR_DEFINE_INT32(thecrew_prueba_min, 0, "The Crew",
                     "Prueba automatica: entra en la partida, conduce estos minutos, escribe medida.txt y sale (0: no; "
                     "-1: solo entra en la partida y te da el mando)")
    .lifecycle(rex::cvar::Lifecycle::kInitOnly);
REXCVAR_DEFINE_BOOL(thecrew_prueba_cede, false, "The Crew",
                    "Al acabar la prueba automatica no cierra: da el mando al jugador y sigue midiendo")
    .lifecycle(rex::cvar::Lifecycle::kInitOnly);

namespace {

class TheCrewApp : public rex::ReXApp {
 public:
  using rex::ReXApp::ReXApp;

  static std::unique_ptr<rex::ui::WindowedApp> Create(rex::ui::WindowedAppContext& ctx) {
    return std::unique_ptr<TheCrewApp>(new TheCrewApp(ctx, "thecrew", PPCImageConfig));
  }

  std::string_view BuiltInConfig() const override { return kAjustesFijos; }
  std::string_view DefaultConfigFile() const override { return kAjustesJugador; }

#if defined(__SWITCH__) || defined(CREW_DKGL)
  // fh1_renderer = "deko3d" usa el motor propio (switch/motor); "null", la prueba sin imagen
  void OnPreSetup(rex::RuntimeConfig& config) override {
#if defined(__SWITCH__)
    fh1::ajustes::PedirPerfilGpu();  // 460,8 MHz en portatil (perfil oficial de Nintendo); la consola arranca a 307,2
#endif
    if (fh1nx::Deko3dActivo()) config.graphics = std::make_unique<fh1nx::Deko3dGraphicsSystem>();
  }
#endif

  // Todo cuelga de la carpeta del programa: juego/ (disco 2) y datos/ (paquetes instalados y partida)
  void OnConfigurePaths(rex::PathConfig& p) override {
    const auto aqui = rex::filesystem::GetExecutableFolder();
    if (p.game_data_root.empty()) p.game_data_root = aqui / "juego";
    if (REXCVAR_GET(user_data_root).empty()) p.user_data_root = aqui / "datos";
    p.cache_root = p.user_data_root / "partida" / "cache";
    std::error_code e;
    std::filesystem::create_directories(p.cache_root, e);
  }

  void OnPostSetup() override {
    // La partida va en cache:\The Crew\1.gameSave y el juego enlaza cache: con \Device\cache1 (o cache0)
    for (const char* n : {"\\Device\\cache0", "\\Device\\cache1"}) {
      auto d = std::make_unique<rex::filesystem::HostPathDevice>(n, std::filesystem::absolute(cache_root()), false);
      if (!d->Initialize() || !runtime()->file_system()->RegisterDevice(std::move(d))) {
        REXLOG_ERROR("No se pudo montar {}", n);
      }
    }
    {
      const int minutos = REXCVAR_GET(thecrew_prueba_min);
      // Con 0 minutos solo apunta medida.txt y atiende el cierre con + y -. Cerrar la ventana, no QuitFromUIThread: OnClosing es quien para los hilos del juego
      thecrew::IniciaPrueba(runtime(), rex::filesystem::GetExecutableFolder() / "logs", minutos, minutos <= 0 || REXCVAR_GET(thecrew_prueba_cede), [this] {
        app_context().CallInUIThreadDeferred([this] {
          if (window()) window()->RequestClose();
        });
      });
    }
  }

  void OnShutdown() override { thecrew::TerminaPrueba(); }

#if defined(__SWITCH__)
  // El proceso acaba con hilos aun vivos: antes, la GPU se queda sin trabajo pendiente y el sonido parado, para no
  // dejarle nada a medias al sistema. Con limite de tiempo: el cierre no puede colgarse.
  void OnHardExit() override {
    thecrew::OlvidaTirones();
    if (!fh1nx::Deko3dActivo()) return;
    const bool gpu = fh1::deko::CerrarGpuParaSalir(1500);
    const Result sonido = audoutStopAudioOut();
    REXLOG_INFO("Cierre: GPU {}, sonido 0x{:X}", gpu ? "sin trabajo pendiente" : "NO vaciada a tiempo", sonido);
  }
#endif
};

}  // namespace

REX_DEFINE_APP(thecrew, TheCrewApp::Create)
