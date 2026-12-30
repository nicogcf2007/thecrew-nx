// the-crew-nx: the tone mapping and the colour grading of the PC version (Wild Run).
//
// The PC ends the picture with g = 1.035 c / (c + 0.133), a soft curve without a toe, and four 16x16x16 colour tables per
// weather mixed by the time of day. The console ends it with a filmic curve of its own, much harder. The console's 20
// tone mapping shaders are patched (switch/shaders/pasos/tono_pc.py) to use the PC's curve and, for the tables,
// q = g (g (g A + B) + C) per channel and a saturation: the mean error left is 1 to 4 of 255. It costs the GPU nothing.
//   c70  A, saturation     c71  B, exposure (0: the console's own curve)     c72  C, glow of the lights
#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

namespace fh1::deko {

struct ColorPc {
  float a[3], b[3], c[3], saturacion;
};

// {dawn, day, dusk, night}
inline constexpr std::array<ColorPc, 4> kColorPcDespejado = {{
    {{-0.764f, -0.720f, -0.773f}, {1.207f, 1.131f, 1.202f}, {0.587f, 0.620f, 0.597f}, 0.977f},
    {{-1.004f, -0.959f, -0.939f}, {1.382f, 1.284f, 1.273f}, {0.624f, 0.677f, 0.669f}, 1.214f},
    {{-1.275f, -0.605f, -0.193f}, {1.729f, 1.023f, 0.477f}, {0.560f, 0.615f, 0.754f}, 0.944f},
    {{-0.530f, -0.250f, -0.007f}, {0.668f, 0.399f, 0.043f}, {0.868f, 0.864f, 0.980f}, 0.992f}}};

inline constexpr std::array<ColorPc, 4> kColorPcLluvia = {{
    {{-1.774f, -1.623f, -1.473f}, {2.699f, 2.542f, 2.448f}, {0.099f, 0.110f, 0.063f}, 0.83f},
    {{-1.886f, -1.761f, -1.855f}, {2.614f, 2.485f, 2.507f}, {0.280f, 0.289f, 0.352f}, 0.85f},
    {{-1.562f, -1.421f, -1.614f}, {2.546f, 2.384f, 2.551f}, {0.052f, 0.077f, 0.093f}, 0.80f},
    {{-0.764f, -0.594f, -0.373f}, {0.803f, 0.648f, 0.232f}, {0.951f, 0.946f, 1.143f}, 0.963f}}};

// How much light the console's scene has for the PC's curve, at the same four times: clear and raining. The PC measures it in
// each frame (automatic exposure); measured here with pairs of photos of the same place in both versions.
inline constexpr std::array<float, 4> kExposicionDespejado = {1.0f / 21.0f, 1.0f / 21.0f, 1.0f / 21.0f, 1.0f / 25.0f};
inline constexpr std::array<float, 4> kExposicionLluvia = {1.0f / 22.0f, 1.0f / 22.0f, 1.0f / 23.0f, 1.0f / 28.0f};

// The glow drawn over each light (luz_pc.py, `halo`): with the PC's light it covered the tail lights and half the car by day.
inline constexpr std::array<float, 4> kHalo = {0.1f, 0.1f, 0.1f, 1.0f};
inline constexpr uint64_t kSombreadorHalo = 0x0650BFA2D4FB59B2ull;

// c70, c71 and c72. Mixed as the PC does: dawn from 0.20 to 0.35 of the day, day to 0.70, dusk to 0.80, night the rest.
// `lluvia`: how much of the bad weather there is.
inline std::array<float, 12> ColorPcA(float hora, float lluvia = 0.0f) {
  const float d = std::clamp(hora / 86400.0f, 0.0f, 1.0f);
  const auto rampa = [d](float a, float b) { return std::clamp((d - a) / (b - a), 0.0f, 1.0f); };
  const float amanece = rampa(0.20f, 0.25f), dia = rampa(0.30f, 0.35f), tarde = rampa(0.65f, 0.70f),
              noche = rampa(0.75f, 0.80f);
  const float pesos[4] = {amanece * (1.0f - dia), dia * (1.0f - tarde), tarde * (1.0f - noche),
                          1.0f - amanece + noche};
  std::array<float, 12> r = {};
  for (uint32_t i = 0; i < 4; ++i) {
    for (uint32_t tiempo = 0; tiempo < 2; ++tiempo) {
      const ColorPc& t = tiempo ? kColorPcLluvia[i] : kColorPcDespejado[i];
      const float p = pesos[i] * (tiempo ? lluvia : 1.0f - lluvia);
      for (uint32_t c = 0; c < 3; ++c) {
        r[c] += t.a[c] * p;
        r[4 + c] += t.b[c] * p;
        r[8 + c] += t.c[c] * p;
      }
      r[3] += t.saturacion * p;
      r[7] += (tiempo ? kExposicionLluvia[i] : kExposicionDespejado[i]) * p;
    }
    r[11] += kHalo[i] * pesos[i];
  }
  return r;
}

// The automatic exposure of the PC (fh1_dk_exposicion.cpp), over the fixed one. `imagen`: `n` RGBA8 pixels of the tone mapped
// picture; `pc`: what it was drawn with; `con`: the exposure it had. The night was measured with the fixed one, and keeps it.
inline float ExposicionPc(const uint8_t* imagen, uint32_t n, const std::array<float, 12>& pc, float con, float hora,
                          float fuerza) {
  constexpr float kMedia = 0.105f;  // the PC's log average, and how much of a brighter or darker place is left
  constexpr float kQueda = 0.31f;
  const float d = hora / 86400.0f, peso = fuerza * std::clamp(std::min((d - 0.20f), (0.80f - d)) / 0.06f, 0.0f, 1.0f);
  if (peso <= 0.0f) {
    return 1.0f;
  }
  constexpr float kY[3] = {0.2126f, 0.7152f, 0.0722f};
  float a = 0, b = 0, c = 0;
  for (uint32_t i = 0; i < 3; ++i) {
    a += pc[i] * kY[i], b += pc[4 + i] * kY[i], c += pc[8 + i] * kY[i];
  }
  std::array<float, 256> tabla;  // the light's logarithm of each brightness of the picture
  float g = 0.0f;
  for (uint32_t i = 0; i < 256; ++i) {
    while (g < 0.95f && g * (g * (g * a + b) + c) < float(i) / 255.0f) {
      g += 0.004f;
    }
    tabla[i] = std::log(std::min(0.133f * g / (1.035f - g), 1.5f) + 0.003f);
  }
  float suma = 0.0f;
  for (uint32_t i = 0; i < n; ++i) {
    suma += tabla[(imagen[i * 4] * 54u + imagen[i * 4 + 1] * 183u + imagen[i * 4 + 2] * 19u) >> 8];
  }
  const float media = std::exp(suma / float(n)) / std::max(con, 0.05f);
  return std::pow(std::clamp(std::pow(media / kMedia, kQueda - 1.0f), 0.35f, 1.30f), peso);
}

// The pixel shaders that end the picture: switch/shaders/pasos/tono_pc.py gave them the PC's curve.
inline bool EsTonoDelJuego(uint64_t huella) {
  static constexpr std::array<uint64_t, 20> kTonos = {
      0x2B7C0DFBE6F6660Dull, 0x2BC34BDC56657524ull, 0x388600F4D081DA6Dull, 0x63CAA727CB1820BDull,
      0x6E1462CA7A61459Dull, 0x71031B8EA197C3EEull, 0x776768D0055B51BBull, 0x7C7A1D74F15AB709ull,
      0x8650DE032199C914ull, 0x988B878BF136F1C2ull, 0x9D552046680EE1F6ull, 0xAA1D9636F7E0C9E5ull,
      0xAAA2C761CBC6CC98ull, 0xAC6A92507182BE29ull, 0xB285BE29DB32CFF3ull, 0xB33D823E9F21438Cull,
      0xBFED0BA394515E4Full, 0xC2EC6DF77C8DE164ull, 0xDAB097DABEB19435ull, 0xDF9589EFFB2434ECull};
  return std::binary_search(kTonos.begin(), kTonos.end(), huella);
}

}  // namespace fh1::deko
