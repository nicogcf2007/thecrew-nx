// Lo tapado. El juego reduce la profundidad de la escena a 256x128, su procesador la lee, la pasa de la camara de entonces a la de
// ahora y con ella decide que no se dibuja. Guarda las camaras de los tres ultimos cuadros y da por hecho que la profundidad que lee
// es la del penultimo: en la 360 lo es, aqui depende de lo que tarde la GPU. Con la camara de otro cuadro, en los cambios bruscos
// (mirar atras y volver, el nitro) tapa cosas que se ven y parpadean. Aqui cada profundidad va con la camara de su cuadro.
//
// Dentro del coche hay otro caso: el juego trata toda la profundidad como parte del mundo, quieta, pero el interior va con la camara.
// Al mirar atras en marcha, el techo y los asientos de hace unos cuadros "se quedan" detras, encogen hacia el centro y tapan lo que
// se ve por la luneta. Mirando adelante pasa al reves: se salen de la pantalla y no tapan nada de lo que de verdad tapan. Aqui lo que
// esta pegado a la camara se separa antes y se pone en el mismo sitio de la pantalla.
#include <atomic>
#include <bit>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <mutex>
#include <string>

#include <fmt/format.h>

#include <rex/cvar.h>
#include <rex/kernel/xboxkrnl/video.h>
#include <rex/logging.h>

#include "thecrew_init.h"

REXCVAR_DEFINE_BOOL(thecrew_oclusion, true, "The Crew", "La profundidad con la que se decide lo tapado va con la camara de su cuadro");
REXCVAR_DEFINE_BOOL(thecrew_oclusion_notas, false, "The Crew", "Pruebas: anotar de que cuadro es la profundidad y la camara de lo tapado");

REXCVAR_DEFINE_BOOL(thecrew_oclusion_interior, true, "The Crew", "Lo tapado, dentro del coche: el interior se mueve con la camara");
// Cuadro en que se movio por ultima vez la camara interior (camara.cpp); 0 al pasar a otra
extern std::atomic<uint32_t> crew_interior_cuadro;

// Las escribe el motor: intercambios procesados, y cuadro (+1) de la profundidad que tiene ahora la memoria del juego
std::atomic<uint32_t> crew_cuadro_gpu{0}, crew_profundidad_cuadro{0};

namespace {
constexpr uint32_t kBytes = 0x60;  // matriz de 4x4 y siete numeros
struct Camara {
  uint32_t cuadro = 0;
  bool interior = false;
  uint8_t datos[kBytes];
};
std::mutex g_candado;
Camara g_camaras[16];
uint32_t g_ranura[3];               // cuadro de cada camara de las tres del juego
std::atomic<uint32_t> g_lineal{0};  // cuadro de la profundidad copiada en +0x214
uint32_t g_usos = 0, g_otras = 0, g_sin = 0;

constexpr uint32_t kAncho = 256, kAlto = 128, kPuntos = kAncho * kAlto;
constexpr float kInterior = 2.5f;   // metros: el salpicadero, los asientos y el techo
uint8_t g_cerca[kPuntos];           // 1: ese punto era del interior
uint32_t g_cerca_cuadro = 0, g_cerca_cuantos = 0, g_ultima = 0, g_fijos = 0;

// Pruebas en el PC, para comparar en la misma sesion: con las notas, el archivo "sin_oclusion" quita el arreglo de la camara,
// "sin_interior" el del coche, y "mueve" lleva los metros que se finge que ha avanzado el coche desde la profundidad, mirando atras
bool Hay(const char* n, float* x = nullptr) {
#if defined(_WIN32)
  if (REXCVAR_GET(thecrew_oclusion_notas)) {
    if (FILE* f = std::fopen(n, "rb")) return (!x || std::fscanf(f, "%f", x) == 1) && !std::fclose(f);
  }
#endif
  return false;
}
bool SinArreglo() { return Hay("sin_oclusion"); }

float Real(const uint8_t* p) {
  uint32_t u;
  std::memcpy(&u, p, 4);
  return std::bit_cast<float>(std::byteswap(u));
}

// Aparta de la profundidad recien copiada lo que esta a menos de kInterior. Son numeros positivos: se comparan como enteros
void ApartaInterior(uint8_t* p, float lejos) {
  const uint32_t corte = std::bit_cast<uint32_t>(kInterior / lejos), uno = std::byteswap(std::bit_cast<uint32_t>(1.0f));
  static uint8_t cerca[kPuntos];
  uint32_t* const v = reinterpret_cast<uint32_t*>(p);
  uint32_t n = 0;
  for (uint32_t i = 0; i < kPuntos; ++i) {
    const bool si = std::byteswap(v[i]) < corte;
    cerca[i] = si, n += si;
    v[i] = si ? uno : v[i];
  }
  // Un punto de margen en el borde: la cabeza se mueve un poco
  for (uint32_t y = 0; y < kAlto; ++y) {
    const uint8_t *const m = cerca + y * kAncho, *const a = y ? m - kAncho : m, *const b = y + 1 < kAlto ? m + kAncho : m;
    uint8_t* const o = g_cerca + y * kAncho;
    for (uint32_t x = 1; x + 1 < kAncho; ++x) o[x] = m[x - 1] & m[x] & m[x + 1] & a[x] & b[x];
    o[0] = m[0] & m[1] & a[0] & b[0], o[kAncho - 1] = m[kAncho - 1] & m[kAncho - 2] & a[kAncho - 1] & b[kAncho - 1];
  }
  g_cerca_cuantos = n;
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
  const uint32_t dentro = crew_interior_cuadro.load();
  g.interior = dentro && cuadro - dentro <= 2;
  g_ultima = cuadro;
  g_ranura[ranura] = cuadro;
}

// La GPU acabo con la profundidad: el juego la copia de la textura a +0x214
extern "C" REX_FUNC(__imp__sub_835830D8);
extern "C" REX_FUNC(__imp__sub_8397D660);
extern "C" REX_FUNC(__imp__sub_8397D658);
extern "C" REX_FUNC(sub_835830D8) {
  const uint32_t cuadro = crew_profundidad_cuadro.load(), c = REX_LOAD_U32(0x83BD4F60);
  // El candado del juego (+0x21C) admite que el mismo hilo lo coja dos veces
  PPCContext x = ctx;
  x.r3.u64 = c + 0x21C;
  __imp__sub_8397D660(x, base);
  __imp__sub_835830D8(ctx, base);
  g_lineal.store(cuadro);
  {
    std::lock_guard<std::mutex> l(g_candado);
    const Camara& g = g_camaras[cuadro % 16];
    g_cerca_cuadro = 0;
    if (cuadro && g.cuadro == cuadro && g.interior && REXCVAR_GET(thecrew_oclusion_interior) && !Hay("sin_interior")) {
      const float lejos = Real(g.datos + 0x58);
      if (lejos > 100.f) ApartaInterior(base + REX_LOAD_U32(c + 0x214), lejos), g_cerca_cuadro = cuadro;
    }
  }
  x = ctx;
  x.r3.u64 = c + 0x21C;
  __imp__sub_8397D658(x, base);
}

// Justo antes de rellenar los huecos de la profundidad ya recolocada (r3: 256x128, z/w): se le pone el interior donde estaba, si la
// camara sigue dentro y mira al mismo lado. Va con la z de kInterior, el punto mas lejano que puede tener
extern "C" REX_FUNC(__imp__sub_835D0300);
extern "C" REX_FUNC(sub_835D0300) {
  const uint32_t c = REX_LOAD_U32(0x83BD4F60);
  if (ctx.r3.u32 == REX_LOAD_U32(c + 232)) {
    std::lock_guard<std::mutex> l(g_candado);
    const Camara &a = g_camaras[g_cerca_cuadro % 16], &b = g_camaras[g_ultima % 16];
    g_fijos = 0;
    if (g_cerca_cuadro && a.cuadro == g_cerca_cuadro && b.interior) {
      float giro = 0;  // 1 + 2 cos del angulo entre las dos
      for (uint32_t i = 0; i < 12; ++i)
        if (i % 4 != 3) giro += Real(a.datos + 4 * i) * Real(b.datos + 4 * i);
      const uint8_t* const p = base + c + 864;  // proyeccion de ahora
      const float w = Real(p + 0x2C), z = (Real(p + 0x28) * (w < 0 ? -kInterior : kInterior) + Real(p + 0x38)) / kInterior;
      if (giro > 2.8f && std::fabs(std::fabs(w) - 1.f) < .01f && z > 0.f && z < 1.f) {
        const uint32_t zz = std::bit_cast<uint32_t>(z), zb = std::byteswap(zz);
        uint32_t* const v = reinterpret_cast<uint32_t*>(base + ctx.r3.u32);
        for (uint32_t i = 0; i < kPuntos; ++i) {
          const bool si = g_cerca[i] && std::byteswap(v[i]) > zz;
          v[i] = si ? zb : v[i], g_fijos += si;
        }
      }
      if (REXCVAR_GET(thecrew_oclusion_notas)) {
        static uint32_t n = 0;
        std::string m;
        if (n++ % 50 == 0)
          for (uint32_t i = 0; i < 40; ++i) m += fmt::format(" {:.4g}", Real(base + c + 800 + 4 * i));
        REXLOG_INFO("[oclusion] interior: prof {} ahora {} giro {:.3f} z {:.5f} lejos {:.0f} cerca {} fijos {}{}", g_cerca_cuadro, g_ultima, giro, z,
                    Real(a.datos + 0x58), g_cerca_cuantos, g_fijos, m);
      }
    }
  }
  __imp__sub_835D0300(ctx, base);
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
    if (float m = 0; Hay("mueve", &m)) {
      for (uint32_t i = 0; i < 3; ++i) {
        const uint32_t x = std::byteswap(std::bit_cast<uint32_t>(Real(g.datos + 0x48 + 4 * i) - m * Real(g.datos + 0x20 + 4 * i)));
        std::memcpy(destino + 0x48 + 4 * i, &x, 4);
      }
      g_ranura[ranura] = 0;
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
