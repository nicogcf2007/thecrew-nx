// Vista desde dentro del coche. El juego la trae (CameraInterior, la numero 6 del gestor de camaras) pero en la 360 el boton
// de cambiar de camara se la salta a proposito. Aqui entra en la vuelta como una mas.
#include <atomic>
#include <cstdint>
#include <string>

#include <fmt/format.h>

#include <rex/cvar.h>
#include <rex/kernel/xboxkrnl/video.h>
#include <rex/logging.h>

#include "thecrew_init.h"

REXCVAR_DEFINE_BOOL(thecrew_camara_interior, true, "The Crew", "El boton de cambiar de camara pasa tambien por la vista interior");
REXCVAR_DEFINE_BOOL(thecrew_camara_notas, false, "The Crew", "Pruebas: anotar las camaras cada vez que se cambia");

std::atomic<uint32_t> crew_interior_cuadro{0};  // cuadro en que se movio por ultima vez la camara interior (oclusion.cpp)

// SiguienteCamara(gestor, int* cual): +0x48 las 10 camaras, +0x50 la actual, +0x54 a la que se va, +0x5C el numero de la actual.
// Cada camara: +8 activa, +0xFD elegible, +0xC orden. La siguiente es otra con el mismo orden y numero mayor; si no, la de
// orden inmediatamente mayor; si no, la de orden menor.
extern "C" REX_FUNC(sub_8270F468) {
  const uint32_t gestor = ctx.r3.u32, salida = ctx.r4.u32;
  const uint32_t lista = REX_LOAD_U32(gestor + 0x48);
  if (REXCVAR_GET(thecrew_camara_notas)) {
    for (uint32_t i = 0; i < 10; ++i) {
      const uint32_t c = REX_LOAD_U32(lista + 4 * i);
      if (c) REXLOG_INFO("[camara] {}: tabla {:08X} activa {} elegible {} orden {}", i, REX_LOAD_U32(c), REX_LOAD_U8(c + 8), REX_LOAD_U8(c + 0xFD), REX_LOAD_U32(c + 0xC));
    }
  }
  if (!REXCVAR_GET(thecrew_camara_interior)) return __imp__sub_8270F468(ctx, base);
  uint32_t actual = REX_LOAD_U32(gestor + 0x54);
  if (!actual) actual = REX_LOAD_U32(gestor + 0x50);
  const uint32_t orden = actual ? REX_LOAD_U32(actual + 0xC) : 0, numero = REX_LOAD_U32(gestor + 0x5C);
  uint32_t mismo = 0, mayor = 0, menor = 0, orden_mayor = 1000, orden_menor = 1000;
  for (uint32_t i = 1; i < 10; ++i) {
    const uint32_t c = REX_LOAD_U32(lista + 4 * i);
    if (!c || !REX_LOAD_U8(c + 8) || !REX_LOAD_U8(c + 0xFD)) continue;
    const uint32_t o = REX_LOAD_U32(c + 0xC);
    if (!mismo && i > numero && o == orden) mismo = i;
    if (o > orden && o < orden_mayor) mayor = i, orden_mayor = o;
    if (o < orden_menor) menor = i, orden_menor = o;
  }
  const uint32_t cual = mismo ? mismo : mayor ? mayor : menor;
  if (REXCVAR_GET(thecrew_camara_notas)) REXLOG_INFO("[camara] de la {} (orden {}) a la {}", numero, orden, cual);
  if (cual) REX_STORE_U32(salida, cual);
  crew_interior_cuadro = 0;
  ctx.r3.u64 = cual != 0;
}

// Mirar atras desde dentro del coche. El juego pasa al modo 1 (+0x10C) y las demas camaras giran media vuelta, pero en la interior
// esa parte no se termino: solo cambia el campo de vision (+0x100 = +4) y parece un zoom hacia delante. Aqui tambien se gira.
REXCVAR_DEFINE_INT32(thecrew_camara_atras, 1, "The Crew", "Mirar atras en la vista interior: 0 como el juego, 1 gira la cabeza");
namespace {
float Real(uint8_t* base, uint32_t d) {
  union { uint32_t u; float f; } x{REX_LOAD_U32(d)};
  return x.f;
}
void Pon(uint8_t* base, uint32_t d, float f) {
  union { float f; uint32_t u; } x{f};
  REX_STORE_U32(d, x.u);
}
}  // namespace
// Donde van los ojos: +0x3D8 el asiento de este coche mas +0x408 lo que se levantan sobre el (al lado, adelante, arriba: 0, 0,15 y 0,88 m)
// dan +0x344. A eso el juego le suma dos curvas segun la velocidad (+0x32C adelante, +0x324 arriba): 10 cm mas cerca del volante a 70 km/h,
// 22 a 100 y 27 a 300. Parado se ven demasiado los brazos y rapido casi solo el volante. Aqui la distancia es siempre la misma, a medio camino:
// lo que hay a unos 75 km/h.
REXCVAR_DEFINE_DOUBLE(thecrew_interior_atras, -0.05, "The Crew", "Vista interior: metros que se echa atras la cabeza (negativo: hacia el volante; 0: como el juego parado)");
REXCVAR_DEFINE_DOUBLE(thecrew_interior_abajo, 0.055, "The Crew", "Vista interior: metros que baja la cabeza (0: como el juego)");
REXCVAR_DEFINE_DOUBLE(thecrew_interior_velocidad, 0.0, "The Crew", "Vista interior: cuanto se acerca al volante con la velocidad (0: nada; 1: como el juego)");
REXCVAR_DEFINE_DOUBLE(thecrew_interior_tirones, 0.25, "The Crew", "Vista interior: cuanto se levanta al acelerar, al frenar y con el nitro (0: nada; 1: como el juego)");
namespace {
void Sienta(uint8_t* base, uint32_t c) {
  static uint32_t camara = 0;
  static float suyo[2]{}, puesto[2]{};  // adelante y arriba: lo del juego y lo que queda
  const float ahora[2] = {Real(base, c + 0x40C), Real(base, c + 0x410)};
  if (camara != c || ahora[0] != puesto[0] || ahora[1] != puesto[1]) camara = c, suyo[0] = ahora[0], suyo[1] = ahora[1];
  const float quiere[2] = {suyo[0] - float(REXCVAR_GET(thecrew_interior_atras)), suyo[1] - float(REXCVAR_GET(thecrew_interior_abajo))};
  for (int i = 0; i < 2; ++i) {
    if (quiere[i] == ahora[i]) continue;
    Pon(base, c + 0x40C + 4 * i, quiere[i]);
    if (REX_LOAD_U32(c + 0x10C) != 1) Pon(base, c + 0x348 + 4 * i, Real(base, c + 0x348 + 4 * i) + quiere[i] - ahora[i]);  // 1: mirando atras
  }
  puesto[0] = quiere[0], puesto[1] = quiere[1];
}
}  // namespace
extern "C" REX_FUNC(__imp__sub_8270FC80);
extern "C" REX_FUNC(__imp__sub_8271E350);
extern "C" REX_FUNC(sub_8271E350) {
  const uint32_t c = ctx.r3.u32, antes = REX_LOAD_U32(c + 0x10C);
  if (REX_LOAD_U8(c + 0x380)) Sienta(base, c);
  __imp__sub_8271E350(ctx, base);
  const uint32_t modo = REX_LOAD_U32(c + 0x10C);
  if (REX_LOAD_U8(c + 0x380)) crew_interior_cuadro = uint32_t(rex::kernel::xboxkrnl::VdSwapCount()) + 1;
  if (REXCVAR_GET(thecrew_camara_atras) && REX_LOAD_U8(c + 0x380) && (modo == 1 || antes == 1)) {
    const float giro = modo == 1 ? 3.14159265f : 0.f;
    if (modo == 1 || modo == 0) Pon(base, c + 0x38, giro);
    Pon(base, c + 0x34, giro);
    // La cabeza se aparta del asiento hacia el centro del coche: esta funcion del juego lo hace, pero nadie la llamaba
    PPCContext x = ctx;
    x.r3.u64 = c;
    __imp__sub_8270FC80(x, base);
  }
  if (!REXCVAR_GET(thecrew_camara_notas)) return;
  static uint32_t n = 0;
  if (!n) {  // una vez: quien llama, siguiendo la pila del juego
    std::string s;
    for (uint32_t p = REX_LOAD_U32(ctx.r1.u32), i = 0; p && i < 14; ++i, p = REX_LOAD_U32(p)) s += fmt::format(" {:08X}", REX_LOAD_U32(p - 8));
    REXLOG_INFO("[camara] pila {:08X}{}", uint32_t(ctx.lr), s);
  }
  if (antes == modo && ++n % 60) return;
  auto f = [&](uint32_t d) { return Real(base, c + d); };
  REXLOG_INFO("[camara] interior {:08X} modo {} suya {} | giro {:.3f} -> {:.3f} | campo {:.3f} base {:.3f} | 33C {:.3f} 344 {:.3f} {:.3f} {:.3f} | 384 {:.3f} {:.3f} {:.3f} | 408 {:.3f} {:.3f} {:.3f} | 414 {:.3f} {:.3f} {:.3f}",
              c, modo, REX_LOAD_U8(c + 0x380), f(0x34), f(0x38), f(0x100), f(4), f(0x33C), f(0x344), f(0x348), f(0x34C), f(0x384), f(0x388), f(0x38C), f(0x408), f(0x40C), f(0x410), f(0x414), f(0x418), f(0x41C));
}
// Su campo de vision: en el modo 1 vuelve al de base, mas estrecho; con el giro no hace falta
extern "C" REX_FUNC(__imp__sub_82712500);
extern "C" REX_FUNC(sub_82712500) {
  if (!REXCVAR_GET(thecrew_camara_atras)) __imp__sub_82712500(ctx, base);
}

namespace {
bool Interior(uint8_t* base, uint32_t c) { return REX_LOAD_U32(c) == 0x8203E898 && REX_LOAD_U8(c + 0x380); }
#if defined(_WIN32)
void Anota(uint8_t* base, uint32_t c, uint32_t v, uint32_t cabeceo, uint32_t alabeo, uint32_t sitio, float dt);
#endif
}  // namespace
// r9: lo que se mueven los ojos (llega a cero); las curvas de la velocidad. r7: el cabeceo, que con el acelerador a fondo o el nitro sube 12
// grados en 0,2 s y baja en 3 (8270F8C8: +0x4C, +0x50 y +0x54)
extern "C" REX_FUNC(__imp__sub_82716578);
extern "C" REX_FUNC(sub_82716578) {
  const uint32_t c = ctx.r3.u32, sube = ctx.r7.u32, sitio = ctx.r9.u32;
#if defined(_WIN32)
  const uint32_t v = ctx.r4.u32, cabeceo = ctx.r6.u32, alabeo = ctx.r8.u32;
  const float dt = float(ctx.f1.f64);
#endif
  __imp__sub_82716578(ctx, base);
  if (Interior(base, c)) {
    Pon(base, sube, Real(base, sube) * float(REXCVAR_GET(thecrew_interior_tirones)));
    for (uint32_t i = 4; i <= 8; i += 4) Pon(base, sitio + i, Real(base, sitio + i) * float(REXCVAR_GET(thecrew_interior_velocidad)));
  }
#if defined(_WIN32)
  Anota(base, c, v, cabeceo, alabeo, sitio, dt);
#endif
}
// Los demas tirones (cambio de marcha, golpes...). r4 sitio (lo pone), r5 cabeceo y r6 alabeo (les suma), en radianes
extern "C" REX_FUNC(__cuerpo__sub_82718F70);
extern "C" REX_FUNC(__imp__sub_82718F70) {
  const uint32_t c = ctx.r3.u32, sitio = ctx.r4.u32, giros[2] = {ctx.r5.u32, ctx.r6.u32};
  if (!Interior(base, c)) return __cuerpo__sub_82718F70(ctx, base);
  const float antes[2] = {Real(base, giros[0]), Real(base, giros[1])}, k = float(REXCVAR_GET(thecrew_interior_tirones));
  __cuerpo__sub_82718F70(ctx, base);
  for (uint32_t i = 0; i < 12; i += 4) Pon(base, sitio + i, Real(base, sitio + i) * k);
  for (int i = 0; i < 2; ++i) Pon(base, giros[i], antes[i] + (Real(base, giros[i]) - antes[i]) * k);
}
extern "C" REX_FUNC(sub_82718F70) { __imp__sub_82718F70(ctx, base); }

#if defined(_WIN32)
// Pruebas en el PC: con thecrew_camara_notas, "camara.bin" con lo que cambia la camara interior en cada cuadro (temblor)
#include <chrono>
#include <cstdio>
#include <cstring>
#include <mutex>
namespace {
std::mutex g_vuelca;
uint8_t g_foto[0x20 + 0x480 + 0x240];
uint32_t g_foto_n = 0;
}  // namespace
namespace {
void Anota(uint8_t* base, uint32_t c, uint32_t v, uint32_t a, uint32_t b, uint32_t d, float dt) {
  if (!REXCVAR_GET(thecrew_camara_notas)) return;
  std::lock_guard<std::mutex> l(g_vuelca);
  std::memcpy(g_foto, &dt, 4);
  ++g_foto_n;
  std::memcpy(g_foto + 4, &g_foto_n, 4);
  std::memcpy(g_foto + 8, base + a, 4);
  std::memcpy(g_foto + 12, base + b, 4);
  std::memcpy(g_foto + 16, base + d, 12);
  std::memcpy(g_foto + 0x20, base + c, 0x480);
  std::memcpy(g_foto + 0x4A0, base + v, 0x240);
}
}  // namespace
void crew_camara_vuelca(const uint8_t* datos, uint32_t cuadro) {
  if (!REXCVAR_GET(thecrew_camara_notas)) return;
  static FILE* f = std::fopen("camara.bin", "wb");
  if (!f) return;
  const double t = std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
  std::lock_guard<std::mutex> l(g_vuelca);
  std::fwrite(&cuadro, 4, 1, f), std::fwrite(&t, 8, 1, f), std::fwrite(datos, 0x60, 1, f), std::fwrite(g_foto, sizeof g_foto, 1, f);
  if (cuadro % 16 == 0) std::fflush(f);
}
#endif
