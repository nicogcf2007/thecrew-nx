// Lo tapado. El juego reduce la profundidad de la escena a 256x128, su procesador la lee, la pasa de la camara de entonces a la de
// ahora y con ella decide que no se dibuja. Guarda las camaras de los tres ultimos cuadros y da por hecho que la profundidad que lee
// es la del penultimo: en la 360 lo es, aqui depende de lo que tarde la GPU. Con la camara de otro cuadro, en los cambios bruscos
// (mirar atras y volver, el nitro) tapa cosas que se ven y parpadean. Aqui cada profundidad va con la camara de su cuadro.
//
// Dentro del coche hay otro caso: el juego trata toda la profundidad como parte del mundo, quieta, pero el interior va con la camara.
// Al mirar atras en marcha, el techo y los asientos de hace unos cuadros "se quedan" detras, encogen hacia el centro y tapan lo que
// se ve por la luneta. Mirando adelante pasa al reves: se salen de la pantalla y no tapan nada de lo que de verdad tapan. Aqui lo que
// esta pegado a la camara se separa antes y se pone en el mismo sitio de la pantalla.
//
// Y lo que se mueve: en la profundidad de hace unos cuadros esta el propio coche donde estaba entonces. Si se aleja de la camara, ese
// coche de antes queda delante y lo tapa: se quedan solo las luces, o falta un trozo. En la 360 son dos cuadros y el juego perdona 2,5 m;
// aqui son mas. Lo que sale tapado y se mueve se mira otra vez donde estaba cuando se hizo la profundidad: si alli se veia, se dibuja.
//
// Desde dentro, lo que esta pegado a la camara (tableros digitales, mandos) no lo tapa nada que quepa entre los dos: no se mira. El tablero
// de las motos, a 4 mm de su carcasa, desaparecia unos cuadros a menudo.
#include <algorithm>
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

#include "limpia.h"
#include "thecrew_init.h"

REXCVAR_DEFINE_BOOL(thecrew_oclusion, true, "The Crew", "La profundidad con la que se decide lo tapado va con la camara de su cuadro");
REXCVAR_DEFINE_BOOL(thecrew_oclusion_notas, false, "The Crew", "Pruebas: anotar de que cuadro es la profundidad y la camara de lo tapado");

REXCVAR_DEFINE_DOUBLE(thecrew_oclusion_margen, 0.04, "The Crew",
                      "Lo tapado a lo lejos: cuanto mas atras de lo que lo tapa ha de estar, por metro de distancia (el juego, 2,5 m fijos)");
REXCVAR_DEFINE_BOOL(thecrew_oclusion_interior, true, "The Crew", "Lo tapado, dentro del coche: el interior se mueve con la camara");
REXCVAR_DEFINE_INT32(thecrew_oclusion_espera, 5, "The Crew", "Lo tapado: cuadros seguidos que ha de salir tapado lo que se acaba de ver antes de dejar de dibujarlo");
REXCVAR_DEFINE_INT32(thecrew_oclusion_espera_edad, 2, "The Crew", "Lo tapado: cuadros mas de espera por cada cuadro de retraso de la profundidad a partir del segundo");
REXCVAR_DEFINE_INT32(thecrew_oclusion_encoge, 3, "The Crew", "Lo tapado: con este retraso o mas, lo que tapa encoge un punto por cada lado (0: nunca)");
REXCVAR_DEFINE_BOOL(thecrew_oclusion_moviles, true, "The Crew", "Lo tapado: un coche en marcha no se tapa a si mismo con su sitio de hace unos cuadros");
// Cuadro en que se movio por ultima vez la camara interior (camara.cpp); 0 al pasar a otra
extern std::atomic<uint32_t> crew_interior_cuadro;
#if defined(_WIN32)
void crew_camara_vuelca(const uint8_t* datos, uint32_t cuadro);
FILE* crew_apunte_piezas();  // moto.cpp
#endif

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

// Donde estaba cada objeto (por su ficha en la tabla del juego) y cuanto se mueve por cuadro
struct Movil {
  float p[3];
  uint32_t cuadro;
  float v[3];
  uint32_t visto;  // ultimo cuadro en que no salio tapado
};
constexpr uint32_t kFichas = 0x8000;
constexpr float kEspera = 12.f;  // puntos de 256x128: lo mas pequeno (unos 18x18 en 1280x720) no espera
Movil g_moviles[kFichas];
std::atomic<uint32_t> g_edad{0};      // cuadros de retraso de la profundidad con la que se decide ahora
std::atomic<bool> g_mira{false};      // hay que mirar lo que se mueve
thread_local uint8_t t_esquinas[128];  // las ocho esquinas del objeto que se esta probando, sin dividir por w
thread_local const Movil* t_movil = nullptr;
thread_local Movil* t_ficha = nullptr;
thread_local uint32_t t_vista = 0;
thread_local bool t_pegado = false;  // desde dentro, a menos de kPegado de los ojos
std::atomic<bool> g_dentro{false};
constexpr float kPegado = 1.f;
// Probados, tapados, se mueven, se mueven y tapados, de esos los que se dibujan; y los que se dibujan por haberse visto hace nada
std::atomic<uint32_t> g_cuenta[7], g_media{0}, g_espera{0};  // g_media: la profundidad cambio mientras el juego la copiaba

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

// A 200 m un punto de la profundidad reducida es casi un metro y el juego solo perdona 2,5 m: las ventanas y puertas metidas en una
// fachada tapan o no segun donde caiga cada punto, y con la camara meciendose aparecen y desaparecen. Se aleja todo un tanto por uno:
// con z/w = a + b/d es una cuenta lineal, z' = a + (z - a) / (1 + margen), y lo que no tapa nada (1) se queda en 1.
void Margen(uint8_t* p, float a, float margen) {
  const float k = 1.f / (1.f + margen), s = a - a * k;
  uint32_t* const v = reinterpret_cast<uint32_t*>(p);
  for (uint32_t i = 0; i < kPuntos; ++i) v[i] = std::byteswap(std::bit_cast<uint32_t>(std::bit_cast<float>(std::byteswap(v[i])) * k + s));
}

// Cada punto, el mas lejano de los nueve de alrededor: lo que tapa encoge un punto por lado. Con la profundidad de hace tres cuadros o mas, el borde de un edificio
// cercano esta donde estaba entonces y tapa lo que ya asoma por detras: en Nueva York, puentes y edificios se iban y volvian. Numeros positivos: se comparan como enteros
void Encoge(uint8_t* p) {
  static uint32_t a[kPuntos], b[kPuntos];
  uint32_t* const v = reinterpret_cast<uint32_t*>(p);
  for (uint32_t i = 0; i < kPuntos; ++i) a[i] = std::byteswap(v[i]);
  for (uint32_t y = 0; y < kAlto; ++y) {
    const uint32_t* const o = a + y * kAncho;
    uint32_t* const d = b + y * kAncho;
    for (uint32_t x = 1; x + 1 < kAncho; ++x) d[x] = std::max(o[x], std::max(o[x - 1], o[x + 1]));
    d[0] = std::max(o[0], o[1]), d[kAncho - 1] = std::max(o[kAncho - 1], o[kAncho - 2]);
  }
  for (uint32_t y = 0; y < kAlto; ++y) {
    const uint32_t *const o = b + y * kAncho, *const s = y ? o - kAncho : o, *const t = y + 1 < kAlto ? o + kAncho : o;
    for (uint32_t x = 0; x < kAncho; ++x) v[y * kAncho + x] = std::byteswap(std::max(o[x], std::max(s[x], t[x])));
  }
}
}  // namespace

// Por cada objeto delante de la camara (83639730), antes de pasar sus esquinas a la pantalla. r8: su ficha de 32 bytes (centro, radio...);
// r9: los datos de la vista. Solo desde ahi: lo pone herramientas/engancha.py
extern "C" REX_FUNC(__imp__sub_83623730);
extern "C" REX_FUNC(__imp__sub_836393A8);
extern "C" REX_FUNC(sub_83623730) {
  t_movil = nullptr, t_ficha = nullptr;
  const uint32_t ficha = ctx.r8.u32;
  t_vista = ctx.r9.u32;
  t_pegado = false;
  if (g_dentro.load(std::memory_order_relaxed))
    for (uint32_t i = 0; i < 8; ++i) t_pegado |= Real(base + ctx.r4.u32 + 16 * i + 12) < kPegado;
  if (g_mira.load(std::memory_order_relaxed)) {
    const uint32_t id = (ficha - REX_LOAD_U32(REX_LOAD_U32(0x83BD4F60) + 20)) >> 5, cuadro = g_ultima;
    if (id < kFichas) {
      Movil& m = g_moviles[id];
      t_ficha = &m;
      if (const uint32_t n = cuadro - m.cuadro; n) {
        const float s = n <= 8 ? 1.f / float(n) : 0.f;
        for (uint32_t i = 0; i < 3; ++i) {
          const float x = Real(base + ficha + 4 * i);
          m.v[i] = (x - m.p[i]) * s, m.p[i] = x;
        }
        m.cuadro = cuadro;
      }
      const float d = std::max({std::fabs(m.v[0]), std::fabs(m.v[1]), std::fabs(m.v[2])}) * float(g_edad.load(std::memory_order_relaxed));
      if (d > .25f && d < 60.f) t_movil = &m, std::memcpy(t_esquinas, base + ctx.r4.u32, sizeof t_esquinas);
    }
  }
  __imp__sub_83623730(ctx, base);
}

// Si el objeto en marcha se veia donde estaba al hacerse la profundidad (r3: 0). r3 y r4, como para 836393A8
void MiraDonde(PPCContext& ctx, uint8_t* base) {
  const uint32_t caja = ctx.r3.u32, puntos = ctx.r4.u32;
  float d[4] = {}, v[3];
  const float edad = float(g_edad.load(std::memory_order_relaxed));
  for (uint32_t i = 0; i < 3; ++i) v[i] = -t_movil->v[i] * edad;
  const uint8_t* const m = base + t_vista + 272;  // de mundo a pantalla, por filas
  for (uint32_t i = 0; i < 4; ++i) d[i] = v[0] * Real(m + 4 * i) + v[1] * Real(m + 16 + 4 * i) + v[2] * Real(m + 32 + 4 * i);
  bool delante = true;
  for (uint32_t i = 0; i < 32; ++i) {
    const float x = Real(t_esquinas + 4 * i) + d[i % 4];
    if (i % 4 == 2 && !(x >= 0.f)) delante = false;
    REX_STORE_U32(puntos + 4 * i, std::bit_cast<uint32_t>(x));
  }
  if (delante) {  // los mismos argumentos que usa 83639730
    const uint32_t pila = ctx.r1.u32;
    ctx.r3.u64 = pila + 256, ctx.r4.u64 = puntos, ctx.r5.u64 = pila + 96, ctx.r6.u64 = pila + 144, ctx.r7.u64 = pila + 160;
    __imp__sub_83623730(ctx, base);
    ctx.r3.u64 = caja, ctx.r4.u64 = puntos;
    __imp__sub_836393A8(ctx, base);
  } else {
    ctx.r3.u64 = 0;
  }
  if (ctx.r3.u8 == 0) ++g_cuenta[4];
}

// Lo que ocupa en la profundidad reducida (256x128) una caja de ocho esquinas ya en pantalla
float Area(const uint8_t* e) {
  float a[2] = {256.f, 128.f}, b[2] = {};
  for (uint32_t i = 0; i < 8; ++i)
    for (uint32_t k = 0; k < 2; ++k) a[k] = std::min(a[k], Real(e + 16 * i + 4 * k)), b[k] = std::max(b[k], Real(e + 16 * i + 4 * k));
  return (std::min(b[0], 256.f) - std::max(a[0], 0.f)) * (std::min(b[1], 128.f) - std::max(a[1], 0.f));
}

// r3 distinto de 0: tapado. La profundidad es pequena y de hace unos cuadros: lo del fondo sale tapado un momento y vuelve. Lo que se
// acaba de ver no se quita hasta que sale tapado unos cuadros seguidos
extern "C" REX_FUNC(sub_836393A8) {
  const uint32_t caja = ctx.r3.u32, puntos = ctx.r4.u32;
  __imp__sub_836393A8(ctx, base);
  bool tapado = ctx.r3.u8 != 0;
#if defined(_WIN32)
  ++g_cuenta[0], g_cuenta[1] += tapado, g_cuenta[2] += t_movil != nullptr, g_cuenta[3] += t_movil && tapado;
#endif
  if (t_pegado) {
    if (tapado) ctx.r3.u64 = 0, ++g_cuenta[6];
    if (t_ficha) t_ficha->visto = t_ficha->cuadro;
    return;
  }
  if (!t_ficha) return;
  const bool espera = tapado && t_ficha->cuadro - t_ficha->visto < g_espera.load(std::memory_order_relaxed) && Area(base + puntos) > kEspera;
  if (tapado && t_movil) ctx.r3.u64 = caja, ctx.r4.u64 = puntos, MiraDonde(ctx, base), tapado = ctx.r3.u8 != 0;
  if (!tapado) {
    t_ficha->visto = t_ficha->cuadro;
  } else if (espera) {
    ctx.r3.u64 = 0, ++g_cuenta[5];
  }
}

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
  g_dentro.store(g.interior, std::memory_order_relaxed);
  g_ultima = cuadro;
  g_ranura[ranura] = cuadro;
  crew_limpia_camara(g.datos);
#if defined(_WIN32)
  crew_camara_vuelca(g.datos, cuadro);
  if (FILE* f = crew_apunte_piezas()) {
    std::fprintf(f, "%u,c,%x", uint32_t(rex::kernel::xboxkrnl::VdSwapCount()), c);
    for (uint32_t i = 0; i < 24; ++i) std::fprintf(f, ",%.6f", Real(g.datos + 4 * i));
    std::fputc(10, f);
  }
#endif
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
  if (crew_profundidad_cuadro.load() != cuadro) ++g_media;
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
  const uint32_t puntos = ctx.r3.u32;
  __imp__sub_835D0300(ctx, base);
  if (puntos == REX_LOAD_U32(c + 232)) {
    float margen = float(REXCVAR_GET(thecrew_oclusion_margen));
    Hay("margen", &margen);
    const uint8_t* const p = base + c + 864;  // proyeccion: z/w = p[10]/p[11] + p[14]/d
    if (const float w = Real(p + 0x2C), lejos = Real(p + 0x28) / w; margen > 0.f && margen < 1.f && std::fabs(std::fabs(w) - 1.f) < .01f && std::fabs(lejos - 1.f) < .01f) {
      Margen(base + puntos, lejos, margen);
    }
    if (const int desde = REXCVAR_GET(thecrew_oclusion_encoge); desde > 0 && g_edad.load(std::memory_order_relaxed) >= uint32_t(desde) && !Hay("sin_encoge")) Encoge(base + puntos);
  }
}

// Pasa la profundidad a la camara de ahora con la camara de la ranura (+0x210 + 1) % 3
extern "C" REX_FUNC(__imp__sub_835D1A98);
extern "C" REX_FUNC(sub_835D1A98) {
  const uint32_t c = ctx.r3.u32, ranura = (REX_LOAD_U32(c + 0x210) + 1) % 3, cuadro = g_lineal.load();
  uint8_t* const destino = base + c + 0xF0 + ranura * kBytes;
  g_edad.store(cuadro && g_ultima - cuadro < 16 ? g_ultima - cuadro : 0);
  g_mira.store(cuadro && REXCVAR_GET(thecrew_oclusion_moviles) && !Hay("sin_moviles"));
  float espera = float(REXCVAR_GET(thecrew_oclusion_espera));
  Hay("espera", &espera);
  if (const uint32_t edad = g_edad.load(); espera > 0 && edad > 2) espera += float(REXCVAR_GET(thecrew_oclusion_espera_edad)) * float(edad - 2);
  g_espera.store(uint32_t(std::clamp(espera, 0.f, 60.f)));
  static uint32_t n = 0, edades = 0, peor = 0;
  edades += g_edad.load(), peor = std::max(peor, g_edad.load());
  if (++n == 600 && !REXCVAR_GET(thecrew_oclusion_notas)) {
    REXLOG_INFO("[oclusion] la profundidad llega {:.1f} cuadros tarde, la peor {}; a media copia {}; objetos en marcha salvados {}, en espera {}, pegados {}; con otra camara {} de {}",
                float(edades) / float(n), peor, g_media.exchange(0), g_cuenta[4].exchange(0), g_cuenta[5].exchange(0), g_cuenta[6].exchange(0), g_otras, g_usos);
    n = edades = peor = 0;
  }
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
      REXLOG_INFO("[oclusion] {} gpu {} prof {} juego {} cam {:.4f} {:.4f} {:.4f} media {:.4f} usos {} otras {} sin {}; probados {} tapados {}, se mueven {}, tapados {}, salvados {}; en espera {}",
                  uint32_t(rex::kernel::xboxkrnl::VdSwapCount()) + 1, crew_cuadro_gpu.load() + 1, cuadro, suya, Real(g.datos), Real(g.datos + 4),
                  Real(g.datos + 20), suma / 4096, g_usos, g_otras, g_sin, g_cuenta[0].exchange(0), g_cuenta[1].exchange(0),
                  g_cuenta[2].exchange(0), g_cuenta[3].exchange(0), g_cuenta[4].exchange(0), g_cuenta[5].exchange(0));
    }
  }
  __imp__sub_835D1A98(ctx, base);
}
