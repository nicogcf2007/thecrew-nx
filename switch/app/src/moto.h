// Lo que comparten la conduccion (manejo.cpp) y el dibujo (moto.cpp) de las motos de Wild Run
#pragma once
#include <cmath>
#include <cstdint>

#include "thecrew_init.h"

namespace moto {
struct V3 {
  double x = 0, y = 0, z = 0;
  V3 operator+(const V3& o) const { return {x + o.x, y + o.y, z + o.z}; }
  V3 operator-(const V3& o) const { return {x - o.x, y - o.y, z - o.z}; }
  V3 operator*(double k) const { return {x * k, y * k, z * k}; }
  double por(const V3& o) const { return x * o.x + y * o.y + z * o.z; }
  V3 cruz(const V3& o) const { return {y * o.z - z * o.y, z * o.x - x * o.z, x * o.y - y * o.x}; }
  double largo() const { return std::sqrt(por(*this)); }
};
inline V3 Gira(const V3& v, const V3& eje, double a) {
  const double c = std::cos(a), s = std::sin(a);
  return v * c + eje.cruz(v) * s + eje * (eje.por(v) * (1 - c));
}
// Como va la moto del jugador. Angulos en radianes, positivos hacia la izquierda y con el morro hacia arriba
struct Marcha {
  double inclina = 0, levanta = 0, direccion = 0, velocidad = 0, gas = 0, freno = 0, giro = 0;
  V3 derecha{1, 0, 0}, delante{0, 1, 0}, arriba{0, 0, 1};  // sin inclinar
  int64_t cuando = 0;  // ms; 0, nunca
};
Marcha LeeMarcha();
int64_t Ahora();  // ms
// La moto que se acaba de colocar, para el piloto (piloto.cpp)
struct Colocada {
  V3 sitio, buje, direccion;                     // el centro, en el mundo; el de la rueda de delante y el eje del manillar, en la moto
  double inclina = 0, levanta = 0, gira = 0, suelo = 0;
  bool inclinada = false, dentro = false;        // la pieza del piloto ya viene inclinada; se mira desde sus ojos
};
void MueveAlPiloto(PPCContext& ctx, uint8_t* base, uint32_t entidad, uint32_t cual, const Colocada& c);
}  // namespace moto
