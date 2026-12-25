// La version «medidora» (CREW_PERFIL=apunta): GCC cuenta por que rama pasa cada funcion y esto lo guarda en la tarjeta para compilar
// despues la rapida con esos datos (herramientas/perfil_junta.py, CREW_PERFIL=usa). Las cuentas de cada archivo se registran en una
// seccion (-fprofile-info-section=gcov_info) y se escriben todas seguidas en perfil/crew_N.stream, junto al NRO: cada 2 minutos y al
// salir. Solo crecen: cada escritura contiene toda la sesion y sustituye a la anterior.
// De banjo-nx y sa2-nx (app/src/banjo_pgo.cpp, GPL-3.0), recortado.
#include "perfil.h"

#if (defined(CREW_PERFIL_APUNTA) || defined(CREW_SUELTA)) && defined(__SWITCH__)
extern "C" int __system_argc;
extern "C" char** __system_argv;

// La medidora y la de repuesto (CREW_SUELTA) van sueltas en /switch, fuera de la carpeta del juego: los menus solo ensenan thecrew.nro de /switch/thecrew.
// Todo lo suyo (juego, partida, ajustes, registros) cuelga de la carpeta del programa, asi que dice ser el de siempre.
#pragma GCC diagnostic ignored "-Wprio-ctor-dtor"  // 100: antes que switch_crash_hooks.c (101), que toma de ahi la carpeta de registros
__attribute__((constructor(100))) static void DiceSerElDeSiempre() {
  static char ruta[] = "sdmc:/switch/thecrew/thecrew.nro";
  if (__system_argc > 0 && __system_argv) __system_argv[0] = ruta;
}
#endif

#if defined(CREW_PERFIL_APUNTA) && defined(__SWITCH__)

#include <atomic>
#include <cstdio>
#include <filesystem>
#include <memory>
#include <mutex>
#include <string>
#include <system_error>
#include <vector>

extern "C" {
#include <gcov.h>
}
#include <switch.h>

#include <rex/filesystem.h>
#include <rex/logging.h>

extern "C" const struct gcov_info* const __start_gcov_info[];
extern "C" const struct gcov_info* const __stop_gcov_info[];

namespace {
std::mutex g_uno;
std::filesystem::path g_archivo;
std::atomic<bool> g_fin{false};
Thread g_hilo;

struct Flujo {
  std::FILE* f = nullptr;
  bool bien = true;
  std::vector<std::unique_ptr<unsigned char[]>> ratos;
};
void Escribe(const void* d, unsigned n, void* a) {
  auto* s = static_cast<Flujo*>(a);
  if (s->bien && n && std::fwrite(d, 1, n, s->f) != n) s->bien = false;
}
void Nombre(const char* n, void* a) { __gcov_filename_to_gcfn(n, Escribe, a); }
void* Pide(unsigned n, void* a) {
  auto* s = static_cast<Flujo*>(a);
  s->ratos.push_back(std::make_unique<unsigned char[]>(n ? n : 1));
  return s->ratos.back().get();
}

void Bucle(void*) {
  for (int s = 0; !g_fin.load(); ++s) {
    svcSleepThread(1000000000ll);
    if (s % 120 == 119) thecrew::GuardaPerfil();
  }
}
}  // namespace

namespace thecrew {
void GuardaPerfil() {
  std::lock_guard<std::mutex> l(g_uno);
  if (g_archivo.empty()) return;
  std::filesystem::path t = g_archivo;
  t += ".tmp";
  Flujo s;
  s.f = std::fopen(t.string().c_str(), "wb");
  if (!s.f) return;
  static std::vector<char> bufer(1 << 20);
  std::setvbuf(s.f, bufer.data(), _IOFBF, bufer.size());
  const gcov_info* const* i = __start_gcov_info;
  const gcov_info* const* const z = __stop_gcov_info;
  __asm__("" : "+r"(i));
  uint32_t n = 0;
  for (; i != z && s.bien; ++i) {
    if (*i) __gcov_info_to_gcda(*i, Nombre, Escribe, Pide, &s), ++n;
  }
  const bool cerrado = std::fclose(s.f) == 0;
  std::error_code e;
  if (!s.bien || !cerrado) {
    REXLOG_ERROR("[perfil] no se pudo escribir (tarjeta llena?)");
    return;
  }
  std::filesystem::rename(t, g_archivo, e);
  if (e) {
    std::filesystem::remove(g_archivo, e);
    std::filesystem::rename(t, g_archivo, e);
  }
  REXLOG_INFO("[perfil] guardado: {} archivos, {} MB", n, std::filesystem::file_size(g_archivo, e) >> 20);
}

void IniciaPerfil() {
  const auto c = rex::filesystem::GetExecutableFolder() / "perfil";
  std::error_code e;
  std::filesystem::create_directories(c, e);
  for (int n = 1; n < 1000 && g_archivo.empty(); ++n) {
    const auto x = c / ("crew_" + std::to_string(n) + ".stream");
    if (!std::filesystem::exists(x, e)) g_archivo = x;
  }
  if (R_SUCCEEDED(threadCreate(&g_hilo, Bucle, nullptr, nullptr, 0x20000, 0x3B, -2))) threadStart(&g_hilo);
  REXLOG_INFO("[perfil] esta version apunta por donde pasa el codigo: va despacio. Escribe en {}", g_archivo.string());
}

void TerminaPerfil() {
  g_fin = true;
  GuardaPerfil();
}
}  // namespace thecrew

#else

namespace thecrew {
void IniciaPerfil() {}
void GuardaPerfil() {}
void TerminaPerfil() {}
}  // namespace thecrew

#endif
