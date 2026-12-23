// The Crew NX: contador de FPS del motor de fh1-nx, sin implementar todavia (Activo() = false).
#pragma once
#include <cstdint>
namespace fh1::fps_overlay {
struct Vertex { float x = 0, y = 0, u = 0, v = 0; uint32_t color = 0; };
struct CuadroOverlay {
  bool dibujar = false;
  const uint8_t* atlas_rgba = nullptr;
  uint32_t atlas_w = 0, atlas_h = 0;
  uint64_t atlas_version = 0;
  const Vertex* vertices = nullptr;
  uint32_t vertex_count = 0;
  const uint16_t* indices = nullptr;
  uint32_t index_count = 0;
};
inline bool Activo() { return false; }
inline void AlSwap(uint64_t, float, float, float, float, float, uint32_t) {}
inline CuadroOverlay PrepararCuadro(uint32_t, uint32_t, int32_t, int32_t, uint32_t, uint32_t, bool) { return {}; }
}  // namespace fh1::fps_overlay
