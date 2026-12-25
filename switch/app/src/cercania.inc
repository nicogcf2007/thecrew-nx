// Dentro del trabajo que mira si cada objeto esta a la vista (sub_8363A1A8; lo mete herramientas/engancha.py en el C++ generado, justo antes
// de comparar): v4 es la distancia al objeto por el factor de la vista, que lleva dentro la rebaja automatica (distancias.cpp). Lo que esta
// a menos de crew_distancia_cerca metros no la lleva: los semaforos y las farolas salen donde siempre y se ahorra en lo del fondo.
#pragma once
extern float crew_distancia_rebaja, crew_distancia_cerca;
#if defined(_WIN32)
extern bool crew_distancia_apunta;
void crew_distancia_objeto(float distancia, float maxima);
#endif
inline void CrewCercania(float* v4, [[maybe_unused]] const float* v124) {
  const float d = v4[0] * crew_distancia_rebaja;
#if defined(_WIN32)
  if (crew_distancia_apunta) crew_distancia_objeto(d, v124[0]);
#endif
  if (d <= crew_distancia_cerca) v4[0] = v4[1] = v4[2] = v4[3] = d;
}
