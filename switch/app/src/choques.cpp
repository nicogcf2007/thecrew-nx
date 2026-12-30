// Destrozos. Cada punto de la jaula de la chapa se hunde energia / LethalCollisionEnergy (2.000.000 J para todos), menos cuanto mas lejos del golpe, y se cura
// un 1,5 % por segundo. Como la energia es media masa por la velocidad al cuadrado, un coche ligero sale casi intacto del mismo golpe que abolla a uno pesado, y
// a menos de 140 km/h no se nota en ninguno (prueba 20: «muchos casi no se destruyen»). Aqui manda la velocidad del golpe y no el peso.
// Lo hundido del todo tambien cambia mucho de un coche a otro (11 cm de media en el morro del LaFerrari, 29 en el del Camaro), y la policia y el trafico no se
// hundian nada: al rellenar la jaula de cada coche se alarga hasta lo de los que mejor se abollan, y a los que no tienen recorrido se les pone uno.
#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdint>

#include <rex/cvar.h>
#include <rex/logging.h>

#include "thecrew_init.h"

REXCVAR_DEFINE_DOUBLE(thecrew_choque_kmh, 125.0, "The Crew", "Velocidad de choque que hunde del todo la chapa, igual para todos los coches; 0: como el juego, segun el peso");
REXCVAR_DEFINE_DOUBLE(thecrew_choque_hundido, 0.6, "The Crew", "Lo que se mete como mucho la chapa de un coche hundida del todo, en metros; 0: como el juego (de 0 a 0,6 segun el coche)");
REXCVAR_DEFINE_DOUBLE(thecrew_choque_cura, 0.004, "The Crew", "Lo que se arregla sola la chapa por segundo (el juego, 0.015: entera en un minuto); 0: como el juego");
REXCVAR_DEFINE_BOOL(thecrew_choque_traza, false, "The Crew", "Registro de cada golpe y de quien cambia el hundimiento de la chapa");

namespace {
constexpr uint32_t kMundo = 0x83AFE088;
struct Suma { float total = 0, mayor = 0; uint32_t n = 0; };
// coche +0x19F4: listas de puntos de 0x58 bytes; +0x48 lo hundido (0 a 1)
Suma Hundido(uint8_t* base, uint32_t coche) {
  Suma s;
  const uint32_t lista = REX_LOAD_U32(coche + 0x19F4), listas = REX_LOAD_U32(coche + 0x19F8) >> 14;
  for (uint32_t i = 0; i < listas && i < 16; ++i)
    for (uint32_t j = 0, p = REX_LOAD_U32(lista + 8 * i), q = REX_LOAD_U32(lista + 8 * i + 4) >> 14; j < q && j < 1024; ++j, ++s.n) {
      const float x = std::bit_cast<float>(REX_LOAD_U32(p + 0x58 * j + 0x48));
      s.total += x, s.mayor = std::max(s.mayor, x);
    }
  return s;
}
// Si toda la chapa se mete lo mismo, el coche solo parece mas corto: cada punto va un poco por libre, siempre igual (1 +- cuanto)
float Arruga(uint32_t punto, float cuanto) { return 1 + cuanto * (float((punto * 2654435761u + 40503u) >> 16 & 0xFFFF) / 32767.5f - 1); }
void Traza(const char* que, uint32_t coche, const Suma& a, const Suma& b, uint64_t desde) {
  REXLOG_INFO("[choque] {} {:08X} puntos {} suma {:.2f} -> {:.2f} mayor {:.2f} -> {:.2f} desde {:08X}", que, coche, b.n, a.total, b.total, a.mayor, b.mayor, uint32_t(desde));
}
}  // namespace

// Un golpe: r3 el coche, r4 el choque (+4 un objeto: metodo 0x14 la velocidad, negativa al acercarse, y 0x10 la energia)
extern "C" REX_FUNC(__imp__sub_8279D2C0);
extern "C" REX_FUNC(sub_8279D2C0) {
  const uint32_t coche = ctx.r3.u32, golpe = ctx.r4.u32, mundo = REX_LOAD_U32(kMundo), ficha = mundo ? REX_LOAD_U32(mundo + 0x15F0) : 0;
  const double tope = REXCVAR_GET(thecrew_choque_kmh) / 3.6;
  if (!golpe || !ficha || tope <= 0 || REX_LOAD_U8(coche + 0x111) || (REX_LOAD_U32(golpe + 0x180) & 0x3800)) {
    __imp__sub_8279D2C0(ctx, base);
    return;
  }
  const uint32_t tabla = REX_LOAD_U32(golpe + 4);
  auto pide = [&](uint32_t metodo) {
    PPCContext x = ctx;
    x.r3.u64 = golpe + 4;
    [&](PPCContext& ctx) { const uint32_t f = REX_LOAD_U32(tabla + metodo); REX_CALL_INDIRECT_FUNC(f); }(x);
    return x.f1.f64;
  };
  const double v = pide(0x14), e = v < 0 ? pide(0x10) : 0;
  if (e <= 0) {
    __imp__sub_8279D2C0(ctx, base);
    return;
  }
  // El juego divide la energia por ese numero: se le da el que deja el hundimiento que toca a esta velocidad, y luego se repone
  if (const float cura = float(REXCVAR_GET(thecrew_choque_cura)); cura > 0) REX_STORE_U32(ficha + 0x294, std::bit_cast<uint32_t>(cura));
  const uint32_t letal = REX_LOAD_U32(ficha + 0x278);
  const double suyo = std::bit_cast<float>(letal), parte = std::clamp(std::pow(-v / tope, 1.5), 1e-3, 1.0);
  const bool traza = REXCVAR_GET(thecrew_choque_traza);
  const Suma antes = traza ? Hundido(base, coche) : Suma{};
  REX_STORE_U32(ficha + 0x278, std::bit_cast<uint32_t>(float(std::min(suyo, e / parte))));
  __imp__sub_8279D2C0(ctx, base);
  REX_STORE_U32(ficha + 0x278, letal);
  if (traza) {
    REXLOG_INFO("[choque] golpe a {:.0f} km/h, {:.0f} J ({:.0f} kg): el juego hundia {:.2f}, ahora {:.2f}", -v * 3.6, e, 2 * e / (v * v), e / suyo, std::max(e / suyo, parte));
    Traza("golpe", coche, antes, Hundido(base, coche), ctx.lr);
  }
}


// Un punto (0x58 bytes): +0 su sitio, +0xC y +0x18 hundido hacia dentro y hacia fuera, +0x24 el sitio otra vez, +0x30 y +0x3C hacia donde va, +0x48 lo hundido,
// +0x4C y +0x50 cuanto recorre. Dos listas iguales por jaula (+0x19EC y +0x19F4); la jaula 0 es la carroceria (64 puntos; 15 en policia y trafico) y la 1 el capo.
extern "C" REX_FUNC(__imp__sub_8279DA88);
extern "C" REX_FUNC(sub_8279DA88) {
  const uint32_t coche = ctx.r3.u32;
  __imp__sub_8279DA88(ctx, base);
  const float mayor = float(REXCVAR_GET(thecrew_choque_hundido));
  if (mayor <= 0) return;
  const auto lee = [&](uint32_t a) { return std::bit_cast<float>(REX_LOAD_U32(a)); };
  const auto pon = [&](uint32_t a, float x) { REX_STORE_U32(a, std::bit_cast<uint32_t>(x)); };
  const auto Mete = [&](const float* d, uint32_t q, uint32_t o) {  // el punto q recorre d; o: 0xC hacia dentro, 0x18 hacia fuera
    const float l = std::hypot(d[0], d[1], d[2]);
    for (int e = 0; e < 3; ++e) pon(q + o + 4 * e, lee(q + 4 * e) + d[e]), pon(q + o + 0x24 + 4 * e, l > 1e-4f ? d[e] / l : 0);
    pon(q + (o == 0xC ? 0x4C : 0x50), l);
  };
  for (const uint32_t cual : {0x19ECu, 0x19F4u}) {
    const uint32_t lista = REX_LOAD_U32(coche + cual), jaulas = std::min(REX_LOAD_U32(coche + cual + 4) >> 14, 2u);
    for (uint32_t j = 0; j < jaulas; ++j) {
      const uint32_t p = REX_LOAD_U32(lista + 8 * j), n = std::min(REX_LOAD_U32(lista + 8 * j + 4) >> 14, 256u);
      float media = 0, tope = 0, medio[3] = {};
      for (uint32_t i = 0; i < n; ++i) {
        const float l = lee(p + 0x58 * i + 0x4C);
        media += l / n, tope = std::max(tope, l);
        for (int e = 0; e < 3; ++e) medio[e] = std::max(medio[e], std::abs(lee(p + 0x58 * i + 4 * e)));
      }
      if (!n || (!j && medio[0] < 0.6f)) break;  // las motos, como estan
      float k = 1;
      if (tope >= 0.01f) {
        k = std::clamp(std::min((j ? 0.27f : 0.22f) * mayor / media, (j ? 0.65f : 1.0f) * mayor / tope), 1.0f, 4.0f);
        for (uint32_t i = 0; i < n; ++i) {
          const uint32_t q = p + 0x58 * i;
          const float r = k * Arruga(i, 0.45f);
          for (const uint32_t o : {0xCu, 0x18u}) {
            float d[3];
            for (int e = 0; e < 3; ++e) d[e] = (lee(q + o + 4 * e) - lee(q + 4 * e)) * r;
            d[2] += std::hypot(d[0], d[1]) * (Arruga(i + 101, 0.3f) - 1);
            Mete(d, q, o);
          }
        }
      } else if (!j && medio[0] > 0.3f && medio[1] > 0.8f) {  // sin recorrido: morro y zaga hacia el centro, los lados algo y el techo un poco
        for (uint32_t i = 0; i < n; ++i) {
          const uint32_t q = p + 0x58 * i;
          float d[3];
          for (int e = 0; e < 3; ++e) {
            constexpr float kParte[3] = {0.22f, 0.62f, 0.18f};
            const float s = lee(q + 4 * e), a = medio[e] > 0.1f ? std::abs(s) / medio[e] : 0;
            d[e] = e == 2 && s < 0.4f ? 0 : -std::copysign(kParte[e] * mayor * std::clamp((a - 0.45f) / 0.45f, 0.0f, 1.0f), s);
          }
          for (float& x : d) x *= Arruga(i, 0.45f);
          for (const uint32_t o : {0xCu, 0x18u}) Mete(d, q, o);
        }
        k = 0;
      }
      if (REXCVAR_GET(thecrew_choque_traza) && cual == 0x19F4) REXLOG_INFO("[choque] coche {:08X} jaula {} de {} puntos, {:.2f} x {:.2f} m: media {:.3f} y tope {:.2f} m, por {:.2f}", coche, j, n, medio[0], medio[1], media, tope, k);
    }
  }
}
