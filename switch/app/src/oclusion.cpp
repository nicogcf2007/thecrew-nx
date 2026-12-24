// Lo tapado. El juego reduce la profundidad de la escena a 256x128, su procesador la lee, la pasa de la camara de entonces a la de
// ahora y con ella decide que no se dibuja. Guarda las camaras de los tres ultimos cuadros y da por hecho que la profundidad que lee
// es la del penultimo: en la 360 lo es, aqui depende de lo que tarde la GPU. Con la camara de otro cuadro, en los cambios bruscos
// (mirar atras y volver, el nitro) tapa cosas que se ven y parpadean. Aqui cada profundidad va con la camara de su cuadro.
#include <atomic>
#include <bit>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <mutex>

#include <rex/cvar.h>
#include <rex/kernel/xboxkrnl/video.h>
#include <rex/logging.h>

#include "thecrew_init.h"

REXCVAR_DEFINE_BOOL(thecrew_oclusion, true, "The Crew", "La profundidad con la que se decide lo tapado va con la camara de su cuadro");
REXCVAR_DEFINE_BOOL(thecrew_oclusion_notas, false, "The Crew", "Pruebas: anotar de que cuadro es la profundidad y la camara de lo tapado");

// Las escribe el motor: intercambios procesados, y cuadro (+1) de la profundidad que tiene ahora la memoria del juego
std::atomic<uint32_t> crew_cuadro_gpu{0}, crew_profundidad_cuadro{0};

namespace {
constexpr uint32_t kBytes = 0x60;  // matriz de 4x4 y siete numeros
struct Camara {
  uint32_t cuadro = 0;
  uint8_t datos[kBytes];
};
std::mutex g_candado;
Camara g_camaras[16];
uint32_t g_ranura[3];               // cuadro de cada camara de las tres del juego
std::atomic<uint32_t> g_lineal{0};  // cuadro de la profundidad copiada en +0x214
uint32_t g_usos = 0, g_otras = 0, g_sin = 0;

// Pruebas en el PC, para comparar en la misma sesion: con las notas, el archivo "sin_oclusion" quita el arreglo
bool SinArreglo() {
#if defined(_WIN32)
  if (REXCVAR_GET(thecrew_oclusion_notas)) {
    if (FILE* f = std::fopen("sin_oclusion", "rb")) return std::fclose(f), true;
  }
#endif
  return false;
}

float Real(const uint8_t* p) {
  uint32_t u;
  std::memcpy(&u, p, 4);
  return std::bit_cast<float>(std::byteswap(u));
}
}  // namespace

// Guarda la camara del cuadro que se esta preparando en la ranura +0x210
extern "C" REX_FUNC(__imp__sub_835D0838);
extern "C" REX_FUNC(sub_835D0838) {
  const uint32_t c = ctx.r3.u32, ranura = REX_LOAD_U32(c + 0x210) % 3;
  __imp__sub_835D0838(ctx, base);
  const uint32_t cuadro = uint32_t(rex::kernel::xboxkrnl::VdSwapCount()) + 1;
  std::lock_guard<std::mutex> l(g_candado);
  Camara& g = g_camaras[cuadro % 16];
  g.cuadro = cuadro;
  std::memcpy(g.datos, base + c + 0xF0 + ranura * kBytes, kBytes);
  g_ranura[ranura] = cuadro;
}

// La GPU acabo con la profundidad: el juego la copia de la textura a +0x214
extern "C" REX_FUNC(__imp__sub_835830D8);
extern "C" REX_FUNC(sub_835830D8) {
  const uint32_t cuadro = crew_profundidad_cuadro.load();
  __imp__sub_835830D8(ctx, base);
  g_lineal.store(cuadro);
}

// Pasa la profundidad a la camara de ahora con la camara de la ranura (+0x210 + 1) % 3
extern "C" REX_FUNC(__imp__sub_835D1A98);
extern "C" REX_FUNC(sub_835D1A98) {
  const uint32_t c = ctx.r3.u32, ranura = (REX_LOAD_U32(c + 0x210) + 1) % 3, cuadro = g_lineal.load();
  uint8_t* const destino = base + c + 0xF0 + ranura * kBytes;
  if (cuadro) {
    std::lock_guard<std::mutex> l(g_candado);
    const Camara& g = g_camaras[cuadro % 16];
    const uint32_t suya = g_ranura[ranura];
    ++g_usos;
    if (g.cuadro != cuadro) {
      ++g_sin;
    } else if (suya != cuadro) {
      ++g_otras;
      if (REXCVAR_GET(thecrew_oclusion) && !SinArreglo()) std::memcpy(destino, g.datos, kBytes), g_ranura[ranura] = cuadro;
    }
    if (REXCVAR_GET(thecrew_oclusion_notas)) {
      float suma = 0;
      const uint8_t* const p = base + REX_LOAD_U32(c + 0x214);
      for (uint32_t i = 0; i < 32768; i += 8) suma += Real(p + 4 * i);
      REXLOG_INFO("[oclusion] {} gpu {} prof {} juego {} cam {:.4f} {:.4f} {:.4f} media {:.4f} usos {} otras {} sin {}",
                  uint32_t(rex::kernel::xboxkrnl::VdSwapCount()) + 1, crew_cuadro_gpu.load() + 1, cuadro, suya, Real(g.datos), Real(g.datos + 4),
                  Real(g.datos + 20), suma / 4096, g_usos, g_otras, g_sin);
    }
  }
  __imp__sub_835D1A98(ctx, base);
}
