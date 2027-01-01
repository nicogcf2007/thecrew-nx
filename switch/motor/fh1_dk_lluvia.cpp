// the-crew-nx: the rain of the PC version (Wild Run), which the console's game never had.
//
// The console's engine does carry the mix towards each weather's "bad weather" (environment +0x670), but nothing ever
// turns it on. fh1_dk_graphics.cpp does now (fh1_lluvia.h keeps the times, the PC's), and that alone changes the sky, the
// sun and the fog. This file draws what the console's shaders lack, only while it rains or the ground is still wet:
//   MojarSuelo    after the geometry and before the first light: one full-screen triangle over the resolved G-buffer that
//                 darkens the colour of what looks up, raises its shine and flattens the normal in the puddles. The game's
//                 own lights, shadows and reflections do the rest.
//   PintarLluvia  after the tone mapping: the drops (lines anchored in the world, stretched by the camera's own speed) and
//                 the splashes on the ground, hidden by the scene's depth. Then the windscreen wipers of the car the camera
//                 is in (or nearest to), that clear the drops of the glass seen from inside.
// thecrew_lluvia = 0 turns it all off and the frame is the console's.

#include <algorithm>
#include <atomic>
#include <bit>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>

#include <rex/cvar.h>
#include <rex/kernel/xboxkrnl/video.h>
#include <rex/logging.h>

#include "fh1_dk_compilador.h"
#include "fh1_dk_render.h"
#include "fh1_lluvia.h"
#include "fh1_nativo_xenos.h"
#include "limpia.h"
#include "rociada.h"

REXCVAR_DEFINE_INT32(thecrew_lluvia, 1, "The Crew",
                     "Lluvia de la version de PC: 0 = nunca (como en la 360), 1 = de vez en cuando, 2 = siempre");
REXCVAR_DEFINE_INT32(thecrew_lluvia_gotas, 100, "The Crew",
                     "Fuerza de las gotas y salpicaduras de la lluvia, en % (0 = no se dibujan, solo el suelo mojado)");
REXCVAR_DEFINE_INT32(thecrew_lluvia_cielo, 55, "The Crew",
                     "Cuanto se nubla el cielo cuando llueve, en %: a 100, la tormenta de la 360, casi de noche a mediodia");
REXCVAR_DEFINE_INT32(thecrew_lluvia_reflejo, 100, "The Crew",
                     "Cuanto refleja el suelo mojado la calle y el cielo, en % (0 = no se dibuja)");
REXCVAR_DEFINE_BOOL(thecrew_lluvia_suelo, true, "The Crew", "Suelo mojado y charcos cuando llueve");
REXCVAR_DEFINE_BOOL(thecrew_lluvia_paga, true, "The Crew",
                    "Mientras llueve o el suelo sigue mojado, sin el suavizado SMAA de la salida (queda el del juego): "
                    "su tiempo de GPU paga el de la lluvia");

std::atomic<float> crew_lluvia_nube{0.0f}, crew_lluvia_gotas{0.0f}, crew_lluvia_mojado{0.0f}, crew_lluvia_charcos{0.0f};
extern std::atomic<float> crew_hora_juego;  // fh1_dk_dibujos.cpp
extern std::atomic<uint32_t> crew_interior_cuadro;  // camara.cpp: the last frame seen from inside the car

REXCVAR_DECLARE(int32_t, thecrew_rociada);  // rociada.cpp
REXCVAR_DECLARE(int32_t, thecrew_rayos);  // fh1_dk_rayos.cpp
bool crew_rayos_hay();

float crew_lluvia_agua[4] = {0.20f, 0.14f, 0.10f, 0.335f};  // Lluvia.agua

namespace {

constexpr uint32_t kGotas = 1700, kSalpicaduras = 360, kLente = 26, kCristal = 3000, kEspuma = 1000;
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
  vec4 vista;                // 1 from inside the car; the wipers: seconds into their cycle, its length (0: none)
  vec4 pivote[2];            // each wiper's, seen by the camera; w: 1 if there is one
  vec4 cristal;              // the windscreen's normal
  vec4 hacia[2];             // where each points at rest and, in w, the angle it sweeps, with its sign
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
layout(location = 3) out vec4 s_moja;  // for the reflections (kFsReflejo): how wet, and how much of it is a puddle
// The noise's texture, mirrored so that it goes on for ever; whole repetitions in the 4096 m the position is kept in.
float ruido(vec2 m, float veces) { return texture(t_ruido, abs(fract(m * (veces / 4096.0)) * 2.0 - 1.0)).x; }
void main() {
  ivec2 p = ivec2(gl_FragCoord.xy);
  vec3 n = texelFetch(t_normal, p, 0).xyz * 2.0 - 1.0;
  float d = texelFetch(t_fondo, p, 0).x * u.proyeccion.z;
  float nn = dot(n, n);
  s_color = vec4(1.0);
  s_normal = s_material = s_moja = vec4(0.0);
  // Not the sky nor the cars (the colour's alpha, 0 in the world, is their paint).
  if (nn < 0.25 || d > 2000.0 || texelFetch(t_color, p, 0).a > 0.01) return;
  vec2 ndc = vec2(gl_FragCoord.x * u.pantalla.z * 2.0 - 1.0, 1.0 - gl_FragCoord.y * u.pantalla.w * 2.0);
  vec3 v = vec3(ndc * u.proyeccion.xy * d, -d);
  // Leaves have normals that look up too: only what is really a floor (the depth's own slope) shines.
  vec3 g = cross(dFdx(v), dFdy(v));
  float plano = smoothstep(0.75, 0.95, abs(dot(g, u.arriba.xyz)) * inversesqrt(max(dot(g, g), 1e-12)));
  float sube = dot(n, u.arriba.xyz) * inversesqrt(nn);
  float suelo = smoothstep(0.35, 0.65, sube) * plano;
  float charco = 0.0;
  if (suelo > 0.5 && u.cantidad.y > 0.01) {
    vec2 m = vec2(u.este.w + dot(v, u.este.xyz), u.norte.w + dot(v, u.norte.xyz));
    float borde = 0.92 - u.agua.w * u.cantidad.y;
    // Patches of a few metres with a clean edge; the last one is the asphalt's grains, that stick out of the water there.
    charco = smoothstep(borde, borde + 0.05, ruido(m, 1.0) * 0.30 + ruido(m, 2.6) * 0.40 + ruido(m + vec2(7.0, 3.0), 7.0) * 0.22 +
                                              ruido(m, 24.0) * 0.08 + ruido(m, 248.0) * 0.05 * smoothstep(25.0, 5.0, d) - 0.025);
    // Far away the puddles are smaller than a pixel: what they cover on average.
    charco = mix(0.14 * u.cantidad.y * u.cantidad.y, charco, smoothstep(220.0, 90.0, d));
  }
  float moja = u.cantidad.x * mix(0.35, 1.0, suelo);
  // Water shines at a low angle and lets the ground be seen from above.
  float roza = 1.0 - clamp(dot(-normalize(v), u.arriba.xyz), 0.0, 1.0);
  float fresnel = roza * roza * roza * roza;
  // The colour is multiplied: the PC's AlbedoLumCurve ends at 0.65; a puddle, a little darker.
  s_color = vec4(vec3(mix(1.0, mix(0.62, 0.40, charco), moja)), 1.0);
  vec3 llano = u.arriba.xyz * 0.5 + 0.5;
  s_normal = vec4(llano, u.cantidad.x * mix(0.45 * suelo, 0.97, charco));
  vec3 material = mix(vec3(u.agua.z, 0.0, 0.34), vec3(u.agua.x, 0.0, 0.85), charco);
  material.x *= mix(u.agua.y, 1.0, fresnel);
  s_material = vec4(material,
                    u.cantidad.x * suelo * mix(0.55, 1.0, charco) * smoothstep(1500.0, 300.0, d));
  s_moja = vec4(u.cantidad.x * suelo * smoothstep(1500.0, 300.0, d), charco, 0.0, 0.0);
}
)";

// What the wet ground reflects: the picture itself, looked up where the mirrored ray ends. Three guesses of how far it goes, each
// with the depth found at the last one, then three reads one above the other: water on asphalt smears what it reflects.
// The light is added as light: out of the PC's curve (fh1_color_pc.h) and back into it. The target reads itself, after a
// barrier: the ground reads what is above it.
constexpr const char* kFsReflejo = R"(
layout(binding = 0) uniform sampler2D t_moja;
layout(binding = 1) uniform sampler2D t_fondo;
layout(binding = 2) uniform sampler2D t_imagen;
layout(binding = 3) uniform sampler2D t_ruido;
layout(location = 0) out vec4 salida;
float ruido(vec2 m, float veces) { return texture(t_ruido, abs(fract(m * (veces / 4096.0)) * 2.0 - 1.0)).x; }
vec2 apantalla(vec3 v) { return v.xy / (-v.z * u.proyeccion.xy); }
vec3 luz(vec3 g) { return 0.133 * g / (1.035 - g); }
void main() {
  ivec2 p = ivec2(gl_FragCoord.xy);
  vec2 q = texelFetch(t_moja, p, 0).xy;
  if (q.x < 0.01) discard;
  float d = texelFetch(t_fondo, p, 0).x * u.proyeccion.z;
  vec2 ndc = vec2(gl_FragCoord.x * u.pantalla.z * 2.0 - 1.0, 1.0 - gl_FragCoord.y * u.pantalla.w * 2.0);
  vec3 v = vec3(ndc * u.proyeccion.xy * d, -d), w = normalize(v);
  vec2 m = vec2(u.este.w + dot(v, u.este.xyz), u.norte.w + dot(v, u.norte.xyz));
  // The asphalt's grain, close by, and the patches where the water has not filled it.
  vec2 g = (vec2(ruido(m, 248.0), ruido(m.yx + 37.0, 248.0)) - 0.5) * smoothstep(45.0, 6.0, d) * mix(0.14, 0.015, q.y);
  float roto = mix(mix(0.25, 1.0, smoothstep(0.38, 0.62, ruido(m, 22.0) * 0.6 + ruido(m, 5.0) * 0.4)), 1.0, q.y);
  vec3 r = reflect(w, normalize(u.arriba.xyz + u.este.xyz * g.x + u.norte.xyz * g.y));
  float t = 0.3 * d;
  vec2 s = ndc;
  for (int i = 0; i < 4; ++i) {
    vec3 x = v + r * t;
    s = clamp(apantalla(vec3(x.xy, min(x.z, -0.3))), vec2(-0.99), vec2(0.99));
    if (i < 3) {
      float z = texelFetch(t_fondo, ivec2(u.pantalla.xy * vec2(s.x * 0.5 + 0.5, 0.5 - s.y * 0.5)), 0).x * u.proyeccion.z;
      t = clamp((z + v.z) / max(-r.z, 0.05), 0.3, 500.0);
    }
  }
  vec2 escala = u.pantalla.xy / vec2(textureSize(t_imagen, 0)), uv = vec2(s.x * 0.5 + 0.5, 0.5 - s.y * 0.5);
  vec3 suma = vec3(0.0);
  for (int k = 0; k < 3; ++k) {
    vec2 a = vec2(uv.x, clamp(uv.y - float(k) * mix(0.045, 0.006, q.y), 0.004, 0.996));
    suma += luz(textureLod(t_imagen, a * escala, 0.0).rgb);
  }
  float c = 1.0 - clamp(-dot(w, u.arriba.xyz), 0.0, 1.0), c2 = c * c;
  float f = (0.02 + 0.98 * c2 * c2 * c) * mix(u.agua.y, 1.0, q.y) * roto * q.x * u.cantidad.w;
  vec3 x = mix(luz(texelFetch(t_imagen, p, 0).rgb), suma / 3.0, clamp(f, 0.0, 1.0));
  salida = vec4(1.035 * x / (x + 0.133), 1.0);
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
// The seconds since a wiper went over that point of the image, where it is the windscreen; many if none does.
float limpio(vec2 n) {
  if (u.vista.z <= 0.0) return 1e9;
  vec3 rayo = vec3(n * u.proyeccion.xy, -1.0);
  float menos = 1e9;
  for (int k = 0; k < 2; ++k) {
    if (u.pivote[k].w < 0.5) continue;
    float s = dot(u.cristal.xyz, u.pivote[k].xyz) / dot(u.cristal.xyz, rayo);
    vec3 x = rayo * s - u.pivote[k].xyz;
    float r = length(x), barre = abs(u.hacia[k].w);
    if (s <= 0.0 || r > u.pivote[k].w || r < u.pivote[k].w * 0.25) continue;
    float a = atan(dot(cross(u.cristal.xyz, u.hacia[k].xyz), x) * sign(u.hacia[k].w), dot(u.hacia[k].xyz, x)) / barre;
    if (a < -0.03 || a > 1.03) continue;
    float p = acos(1.0 - 2.0 * clamp(a, 0.0, 1.0)) / 3.14159265, t1 = SUBE * p, t2 = SUBE * (2.0 - p), t = u.vista.y;
    menos = min(menos, t >= t2 ? t - t2 : t >= t1 ? t - t1 : t + u.vista.z - t2);
  }
  return menos;
}
void main() {
  int k = gl_VertexID % 6;
  vec2 e = vec2((k == 1 || k == 2 || k == 4) ? 1.0 : -1.0, (k == 2 || k == 4 || k == 5) ? 1.0 : 0.0);
  int i = gl_VertexID / 6;
  gl_Position = vec4(2.0, 2.0, 0.0, 1.0);
  v_dato = vec4(0.0);
  v_anillo = 0.0;
  if (i >= GOTAS + SALPICA + CRISTAL) {
    // The froth the wipers push to the edge of what they sweep: along the arc's end and, less, along its far side.
    int k = i & 1;
    if (u.pivote[k].w < 0.5) return;
    vec3 g = azar3(float(i) * 3.0 + 11.0), h = azar3(float(i) + 1.0);
    bool lado = g.x > 0.76;
    float grosor = g.y * g.y * g.y, a = lado ? 1.01 + 0.05 * grosor : h.x, r = u.pivote[k].w * (lado ? 0.35 + 0.65 * h.x : 1.0 + 0.040 * grosor);
    a *= u.hacia[k].w;
    vec3 x = u.pivote[k].xyz + (u.hacia[k].xyz * cos(a) + cross(u.cristal.xyz, u.hacia[k].xyz) * sin(a)) * r;
    if (x.z > -0.2) return;
    vec2 n = apantalla(x);
    if (abs(n.x) > 1.0 || abs(n.y) > 1.0 || limpio(n) < 1e8) return;
    if (texelFetch(t_fondo, ivec2(u.pantalla.xy * vec2(n.x * 0.5 + 0.5, 0.5 - n.y * 0.5)), 0).x * u.proyeccion.z < -x.z) return;
    float radio = 0.0035 + 0.0065 * g.z * g.z * g.z;
    gl_Position = vec4(n + vec2(e.x * u.pantalla.y * u.pantalla.z, e.y * 2.0 - 1.0) * radio, 0.0, 1.0);
    v_dato = vec4(e.x, e.y * 2.0 - 1.0, (0.45 + 0.45 * h.y) * min(u.cantidad.z * 2.0, 1.0), 0.0);
    v_anillo = 5.0;
    return;
  }
  // Under a roof (a tunnel, a bridge) there is no rain: what the upper part of the image shows faces down. The car's own
  // does not count: from inside, what is seen through the windscreen.
  float techo = 0.0;
  for (int j = 0; j < 8; ++j) {
    ivec2 q = ivec2(u.pantalla.xy * vec2(0.08 + 0.12 * float(j), ((j & 1) == 0 ? 0.08 : 0.22) + (u.vista.x > 0.5 ? 0.24 : 0.0)));
    vec3 a = sitio(q);
    techo += a.z > -60.0 && a.z < (u.vista.x > 0.5 ? -2.5 : 0.0) && mira(q, a) < -0.6 ? 1.0 : 0.0;
  }
  // What is already on the glass stays there: the leaves over the road looked like a roof for a frame and all of it blinked (test 21).
  float cae = u.cantidad.z * (u.vista.x > 0.5 && i >= GOTAS + SALPICA ? 1.0 : clamp(2.5 - 0.5 * techo, 0.0, 1.0));
  if (cae <= 0.0) return;
  vec3 h = azar3(float(i) + 1.0);
  if (i < GOTAS) {
    if (h.y * 0.999 > cae) return;
    vec3 m = (fract(h + u.caja.xyz) - 0.5) * vec3(26.0, 26.0, 13.0);
    vec3 a = aojo(m), b = aojo(m + u.estela.xyz);
    if (a.z > (u.vista.x > 0.5 ? -2.5 : -0.7) || b.z > -0.7) return;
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
    if (g.z > cae || d > 22.0 || d < 1.6 || mira(q, a) < 0.85) return;
    vec2 centro = (vec2(q) + 0.5) * u.pantalla.zw * 2.0 - 1.0;
    float radio = (0.008 + 0.024 * vida) / d;
    vec2 pos = vec2(centro.x, -centro.y) + vec2(e.x, (e.y * 2.0 - 1.0) * 0.55) * radio / u.proyeccion.xy;
    gl_Position = vec4(pos, 0.0, 1.0);
    v_dato = vec4(e.x, e.y * 2.0 - 1.0, (1.0 - vida) * 0.70 * smoothstep(1.6, 4.0, d), 0.0);
    v_anillo = 1.0;
  } else {
    // On the lens, as the PC does: round soft spots out of focus, still on the screen, that last a second and a half. From inside
    // the car the drops are on its windows (where what is seen is far): small, sharp, and they last longer.
    bool dentro = u.vista.x > 0.5;
    if (!dentro && i >= GOTAS + SALPICA + LENTE) return;
    float reloj = u.proyeccion.w * (dentro ? 0.25 : 0.5) + h.x, vez = floor(reloj), vida = reloj - vez;
    vec3 g = azar3(float(i) * 5.0 + mod(vez, 977.0) * 57.0);
    if (fract(g.z * 7.31) > cae) return;
    if (dentro) g.y = 0.3 + 0.7 * g.y;  // lower there is only dashboard
    float grande = g.z * g.z * g.z, radio = dentro ? 0.0065 + 0.0165 * grande : 0.012 + 0.050 * grande;
    if (dentro && texelFetch(t_fondo, ivec2(u.pantalla.xy * vec2(g.x, 1.0 - g.y)), 0).x * u.proyeccion.z < 2.5) return;
    if (dentro && vida * 4.0 > limpio(g.xy * 2.0 - 1.0)) return;
    vec2 pos = g.xy * 2.0 - 1.0 + vec2(e.x * u.pantalla.y * u.pantalla.z, e.y * 2.0 - 1.0) * radio;
    gl_Position = vec4(pos, 0.0, 1.0);
    v_dato = vec4(e.x, e.y * 2.0 - 1.0, smoothstep(0.0, 0.04, vida) * smoothstep(1.0, 0.7, vida), radio * u.pantalla.y * 0.5);
    v_anillo = 2.0 + h.z;
  }
}
)";

constexpr const char* kFsGotas = R"(
layout(binding = 1) uniform sampler2D t_fondo;
layout(binding = 2) uniform sampler2D t_imagen;  // the target itself: a drop only reads around it, after a barrier
layout(location = 0) in vec4 v_dato;
layout(location = 1) flat in float v_anillo;
layout(location = 0) out vec4 salida;
void main() {
  float a;
  if (v_anillo > 4.5) {
    float r = length(v_dato.xy);
    salida = vec4(min(u.color.rgb * (1.05 + 0.25 * v_dato.y), vec3(0.96)), smoothstep(1.0, 0.35, r) * v_dato.z);
    return;
  }
  if (v_anillo > 1.5) {
    // Not quite round. What is behind it, blurred and upside down as in a lens, a little lighter above and darker below.
    float s = (v_anillo - 2.0) * 40.0, w = atan(v_dato.y, v_dato.x), dentro = u.vista.x;
    float r = length(v_dato.xy) * (1.10 + 0.07 * sin(w * 2.0 + s) + 0.04 * sin(w * 3.0 + s * 1.7));
    if (r >= 1.0) discard;
    vec2 q = vec2(v_dato.x, -v_dato.y), pieza = 1.0 / vec2(textureSize(t_imagen, 0));
    vec2 c = gl_FragCoord.xy - q * v_dato.w * mix(1.9, 3.6, dentro);
    vec3 suma = vec3(0.0);
    for (int k = 0; k < 8; ++k) {
      float g = float(k) * 2.4 + s;
      vec2 o = vec2(cos(g), sin(g)) * sqrt((float(k) + 0.5) / 8.0) * v_dato.w * mix(1.5, 0.7, dentro);
      suma += textureLod(t_imagen, clamp((c + o) * pieza, vec2(0.002), min(u.pantalla.xy * pieza, vec2(1.0)) - 0.002), 0.0).rgb;
    }
    suma *= 0.125;
    float borde = smoothstep(0.45, 0.95, r), luz = -q.y;
    suma = suma * (1.0 + borde * luz * mix(0.14, 0.40, dentro)) + u.color.rgb * (mix(0.045, 0.14, dentro) + mix(0.10, 0.32, dentro) * borde * max(luz, 0.0));
    salida = vec4(suma, v_dato.z * mix(smoothstep(1.0, 0.45, r) * 0.78, smoothstep(1.0, 0.80, r) * 0.88, dentro));
    return;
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

// The water the wheels throw with the ground wet: each wheel's drops are born where it was a moment ago and keep part of its speed. Most are mist, soft and
// growing; one in four, a drop that leaves a streak. 6 vertices each, kRocio for every wheel.
constexpr uint32_t kRocio = 44;
constexpr const char* kVsRociada = R"(
struct Rueda { vec4 sitio, marcha; };
layout(std430, binding = 0) readonly buffer Ruedas { Rueda r[]; };
layout(binding = 1) uniform sampler2D t_fondo;
layout(location = 0) out vec4 v_dato;  // across, along, strength, distance
layout(location = 1) flat out float v_gota;
vec3 azar3(float n) {
  vec3 q = fract(vec3(n) * vec3(0.1031, 0.1030, 0.0973));
  q += dot(q, q.yzx + 33.33);
  return fract((q.xxy + q.yzz) * q.zyx);
}
vec3 aojo(vec3 m) { return u.este.xyz * m.x + u.norte.xyz * m.y + u.arriba.xyz * m.z; }
void main() {
  int k = gl_VertexID % 6, i = gl_VertexID / 6, n = i % ROCIO;
  vec2 e = vec2((k == 1 || k == 2 || k == 4) ? 1.0 : -1.0, (k == 2 || k == 4 || k == 5) ? 1.0 : -1.0);
  Rueda w = r[i / ROCIO];
  gl_Position = vec4(2.0, 2.0, 0.0, 1.0);
  v_dato = vec4(0.0);
  bool gota = (n & 3) == 3;
  v_gota = gota ? 1.0 : 0.0;
  // What it lasts: until it is some 8 m behind (a drop, 5). In steps, so that the clock of each one does not jump with the speed.
  float v = length(w.marcha.xy), semilla = w.marcha.w * 211.0 + float(n);
  float dura = clamp((gota ? 9.0 : 14.0) / max(v, 1.0), 0.16, gota ? 0.45 : 0.80);
  dura = exp2(floor(log2(dura) * 2.0 + 0.5) * 0.5);
  float reloj = u.proyeccion.w / dura + azar3(semilla + 1.0).x, vez = floor(reloj), t = (reloj - vez) * dura;
  vec3 h = azar3(semilla * 3.0 + mod(vez, 977.0) * 59.0), g = azar3(semilla + mod(vez, 991.0) * 83.0 + 7.0);
  float fuerza = w.sitio.w;
  if (h.x > 0.25 + 0.75 * fuerza) return;
  vec2 ad = w.marcha.xy / max(v, 0.1), la = vec2(-ad.y, ad.x);
  // Part of the speed stays with it, and the air takes it away.
  float sube = (gota ? 1.6 + 2.6 * g.x : 0.7 + 1.5 * g.x) * (0.4 + 0.8 * fuerza), lado = (g.y * 2.0 - 1.0) * (gota ? 1.9 : 1.1);
  vec3 sale = vec3(ad * v * (gota ? 0.50 : 0.45) * (0.6 + 0.8 * g.z) + la * lado, sube);
  float frena = (1.0 - exp(-2.2 * t)) / 2.2;
  vec3 x = w.sitio.xyz - w.marcha.xyz * t + sale * frena - vec3(0.0, 0.0, (gota ? 4.9 : 1.1) * t * t);
  x.xy += la * (h.y - 0.5) * 0.22;
  x.z += 0.06 + (gota ? 0.0 : 0.45 * fuerza * (t / dura) * (0.3 + g.x));
  vec3 a = aojo(x);
  if (a.z > -0.8) return;
  float vida = t / dura, d = -a.z;
  float radio = gota ? 0.013 : (0.10 + 0.55 * vida) * (0.7 + 0.6 * h.z) * u.cristal.w;
  vec2 c = a.xy / (d * u.proyeccion.xy), px = 1.0 / (d * u.proyeccion.xy);
  if (gota) {
    vec3 b = aojo(x - (sale * exp(-2.2 * t) - vec3(0.0, 0.0, 9.8 * t)) * 0.022);
    if (b.z > -0.8) return;
    vec2 cb = b.xy / (-b.z * u.proyeccion.xy), l = (c - cb) * u.pantalla.xy;
    vec2 q = length(l) > 0.5 ? normalize(l) : vec2(0.0, 1.0);
    vec2 ancho = vec2(-q.y, q.x) * max(radio * px.y * u.pantalla.y, 1.3);
    gl_Position = vec4(mix(cb, c, e.y * 0.5 + 0.5) + (ancho * e.x + q * e.y * 1.3) * u.pantalla.zw, 0.0, 1.0);
    v_dato = vec4(e, 0.65 * (1.0 - vida) * smoothstep(40.0, 15.0, d), d);
  } else {
    gl_Position = vec4(c + e * radio * px, 0.0, 1.0);
    v_dato = vec4(e, u.vista.w * fuerza * smoothstep(0.0, 0.10, vida) * (1.0 - vida) * (1.0 - vida * 0.5) * smoothstep(70.0, 45.0, d) * smoothstep(0.8, 2.5, d), d);
  }
}
)";
constexpr const char* kFsRociada = R"(
layout(binding = 1) uniform sampler2D t_fondo;
layout(location = 0) in vec4 v_dato;
layout(location = 1) flat in float v_gota;
layout(location = 0) out vec4 salida;
void main() {
  // Soft against what it touches: the road and the car cut the mist without an edge.
  float libre = texelFetch(t_fondo, ivec2(gl_FragCoord.xy), 0).x * u.proyeccion.z - v_dato.w;
  float r = dot(v_dato.xy, v_dato.xy);
  if (r >= 1.0 || libre <= 0.0) discard;
  float a = (1.0 - r) * v_dato.z * mix(clamp(libre * 3.0, 0.0, 1.0) * (1.0 - r), 1.0, v_gota);
  salida = vec4(u.color.rgb, a);
}
)";

// The wipers: a mesh of triangles, 8 bytes a vertex (herramientas/pc_limpia.py).
constexpr const char* kVsLimpia = R"(#version 460
layout(std140, binding = 0) uniform Limpia {
  vec4 brazo[9];     // from the car to the camera, three rows for each: the left arm, the right one and what stays still
  vec4 proyeccion;   // half widths at 1 m (x, y), the depth's scale
  vec4 pantalla;
  vec4 color;
} u;
layout(std430, binding = 0) readonly buffer Malla { uvec2 v[]; };
layout(location = 0) out vec3 v_normal;
layout(location = 1) out float v_lejos;
void main() {
  uvec2 q = v[gl_VertexID];
  vec4 p = vec4(vec3(float(int(q.x << 16) >> 16), float(int(q.x) >> 16), float(int(q.y << 16) >> 16)) / 8192.0, 1.0);
  uint w = q.y >> 16, k = min((w >> 12) & 3u, 2u) * 3u;
  vec2 o = vec2(float(w & 63u), float((w >> 6) & 63u)) / 31.5 - 1.0;
  vec3 n = vec3(o, 1.0 - abs(o.x) - abs(o.y));
  if (n.z < 0.0) n.xy = (1.0 - abs(n.yx)) * vec2(n.x < 0.0 ? -1.0 : 1.0, n.y < 0.0 ? -1.0 : 1.0);
  vec3 x = vec3(dot(u.brazo[k], p), dot(u.brazo[k + 1u], p), dot(u.brazo[k + 2u], p));
  v_normal = vec3(dot(u.brazo[k].xyz, n), dot(u.brazo[k + 1u].xyz, n), dot(u.brazo[k + 2u].xyz, n));
  v_lejos = -x.z;
  gl_Position = vec4(x.xy / u.proyeccion.xy, -x.z * 0.5, -x.z);
}
)";
constexpr const char* kFsLimpia = R"(#version 460
layout(std140, binding = 0) uniform Limpia {
  vec4 brazo[9];
  vec4 proyeccion;
  vec4 pantalla;
  vec4 color;        // the sky's light; w: how much of it reaches the wipers
} u;
layout(binding = 1) uniform sampler2D t_fondo;
layout(location = 0) in vec3 v_normal;
layout(location = 1) in float v_lejos;
layout(location = 0) out vec4 salida;
void main() {
  if (texelFetch(t_fondo, ivec2(gl_FragCoord.xy), 0).x * u.proyeccion.z < v_lejos - 0.03) discard;
  vec3 n = normalize(v_normal);
  salida = vec4(u.color.rgb * u.color.w * (0.03 + 0.11 * max(n.y, 0.0)), 1.0);
}
)";
struct DatosLimpia {
  float brazo[9][4], proyeccion[4], pantalla[4], color[4];
};
static_assert(sizeof(DatosLimpia) <= 256);
// Up in kSube seconds, down in as many, and a rest: what the PC's take, whatever the rain or the speed.
constexpr double kSube = 0.55, kCiclo = 1.9;

struct Datos {
  float este[4], norte[4], arriba[4], proyeccion[4], pantalla[4], cantidad[4], caja[4], estela[4], color[4], agua[4], vista[4], pivote[2][4],
      cristal[4], hacia[2][4];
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
#if defined(_WIN32)
  // Tests on the PC: "agua.txt" next to the game, the four values of the wet ground, read again twice a second.
  static uint32_t vuelta = 0;
  if (++vuelta % 15 == 0) {
    if (FILE* x = std::fopen("agua.txt", "rb")) {
      float v[4];
      if (std::fscanf(x, "%f %f %f %f", v, v + 1, v + 2, v + 3) == 4) std::copy_n(v, 4, crew_lluvia_agua);
      std::fclose(x);
    }
  }
#endif
  std::copy_n(crew_lluvia_agua, 4, u.agua);
  u.caja[3] = 6.0f;
  const uint32_t dentro = crew_interior_cuadro.load(std::memory_order_relaxed);
  u.vista[0] = dentro && uint32_t(rex::kernel::xboxkrnl::VdSwapCount()) + 1 - dentro <= 3 ? 1.0f : 0.0f;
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
  // The plain blue sky of test 21 was only seen on the console: what the game had for a sky, once every game hour.
  static int apuntada = -1;
  if (const int hora = int(crew_hora_juego.load(std::memory_order_relaxed) / 3600.0f); hora != apuntada) {
    apuntada = hora;
    const auto real = [e](uint32_t d) { return std::bit_cast<float>(__builtin_bswap32(*reinterpret_cast<const uint32_t*>(e + d))); };
    REXLOG_INFO("[cielo] {} h: weather {:X}, second {:X} at {:.2f}, bad weather {:.2f}; sun {:.2f} {:.2f} {:.2f}, its colour {:.2f} {:.2f} {:.2f}; rain {:.2f}, wet {:.2f}",
                hora, clima, segundo, real(0x6E8), real(0x670), real(0x424), real(0x428), real(0x42C), real(0x510), real(0x514), real(0x518),
                crew_lluvia_gotas.load(std::memory_order_relaxed), crew_lluvia_mojado.load(std::memory_order_relaxed));
  }
  // Places with a roof (garage, dealers, headquarters) and the snow: their weathers. A mission may also force its own.
  bool dentro = clima == kNinguno || clima == 0 || e[0x6D5] != 0;
  for (const uint32_t d : {0x066CD151u, 0x0785249Fu, 0x078649C9u, 0x07871233u, 0x078525D7u, 0x078470C8u, 0x078482FBu,
                           0x0252CEC4u, 0x07876668u, 0x078753EFu}) {
    dentro = dentro || clima == d;
  }
  const float nube =
      lluvia.Avanza(std::chrono::duration<double>(ahora).count(), REXCVAR_GET(thecrew_lluvia), dentro);
  crew_rociada_mojado.store(crew_lluvia_mojado.load(std::memory_order_relaxed), std::memory_order_relaxed);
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
  float tope = float(std::clamp(REXCVAR_GET(thecrew_lluvia_cielo), 0, 100)) / 100.0f;
#if defined(_WIN32)
  // Tests on the PC: a file "lluvia" with that share and the slope of the rain's colour curve, without leaving the game.
  static float prueba[2] = {-1.0f, -1.0f};
  if (static uint32_t n = 0; n++ % 16 == 0) {
    prueba[0] = prueba[1] = -1.0f;
    if (FILE* f = std::fopen("lluvia", "r")) {
      if (std::fscanf(f, "%f %f", &prueba[0], &prueba[1]) < 1) prueba[0] = -1.0f;
      std::fclose(f);
    }
  }
  if (prueba[0] >= 0.0f) tope = prueba[0];
#endif
  *reinterpret_cast<uint32_t*>(e + 0x670) = __builtin_bswap32(std::bit_cast<uint32_t>(nube * tope));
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
                            "\n#define SALPICA " + std::to_string(kSalpicaduras) + "\n#define LENTE " + std::to_string(kLente) + "\n#define CRISTAL " + std::to_string(kCristal) +
                            "\n#define SUBE " + std::to_string(kSube) + "\n";
  const deko::Compilador::Resultado suelo = compilador_.Compilar(false, comun + kFsSuelo);
  const deko::Compilador::Resultado reflejo = compilador_.Compilar(false, comun + kFsReflejo);
  const deko::Compilador::Resultado vs = compilador_.Compilar(true, comun + kVsGotas);
  const deko::Compilador::Resultado fs = compilador_.Compilar(false, comun + kFsGotas);
  const deko::Compilador::Resultado vsl = compilador_.Compilar(true, kVsLimpia), fsl = compilador_.Compilar(false, kFsLimpia);
  if (!vsl.ok || !fsl.ok || !nucleo_.CargarShader(vs_limpia_, vsl.dksh, "wipers (vertex)") ||
      !nucleo_.CargarShader(fs_limpia_, fsl.dksh, "wipers")) {
    REXLOG_ERROR("[deko3d] could not compile the wipers: {} {}", vsl.log, fsl.log);
    return false;
  }
  if (!suelo.ok || !reflejo.ok || !vs.ok || !fs.ok || !nucleo_.CargarShader(fs_lluvia_suelo_, suelo.dksh, "wet ground") ||
      !nucleo_.CargarShader(fs_lluvia_reflejo_, reflejo.dksh, "wet ground's reflections") ||
      !nucleo_.CargarShader(vs_lluvia_, vs.dksh, "rain (vertex)") ||
      !nucleo_.CargarShader(fs_lluvia_, fs.dksh, "rain")) {
    REXLOG_ERROR("[deko3d] could not compile the rain, off: {} {} {} {}", suelo.log, reflejo.log, vs.log, fs.log);
    return false;
  }
  const std::string rocio = std::string(kComun) + "#define ROCIO " + std::to_string(kRocio) + "\n";
  const deko::Compilador::Resultado vsr = compilador_.Compilar(true, rocio + kVsRociada), fsr = compilador_.Compilar(false, rocio + kFsRociada);
  rociada_ = vsr.ok && fsr.ok && nucleo_.CargarShader(vs_rociada_, vsr.dksh, "wheels' spray (vertex)") &&
             nucleo_.CargarShader(fs_rociada_, fsr.dksh, "wheels' spray");
  if (!rociada_) {
    REXLOG_ERROR("[deko3d] could not compile the wheels' spray, off: {} {}", vsr.log, fsr.log);
  }
  lluvia_shaders_ = 1;
  REXLOG_INFO("[deko3d] rain: its shaders compiled in {:.1f} ms", double(deko::AhoraNs() - inicio) / 1e6);
  return true;
}

// `texturas`: read as the engine wrote them (intercambio_rb is only what the game's own fetches undo).
// What both passes share: a whole target without depth, `n` targets blended, the textures and the uniforms.
void RenderDk::PasadaLluvia(const std::array<const ImagenDk*, 4>& destinos, uint32_t n, const DkBlendState* mezclas,
                            uint32_t mascaras, const DkShader* vs, const DkShader* fs,
                            const std::array<const ImagenDk*, 3>& texturas, DkGpuAddr datos, uint32_t vertices,
                            DkGpuAddr bufer, uint32_t bytes) {
  uint32_t vistas[3];
  for (uint32_t i = 0; i < 3; ++i) {
    vistas[i] = VistaDe(*texturas[i], 0x688, 0x688);
  }
  const uint32_t ruido = lluvia_ruido_.viva ? VistaDe(lluvia_ruido_, 0x688, 0x688) : vistas[0];
  DesactivarTiledCache(true);
  DkCmdBuf cmd = nucleo_.comandos();
  dkCmdBufBarrier(cmd, transferencia_sin_barrera_ ? DkBarrier_Full : DkBarrier_Fragments, DkInvalidateFlags_Image);
  DkImageView vista[4];
  const DkImageView* colores[4];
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
  if (bufer) {
    dkCmdBufBindStorageBuffer(cmd, DkStage_Vertex, 0, bufer, bytes);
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
  if (REXCVAR_GET(thecrew_rayos) > 0) {
    CrearShadersRayos();
  }
  if (!lluvia_shaders_ && REXCVAR_GET(thecrew_lluvia)) {
    CrearShadersLluvia();  // now, with the first frame of the world: not while driving, when it starts to rain
  }
  const float mojado = crew_lluvia_mojado.load(std::memory_order_relaxed);
  if (mojado <= 0.004f && crew_lluvia_gotas.load(std::memory_order_relaxed) <= 0.004f && !crew_rayos_hay()) {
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
  if (!ubo || !CrearRuidoLluvia() ||
      (!lluvia_moja_.viva && !CrearImagen(lluvia_moja_, DkImageType_2D, DkImageFormat_RG8_Unorm, b[0]->ancho,
                                          std::min(b[0]->alto, kAltoEscena), 1, 1, DkImageFlags_UsageRender, "wet ground"))) {
    return;
  }
  Datos u = DatosDe(lluvia_camara_, b[0]->ancho, std::min(b[0]->alto, kAltoEscena));
  std::memcpy(ubo.cpu, &u, sizeof(u));
  EmitirCieloPendiente();
  DkBlendState mezclas[4];
  for (DkBlendState& m : mezclas) {
    dkBlendStateDefaults(&m);
    dkBlendStateSetFactors(&m, DkBlendFactor_SrcAlpha, DkBlendFactor_InvSrcAlpha, DkBlendFactor_Zero, DkBlendFactor_One);
  }
  dkBlendStateSetFactors(&mezclas[0], DkBlendFactor_Zero, DkBlendFactor_SrcColor, DkBlendFactor_Zero, DkBlendFactor_One);
  dkBlendStateSetFactors(&mezclas[3], DkBlendFactor_One, DkBlendFactor_Zero, DkBlendFactor_One, DkBlendFactor_Zero);
  PasadaLluvia({b[0], b[1], b[2], &lluvia_moja_}, 4, mezclas, 0x7u | (0x7u << 4) | (0x5u << 8) | (0x3u << 12), &vs_salida_,
               &fs_lluvia_suelo_, {b[1], b[3], b[0]}, ubo.gpu, 3);
  lluvia_moja_lista_ = true;
}

// The drops and the wipers, over the target the tone mapping has just drawn and before it is resolved.
void RenderDk::PintarLluvia(const RegistrosCopia& reg) {
  lluvia_tono_ = false;
  const float refleja = lluvia_moja_lista_ ? float(std::clamp(REXCVAR_GET(thecrew_lluvia_reflejo), 0, 200)) / 100.0f : 0.0f;
  lluvia_moja_lista_ = false;
  const float llueve = crew_lluvia_gotas.load(std::memory_order_relaxed),
              gotas = std::min(llueve, 1.0f) * float(REXCVAR_GET(thecrew_lluvia_gotas)) / 100.0f;
  // The wipers work while it rains, end the sweep they are in and stay at rest until the ground is dry.
  static double fase = 0;
  static uint64_t antes = 0;
  const uint64_t ahora = deko::AhoraNs();
  const double paso = std::min(double(ahora - antes) / 1e9, 0.25);
  antes = ahora;
  if (llueve > 0.25f || fase > 0) {
    fase += paso;
    if (fase >= kCiclo) {
      fase = llueve > 0.25f ? std::fmod(fase, kCiclo) : 0;
    }
  }
  if ((gotas <= 0.004f && crew_lluvia_mojado.load(std::memory_order_relaxed) <= 0.004f) || !lluvia_camara_valida_ ||
      (reg.rb_copy_control & 0x7) || !CrearShadersLluvia()) {
    return;
  }
  const uint32_t info = reg.rb_color_info[0];
  ImagenDk* destino = DestinoColor(info & 0xFFF, (info >> 16) & 0xF, reg.rb_surface_info & 0x3FFF);
  const ImagenDk* fondo = TexturaResuelta(lluvia_base_[3]);
  if (!destino || !fondo || destino->ancho != kAnchoEscena || fondo->ancho != kAnchoEscena || destino->profundidad) {
    return;
  }
  crew::VistaLimpia vista;
  crew::MallaLimpia malla{};
  const bool limpia = crew_limpia_lee(lluvia_camara_.data(), vista, malla);
  crew::Rociada ruedas[crew::kRociadaRuedas];
  const uint32_t mojan = rociada_ ? crew_rociada_lee(lluvia_camara_.data(), ruedas) : 0;
  if (gotas <= 0.004f && !limpia && refleja <= 0.0f && !mojan) {
    return;
  }
  const deko::Subida ubo = Reservar(256, DK_UNIFORM_BUF_ALIGNMENT);
  if (!ubo) {
    return;
  }
  Datos u = DatosDe(lluvia_camara_, destino->ancho, kAltoEscena);
  u.cantidad[2] = gotas, u.cantidad[3] = refleja;
  static float rocio[2] = {0.55f, 1.2f};  // the mist's strength and size
#if defined(_WIN32)
  // Tests on the PC: "rocio.txt" next to the game, those two values.
  static uint32_t vuelta = 0;
  if (mojan && ++vuelta % 8 == 0) {
    if (FILE* x = std::fopen("rocio.txt", "rb")) {
      float v[2];
      if (std::fscanf(x, "%f %f", v, v + 1) == 2) std::copy_n(v, 2, rocio);
      std::fclose(x);
    }
    REXLOG_INFO("[rociada] {} wheels; the nearest at {:.1f} {:.1f} {:.1f}, strength {:.2f}, {:.1f} {:.1f} m/s", mojan, ruedas[0].sitio[0],
                ruedas[0].sitio[1], ruedas[0].sitio[2], ruedas[0].sitio[3], ruedas[0].marcha[0], ruedas[0].marcha[1]);
  }
#endif
  u.vista[3] = rocio[0];
  DatosLimpia l{};
  if (limpia) {
    const auto lleva = [&vista](const float* p, float w, float* sale) {
      for (uint32_t i = 0; i < 3; ++i) {
        sale[i] = vista.m[i][0] * p[0] + vista.m[i][1] * p[1] + vista.m[i][2] * p[2] + vista.m[i][3] * w;
      }
    };
    const double sube = fase < kSube ? fase / kSube : std::max(2.0 - fase / kSube, 0.0);
    const float parte = float(0.5 - 0.5 * std::cos(3.14159265358979 * sube));
    u.vista[1] = float(fase), u.vista[2] = fase > 0 ? float(kCiclo) : 0.0f;
    const float* const n = malla.datos + 24;
    lleva(n, 0.0f, u.cristal);
    for (uint32_t k = 0; k < 3; ++k) {
      float r[3][4] = {{1, 0, 0, 0}, {0, 1, 0, 0}, {0, 0, 1, 0}};
      const float* const d = malla.datos + 12 * k;
      if (k < 2 && d[3] > 0.5f) {
        lleva(d, 1.0f, u.pivote[k]), lleva(d + 4, 0.0f, u.hacia[k]);
        u.pivote[k][3] = d[9], u.hacia[k][3] = d[7];
        // Around the glass's normal, at the pivot (Rodrigues).
        const float a = d[7] * parte, c = std::cos(a), s = std::sin(a), t = 1.0f - c;
        const float g[3][3] = {{c + n[0] * n[0] * t, n[0] * n[1] * t - n[2] * s, n[0] * n[2] * t + n[1] * s},
                               {n[1] * n[0] * t + n[2] * s, c + n[1] * n[1] * t, n[1] * n[2] * t - n[0] * s},
                               {n[2] * n[0] * t - n[1] * s, n[2] * n[1] * t + n[0] * s, c + n[2] * n[2] * t}};
        for (uint32_t i = 0; i < 3; ++i) {
          std::copy_n(g[i], 3, r[i]);
          r[i][3] = d[i] - g[i][0] * d[0] - g[i][1] * d[1] - g[i][2] * d[2];
        }
      }
      for (uint32_t i = 0; i < 3; ++i) {
        for (uint32_t j = 0; j < 4; ++j) {
          l.brazo[3 * k + i][j] = vista.m[i][0] * r[0][j] + vista.m[i][1] * r[1][j] + vista.m[i][2] * r[2][j] +
                                  (j == 3 ? vista.m[i][3] : 0.0f);
        }
      }
    }
    std::copy_n(u.proyeccion, 4, l.proyeccion);
    std::copy_n(u.pantalla, 4, l.pantalla);
    std::copy_n(u.color, 3, l.color);
    l.color[3] = u.vista[0] > 0.5f ? 0.6f : 1.0f;
  }
  u.cristal[3] = rocio[1];
  std::memcpy(ubo.cpu, &u, sizeof(u));
  HacerBorradoPendiente(*destino);
  DkBlendState mezcla;
  dkBlendStateDefaults(&mezcla);
  dkBlendStateSetFactors(&mezcla, DkBlendFactor_SrcAlpha, DkBlendFactor_InvSrcAlpha, DkBlendFactor_Zero, DkBlendFactor_One);
  if (refleja > 0.0f) {
    DkBlendState tapa;
    dkBlendStateDefaults(&tapa);
    dkBlendStateSetFactors(&tapa, DkBlendFactor_One, DkBlendFactor_Zero, DkBlendFactor_One, DkBlendFactor_Zero);
    PasadaLluvia({destino}, 1, &tapa, 0x7u, &vs_salida_, &fs_lluvia_reflejo_, {&lluvia_moja_, fondo, destino}, ubo.gpu, 3);
  }
  if (mojan) {
    const uint32_t bytes = mojan * sizeof(crew::Rociada);
    if (const deko::Subida datos = Reservar(bytes, 256)) {
      for (uint32_t i = 0; i < mojan; ++i) {
        ruedas[i].sitio[3] *= float(std::clamp(REXCVAR_GET(thecrew_rociada), 0, 200)) / 100.0f;
      }
      std::memcpy(datos.cpu, ruedas, bytes);
      PasadaLluvia({destino, nullptr, nullptr}, 1, &mezcla, 0x7u, &vs_rociada_, &fs_rociada_, {fondo, fondo, fondo}, ubo.gpu,
                   mojan * kRocio * 6, datos.gpu, bytes);
    }
  }
  if (gotas > 0.004f) {
    PasadaLluvia({destino, nullptr, nullptr}, 1, &mezcla, 0x7u, &vs_lluvia_, &fs_lluvia_, {fondo, fondo, destino},
                 ubo.gpu, (kGotas + kSalpicaduras + (u.vista[0] < 0.5f ? kLente : u.vista[2] > 0.0f ? kCristal + kEspuma : kCristal)) * 6);
  }
  if (limpia) {
    const uint32_t bytes = malla.cuantos * 8;
    const deko::Subida datos = Reservar(256, DK_UNIFORM_BUF_ALIGNMENT), puntos = Reservar(bytes, 256);
    if (datos && puntos) {
      std::memcpy(datos.cpu, &l, sizeof(l));
      std::memcpy(puntos.cpu, malla.vertices, bytes);
      PasadaLluvia({destino, nullptr, nullptr}, 1, &mezcla, 0x7u, &vs_limpia_, &fs_limpia_, {fondo, fondo, fondo},
                   datos.gpu, malla.cuantos, puntos.gpu, bytes);
    }
  }
}

}  // namespace fh1::nativo
