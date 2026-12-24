// Dibuja en el PC un fotograma guardado del juego con el motor de la Switch (switch/motor) sobre OpenGL (dkgl.cpp).
// Uso: fotograma.exe CARPETA [vueltas]   CARPETA: frame.fh1frame, fh1_shaders.nfsspv, deko3d_glsl.bin y flags.txt (opcional)
// Deja en CARPETA: results.txt, log.txt, opengl.txt, front.bin y resolved/*.bin (herramientas/ver_bin.py los pasa a PNG).
#include <cinttypes>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <memory>
#include <string>

#include <rex/cvar.h>
#include <rex/logging.h>
#include <rex/memory.h>

#include "anillo.h"
#include "dkgl.h"
#include "fh1_ajustes_graficos.h"
#include "fh1_dk_base.h"
#include "fh1_dk_nucleo.h"
#include "fh1_dk_render.h"
#include "fh1_dk_shaders.h"
#include "fh1_nativo_peticion.h"
#include "fh1_nativo_shaders.h"
#include "volcado.h"

static std::string g_carpeta = ".";
static FILE* g_log = nullptr;
static FILE* g_res = nullptr;
#define RES(...) (std::printf(__VA_ARGS__), std::fprintf(g_res, __VA_ARGS__), std::fflush(g_res))

// ---- Lo que en la consola pone fotograma/source/apoyo.cpp
namespace fh1::replay {
void LogLine(char nivel, const std::string& linea) {
  if (g_log) {
    std::fprintf(g_log, "%c %s\n", nivel, linea.c_str());
    std::fflush(g_log);
  }
}
}  // namespace fh1::replay
namespace fh1::nativo {
void InformeDiferido(std::string linea) { fh1::replay::LogLine('I', linea); }
}  // namespace fh1::nativo
namespace rex::filesystem {
std::filesystem::path GetExecutableFolder() { return g_carpeta; }
}  // namespace rex::filesystem
namespace fh1::ajustes {
Posproceso LeerPosproceso() { return {}; }
uint64_t VersionPosproceso() { return 0; }
bool AntialiasingFxaa() { return false; }
bool AntialiasingSmaa() { static const bool s = std::getenv("CREW_SMAA") != nullptr; return s; }
ModoEscalado Escalado() { static const char* e = std::getenv("CREW_ESCALADO"); return ModoEscalado(e ? std::atoi(e) : 0); }
float FsrNitidez() { return 1; }
float FsrPlano() { return 0; }
int ResplandorCielo() { return 0; }
int TratamientoVisual() { return 0; }
}  // namespace fh1::ajustes
extern "C" char* fake_heap_end;
char* fake_heap_end = reinterpret_cast<char*>(uintptr_t(8) << 30);
extern "C" void RexSwitchPerfCount(unsigned) {}
namespace fh1::guardia30 {
void Latir(double) {}
}  // namespace fh1::guardia30
void Fh1NotificarDibujosFotograma(unsigned int) {}
namespace fh1::deko::lsfg {
bool Active() { return false; }
double EstimatedGpuOverheadMs() { return 0; }
int HoldFps() { return 0; }
}  // namespace fh1::deko::lsfg

namespace {
class Replay final : public fh1::deko::BaseDeko3d {
 public:
  Replay() { CrearBase(false); }
};

void Guardar(const std::string& ruta, uint32_t w, uint32_t h, uint32_t f, const std::vector<uint8_t>& t) {
  if (FILE* s = std::fopen(ruta.c_str(), "wb")) {
    const uint32_t c[3] = {w, h, f};
    std::fwrite(c, 12, 1, s);
    std::fwrite(t.data(), 1, t.size(), s);
    std::fclose(s);
  }
}

void Ajustes() {
  FILE* f = std::fopen((g_carpeta + "/flags.txt").c_str(), "r");
  if (!f) return;
  char linea[256];
  while (std::fgets(linea, sizeof(linea), f)) {
    std::string l = linea;
    while (!l.empty() && (l.back() == '\n' || l.back() == '\r' || l.back() == ' ')) l.pop_back();
    const size_t igual = l.find('=');
    if (l.empty() || l[0] == '#' || igual == std::string::npos) continue;
    if (!rex::cvar::SetFlagByName(l.substr(0, igual), l.substr(igual + 1))) RES("no existe el ajuste %s\n", l.c_str());
  }
  std::fclose(f);
}
}  // namespace

int main(int argc, char** argv) {
  if (argc > 1) g_carpeta = argv[1];
  const int vueltas = argc > 2 ? std::atoi(argv[2]) : 2;
  dkgl::g_carpeta = g_carpeta;
  g_log = std::fopen((g_carpeta + "/log.txt").c_str(), "w");
  g_res = std::fopen((g_carpeta + "/results.txt").c_str(), "w");
  if (!g_log || !g_res) return std::printf("no se puede escribir en %s\n", g_carpeta.c_str()), 1;
  fh1::deko::FijarRegistro([](const char* l) { fh1::replay::LogLine('D', l); }, [] {});

  std::string motivo;
  fh1::replay::Volcado volcado;
  if (!volcado.Cargar(g_carpeta + "/frame.fh1frame", motivo)) return RES("volcado: %s\n", motivo.c_str()), 1;
  fh1::deko::PaqueteGlsl paquete;
  if (!paquete.Cargar(std::filesystem::path(g_carpeta + "/deko3d_glsl.bin"), motivo)) return RES("GLSL: %s\n", motivo.c_str()), 1;
  fh1::nativo::ShadersNativos shaders;
  if (!shaders.Cargar(g_carpeta + "/fh1_shaders.nfsspv")) return RES("biblioteca de shaders: ver log.txt\n"), 1;
  RES("cuadro %" PRIu64 ", %zu palabras, %zu bloques, %zu shaders\n", volcado.fotograma, volcado.paquetes.size(),
      volcado.bloques.size(), paquete.entradas().size());

  std::vector<uint8_t> memoria(rex::memory::kMemoriaFisica + 0x1000);
  uint8_t* base = reinterpret_cast<uint8_t*>((uintptr_t(memoria.data()) + 0xFFF) & ~uintptr_t(0xFFF));
  rex::memory::Memory guest(base);
  Ajustes();
  dkgl::g_medir = std::getenv("CREW_MEDIR") != nullptr;
  {
    Replay deko;
    auto destinos = fh1::nativo::CrearDestinosDeko3d(&deko, &guest, paquete);
    fh1::replay::Anillo anillo(volcado, shaders, *destinos, base, 624);
    uint64_t rechazos_previos = 0;
    for (int v = 0; v < vueltas; ++v) {
      for (const auto& b : volcado.bloques)
        if (uint64_t(b.direccion & 0x1FFFFFFF) + b.bytes <= rex::memory::kMemoriaFisica)
          std::memcpy(base + (b.direccion & 0x1FFFFFFF), volcado.datos.data() + b.desplazamiento, b.bytes);
      dkgl::EmpezarFotograma();
      const uint64_t t0 = fh1::deko::AhoraNs();
      const fh1::replay::CuentasAnillo c = anillo.Reproducir();
      if (!c.swaps) {
        fh1::nativo::TexturaSwap swap;
        swap.dword[1] = volcado.frontal_direccion;
        destinos->Presentar(nullptr, swap, 0, 0);
      }
      uint64_t copias = 0, borrados = 0, presentados = 0, rechazos = 0;
      destinos->Estadisticas(copias, borrados, presentados, rechazos);
      RES("vuelta %d: %.0f ms; %" PRIu64 " dibujos (%u en OpenGL), %" PRIu64 " copias, %" PRIu64 " rechazos; sin vs %" PRIu64
          ", sin ps %" PRIu64 ", cargas sin identificar %" PRIu64 ", mosaicos saltados %" PRIu64 "; errores de OpenGL %d\n",
          v, double(fh1::deko::AhoraNs() - t0) / 1e6, c.dibujos, dkgl::Dibujos(), c.copias, rechazos - rechazos_previos, c.sin_vs,
          c.sin_ps, c.cargas_sin_identificar, c.mosaicos_saltados, dkgl::g_errores);
      rechazos_previos = rechazos;
    }
    for (const auto& [causa, cuenta] : destinos->EstadisticasDeDibujos().causas) RES("  causa %u: %" PRIu64 "\n", causa, cuenta);
    std::vector<uint8_t> t;
    uint32_t w = 0, h = 0, f = 0, n = 0;
    if (destinos->LeerResueltaEntera(volcado.frontal_direccion, t, w, h, f)) Guardar(g_carpeta + "/front.bin", w, h, f, t);
    else RES("no hay imagen final en %08X\n", volcado.frontal_direccion);
    std::filesystem::remove_all(g_carpeta + "/resolved");
    std::filesystem::create_directories(g_carpeta + "/resolved");
    for (const uint32_t d : destinos->DireccionesResueltas()) {
      if (!destinos->LeerResueltaEntera(d, t, w, h, f)) continue;
      char nombre[32];
      std::snprintf(nombre, sizeof(nombre), "/resolved/%08X.bin", d);
      Guardar(g_carpeta + nombre, w, h, f, t);
      ++n;
    }
    RES("imagen final %08X; %u copias guardadas\n", volcado.frontal_direccion, n);
  }
  return 0;
}
