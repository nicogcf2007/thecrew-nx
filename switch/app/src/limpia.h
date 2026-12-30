// Los limpiaparabrisas: lo que comparten el juego (app/src/limpia.cpp) y el motor (fh1_dk_lluvia.cpp)
#pragma once
#include <atomic>
#include <cstdint>
#include <filesystem>

namespace crew {
struct VistaLimpia {
  bool hay = false;
  uint32_t vez = 0, cual = 0;
  float camara[3]{}, ejes[9]{};  // la del cuadro: sitio, y derecha, arriba y detras
  float m[3][4]{};               // del coche (x derecha, y delante, z arriba) a la camara
  float lejos = 0;               // lo que se diferencia esa camara de la que se pidio
};
struct MallaLimpia {
  float datos[32];  // por brazo, 12: sitio y si lo hay, hacia donde apunta y lo que barre, radios de la goma; y en 24, la normal del cristal
  const uint8_t* vertices;
  uint32_t cuantos;
};
inline uint32_t LimpiaSitio(uint32_t ficha) { return (ficha ^ ficha >> 12) & 0xFFF; }
}  // namespace crew

extern std::atomic<uint64_t> crew_limpia_filtro[64];  // 4096 bits: de las piezas que se colocan, casi todas se descartan con esto
void crew_limpia_abre(const std::filesystem::path& ruta);
void crew_limpia_pieza(uint32_t ficha, const uint8_t* giro, const uint8_t* sitio);
void crew_limpia_camara(const uint8_t* datos);
bool crew_limpia_lee(const float* c, crew::VistaLimpia& sale, crew::MallaLimpia& malla);
inline void crew_limpia_mira(uint32_t ficha, const uint8_t* giro, const uint8_t* sitio) {
  const uint32_t k = crew::LimpiaSitio(ficha);
  if (crew_limpia_filtro[k >> 6].load(std::memory_order_relaxed) >> (k & 63) & 1) [[unlikely]] crew_limpia_pieza(ficha, giro, sitio);
}
