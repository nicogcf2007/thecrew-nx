// El bucle 83624240-836243C0 de sub_83624140, escrito a mano (herramientas/pasadas/instancias.py lo mete en el C++ generado, que es
// quien incluye este archivo). Pasa cada copia de un objeto (28 bytes: posicion, giro y escala en enteros) a una matriz de
// 64 bytes y una esfera (centro y radio) de 16. El original gastaba ~340 instrucciones de ARM por copia; el resultado es el
// mismo bit a bit, salvo el radio (raiz exacta en vez de la estimada y refinada: a lo sumo unas unidades del ultimo bit).
//
//   +0  s16 x 16: h0..h2 posicion (relativa al grupo), h3 h7 h11 tercera fila, h4..h6 primera, h8..h10 segunda;  +25 u8 escala
//
// Aqui solo se hacen las n-1 primeras; la ultima la hace el bucle original, que asi deja todos los registros y la pila como
// siempre. CREW_COMPRUEBA_INSTANCIAS (entorno, solo PC): las hace todas el original y se comparan.
#pragma once
#include <cmath>
#include <cstring>
#if !defined(__aarch64__)
#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <vector>
#include <simde/arm/neon.h>
// En el PC las mismas instrucciones, imitadas por simde (su alias general choca con el C++ generado)
#define float32x4_t simde_float32x4_t
#define float64x2_t simde_float64x2_t
#define int16x4_t simde_int16x4_t
#define int16x8_t simde_int16x8_t
#define vaddq_f32 simde_vaddq_f32
#define vcvt_f32_f64 simde_vcvt_f32_f64
#define vcvt_f64_f32 simde_vcvt_f64_f32
#define vcvt_high_f32_f64 simde_vcvt_high_f32_f64
#define vcvt_high_f64_f32 simde_vcvt_high_f64_f32
#define vcvtq_f32_s32 simde_vcvtq_f32_s32
#define vdupq_n_f32 simde_vdupq_n_f32
#define vdupq_n_f64 simde_vdupq_n_f64
#define vextq_f32 simde_vextq_f32
#define vfmaq_f64 simde_vfmaq_f64
#define vget_low_f32 simde_vget_low_f32
#define vget_low_s16 simde_vget_low_s16
#define vgetq_lane_f32 simde_vgetq_lane_f32
#define vld1_u8 simde_vld1_u8
#define vld1q_u8 simde_vld1q_u8
#define vmovl_high_s16 simde_vmovl_high_s16
#define vmovl_s16 simde_vmovl_s16
#define vmulq_f32 simde_vmulq_f32
#define vmulq_f64 simde_vmulq_f64
#define vmulq_n_f32 simde_vmulq_n_f32
#define vreinterpret_s16_u8 simde_vreinterpret_s16_u8
#define vreinterpretq_f32_u8 simde_vreinterpretq_f32_u8
#define vreinterpretq_s16_u8 simde_vreinterpretq_s16_u8
#define vreinterpretq_u8_f32 simde_vreinterpretq_u8_f32
#define vrev16_u8 simde_vrev16_u8
#define vrev16q_u8 simde_vrev16q_u8
#define vrev32q_u8 simde_vrev32q_u8
#define vsetq_lane_f32 simde_vsetq_lane_f32
#define vst1q_u8 simde_vst1q_u8
#define vzip2q_f32 simde_vzip2q_f32
#endif

namespace crew {
struct Instancias {
  const uint8_t* entrada;
  uint8_t* matrices;
  uint8_t* esferas;
  uint8_t origen[16], escala_pos[16], centro[16], radio[16];  // como en la memoria del juego
  float escala_giro, escala_u8;
};

inline float32x4_t LeeV(const void* p) { return vreinterpretq_f32_u8(vrev32q_u8(vld1q_u8(static_cast<const uint8_t*>(p)))); }
inline void PonV(uint8_t* p, float32x4_t v) { vst1q_u8(p, vrev32q_u8(vreinterpretq_u8_f32(v))); }

// (x f0 + z f2) + y f1 en doble y a simple al final, como vmsum3fp128: cada producto es exacto, asi que da igual sumarlo fundido
struct Filas {
  float64x2_t l0, l1, l2, h0, h1, h2;
};
inline float32x4_t Gira(const Filas& f, float64x2_t x, float64x2_t y, float64x2_t z) {
  const float64x2_t l = vfmaq_f64(vfmaq_f64(vmulq_f64(f.l0, x), f.l2, z), f.l1, y);
  const float64x2_t h = vfmaq_f64(vfmaq_f64(vmulq_f64(f.h0, x), f.h2, z), f.h1, y);
  return vcvt_high_f32_f64(vcvt_f32_f64(l), h);
}

inline void PasaInstancias(const Instancias& a, uint32_t n) {
  const float32x4_t origen = LeeV(a.origen), escala_pos = LeeV(a.escala_pos), centro = LeeV(a.centro), radio = LeeV(a.radio);
  const float64x2_t cx = vdupq_n_f64(vgetq_lane_f32(centro, 0)), cy = vdupq_n_f64(vgetq_lane_f32(centro, 1)),
                    cz = vdupq_n_f64(vgetq_lane_f32(centro, 2)), rx = vdupq_n_f64(vgetq_lane_f32(radio, 0)),
                    ry = vdupq_n_f64(vgetq_lane_f32(radio, 1)), rz = vdupq_n_f64(vgetq_lane_f32(radio, 2));
  const float32x4_t cero = vdupq_n_f32(0.0f);
  const uint8_t* e = a.entrada;
  uint8_t *m = a.matrices, *s = a.esferas;
  for (; n; --n, e += 28, m += 64, s += 16) {
    __builtin_prefetch(e + 192);
    __builtin_prefetch(m + 256, 1);
    const int16x8_t h = vreinterpretq_s16_u8(vrev16q_u8(vld1q_u8(e)));
    const int16x4_t h2 = vreinterpret_s16_u8(vrev16_u8(vld1_u8(e + 16)));
    const float32x4_t pos = vmulq_f32(vcvtq_f32_s32(vmovl_s16(vget_low_s16(h))), escala_pos);
    const float32x4_t g0 = vmulq_n_f32(vcvtq_f32_s32(vmovl_high_s16(h)), a.escala_giro);
    const float32x4_t g1 = vmulq_n_f32(vcvtq_f32_s32(vmovl_s16(h2)), a.escala_giro);
    const float32x4_t g2 = vextq_f32(pos, vextq_f32(vzip2q_f32(g0, g1), cero, 2), 3);  // (h3, h7, h11, 0)
    const float k = float(uint32_t(e[25])) * a.escala_u8;
    const float32x4_t f0 = vsetq_lane_f32(0.0f, vmulq_n_f32(g0, k), 3);
    const float32x4_t f1 = vsetq_lane_f32(0.0f, vmulq_n_f32(g1, k), 3);
    const float32x4_t f2 = vmulq_n_f32(g2, k);
    const float32x4_t f3 = vsetq_lane_f32(1.0f, vaddq_f32(pos, origen), 3);
    PonV(m, f0);
    PonV(m + 16, f1);
    PonV(m + 32, f2);
    PonV(m + 48, f3);
    const Filas f{vcvt_f64_f32(vget_low_f32(f0)), vcvt_f64_f32(vget_low_f32(f1)), vcvt_f64_f32(vget_low_f32(f2)),
                  vcvt_high_f64_f32(f0),          vcvt_high_f64_f32(f1),          vcvt_high_f64_f32(f2)};
    const float32x4_t c = vaddq_f32(f3, Gira(f, cx, cy, cz));
    const float32x4_t r = Gira(f, rx, ry, rz);
    const double x = vgetq_lane_f32(r, 0), y = vgetq_lane_f32(r, 1), z = vgetq_lane_f32(r, 2);
    const float d = std::sqrt(float((x * x + z * z) + y * y));
    PonV(s, vsetq_lane_f32(d, c, 3));
  }
}
}  // namespace crew

// Los datos del bucle, con los registros como estan justo antes de entrar. v4 y v5: centro y radio de la esfera del modelo.
// n_rN: los registros que registros.py pasa a variables de la funcion
#define CREW_INST_DATOS(a, n)                                                                                                 \
  crew::Instancias a;                                                                                                         \
  const uint32_t n = REX_LOAD_U32(n_r23.u32 + 32) >> 8;                                                                     \
  a.entrada = (const uint8_t*)REX_RAW_ADDR(n_r11.u32);                                                                      \
  a.matrices = (uint8_t*)REX_RAW_ADDR(ctx.r7.u32);                                                                            \
  a.esferas = (uint8_t*)REX_RAW_ADDR(n_r28.u32 & ~0xFu);                                                                    \
  std::memcpy(a.origen, REX_RAW_ADDR(REX_LOAD_U32(n_r23.u32 + 0) & ~0xFu), 16);                                             \
  std::memcpy(a.escala_pos, REX_RAW_ADDR(ctx.r3.u32 & ~0xFu), 16);                                                            \
  for (int crew_i = 0; crew_i < 4; ++crew_i) {                                                                                \
    const uint32_t crew_c = __builtin_bswap32(ctx.v4.u32[3 - crew_i]), crew_r = __builtin_bswap32(ctx.v5.u32[3 - crew_i]);    \
    std::memcpy(a.centro + 4 * crew_i, &crew_c, 4);                                                                           \
    std::memcpy(a.radio + 4 * crew_i, &crew_r, 4);                                                                            \
  }                                                                                                                           \
  {                                                                                                                           \
    const uint32_t crew_g = REX_LOAD_U32(ctx.r4.u32), crew_u = REX_LOAD_U32(ctx.r5.u32);                                      \
    std::memcpy(&a.escala_giro, &crew_g, 4);                                                                                  \
    std::memcpy(&a.escala_u8, &crew_u, 4);                                                                                    \
  }

#if defined(__aarch64__)
#define CREW_INST_COMPRUEBA() false
#define CREW_INSTANCIAS_DESPUES() ((void)0)
#define CREW_INST_GUARDA(a, n) ((void)0)
#else
namespace crew {
struct Comprobacion {
  std::vector<uint8_t> m, s;
  uint8_t *dm = nullptr, *ds = nullptr;
};
inline thread_local Comprobacion t_comp;
inline std::atomic<uint64_t> g_inst_llamadas{0}, g_inst_copias{0}, g_inst_malas{0}, g_inst_radio{0}, g_inst_cortas{0};
inline bool CompruebaInstancias() {
  static const bool si = std::getenv("CREW_COMPRUEBA_INSTANCIAS") != nullptr;
  return si;
}
inline void GuardaInstancias(Instancias a, uint32_t n) {
  Comprobacion& c = t_comp;
  c.m.assign(size_t(n) * 64, 0);
  c.s.assign(size_t(n) * 16, 0);
  c.dm = a.matrices;
  c.ds = a.esferas;
  a.matrices = c.m.data();
  a.esferas = c.s.data();
  PasaInstancias(a, n);
}
inline void ComparaInstancias() {
  Comprobacion& c = t_comp;
  const size_t n = c.s.size() / 16;
  uint64_t malas = 0;
  for (size_t i = 0; i < n; ++i) {
    bool mal = std::memcmp(c.m.data() + 64 * i, c.dm + 64 * i, 64) || std::memcmp(c.s.data() + 16 * i, c.ds + 16 * i, 12);
    uint32_t ra, rb;
    std::memcpy(&ra, c.s.data() + 16 * i + 12, 4);
    std::memcpy(&rb, c.ds + 16 * i + 12, 4);
    const int64_t d = std::llabs(int64_t(__builtin_bswap32(ra)) - int64_t(__builtin_bswap32(rb)));
    for (uint64_t v = g_inst_radio.load(); uint64_t(d) > v && !g_inst_radio.compare_exchange_weak(v, uint64_t(d));) {}
    if (d > 4) mal = true;
    malas += mal;
    if (mal && g_inst_malas.load() + malas <= 3) {
      std::fprintf(stderr, "[instancias] distinta la %zu de %zu:", i, n);
      for (int k = 0; k < 16; ++k) std::fprintf(stderr, " %02x%02x%02x%02x/%02x%02x%02x%02x", c.m[64 * i + 4 * k], c.m[64 * i + 4 * k + 1], c.m[64 * i + 4 * k + 2], c.m[64 * i + 4 * k + 3], c.dm[64 * i + 4 * k], c.dm[64 * i + 4 * k + 1], c.dm[64 * i + 4 * k + 2], c.dm[64 * i + 4 * k + 3]);
      for (int k = 0; k < 4; ++k) std::fprintf(stderr, " %02x%02x%02x%02x|%02x%02x%02x%02x", c.s[16 * i + 4 * k], c.s[16 * i + 4 * k + 1], c.s[16 * i + 4 * k + 2], c.s[16 * i + 4 * k + 3], c.ds[16 * i + 4 * k], c.ds[16 * i + 4 * k + 1], c.ds[16 * i + 4 * k + 2], c.ds[16 * i + 4 * k + 3]);
      std::fprintf(stderr, "\n");
    }
  }
  g_inst_malas += malas;
  g_inst_copias += n;
  if (n < 4) ++g_inst_cortas;
  if (const uint64_t v = ++g_inst_llamadas; v % 4096 == 1) {
    std::fprintf(stderr, "[instancias] %llu llamadas (%llu con menos de 4), %llu copias, %llu distintas, radio: %llu ulp como mucho\n",
                 (unsigned long long)v, (unsigned long long)g_inst_cortas.load(), (unsigned long long)g_inst_copias.load(),
                 (unsigned long long)g_inst_malas.load(), (unsigned long long)g_inst_radio.load());
    std::fflush(stderr);
  }
}
}  // namespace crew
#define CREW_INST_COMPRUEBA() crew::CompruebaInstancias()
#define CREW_INST_GUARDA(a, n) crew::GuardaInstancias(a, n)
#define CREW_INSTANCIAS_DESPUES()                                  \
  do {                                                             \
    if (crew::CompruebaInstancias()) crew::ComparaInstancias();    \
  } while (0)
#endif

// r29 empieza en 0 (cuantas van); r11 y r10 van 16 bytes separados por la misma entrada; r7 matrices, r28 esferas
#define CREW_INSTANCIAS_ANTES()                                    \
  do {                                                             \
    CREW_INST_DATOS(crew_a, crew_n)                                \
    if (CREW_INST_COMPRUEBA()) {                                   \
      CREW_INST_GUARDA(crew_a, crew_n);                            \
    } else if (crew_n > 1 && n_r29.u32 == 0) {                   \
      const uint32_t crew_k = crew_n - 1;                          \
      crew::PasaInstancias(crew_a, crew_k);                        \
      n_r29.s64 += crew_k;                                       \
      n_r11.s64 += 28 * int64_t(crew_k);                         \
      ctx.r10.s64 += 28 * int64_t(crew_k);                         \
      ctx.r7.s64 += 64 * int64_t(crew_k);                          \
      n_r28.s64 += 16 * int64_t(crew_k);                         \
    }                                                              \
  } while (0)
