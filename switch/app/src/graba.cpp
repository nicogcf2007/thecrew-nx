// Solo para pruebas en el PC: un archivo "graba.txt" con  SEGUNDOS RUTA  guarda en RUTA.wav (estereo) lo que el juego manda a los altavoces
#if defined(_WIN32)
#define NOMINMAX
#include <windows.h>
#include <bit>
#include <cstdio>
#include <string>
#include <vector>

#include "thecrew_init.h"

extern "C" void* __imp___imp__XAudioSubmitRenderDriverFrame;
namespace graba {
void (*g_original)(PPCContext&, uint8_t*) = nullptr;
std::vector<float> g_son;
size_t g_falta = 0;
std::string g_nombre;
void Bloque(PPCContext& ctx, uint8_t* base) {
  static uint32_t n = 0;
  if (!g_falta && ++n % 64 == 0)
    if (FILE* f = std::fopen("graba.txt", "r")) {
      float seg = 0;
      char t[260] = "";
      const int hay = std::fscanf(f, "%f %259s", &seg, t);
      std::fclose(f), std::remove("graba.txt");
      if (hay == 2) g_nombre = t, g_falta = size_t(seg * 187.5f), g_son.clear();
    }
  if (g_falta) {
    const auto c = [&](int k, int i) { return std::bit_cast<float>(uint32_t(REX_LOAD_U32(ctx.r4.u32 + 4 * (256 * k + i)))); };
    for (int i = 0; i < 256; ++i) g_son.push_back(c(0, i) + .7f * c(2, i) + .7f * c(4, i)), g_son.push_back(c(1, i) + .7f * c(2, i) + .7f * c(5, i));
    if (!--g_falta)
      if (FILE* f = std::fopen((g_nombre + ".wav").c_str(), "wb")) {
        const uint32_t b = uint32_t(g_son.size() * 4), h[] = {0x46464952, 36 + b, 0x45564157, 0x20746D66, 16, 0x00020003, 48000, 384000, 0x00200008, 0x61746164, b};
        std::fwrite(h, 1, sizeof h, f), std::fwrite(g_son.data(), 4, g_son.size(), f), std::fclose(f);
      }
  }
  g_original(ctx, base);
}
struct Pone {
  Pone() {
    void** p = &__imp___imp__XAudioSubmitRenderDriverFrame;
    DWORD v;
    VirtualProtect(p, 8, PAGE_READWRITE, &v);
    g_original = reinterpret_cast<void (*)(PPCContext&, uint8_t*)>(*p), *p = reinterpret_cast<void*>(&Bloque);
    VirtualProtect(p, 8, v, &v);
  }
} pone;
}  // namespace graba
#endif
