// El agua que levantan las ruedas con el suelo mojado: lo que comparten el juego (app/src/rociada.cpp) y el motor (fh1_dk_lluvia.cpp)
#pragma once
#include <atomic>
#include <cstdint>

namespace crew {
constexpr uint32_t kRociadaRuedas = 12;
struct Rociada {
  float sitio[4];   // donde pisa, en el mundo menos la camara que se pide; w: fuerza, de 0 a 1
  float marcha[4];  // m/s en el mundo; w: un numero fijo de cada rueda
};
}  // namespace crew

extern std::atomic<float> crew_rociada_mojado;  // lo mojado que esta el suelo, de 0 a 1: lo pone el motor en cada cuadro
void crew_rociada_rueda(uint32_t rueda, const float* sitio);  // cada rueda de cada coche, cuando el juego le mira las huellas
void crew_rociada_camara(const float* sitio);                 // la camara de cada cuadro
// c: la camara con la que se dibuja (RenderDk::lluvia_camara_). Las ruedas que levantan agua, la mas cercana primero
uint32_t crew_rociada_lee(const float* c, crew::Rociada (&sale)[crew::kRociadaRuedas]);
