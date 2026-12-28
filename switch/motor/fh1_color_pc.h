// the-crew-nx: the colour grading of the PC version (Wild Run) through the constants the console's tone mapping
// already has, so it costs the GPU nothing.
//
// The PC grades the image with four 16x16x16 tables per weather, mixed by the time of day. The console's 20 tone
// mapping shaders end with v (v (v a + b) + c) on the linear colour, a mix with its luminance (saturation) and the
// gamma. That form is fitted here to each table; the mean error left is 4 to 6 of 255.
#pragma once

#include <algorithm>
#include <array>
#include <cstdint>

namespace fh1::deko {

struct ColorPc {
  float cubo, cuadrado, lineal, saturacion;
};

// {dawn, day, dusk, night}
inline constexpr std::array<ColorPc, 4> kColorPcDespejado = {{{-1.293f, 1.702f, 0.614f, 1.023f},
                                                              {-1.418f, 1.539f, 0.824f, 1.151f},
                                                              {-0.997f, 1.380f, 0.686f, 0.999f},
                                                              {-0.375f, 0.474f, 0.936f, 0.998f}}};

inline constexpr std::array<ColorPc, 4> kColorPcLluvia = {{{-2.459f, 3.266f, 0.216f, 1.047f},
                                                          {-2.984f, 3.416f, 0.544f, 1.043f},
                                                          {-2.147f, 3.077f, 0.182f, 1.035f},
                                                          {-0.469f, 0.118f, 1.339f, 0.981f}}};

// Mixed as the PC does: dawn from 0.20 to 0.35 of the day, day to 0.70, dusk to 0.80, night the rest.
// `lluvia`: how much of the bad weather there is.
inline ColorPc ColorPcA(float hora, float lluvia = 0.0f) {
  const float d = std::clamp(hora / 86400.0f, 0.0f, 1.0f);
  const auto rampa = [d](float a, float b) { return std::clamp((d - a) / (b - a), 0.0f, 1.0f); };
  const float amanece = rampa(0.20f, 0.25f), dia = rampa(0.30f, 0.35f), tarde = rampa(0.65f, 0.70f),
              noche = rampa(0.75f, 0.80f);
  const float pesos[4] = {amanece * (1.0f - dia), dia * (1.0f - tarde), tarde * (1.0f - noche),
                          1.0f - amanece + noche};
  ColorPc r = {0.0f, 0.0f, 0.0f, 0.0f};
  for (uint32_t i = 0; i < 4; ++i) {
    const ColorPc &t = kColorPcDespejado[i], &m = kColorPcLluvia[i];
    r.cubo += (t.cubo + (m.cubo - t.cubo) * lluvia) * pesos[i];
    r.cuadrado += (t.cuadrado + (m.cuadrado - t.cuadrado) * lluvia) * pesos[i];
    r.lineal += (t.lineal + (m.lineal - t.lineal) * lluvia) * pesos[i];
    r.saturacion += (t.saturacion + (m.saturacion - t.saturacion) * lluvia) * pesos[i];
  }
  return r;
}

// The pixel shaders that end with that polynomial: c68.xyz its coefficients and c69.x the saturation.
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
