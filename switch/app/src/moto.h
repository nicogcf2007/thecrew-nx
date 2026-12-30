// Lo que comparten la conduccion (manejo.cpp) y el dibujo (moto.cpp) de las motos de Wild Run
#pragma once
#include <cmath>
#include <cstdint>
#include <iterator>

#include "thecrew_init.h"

namespace moto {
// Las 16, en el orden de MOTOS (herramientas/pc_moto.py)
inline constexpr uint32_t kModelos[] = {0x7937FEF, 0x7937FF0, 0x7938586, 0x793AA4F, 0x793E2FE, 0x793EC06, 0x79411E2, 0x79422AC,
                                        0x7942447, 0x7942C5E, 0x79437A7, 0x7943A46, 0x7943D39, 0x794A4F3, 0x794B0C1, 0x794BE8C};
inline int Cual(uint64_t modelo) {
  for (int i = 0; i < int(std::size(kModelos)); ++i)
    if (modelo == kModelos[i]) return i;
  return -1;
}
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
  double deriva = 0;                                       // lo que mira la moto hacia dentro de por donde va, derrapando
  double empuja = 0, camina = 0;                           // hacia atras con los pies: m/s y los metros que lleva
  V3 derecha{1, 0, 0}, delante{0, 1, 0}, arriba{0, 0, 1};  // sin inclinar
  int64_t cuando = 0;  // ms; 0, nunca
};
Marcha LeeMarcha();
int64_t Ahora();  // ms
// De donde pone el juego la moto (un coche: va de pie y la suspension lo cabecea) a donde se dibuja. Puntos y ejes, en las medidas de la moto
struct Dibujo {
  double cabeceo = 0, alto = 0;                  // lo que se corrige para que las dos ruedas queden en su sitio sin separarse del bastidor
  double levanta = 0, inclina = 0;
  V3 delantera{0, .75, .11}, trasera{0, -.75, .11};  // los bujes: se levanta alrededor del de la rueda que queda en el suelo
  double linea = -.12;                           // la goma es redonda: se inclina rodando alrededor de una linea a 7 cm del suelo
  V3 Eje(const V3& v) const { return Gira(Gira(v, {1, 0, 0}, cabeceo + levanta), {0, 1, 0}, -inclina); }
  V3 Nivela(const V3& v) const { return Gira(v, {1, 0, 0}, cabeceo) + V3{0, 0, alto}; }
  V3 Punto(const V3& v) const {
    const V3 &c = levanta >= 0 ? trasera : delantera, l{0, 0, linea};
    return l + Gira(c + Gira(Nivela(v) - c, {1, 0, 0}, levanta) - l, {0, 1, 0}, -inclina);
  }
};
Dibujo LeeDibujo();  // el de la ultima moto dibujada
// La moto que se acaba de colocar, para el piloto (piloto.cpp)
struct Colocada {
  V3 sitio, buje, direccion;                     // el centro, en el mundo; el de la rueda de delante y el eje del manillar, en la moto
  double gira = 0;
  Dibujo dibujo;
  bool inclinada = false, dentro = false;        // la pieza del piloto ya viene inclinada; se mira desde sus ojos
};
void MueveAlPiloto(PPCContext& ctx, uint8_t* base, uint32_t entidad, uint32_t cual, const Colocada& c);
}  // namespace moto
