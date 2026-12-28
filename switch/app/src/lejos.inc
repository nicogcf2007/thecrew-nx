// Descarte rapido de lo que esta lejos, dentro del trabajo que mira si cada objeto esta a la vista (sub_8363A1A8: cada objeto por cada vista; lo
// mete herramientas/engancha.py en el C++ generado). El juego saca la distancia exacta (raiz por aproximacion y un paso de Newton), le quita el
// radio, la multiplica por el factor de la vista y la compara con la distancia maxima del objeto; casi todos salen ahi. Aqui se compara antes al
// cuadrado, sin raiz: si se pasa por mas de un 1 % (0,5 % en distancia; el error de las dos cuentas es de una millonesima) seguro que el juego lo
// descarta y se salta a la siguiente vista. Lo dudoso, lo cercano y cualquier valor raro siguen por la cuenta del juego.
#pragma once
#include <atomic>
#include <rex/cvar.h>
#include <rex/logging.h>
REXCVAR_DEFINE_INT32(crew_lejos_rapido, 1, "The Crew",
                     "Descartar sin raiz cuadrada los objetos que estan claramente mas lejos que su distancia maxima (0: solo la cuenta del juego; 2: "
                     "pruebas, las dos y se comparan)");
extern float crew_distancia_rebaja, crew_distancia_cerca;
namespace {
thread_local bool crew_lejos_dicho = false;
std::atomic<uint64_t> crew_lejos_cuentas{0}, crew_lejos_saltos{0}, crew_lejos_fallos{0};
// v126: posicion del objeto (x en [3]) y radio; v127: el radio; v124: distancia maxima; vista + (63 + k) * 16: desde donde mira la vista k;
// vista + (280 + k) * 4: su factor
[[gnu::always_inline]] inline bool CrewLejos(const float* v126, const float* v127, const float* v124, uint32_t vista, uint32_t k, uint8_t* base) {
  const int32_t modo = REXCVAR_GET(crew_lejos_rapido);
  if (!modo) return false;
  const simde__m128 ojo = simde_mm_castsi128_ps(REX_BSWAP128(simde_mm_load_si128((const simde__m128i*)REX_RAW_ADDR(((k + 63) * 16 + vista) & ~0xFu))));
  const simde__m128 d = simde_mm_sub_ps(simde_mm_load_ps(v126), ojo);
  alignas(16) float c[4];
  simde_mm_store_ps(c, simde_mm_mul_ps(d, d));
  const float d2 = c[3] + c[2] + c[1], f = REX_LOAD_F32(vista + (k + 280) * 4), r = v127[0], rebaja = crew_distancia_rebaja;
  float maxima = v124[0];
  if (rebaja != 1.0f) {  // CrewCercania (cercania.inc): lo que sin la rebaja esta a menos de crew_distancia_cerca se compara sin ella
    if (!(rebaja > 0.01f)) return false;
    const float cerca = (crew_distancia_cerca < maxima ? crew_distancia_cerca : maxima) / rebaja;
    if (!(cerca <= maxima)) maxima = cerca;
  }
  const float a = maxima + r * f;
  const bool lejos = f > 0.0f && r >= 0.0f && maxima >= 0.0f && d2 * (f * f) > a * a * 1.01f;
  if (modo == 2) [[unlikely]] {
    crew_lejos_dicho = lejos;
    return false;
  }
  return lejos;
}
// Pruebas: v4 y v124 son lo que compara el juego (lo deja pasar si v124 >= v4)
[[gnu::always_inline]] inline void CrewLejosMira(const float* v4, const float* v124) {
  if (REXCVAR_GET(crew_lejos_rapido) != 2) [[likely]] return;
  const bool pasa = v124[0] >= v4[0] && v124[1] >= v4[1] && v124[2] >= v4[2] && v124[3] >= v4[3];
  const uint64_t n = crew_lejos_cuentas.fetch_add(1, std::memory_order_relaxed) + 1;
  const uint64_t s = crew_lejos_dicho ? crew_lejos_saltos.fetch_add(1, std::memory_order_relaxed) + 1 : crew_lejos_saltos.load(std::memory_order_relaxed);
  static std::atomic<uint64_t> pasan{0};
  if (pasa) pasan.fetch_add(1, std::memory_order_relaxed);
  if (crew_lejos_dicho && pasa && crew_lejos_fallos.fetch_add(1, std::memory_order_relaxed) < 20)
    REXLOG_ERROR("[lejos] DISTINTO: el juego lo deja pasar ({} >= {})", v124[0], v4[0]);
  if (n % 1000000 == 0)
    REXLOG_INFO("[lejos] {} cuentas: {} descartadas sin raiz, {} las deja pasar el juego, {} distintas", n, s, pasan.load(), crew_lejos_fallos.load());
}
}  // namespace
