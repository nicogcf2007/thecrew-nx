// the-crew-nx: the rain of the PC version (Wild Run), which the console's game never had.
//
// The console's engine does carry the mix towards each weather's "bad weather" (environment +0x670), but nothing ever
// turns it on. fh1_dk_graphics.cpp does now (fh1_lluvia.h keeps the times, the PC's), and that alone changes the sky, the
// sun and the fog. This file draws what the console's shaders lack, only while it rains or the ground is still wet:
//   MojarSuelo    after the geometry and before the first light: one full-screen triangle over the resolved G-buffer that
//                 darkens the colour of what looks up, raises its shine and flattens the normal in the puddles. The game's
//                 own lights, shadows and reflections do the rest.
//   PintarLluvia  after the tone mapping: the drops (lines anchored in the world, stretched by the camera's own speed) and
//                 the splashes on the ground, hidden by the scene's depth.
// thecrew_lluvia = 0 turns it all off and the frame is the console's.

#include <algorithm>
#include <bit>
#include <chrono>
#include <cmath>
#include <cstring>
#include <string>

#include <rex/cvar.h>
#include <rex/logging.h>

#include "fh1_dk_compilador.h"
#include "fh1_dk_render.h"
#include "fh1_lluvia.h"
#include "fh1_nativo_xenos.h"

REXCVAR_DEFINE_INT32(thecrew_lluvia, 1, "The Crew",
                     "Lluvia de la version de PC: 0 = nunca (como en la 360), 1 = de vez en cuando, 2 = siempre");
REXCVAR_DEFINE_INT32(thecrew_lluvia_gotas, 100, "The Crew",
                     "Fuerza de las gotas y salpicaduras de la lluvia, en % (0 = no se dibujan, solo el suelo mojado)");
REXCVAR_DEFINE_BOOL(thecrew_lluvia_suelo, true, "The Crew", "Suelo mojado y charcos cuando llueve");
REXCVAR_DEFINE_BOOL(thecrew_lluvia_paga, true, "The Crew",
                    "Mientras llueve o el suelo sigue mojado, sin el suavizado SMAA de la salida (queda el del juego): "
                    "su tiempo de GPU paga el de la lluvia");

std::atomic<float> crew_lluvia_nube{0.0f}, crew_lluvia_gotas{0.0f}, crew_lluvia_mojado{0.0f}, crew_lluvia_charcos{0.0f};
extern std::atomic<float> crew_hora_juego;  // fh1_dk_dibujos.cpp

float crew_lluvia_agua[4] = {0.50f, 0.15f, 0.20f, 0.34f};  // Lluvia.agua

namespace {

constexpr uint32_t kGotas = 1700, kSalpicaduras = 360, kLente = 16;
constexpr uint32_t kFisica = 0x1FFFF000u;

constexpr const char* kComun = R"(#version 460
layout(std140, binding = 0) uniform Lluvia {
  vec4 este, norte, arriba;  // the world's axes as the camera sees them; w: the camera's place (modulo 4096 m)
  vec4 proyeccion;           // half widths at 1 m (x, y), the depth's scale, seconds
  vec4 pantalla;             // width, height and their inverses
  vec4 cantidad;             // wet, puddles, drops
  vec4 caja;                 // the drops' box offset (0 to 1); w: splashes a second
  vec4 estela;               // where a drop was (m)
  vec4 color;
  vec4 agua;                 // the puddle's shine and how much of it is left seen from above; the wet ground's; the puddles' size
} u;
)";

// The wet ground. It reads and writes the same images: each pixel only reads itself, before writing, after a barrier
// (what NV_texture_barrier allows on this hardware).
constexpr const char* kFsSuelo = R"(
layout(binding = 0) uniform sampler2D t_normal;
layout(binding = 1) uniform sampler2D t_fondo;
layout(binding = 2) uniform sampler2D t_color;
layout(binding = 3) uniform sampler2D t_ruido;
layout(location = 0) out vec4 s_color;
layout(location = 1) out vec4 s_normal;
layout(location = 2) out vec4 s_material;
// The noise's texture, mirrored so that it goes on for ever; whole repetitions in the 4096 m the position is kept in.
float ruido(vec2 m, float veces) { return texture(t_ruido, abs(fract(m * (veces / 4096.0)) * 2.0 - 1.0)).x; }
void main() {
  ivec2 p = ivec2(gl_FragCoord.xy);
  vec3 n = texelFetch(t_normal, p, 0).xyz * 2.0 - 1.0;
  float d = texelFetch(t_fondo, p, 0).x * u.proyeccion.z;
  float nn = dot(n, n);
  // Not the sky nor the cars (the colour's alpha, 0 in the world, is their paint).
  if (nn < 0.25 || d > 2000.0 || texelFetch(t_color, p, 0).a > 0.01) discard;
  vec2 ndc = vec2(gl_FragCoord.x * u.pantalla.z * 2.0 - 1.0, 1.0 - gl_FragCoord.y * u.pantalla.w * 2.0);
  vec3 v = vec3(ndc * u.proyeccion.xy * d, -d);
  // Leaves have normals that look up too: only what is really a floor (the depth's own slope) shines.
  vec3 g = cross(dFdx(v), dFdy(v));
  float plano = smoothstep(0.75, 0.95, abs(dot(g, u.arriba.xyz)) * inversesqrt(max(dot(g, g), 1e-12)));
  float sube = dot(n, u.arriba.xyz) * inversesqrt(nn);
  float suelo = smoothstep(0.35, 0.65, sube) * plano;
  float charco = 0.0;
  if (suelo > 0.5 && d < 120.0 && u.cantidad.y > 0.01) {
    vec2 m = vec2(u.este.w + dot(v, u.este.xyz), u.norte.w + dot(v, u.norte.xyz));
    float borde = 0.96 - u.agua.w * u.cantidad.y;
    // The last two are the asphalt's grains, that stick out of the water at the puddle's edge.
    charco = smoothstep(borde, borde + 0.12, ruido(m, 1.0) * 0.66 + ruido(m, 6.0) * 0.26 + ruido(m, 72.0) * 0.08 +
                                              ruido(m, 248.0) * 0.08 * smoothstep(25.0, 5.0, d)) *
             smoothstep(120.0, 60.0, d);
  }
  float moja = u.cantidad.x * mix(0.35, 1.0, suelo);
  // Water shines at a low angle and lets the ground be seen from above.
  float roza = 1.0 - clamp(dot(-normalize(v), u.arriba.xyz), 0.0, 1.0);
  float fresnel = roza * roza * roza * roza;
  // The colour is multiplied: the PC's AlbedoLumCurve ends at 0.65; a puddle, a little darker.
  s_color = vec4(vec3(mix(1.0, mix(0.55, 0.40, charco), moja)), 1.0);
  vec3 llano = u.arriba.xyz * 0.5 + 0.5;
  s_normal = vec4(llano, u.cantidad.x * mix(0.80 * suelo, 0.97, charco));
  vec3 material = mix(vec3(u.agua.z, 0.0, 0.42), vec3(u.agua.x, 0.0, 0.85), charco);
  material.x *= mix(u.agua.y, 1.0, fresnel);
  s_material = vec4(material,
                    u.cantidad.x * suelo * mix(0.55, 1.0, charco) * smoothstep(1500.0, 300.0, d));
}
)";

// The drops: two triangles each, from gl_VertexID. The box around the camera repeats, so they stay put in the world.
constexpr const char* kVsGotas = R"(
layout(binding = 1) uniform sampler2D t_fondo;
layout(location = 0) out vec4 v_dato;  // across (-1 to 1), along (0 to 1), strength, distance
layout(location = 1) flat out float v_anillo;
vec3 azar3(float n) {
  vec3 q = fract(vec3(n) * vec3(0.1031, 0.1030, 0.0973));
  q += dot(q, q.yzx + 33.33);
  return fract((q.xxy + q.yzz) * q.zyx);
}
vec3 aojo(vec3 m) { return u.este.xyz * m.x + u.norte.xyz * m.y + u.arriba.xyz * m.z; }
vec2 apantalla(vec3 v) { return v.xy / (-v.z * u.proyeccion.xy); }
vec3 sitio(ivec2 q) {
  float d = texelFetch(t_fondo, q, 0).x * u.proyeccion.z;
  vec2 n = vec2((float(q.x) + 0.5) * u.pantalla.z * 2.0 - 1.0, 1.0 - (float(q.y) + 0.5) * u.pantalla.w * 2.0);
  return vec3(n * u.proyeccion.xy * d, -d);
}
// How much what is seen at `q` looks up (1), or down (-1), from the depth alone: the normals are gone by now.
float mira(ivec2 q, vec3 a) {
  vec3 n = cross(sitio(q + ivec2(2, 0)) - a, sitio(q - ivec2(0, 2)) - a);
  return dot(n, u.arriba.xyz) * inversesqrt(max(dot(n, n), 1e-12));
}
void main() {
  int k = gl_VertexID % 6;
  vec2 e = vec2((k == 1 || k == 2 || k == 4) ? 1.0 : -1.0, (k == 2 || k == 4 || k == 5) ? 1.0 : 0.0);
  int i = gl_VertexID / 6;
  gl_Position = vec4(2.0, 2.0, 0.0, 1.0);
  v_dato = vec4(0.0);
  v_anillo = 0.0;
  // Under a roof (a tunnel, a bridge) there is no rain: what the upper part of the image shows faces down.
  float techo = 0.0;
  for (int j = 0; j < 8; ++j) {
    ivec2 q = ivec2(u.pantalla.xy * vec2(0.08 + 0.12 * float(j), (j & 1) == 0 ? 0.08 : 0.22));
    vec3 a = sitio(q);
    techo += a.z > -60.0 && mira(q, a) < -0.6 ? 1.0 : 0.0;
  }
  float cae = u.cantidad.z * clamp(2.5 - 0.5 * techo, 0.0, 1.0);
  if (cae <= 0.0) return;
  vec3 h = azar3(float(i) + 1.0);
  if (i < GOTAS) {
    if (h.y * 0.999 > cae) return;
    vec3 m = (fract(h + u.caja.xyz) - 0.5) * vec3(26.0, 26.0, 13.0);
    vec3 a = aojo(m), b = aojo(m + u.estela.xyz);
    if (a.z > -0.7 || b.z > -0.7) return;
    vec2 pa = apantalla(a), pb = apantalla(b);
    vec2 l = (pb - pa) * u.pantalla.xy * 0.5;
    float largo = length(l);
    vec2 t = largo > 0.5 ? l / largo : vec2(0.0, 1.0);
    float d = -a.z, ancho = 0.0035 / (d * u.proyeccion.x) * u.pantalla.x * 0.5, px = max(ancho, 0.75);
    vec2 pos = mix(pa, pb, e.y) + vec2(-t.y, t.x) * e.x * px * 2.0 * u.pantalla.zw;
    gl_Position = vec4(pos, 0.0, 1.0);
    v_dato = vec4(e.x, e.y, clamp(ancho / px, 0.25, 1.0) * smoothstep(13.0, 7.0, d) * smoothstep(0.7, 1.6, d), d);
  } else if (i < GOTAS + SALPICA) {
    float reloj = u.proyeccion.w * u.caja.w + h.x, vez = floor(reloj), vida = reloj - vez;
    vec3 g = azar3(float(i) * 7.0 + mod(vez, 977.0) * 131.0);
    ivec2 q = ivec2(u.pantalla.xy * vec2(g.x, 0.45 + 0.55 * g.y));
    vec3 a = sitio(q);
    float d = -a.z;
    if (g.z > cae || d > 22.0 || d < 1.0 || mira(q, a) < 0.85) return;
    vec2 centro = (vec2(q) + 0.5) * u.pantalla.zw * 2.0 - 1.0;
    float radio = (0.010 + 0.030 * vida) / d;
    vec2 pos = vec2(centro.x, -centro.y) + vec2(e.x, (e.y * 2.0 - 1.0) * 0.55) * radio / u.proyeccion.xy;
    gl_Position = vec4(pos, 0.0, 1.0);
    v_dato = vec4(e.x, e.y * 2.0 - 1.0, (1.0 - vida) * 0.75, 0.0);
    v_anillo = 1.0;
  } else {
    // A few drops on the lens, out of focus: they land, slide a little and dry.
    float reloj = u.proyeccion.w * 0.35 + h.x, vez = floor(reloj), vida = reloj - vez;
    vec3 g = azar3(float(i) * 5.0 + mod(vez, 977.0) * 57.0);
    if (g.z > cae * 0.8) return;
    float radio = 0.008 + 0.022 * g.z * g.z;
    vec2 pos = vec2(g.x, g.y - 0.02 * vida) * 2.0 - 1.0 +
               vec2(e.x * u.pantalla.y * u.pantalla.z, e.y * 2.0 - 1.0) * radio;
    gl_Position = vec4(pos, 0.0, 1.0);
    v_dato = vec4(e.x, e.y * 2.0 - 1.0, 0.32 * smoothstep(0.0, 0.05, vida) * smoothstep(1.0, 0.5, vida), 0.0);
    v_anillo = 2.0;
  }
}
)";

constexpr const char* kFsGotas = R"(
layout(binding = 1) uniform sampler2D t_fondo;
layout(location = 0) in vec4 v_dato;
layout(location = 1) flat in float v_anillo;
layout(location = 0) out vec4 salida;
void main() {
  float a;
  if (v_anillo > 1.5) {
    float r = length(v_dato.xy);
    a = smoothstep(1.0, 0.75, r) * (0.55 + 0.45 * r * r);
  } else if (v_anillo > 0.5) {
    float r = length(v_dato.xy);
    a = smoothstep(0.45, 0.75, r) * smoothstep(1.0, 0.8, r) + smoothstep(0.3, 0.0, r) * 0.6;
  } else {
    if (texelFetch(t_fondo, ivec2(gl_FragCoord.xy), 0).x * u.proyeccion.z < v_dato.w) discard;
    a = (1.0 - v_dato.x * v_dato.x) * (1.0 - abs(v_dato.y * 2.0 - 1.0));
  }
  salida = vec4(u.color.rgb, a * v_dato.z * u.color.a);
}
)";

struct Datos {
  float este[4], norte[4], arriba[4], proyeccion[4], pantalla[4], cantidad[4], caja[4], estela[4], color[4], agua[4];
};
static_assert(sizeof(Datos) <= 256);

// The uniforms of both passes. `c`: the camera, 3 axes with its place in w and then the projection (MojarSuelo).
Datos DatosDe(const std::array<float, 16>& c, uint32_t ancho, uint32_t alto) {
  Datos u{};
  std::memcpy(u.este, &c[0], 48);
  static const auto cero = std::chrono::steady_clock::now();
  const double t = std::chrono::duration<double>(std::chrono::steady_clock::now() - cero).count();
  u.proyeccion[0] = c[12], u.proyeccion[1] = c[13], u.proyeccion[2] = c[14], u.proyeccion[3] = float(std::fmod(t, 3600.0));
  u.pantalla[0] = float(ancho), u.pantalla[1] = float(alto), u.pantalla[2] = 1.0f / float(ancho), u.pantalla[3] = 1.0f / float(alto);
  u.cantidad[0] = crew_lluvia_mojado.load(std::memory_order_relaxed);
  u.cantidad[1] = crew_lluvia_charcos.load(std::memory_order_relaxed);
  // Drops fall at 9 m/s with a little wind; the camera's speed (measured between frames) leans and stretches them.
  static double antes = t;
  static float sitio[3] = {c[3], c[7], c[11]}, marcha[3] = {};
  const double paso = t - antes;
  if (paso > 0.004) {
    for (int i = 0; i < 3; ++i) {
      const float v = float((c[i * 4 + 3] - sitio[i]) / paso);
      marcha[i] += ((std::abs(v) < 120.0f ? v : 0.0f) - marcha[i]) * 0.35f;
      sitio[i] = c[i * 4 + 3];
    }
    antes = t;
  }
  constexpr float kCaida[3] = {1.1f, 0.5f, -9.0f}, kCaja[3] = {26.0f, 26.0f, 13.0f};
  for (int i = 0; i < 3; ++i) {
    const double q = (double(kCaida[i]) * t - double(c[i * 4 + 3])) / kCaja[i];
    u.caja[i] = float(q - std::floor(q));
    u.estela[i] = std::clamp((marcha[i] - kCaida[i]) * 0.030f, -1.6f, 1.6f);
  }
  std::copy_n(crew_lluvia_agua, 4, u.agua);
  u.caja[3] = 6.0f;
  // Lit by the sky: pale by day, almost black at night (they only show against the lights).
  const float d = std::clamp(crew_hora_juego.load(std::memory_order_relaxed) / 86400.0f, 0.0f, 1.0f);
  const float dia = std::clamp(std::min((d - 0.22f) / 0.06f, (0.79f - d) / 0.06f), 0.0f, 1.0f);
  u.color[0] = 0.24f + 0.54f * dia, u.color[1] = 0.26f + 0.55f * dia, u.color[2] = 0.30f + 0.54f * dia;
  u.color[3] = 0.34f + 0.06f * dia;
  // The position only matters modulo the noise's repetition, and the shader's floats like it small.
  u.este[3] = std::fmod(c[3], 4096.0f), u.norte[3] = std::fmod(c[7], 4096.0f);
  return u;
}

}  // namespace

bool crew_lluvia_sin_smaa() {
  return (crew_lluvia_mojado.load(std::memory_order_relaxed) > 0.004f ||
          crew_lluvia_gotas.load(std::memory_order_relaxed) > 0.004f) &&
         REXCVAR_GET(thecrew_lluvia_paga);
}

// Each swap: moves the weather on and tells the game. `e`: its environment in guest memory (big endian).
void crew_lluvia_swap(uint8_t* e) {
  static crew::Lluvia lluvia;
  static uint64_t puesto = 0;  // the second weather we wrote, 0 if none
  const auto ahora = std::chrono::steady_clock::now().time_since_epoch();
  if (!puesto && !lluvia.empezo_) {
    lluvia.empezo_ = true;
    lluvia.semilla_ ^= uint32_t(std::chrono::duration_cast<std::chrono::microseconds>(ahora).count()) | 1u;
  }
  const auto lee = [e](uint32_t d) { return __builtin_bswap64(*reinterpret_cast<const uint64_t*>(e + d)); };
  const auto pon = [e](uint32_t d, uint64_t v) { *reinterpret_cast<uint64_t*>(e + d) = __builtin_bswap64(v); };
  constexpr uint64_t kNinguno = ~uint64_t(0);
  const uint64_t clima = lee(0x6F0), segundo = lee(0x6E0);
  // Places with a roof (garage, dealers, headquarters) and the snow: their weathers. A mission may also force its own.
  bool dentro = clima == kNinguno || clima == 0 || e[0x6D5] != 0;
  for (const uint32_t d : {0x066CD151u, 0x0785249Fu, 0x078649C9u, 0x07871233u, 0x078525D7u, 0x078470C8u, 0x078482FBu,
                           0x0252CEC4u, 0x07876668u, 0x078753EFu}) {
    dentro = dentro || clima == d;
  }
  const float nube =
      lluvia.Avanza(std::chrono::duration<double>(ahora).count(), REXCVAR_GET(thecrew_lluvia), dentro);
  if (nube <= 0.0f) {
    if (puesto) {
      if (segundo == puesto) {
        pon(0x6E0, kNinguno);
      }
      *reinterpret_cast<uint32_t*>(e + 0x670) = 0;
      puesto = 0;
    }
    return;
  }
  // The engine only mixes the bad weather in while it has a second weather: the same one, if the game has none there.
  if (segundo == kNinguno || (puesto && segundo == puesto)) {
    if (segundo != clima) {
      *reinterpret_cast<uint32_t*>(e + 0x6E8) = 0;
      pon(0x6E0, clima);
    }
    puesto = clima;
  }
  *reinterpret_cast<uint32_t*>(e + 0x670) = __builtin_bswap32(std::bit_cast<uint32_t>(nube));
}

namespace fh1::nativo {

// Notes where the frame's G-buffer goes (its three colour resolves and the linear depth made after them).
void RenderDk::LluviaTrasCopia(uint32_t control, uint32_t destino, uint32_t info, uint32_t superficie) {
  const uint32_t i = control & 0x7, formato = (info >> 7) & 0x3F;
  if ((superficie & 0x3FFF) != kAnchoEscena || i > 2) {
    return;
  }
  if (formato == 36) {  // 32_FLOAT: the linear depth
    if (lluvia_paso_ == 1) {
      lluvia_base_[3] = destino & kFisica;
      lluvia_paso_ = 2;
    }
  } else if (formato == 6) {
    lluvia_vista_[i] = destino & kFisica;
    if (i == 2) {
      std::copy_n(lluvia_vista_.begin(), 3, lluvia_base_.begin());
      lluvia_paso_ = 1;
      lluvia_camara_valida_ = false;
    }
  }
}

// The noise is made here: a value for each cell, that the bilinear filter joins.
bool RenderDk::CrearRuidoLluvia() {
  constexpr uint32_t kLado = 256;
  if (lluvia_ruido_.viva) {
    return true;
  }
  const deko::Subida datos = Reservar(kLado * kLado, 256);
  if (!datos || !CrearImagen(lluvia_ruido_, DkImageType_2D, DkImageFormat_R8_Unorm, kLado, kLado, 1, 1, 0, "rain noise")) {
    return false;
  }
  uint32_t azar = 2463534242u;
  std::array<uint8_t, kLado * kLado> valores;
  for (uint8_t& v : valores) {
    azar ^= azar << 13, azar ^= azar >> 17, azar ^= azar << 5;
    v = uint8_t(azar >> 11);
  }
  std::memcpy(datos.cpu, valores.data(), valores.size());
  DkImageView vista;
  dkImageViewDefaults(&vista, &lluvia_ruido_.imagen);
  const DkCopyBuf desde = {datos.gpu, kLado, kLado * kLado};
  const DkImageRect rect = {0, 0, 0, kLado, kLado, 1};
  dkCmdBufCopyBufferToImage(nucleo_.ComandosPrevios(), &desde, &vista, &rect, 0);
  return true;
}

bool RenderDk::CrearShadersLluvia() {
  if (lluvia_shaders_) {
    return lluvia_shaders_ == 1;
  }
  lluvia_shaders_ = 2;
  const uint64_t inicio = deko::AhoraNs();
  const std::string comun = std::string(kComun) + "#define GOTAS " + std::to_string(kGotas) +
                            "\n#define SALPICA " + std::to_string(kSalpicaduras) + "\n";
  const deko::Compilador::Resultado suelo = compilador_.Compilar(false, comun + kFsSuelo);
  const deko::Compilador::Resultado vs = compilador_.Compilar(true, comun + kVsGotas);
  const deko::Compilador::Resultado fs = compilador_.Compilar(false, comun + kFsGotas);
  if (!suelo.ok || !vs.ok || !fs.ok || !nucleo_.CargarShader(fs_lluvia_suelo_, suelo.dksh, "wet ground") ||
      !nucleo_.CargarShader(vs_lluvia_, vs.dksh, "rain (vertex)") ||
      !nucleo_.CargarShader(fs_lluvia_, fs.dksh, "rain")) {
    REXLOG_ERROR("[deko3d] could not compile the rain, off: {} {} {}", suelo.log, vs.log, fs.log);
    return false;
  }
  lluvia_shaders_ = 1;
  REXLOG_INFO("[deko3d] rain: its shaders compiled in {:.1f} ms", double(deko::AhoraNs() - inicio) / 1e6);
  return true;
}

// `texturas`: read as the engine wrote them (intercambio_rb is only what the game's own fetches undo).
// What both passes share: a whole target without depth, `n` targets blended, the textures and the uniforms.
void RenderDk::PasadaLluvia(const std::array<const ImagenDk*, 3>& destinos, uint32_t n, const DkBlendState* mezclas,
                            uint32_t mascaras, const DkShader* vs, const DkShader* fs,
                            const std::array<const ImagenDk*, 3>& texturas, DkGpuAddr datos, uint32_t vertices) {
  uint32_t vistas[3];
  for (uint32_t i = 0; i < 3; ++i) {
    vistas[i] = VistaDe(*texturas[i], 0x688, 0x688);
  }
  const uint32_t ruido = lluvia_ruido_.viva ? VistaDe(lluvia_ruido_, 0x688, 0x688) : vistas[0];
  DesactivarTiledCache(true);
  DkCmdBuf cmd = nucleo_.comandos();
  dkCmdBufBarrier(cmd, transferencia_sin_barrera_ ? DkBarrier_Full : DkBarrier_Fragments, DkInvalidateFlags_Image);
  DkImageView vista[3];
  const DkImageView* colores[3];
  for (uint32_t i = 0; i < n; ++i) {
    dkImageViewDefaults(&vista[i], &destinos[i]->imagen);
    colores[i] = &vista[i];
  }
  const uint32_t ancho = destinos[0]->ancho, alto = destinos[0]->alto;
  dkCmdBufBindRenderTargets(cmd, colores, n, nullptr);
  FijarMuestras(1);
  static const DkViewportSwizzle kIdentidad = {DkSwizzle_PositiveX, DkSwizzle_PositiveY, DkSwizzle_PositiveZ,
                                                DkSwizzle_PositiveW};
  const DkViewport vp = {0.0f, 0.0f, float(ancho), float(std::min(alto, kAltoEscena)), 0.0f, 1.0f};
  const DkScissor tijera = {0, 0, ancho, std::min(alto, kAltoEscena)};
  dkCmdBufSetViewports(cmd, 0, &vp, 1);
  dkCmdBufSetViewportSwizzles(cmd, 0, &kIdentidad, 1);
  dkCmdBufSetScissors(cmd, 0, &tijera, 1);
  DkRasterizerState rs;
  dkRasterizerStateDefaults(&rs);
  rs.cullMode = DkFace_None;
  DkColorState cs;
  dkColorStateDefaults(&cs);
  for (uint32_t i = 0; i < n; ++i) {
    dkColorStateSetBlendEnable(&cs, i, true);
  }
  DkColorWriteState cws;
  dkColorWriteStateDefaults(&cws);
  cws.masks = mascaras;
  DkDepthStencilState ds;
  dkDepthStencilStateDefaults(&ds);
  ds.depthTestEnable = false;
  ds.depthWriteEnable = false;
  ds.stencilTestEnable = false;
  dkCmdBufBindRasterizerState(cmd, &rs);
  dkCmdBufBindColorState(cmd, &cs);
  dkCmdBufBindColorWriteState(cmd, &cws);
  dkCmdBufBindBlendStates(cmd, 0, mezclas, n);
  dkCmdBufBindDepthStencilState(cmd, &ds);
  dkCmdBufBindVtxAttribState(cmd, nullptr, 0);
  dkCmdBufBindVtxBufferState(cmd, nullptr, 0);
  const DkShader* shaders[2] = {vs, fs};
  dkCmdBufBindShaders(cmd, DkStageFlag_GraphicsMask, shaders, 2);
  for (const DkStage etapa : {DkStage_Vertex, DkStage_Fragment}) {
    dkCmdBufBindUniformBuffer(cmd, etapa, 0, datos, 256);
    for (uint32_t i = 0; i < 3; ++i) {
      dkCmdBufBindTexture(cmd, etapa, i, dkMakeTextureHandle(vistas[i], 0));
    }
    dkCmdBufBindTexture(cmd, etapa, 3, dkMakeTextureHandle(ruido, 0));
  }
  dkCmdBufDraw(cmd, DkPrimitive_Triangles, vertices, 1, 0, 0);
  dkCmdBufBarrier(cmd, DkBarrier_Fragments, DkInvalidateFlags_Image);  // the lights (or the copy) read it next
  OlvidarEstado();
  g_.mezclas = {};  // the blend is only bound where it is on, and compared with this
}

// Before the first draw that reads the G-buffer's material. `r`: that draw's registers (the camera is in its constants:
// every light shader has it in the same ones).
void RenderDk::MojarSuelo(const uint32_t* r) {
  constexpr uint32_t kFetch = 0x4800, kConstantes = 0x4400;
  bool lee = false;
  for (uint32_t k = 0; k < 8 && !lee; ++k) {
    lee = (r[kFetch + k * 6 + 1] & kFisica) == lluvia_base_[2];
  }
  if (!lee) {
    return;
  }
  lluvia_paso_ = 0;
  if (!lluvia_shaders_ && REXCVAR_GET(thecrew_lluvia)) {
    CrearShadersLluvia();  // now, with the first frame of the world: not while driving, when it starts to rain
  }
  const float mojado = crew_lluvia_mojado.load(std::memory_order_relaxed);
  if (mojado <= 0.004f && crew_lluvia_gotas.load(std::memory_order_relaxed) <= 0.004f) {
    return;
  }
  const auto c = [r](uint32_t i, uint32_t j) { return std::bit_cast<float>(r[kConstantes + i * 4 + j]); };
  for (uint32_t i = 0; i < 12; ++i) {
    lluvia_camara_[i] = c(4 + i / 4, i % 4);
  }
  lluvia_camara_[12] = c(10, 2), lluvia_camara_[13] = c(10, 3), lluvia_camara_[14] = c(9, 1);
  const float largo = c(6, 0) * c(6, 0) + c(6, 1) * c(6, 1) + c(6, 2) * c(6, 2);
  lluvia_camara_valida_ = largo > 0.98f && largo < 1.02f && c(9, 1) > 100.0f && c(10, 2) > 0.0f && c(10, 3) > 0.0f;
  if (!lluvia_camara_valida_ || mojado <= 0.004f || !REXCVAR_GET(thecrew_lluvia_suelo) || !CrearShadersLluvia()) {
    return;
  }
  std::array<const ImagenDk*, 4> b;
  for (uint32_t i = 0; i < 4; ++i) {
    b[i] = TexturaResuelta(lluvia_base_[i]);
    if (!b[i] || b[i]->ancho != kAnchoEscena || b[i]->alto != b[0]->alto || b[i]->profundidad) {
      return;
    }
  }
  AsegurarTrabajo();
  const deko::Subida ubo = Reservar(256, DK_UNIFORM_BUF_ALIGNMENT);
  if (!ubo || !CrearRuidoLluvia()) {
    return;
  }
  Datos u = DatosDe(lluvia_camara_, b[0]->ancho, std::min(b[0]->alto, kAltoEscena));
  std::memcpy(ubo.cpu, &u, sizeof(u));
  EmitirCieloPendiente();
  DkBlendState mezclas[3];
  for (DkBlendState& m : mezclas) {
    dkBlendStateDefaults(&m);
    dkBlendStateSetFactors(&m, DkBlendFactor_SrcAlpha, DkBlendFactor_InvSrcAlpha, DkBlendFactor_Zero, DkBlendFactor_One);
  }
  dkBlendStateSetFactors(&mezclas[0], DkBlendFactor_Zero, DkBlendFactor_SrcColor, DkBlendFactor_Zero, DkBlendFactor_One);
  PasadaLluvia({b[0], b[1], b[2]}, 3, mezclas, 0x7u | (0x7u << 4) | (0x5u << 8), &vs_salida_, &fs_lluvia_suelo_,
               {b[1], b[3], b[0]}, ubo.gpu, 3);
}

// The drops, over the target the tone mapping has just drawn and before it is resolved.
void RenderDk::PintarLluvia(const RegistrosCopia& reg) {
  lluvia_tono_ = false;
  const float gotas =
      std::min(crew_lluvia_gotas.load(std::memory_order_relaxed), 1.0f) * float(REXCVAR_GET(thecrew_lluvia_gotas)) / 100.0f;
  if (gotas <= 0.004f || !lluvia_camara_valida_ || (reg.rb_copy_control & 0x7) || !CrearShadersLluvia()) {
    return;
  }
  const uint32_t info = reg.rb_color_info[0];
  ImagenDk* destino = DestinoColor(info & 0xFFF, (info >> 16) & 0xF, reg.rb_surface_info & 0x3FFF);
  const ImagenDk* fondo = TexturaResuelta(lluvia_base_[3]);
  if (!destino || !fondo || destino->ancho != kAnchoEscena || fondo->ancho != kAnchoEscena || destino->profundidad) {
    return;
  }
  const deko::Subida ubo = Reservar(256, DK_UNIFORM_BUF_ALIGNMENT);
  if (!ubo) {
    return;
  }
  Datos u = DatosDe(lluvia_camara_, destino->ancho, kAltoEscena);
  u.cantidad[2] = gotas;
  std::memcpy(ubo.cpu, &u, sizeof(u));
  HacerBorradoPendiente(*destino);
  DkBlendState mezcla;
  dkBlendStateDefaults(&mezcla);
  dkBlendStateSetFactors(&mezcla, DkBlendFactor_SrcAlpha, DkBlendFactor_InvSrcAlpha, DkBlendFactor_Zero, DkBlendFactor_One);
  PasadaLluvia({destino, nullptr, nullptr}, 1, &mezcla, 0x7u, &vs_lluvia_, &fs_lluvia_, {fondo, fondo, fondo}, ubo.gpu,
               (kGotas + kSalpicaduras + kLente) * 6);
}

}  // namespace fh1::nativo
