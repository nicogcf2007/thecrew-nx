// The Crew (Xbox 360) para Nintendo Switch: aplicacion sobre el SDK de fh1-nx (switch/fh1sdk).
#include <cstring>
#include <filesystem>
#include <memory>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>

#include <rex/cvar.h>
#include <rex/filesystem.h>
#include <rex/filesystem/deferred_save.h>
#include <rex/filesystem/devices/host_path_device.h>
#include <rex/filesystem/vfs.h>
#include <rex/logging.h>
#include <rex/rex_app.h>

#include "thecrew_init.h"

#include "ajustes_incluidos.h"  // de config/switch.toml y config/jugador.toml (CMake)
#include "perfil.h"
#include "prueba.h"
#if defined(__SWITCH__) || defined(CREW_DKGL)
#include "fh1_ajustes_graficos.h"
#include "fh1_dk_graphics.h"
#endif
#if defined(__SWITCH__)
#include "fh1_dk_nucleo.h"
#include <switch.h>

#include <rex/ui/switch_apm.h>

extern "C" int RexSwitchQuietOtherThreads(void);  // threading_switch.h
#endif

REXCVAR_DECLARE(std::string, user_data_root);
REXCVAR_DECLARE(std::string, user_name);
REXCVAR_DECLARE(uint32_t, user_language);
REXCVAR_DEFINE_BOOL(thecrew_idioma_consola, true, "The Crew", "Usar el idioma de la consola (false: el de user_language)")
    .lifecycle(rex::cvar::Lifecycle::kInitOnly);
REXCVAR_DEFINE_BOOL(thecrew_guardado_fondo, true, "The Crew",
                    "Escribir la partida en la tarjeta en segundo plano: sin esto el juego se para al empezar y acabar cada habilidad")
    .lifecycle(rex::cvar::Lifecycle::kInitOnly);
REXCVAR_DEFINE_INT32(thecrew_prueba_min, 0, "The Crew",
                     "Prueba automatica: entra en la partida, conduce estos minutos, escribe medida.txt y sale (0: no; "
                     "-1: solo entra en la partida y te da el mando)")
    .lifecycle(rex::cvar::Lifecycle::kInitOnly);
REXCVAR_DEFINE_BOOL(thecrew_prueba_cede, false, "The Crew",
                    "Al acabar la prueba automatica no cierra: da el mando al jugador y sigue midiendo")
    .lifecycle(rex::cvar::Lifecycle::kInitOnly);

std::filesystem::path crew_partida;  // la partida, para saber si existe (online.cpp)

namespace {

#if defined(__SWITCH__)
// El nombre del jugador y el idioma, los de la consola, como en cualquier juego de Switch
void DatosDeLaConsola() {
  if (REXCVAR_GET(user_name) == "User" && R_SUCCEEDED(accountInitialize(AccountServiceType_Application))) {
    AccountUid u{};
    s32 hay = 0;
    if (R_FAILED(accountGetLastOpenedUser(&u)) || !accountUidIsValid(&u)) accountListAllUsers(&u, 1, &hay);
    AccountProfile perfil;
    if (accountUidIsValid(&u) && R_SUCCEEDED(accountGetProfile(&perfil, u))) {
      AccountProfileBase datos{};
      if (R_SUCCEEDED(accountProfileGet(&perfil, nullptr, &datos)) && datos.nickname[0]) {
        datos.nickname[sizeof datos.nickname - 1] = 0;
        REXCVAR_SET(user_name, std::string(datos.nickname));
      }
      accountProfileClose(&perfil);
    }
    accountExit();
  }
  if (REXCVAR_GET(thecrew_idioma_consola) && R_SUCCEEDED(setInitialize())) {
    u64 codigo = 0;
    if (R_SUCCEEDED(setGetSystemLanguage(&codigo))) {
      const std::string_view c(reinterpret_cast<const char*>(&codigo), strnlen(reinterpret_cast<const char*>(&codigo), 8));
      // Los idiomas del juego, con su numero de Xbox 360
      constexpr std::pair<std::string_view, uint32_t> kIdiomas[] = {{"en", 1}, {"de", 3}, {"fr", 4}, {"es", 5}, {"it", 6}, {"pt", 9}, {"ru", 12}};
      for (const auto& [corto, numero] : kIdiomas) {
        if (c.substr(0, 2) == corto) REXCVAR_SET(user_language, numero);
      }
    }
    setExit();
  }
}
#endif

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
    DatosDeLaConsola();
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
    crew_partida = p.cache_root / "The Crew" / "1.gameSave";  // online.cpp
    std::error_code e;
    std::filesystem::create_directories(p.cache_root, e);
  }

  void OnPostSetup() override {
    // La partida va en cache:\The Crew\1.gameSave y el juego enlaza cache: con \Device\cache1 (o cache0)
    if (REXCVAR_GET(thecrew_guardado_fondo)) rex::filesystem::deferred_save::Enable(".gameSave");
    for (const char* n : {"\\Device\\cache0", "\\Device\\cache1"}) {
      auto d = std::make_unique<rex::filesystem::HostPathDevice>(n, std::filesystem::absolute(cache_root()), false);
      if (!d->Initialize() || !runtime()->file_system()->RegisterDevice(std::move(d))) {
        REXLOG_ERROR("No se pudo montar {}", n);
      }
    }
    {
#if defined(_WIN32)
      thecrew::IniciaMuestra();
#endif
      thecrew::IniciaPerfil();
      const int minutos = REXCVAR_GET(thecrew_prueba_min);
      // Con 0 minutos solo apunta medida.txt y atiende el cierre con + y -. Cerrar la ventana, no QuitFromUIThread: OnClosing es quien para los hilos del juego
      thecrew::IniciaPrueba(runtime(), rex::filesystem::GetExecutableFolder() / "logs", minutos, minutos <= 0 || REXCVAR_GET(thecrew_prueba_cede), [this] {
        app_context().CallInUIThreadDeferred([this] {
          if (window()) window()->RequestClose();
        });
      });
    }
  }

  void OnShutdown() override {
    AcabaDeGuardar();
    thecrew::TerminaPrueba();
  }

  static void AcabaDeGuardar() {
    if (!rex::filesystem::deferred_save::Finish(8000)) REXLOG_ERROR("Cierre: la partida NO llego entera a la tarjeta; queda la anterior");
  }

#if defined(__SWITCH__)
  // El proceso acaba con hilos aun vivos: antes, la GPU se queda sin trabajo pendiente y el sonido parado, para no
  // dejarle nada a medias al sistema. Con limite de tiempo: el cierre no puede colgarse.
  void OnHardExit() override {
    AcabaDeGuardar();
    thecrew::OlvidaTirones();
    thecrew::RelojesSuelta();
    thecrew::TerminaPerfil();
    if (!fh1nx::Deko3dActivo()) return;
    const bool gpu = fh1::deko::CerrarGpuParaSalir(1500);
    const Result sonido = audoutStopAudioOut();
    RexSwitchApmRestore();
    // Los que siguen vivos no pueden quitarle tiempo a los menus de la consola: solo con el icono (cuatro nucleos) comparten
    // el nucleo del sistema, y ahi el menu de apagado se trababa al salir
    const int hilos = RexSwitchQuietOtherThreads();
    REXLOG_INFO("Cierre: GPU y pantalla {}, sonido 0x{:X}, {} hilos apartados", gpu ? "cerradas" : "NO cerradas a tiempo", sonido, hilos);
  }
#else
  void OnHardExit() override { AcabaDeGuardar(); }
#endif
};

}  // namespace

REX_DEFINE_APP(thecrew, TheCrewApp::Create)
