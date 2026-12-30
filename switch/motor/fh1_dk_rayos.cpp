// the-crew-nx: the light of a low sun in the air, as the PC version has it at dawn and dusk.
//
// After the tone mapping and before the rain's drops, two small passes at a quarter of the resolution and one over the frame:
//   kFsCamino   for each pixel, how much of the straight line towards the sun (on the screen) crosses open sky: buildings,
//               trees and hills in front of it leave their dark shafts. 10 steps shifted in a 4x4 pattern.
//   kFsJunta    the mean of each 4x4, that leaves nothing of the pattern.
//   kFsAire     over the frame: that times the light the air scatters at that angle from the
//               sun and at that distance (nothing on what is close: the car, the cockpit).
// Only with the sun up, in front of the camera and the sky clear: otherwise it costs nothing. The sun's direction and colour
// are the game's (its environment, +0x424 and +0x510). thecrew_rayos = 0 turns it off.

#include <algorithm>
#include <atomic>
#include <bit>
#include <cmath>
#include <cstdio>
#include <cstring>

#include <rex/cvar.h>
#include <rex/logging.h>

#include "fh1_dk_compilador.h"
#include "fh1_dk_render.h"
#include "fh1_nativo_xenos.h"

REXCVAR_DEFINE_INT32(thecrew_rayos, 100, "The Crew",
                     "Luz del sol en el aire al amanecer y al atardecer (como en PC), en %: 0 = no se dibuja");

extern std::atomic<float> crew_lluvia_nube;

namespace {
// The game's: towards the sun (x, y, z up) and its colour.
std::atomic<float> sol[6]{};
std::atomic<bool> hay_sol{false};

constexpr const char* kComunRayos = R"(#version 460
layout(std140, binding = 0) uniform Rayos {
  vec4 pantalla;    // the frame's width and height, and the inverses of this target's
  vec4 proyeccion;  // half widths at 1 m (x, y), the depth's scale, how far the sky is (m)
  vec4 sol;         // towards the sun, seen by the camera; w: metres of air that scatter 63 % of it
  vec4 sitio;       // the sun on the screen (0 to 1, from the top left); z: how much of it the sky takes
  vec4 color;
} u;
layout(binding = 0) uniform sampler2D t_uno;
layout(binding = 1) uniform sampler2D t_fondo;
layout(location = 0) out vec4 salida;
)";
constexpr const char* kFsCamino = R"(
void main() {
  vec2 uv = gl_FragCoord.xy * u.pantalla.zw, escala = u.pantalla.xy / vec2(textureSize(t_fondo, 0));
  ivec2 p = ivec2(gl_FragCoord.xy) & 3;
  float salto = (float(((p.x ^ p.y) & 1) * 8 + (p.y & 1) * 4 + (((p.x ^ p.y) >> 1) & 1) * 2 + (p.y >> 1)) + 0.5) / 16.0;
  float suma = 0.0, peso = 0.0;
  for (int i = 0; i < 10; ++i) {
    float a = (float(i) + salto) / 10.0, w = 0.35 + a;
    vec2 q = clamp(mix(uv, u.sitio.xy, a), vec2(0.004), vec2(0.996)) * escala;
    suma += w * dot(step(vec4(u.proyeccion.w), textureGather(t_fondo, q) * u.proyeccion.z), vec4(0.25));
    peso += w;
  }
  salida = vec4(suma / peso, 0.0, 0.0, 1.0);
}
)";
// Each tap falls on a corner between four pixels. The result is half a pixel off, that kFsAire takes back.
constexpr const char* kFsJunta = R"(
void main() {
  vec2 q = gl_FragCoord.xy + 0.5, g = u.pantalla.zw;
  salida = vec4(0.25 * (textureLod(t_uno, (q + vec2(-1.0, -1.0)) * g, 0.0).x + textureLod(t_uno, (q + vec2(1.0, -1.0)) * g, 0.0).x +
                        textureLod(t_uno, (q + vec2(-1.0, 1.0)) * g, 0.0).x + textureLod(t_uno, (q + vec2(1.0, 1.0)) * g, 0.0).x),
                0.0, 0.0, 1.0);
}
)";
constexpr const char* kFsAire = R"(
void main() {
  vec2 uv = gl_FragCoord.xy * u.pantalla.zw;
  float d = texelFetch(t_fondo, ivec2(gl_FragCoord.xy), 0).x * u.proyeccion.z;
  if (d < 12.0) discard;
  vec3 w = normalize(vec3((uv.x * 2.0 - 1.0) * u.proyeccion.x, (1.0 - uv.y * 2.0) * u.proyeccion.y, -1.0));
  float c = max(dot(w, u.sol.xyz), 0.0), c2 = c * c, c4 = c2 * c2, c8 = c4 * c4;
  float paso = textureLod(t_uno, uv - 0.5 / vec2(textureSize(t_uno, 0)), 0.0).x;
  float aire = d >= u.proyeccion.w ? u.sitio.z : 0.75 - 0.75 * exp((12.0 - d) / u.sol.w);
  salida = vec4(clamp(u.color.rgb * ((0.35 * c4 + 0.65 * c8 * c8) * aire * paso * paso), 0.0, 1.0), 1.0);
}
)";

struct Datos {
  float pantalla[4], proyeccion[4], sol[4], sitio[4], color[4];
};
static_assert(sizeof(Datos) <= 256);

}  // namespace

// Each swap. `e`: the game's environment in guest memory (big endian); null outside the world.
void crew_rayos_swap(const uint8_t* e) {
  if (!e) {
    hay_sol.store(false, std::memory_order_relaxed);
    return;
  }
  const auto lee = [e](uint32_t d) { return std::bit_cast<float>(__builtin_bswap32(*reinterpret_cast<const uint32_t*>(e + d))); };
  float largo = 0.0f;
  for (uint32_t i = 0; i < 3; ++i) {
    const float x = lee(0x424 + i * 4);
    sol[i].store(x, std::memory_order_relaxed);
    sol[3 + i].store(lee(0x510 + i * 4), std::memory_order_relaxed);
    largo += x * x;
  }
  hay_sol.store(largo > 0.98f && largo < 1.02f, std::memory_order_relaxed);
}

bool crew_rayos_hay() {
  return hay_sol.load(std::memory_order_relaxed) && REXCVAR_GET(thecrew_rayos) > 0 &&
         sol[2].load(std::memory_order_relaxed) > -0.03f && crew_lluvia_nube.load(std::memory_order_relaxed) < 0.9f;
}

namespace fh1::nativo {

bool RenderDk::CrearShadersRayos() {
  if (rayos_shaders_) {
    return rayos_shaders_ == 1;
  }
  rayos_shaders_ = 2;
  const deko::Compilador::Resultado camino = compilador_.Compilar(false, std::string(kComunRayos) + kFsCamino);
  const deko::Compilador::Resultado junta = compilador_.Compilar(false, std::string(kComunRayos) + kFsJunta);
  const deko::Compilador::Resultado aire = compilador_.Compilar(false, std::string(kComunRayos) + kFsAire);
  if (!camino.ok || !junta.ok || !aire.ok || !nucleo_.CargarShader(fs_rayos_junta_, junta.dksh, "sun shafts, smooth") ||
      !nucleo_.CargarShader(fs_rayos_camino_, camino.dksh, "sun shafts") ||
      !nucleo_.CargarShader(fs_rayos_aire_, aire.dksh, "sunlit air")) {
    REXLOG_ERROR("[deko3d] could not compile the sun's light in the air, off: {} {} {}", camino.log, junta.log, aire.log);
    return false;
  }
  rayos_shaders_ = 1;
  return true;
}

// Over the target the tone mapping has just drawn and before it is resolved. The camera: MojarSuelo's.
void RenderDk::PintarRayos(const RegistrosCopia& reg) {
  if (!lluvia_camara_valida_ || (reg.rb_copy_control & 0x7) || !crew_rayos_hay()) {
    return;
  }
  const auto& c = lluvia_camara_;
  float s[3];
  for (uint32_t i = 0; i < 3; ++i) {
    s[i] = c[i] * sol[0].load(std::memory_order_relaxed) + c[4 + i] * sol[1].load(std::memory_order_relaxed) +
           c[8 + i] * sol[2].load(std::memory_order_relaxed);
  }
  // The best angle to the sun any pixel of the frame has (the corners are some 45 degrees away from the centre).
  const float frente = -s[2], alto_sol = sol[2].load(std::memory_order_relaxed);
  if (frente < 0.35f) {
    return;
  }
  const auto suave = [](float a, float b, float x) {
    const float t = std::clamp((x - a) / (b - a), 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
  };
  static float mando[5] = {1.5f, 450.0f, 0.45f, 4000.0f, 0.10f};  // strength, metres of air, the sky's share, its distance, at noon
#if defined(_WIN32)
  // Tests on the PC: "rayos.txt" next to the game, those five values, read again twice a second.
  static uint32_t vuelta = 0;
  if (++vuelta % 15 == 0) {
    if (FILE* x = std::fopen("rayos.txt", "rb")) {
      float v[5];
      if (std::fscanf(x, "%f %f %f %f %f", v, v + 1, v + 2, v + 3, v + 4) == 5) std::copy_n(v, 5, mando);
      std::fclose(x);
    }
  }
#endif
  const float fuerza = mando[0] * float(std::clamp(REXCVAR_GET(thecrew_rayos), 0, 300)) / 100.0f *
                       suave(-0.03f, 0.03f, alto_sol) * (mando[4] + (1.0f - mando[4]) * suave(0.62f, 0.12f, alto_sol)) *
                       suave(0.35f, 0.60f, frente) *
                       (1.0f - suave(0.1f, 0.9f, crew_lluvia_nube.load(std::memory_order_relaxed)));
  if (fuerza < 0.01f) {
    return;
  }
  const uint32_t info = reg.rb_color_info[0];
  ImagenDk* destino = DestinoColor(info & 0xFFF, (info >> 16) & 0xF, reg.rb_surface_info & 0x3FFF);
  const ImagenDk* fondo = TexturaResuelta(lluvia_base_[3]);
  if (!destino || !fondo || destino->ancho != kAnchoEscena || fondo->ancho != kAnchoEscena || destino->profundidad ||
      !CrearShadersRayos()) {
    return;
  }
  constexpr uint32_t kAncho = kAnchoEscena / 4, kAlto = kAltoEscena / 4;
  const deko::Subida ubo = Reservar(512, DK_UNIFORM_BUF_ALIGNMENT);
  if (!ubo) {
    return;
  }
  for (ImagenDk* i : {&rayos_, &rayos_lisa_}) {
    if (!i->viva && !CrearImagen(*i, DkImageType_2D, DkImageFormat_R8_Unorm, kAncho, kAlto, 1, 1, DkImageFlags_UsageRender,
                                 "sun shafts")) {
      return;
    }
  }
  Datos u{};
  u.pantalla[0] = float(kAnchoEscena), u.pantalla[1] = float(kAltoEscena);
  u.pantalla[2] = 1.0f / float(kAncho), u.pantalla[3] = 1.0f / float(kAlto);
  std::copy_n(&c[12], 3, u.proyeccion);
  u.proyeccion[3] = mando[3];
  std::copy_n(s, 3, u.sol);
  u.sol[3] = mando[1];
  u.sitio[0] = 0.5f + 0.5f * s[0] / (frente * c[12]), u.sitio[1] = 0.5f - 0.5f * s[1] / (frente * c[13]);
  u.sitio[2] = mando[2];
  float tope = 0.05f;
  for (uint32_t i = 0; i < 3; ++i) {
    tope = std::max(tope, sol[3 + i].load(std::memory_order_relaxed));
  }
  for (uint32_t i = 0; i < 3; ++i) {
    u.color[i] = std::pow(std::clamp(sol[3 + i].load(std::memory_order_relaxed) / tope, 0.0f, 1.0f), 0.65f) * fuerza;
  }
  std::memcpy(ubo.cpu, &u, sizeof(u));
  u.pantalla[2] = 1.0f / float(kAnchoEscena), u.pantalla[3] = 1.0f / float(kAltoEscena);
  std::memcpy(static_cast<uint8_t*>(static_cast<void*>(ubo.cpu)) + 256, &u, sizeof(u));
  HacerBorradoPendiente(*destino);
  DkBlendState tapa, suma;
  dkBlendStateDefaults(&tapa);
  dkBlendStateSetFactors(&tapa, DkBlendFactor_One, DkBlendFactor_Zero, DkBlendFactor_One, DkBlendFactor_Zero);
  PasadaLluvia({&rayos_}, 1, &tapa, 0x1u, &vs_salida_, &fs_rayos_camino_, {fondo, fondo, fondo}, ubo.gpu, 3);
  PasadaLluvia({&rayos_lisa_}, 1, &tapa, 0x1u, &vs_salida_, &fs_rayos_junta_, {&rayos_, fondo, fondo}, ubo.gpu, 3);
  // Screen: what is bright already hardly changes and nothing goes past white.
  dkBlendStateDefaults(&suma);
  dkBlendStateSetFactors(&suma, DkBlendFactor_One, DkBlendFactor_InvSrcColor, DkBlendFactor_Zero, DkBlendFactor_One);
  PasadaLluvia({destino}, 1, &suma, 0x7u, &vs_salida_, &fs_rayos_aire_, {&rayos_lisa_, fondo, fondo}, ubo.gpu + 256, 3);
}

}  // namespace fh1::nativo
