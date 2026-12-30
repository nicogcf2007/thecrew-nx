// Vista desde dentro del coche. El juego la trae (CameraInterior, la numero 6 del gestor de camaras) pero en la 360 el boton
// de cambiar de camara se la salta a proposito. Aqui entra en la vuelta como una mas.
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <iterator>
#include <cstdio>
#include <string>

#include <fmt/format.h>

#include <rex/cvar.h>
#include <rex/kernel/xboxkrnl/video.h>
#include <rex/logging.h>

#include "moto.h"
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
REXCVAR_DEFINE_DOUBLE(thecrew_interior_abajo, 0.055, "The Crew", "Vista interior: metros que baja la cabeza en el Mustang GT 2011 y el Shelby GT500 2013 (los demas coches, como el juego)");
REXCVAR_DEFINE_DOUBLE(thecrew_interior_velocidad, 0.0, "The Crew", "Vista interior: cuanto se acerca al volante con la velocidad (0: nada; 1: como el juego)");
REXCVAR_DEFINE_BOOL(thecrew_nitro_wildrun, true, "The Crew", "Las motos y las preparaciones Monster, Drift y Drag tienen nitro");
REXCVAR_DEFINE_DOUBLE(thecrew_interior_tirones, 0.25, "The Crew", "Vista interior: cuanto se levanta al acelerar, al frenar y con el nitro (0: nada; 1: como el juego)");
REXCVAR_DEFINE_DOUBLE(thecrew_moto_alabeo, 0.72, "The Crew", "Vista desde la moto: cuanto se inclina la cabeza con ella (0: nada; 1: lo mismo)");
REXCVAR_DEFINE_DOUBLE(thecrew_moto_cabeceo, 0.8, "The Crew", "Vista desde la moto: cuanto se levanta la cabeza en un caballito (0: nada; 1: lo mismo)");
namespace {
// Los 5,5 cm se midieron en el Mustang GT de 2011. En los demas coches tapan la carretera: van como en el juego, salvo los que tienen aqui su medida.
// Se conocen por lo que su ficha levanta los ojos (adelante y arriba, en metros)
struct Asiento { float adelante, arriba, baja; };
constexpr Asiento kAsientos[] = {{.15f, .88f, 1.f}, {.13f, .87f, 1.f}};  // Mustang GT 2011 y Shelby GT500 2013: el mismo interior
float Baja(float y, float z) {
  for (const Asiento& a : kAsientos)
    if (std::fabs(y - a.adelante) < .002f && std::fabs(z - a.arriba) < .002f) return a.baja * float(REXCVAR_GET(thecrew_interior_abajo));
  return 0.f;
}
void Sienta(uint8_t* base, uint32_t c) {
  static uint32_t camara = 0;
  static float suyo[2]{}, puesto[2]{};  // adelante y arriba: lo del juego y lo que queda
  const float ahora[2] = {Real(base, c + 0x40C), Real(base, c + 0x410)};
  if (camara != c || ahora[0] != puesto[0] || ahora[1] != puesto[1]) camara = c, suyo[0] = ahora[0], suyo[1] = ahora[1];
  float baja = Baja(suyo[0], suyo[1]);
#if defined(_WIN32)
  static float s_prueba = 1e9f;  // pruebas: "asiento" con los metros que baja, sin salir del juego
  static uint32_t s_n = 0;
  if (REXCVAR_GET(thecrew_camara_notas)) {
    if (++s_n % 16 == 0) {
      s_prueba = 1e9f;
      if (FILE* f = std::fopen("asiento", "r")) {
        if (std::fscanf(f, "%f", &s_prueba) != 1) s_prueba = 1e9f;
        std::fclose(f);
      }
    }
    if (s_prueba < 1.f) baja = s_prueba;
  }
#endif
  const float quiere[2] = {suyo[0] - float(REXCVAR_GET(thecrew_interior_atras)), suyo[1] - baja};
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
  static float s_asiento = 0;  // al cambiar de coche, siempre
  const float asiento = Real(base, c + 0x3D8) + Real(base, c + 0x3DC) * 8 + Real(base, c + 0x3E0) * 64 + Real(base, c + 0x40C) * 512;
  if (antes == modo && asiento == s_asiento && ++n % 60) return;
  s_asiento = asiento;
  auto f = [&](uint32_t d) { return Real(base, c + d); };
  REXLOG_INFO("[camara] asiento {:.3f} {:.3f} {:.3f}", f(0x3D8), f(0x3DC), f(0x3E0));
  REXLOG_INFO("[camara] interior {:08X} modo {} suya {} | giro {:.3f} -> {:.3f} | campo {:.3f} base {:.3f} | 33C {:.3f} 344 {:.3f} {:.3f} {:.3f} | 384 {:.3f} {:.3f} {:.3f} | 408 {:.3f} {:.3f} {:.3f} | 414 {:.3f} {:.3f} {:.3f}",
              c, modo, REX_LOAD_U8(c + 0x380), f(0x34), f(0x38), f(0x100), f(4), f(0x33C), f(0x344), f(0x348), f(0x34C), f(0x384), f(0x388), f(0x38C), f(0x408), f(0x40C), f(0x410), f(0x414), f(0x418), f(0x41C));
}
// Donde va sentado quien conduce (r3 camara, r4 vehiculo): el juego lo mide en el esqueleto del conductor y entonces lee de la ficha de camaras cuanto se
// levantan los ojos. El piloto de las motos de Wild Run no tiene esqueleto (es una pieza mas) y se quedaba con lo de fabrica, un metro, a la altura del
// manillar. Sin conductor, el sitio de la ficha es el definitivo.
extern "C" REX_FUNC(sub_82725E90);
extern "C" REX_FUNC(sub_82725B08);
extern "C" REX_FUNC(__imp__sub_82721338);
extern "C" REX_FUNC(sub_82721338) {
  const uint32_t c = ctx.r3.u32, coche = ctx.r4.u32;
  __imp__sub_82721338(ctx, base);
  if (ctx.r3.u32 || !coche || Real(base, c + 0x3D8) != 0.f || Real(base, c + 0x3DC) != 0.f || Real(base, c + 0x3E0) != 0.f) return;
  PPCContext x = ctx;
  x.r3.u64 = coche;
  sub_82725E90(x, base);
  const uint32_t ficha = x.r3.u32;
  if (!ficha) return;
  for (uint32_t i = 0; i < 12; i += 4) Pon(base, c + 0x408 + i, Real(base, ficha + 0x2C + i)), Pon(base, c + 0x344 + i, Real(base, ficha + 0x2C + i));
  x.r4.u64 = c + 0x414;
  sub_82725B08(x, base);
  Pon(base, c + 0x420, Real(base, ficha + 0x60));
}

// Tope de los ojos (r3 camara): 10 cm por debajo de lo mas alto de la carroceria. En una moto eso es el manillar y la cabeza va por encima: sin tope.
extern "C" REX_FUNC(__imp__sub_8270FD10);
extern "C" REX_FUNC(sub_8270FD10) {
  const uint32_t c = ctx.r3.u32;
  if (REX_LOAD_U32(c) == 0x8203E898 && Real(base, c + 0x3D8) == 0.f && Real(base, c + 0x3DC) == 0.f && Real(base, c + 0x3E0) == 0.f) return;
  __imp__sub_8270FD10(ctx, base);
}

// La partida guarda con cada coche el numero de su ficha de camaras (+0x2F8, y el modelo en +0x2E8). Las motos entregadas antes de tener la suya
// (herramientas/pc_moto.py) llevan la del coche del que salieron: se cambia al montarlo.
extern "C" REX_FUNC(__imp__sub_828114A0);
extern "C" REX_FUNC(sub_828114A0) {
  const uint32_t e = ctx.r3.u32;
  if (uint32_t(REX_LOAD_U32(e + 0x2FC)) == 0x7903606 && !uint32_t(REX_LOAD_U32(e + 0x2F8)))
    if (const int i = moto::Cual(REX_LOAD_U32(e + 0x2EC)); i >= 0) REX_STORE_U32(e + 0x2FC, 0x7E10070 + 0x100 * i);
  __imp__sub_828114A0(ctx, base);
}

// El juego deja sin nitro a los coches «de serie» (node+0x9A9 a cero al montar el coche, y el indicador del velocimetro apagado). En PC estas
// preparaciones no lo son, y las motos lo llevan con sus kits, que aqui no se pueden comprar
extern "C" REX_FUNC(__imp__sub_8279A148);
extern "C" REX_FUNC(sub_82842038);  // avisa(quien escucha, aparato del nitro, si o no)
extern "C" REX_FUNC(sub_8279A148) {
  const uint32_t nodo = ctx.r3.u32;
  __imp__sub_8279A148(ctx, base);
  const uint32_t w = REX_LOAD_U32(nodo + 0xF98), c = w ? uint32_t(REX_LOAD_U32(w + 0x4F4)) : 0;  // +0x218 el modelo, +0x228 la especialidad
  if (!REXCVAR_GET(thecrew_nitro_wildrun) || !c || REX_LOAD_U8(nodo + 0x9A9) || uint64_t(REX_LOAD_U64(c + 0x228)) != 0x37568E) return;
  const uint64_t m = REX_LOAD_U64(c + 0x218);
  if (m - 0x7E20000 >= 45 * 16 && moto::Cual(m) < 0) return;  // garaje.cpp: kFamilias
  REX_STORE_U8(nodo + 0x9A9, 1);
  PPCContext x = ctx;
  x.r1.u64 = (ctx.r1.u32 - 0x200) & ~15u;
  x.r3.u64 = uint32_t(REX_LOAD_U32(0x83AFE088)) + 0x28A0, x.r4.u64 = nodo + 0xC10, x.r5.u64 = 1;
  sub_82842038(x, base);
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
  // En la moto los ojos van con ella: se inclinan y se levantan lo mismo que el manillar, pero la cabeza deja el horizonte algo mas derecho
  const moto::Marcha m = moto::LeeMarcha();
  if (!m.cuando || moto::Ahora() - m.cuando > 200 || REX_LOAD_U32(c + 0x10C) == 1) return;
  using moto::V3;
  moto::Dibujo d = moto::LeeDibujo();
  d.levanta = m.levanta, d.inclina = m.inclina;
  const V3 ojos{Real(base, c + 0x344), Real(base, c + 0x348), Real(base, c + 0x34C)};
  V3 q = d.Punto(ojos) - ojos;
  q = m.derecha * q.x + m.delante * q.y + m.arriba * q.z;  // el sitio va en los ejes del mundo
  const double mueve[3] = {q.x, q.y, q.z}, gira[2] = {d.cabeceo + m.levanta * REXCVAR_GET(thecrew_moto_cabeceo), -m.inclina * REXCVAR_GET(thecrew_moto_alabeo)};
  for (uint32_t i = 0; i < 3; ++i) Pon(base, sitio + 4 * i, float(Real(base, sitio + 4 * i) + mueve[i]));
  for (int i = 0; i < 2; ++i) Pon(base, giros[i], float(Real(base, giros[i]) + gira[i]));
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

// Camaras de detras segun el tamano del coche (r3 camara, r4 coche): suma al alto k1 * (alto del coche - el de referencia) y a la distancia k2 * lo mismo
// mas k3 * (largo - el de referencia). En la lejana de casi todos k1 = 1 y k2 = 0: con un Escalade la camara sube medio metro sin echarse atras y el techo
// tapa el parachoques. En los que pasan de la referencia, lo que sobra sube la mitad y ademas aleja la camara: hasta 30 cm, todo; a partir de ahi, la mitad.
// Y a esos no se les acerca por cortos (un Mini Countryman salia sin ruedas)
REXCVAR_DEFINE_DOUBLE(thecrew_camara_altos, 2.6, "The Crew", "Camaras de detras en coches altos: metros que se alejan por cada metro de mas (0: como el juego)");
extern "C" REX_FUNC(__imp__sub_82712128);
extern "C" REX_FUNC(sub_82360FF0);
extern "C" REX_FUNC(sub_8347DFB0);
extern "C" REX_FUNC(sub_82712128) {
  const uint32_t c = ctx.r3.u32;
#if defined(_WIN32)
  if (REXCVAR_GET(thecrew_camara_notas) && ctx.r4.u32 && REX_LOAD_U32(ctx.r4.u32 + 0x4F4)) {  // pruebas: la fisica del coche entera, para buscar datos en ella
    PPCContext x = ctx;
    x.r3 = x.r4;
    sub_82360FF0(x, base);
    const uint32_t g = x.r3.u32 ? REX_LOAD_U32(x.r3.u32 + 0x84) : 0;
    if (g) {
      x.r3.u64 = g;
      sub_8347DFB0(x, base);
      if (FILE* f = std::fopen("fisica.bin", "wb")) std::fwrite(base + x.r3.u32, 1, 0x1000, f), std::fclose(f);
    }
  }
#endif
  __imp__sub_82712128(ctx, base);
  const float aleja = float(REXCVAR_GET(thecrew_camara_altos)), mas = Real(base, c + 0x44C) - Real(base, c + 0x364);
  if (REXCVAR_GET(thecrew_camara_notas) && ctx.r3.u32)
    REXLOG_INFO("[camara] {:08X} alto {:.2f} (ref {:.2f}) largo {:.2f} (ref {:.2f}) k {:.2f} {:.2f} {:.2f} -> alto {:.2f} atras {:.2f}", c, Real(base, c + 0x44C), Real(base, c + 0x364),
                Real(base, c + 0x450), Real(base, c + 0x360), Real(base, c + 0x368), Real(base, c + 0x36C), Real(base, c + 0x370), Real(base, c + 0x458), Real(base, c + 0x454));
  if (!ctx.r3.u32 || aleja <= 0.f || mas <= 0.f || mas > 1.3f) return;
  if (Real(base, c + 0x368) > .5f) Pon(base, c + 0x458, Real(base, c + 0x458) - .5f * mas);
  const float corto = Real(base, c + 0x370) * (Real(base, c + 0x450) - Real(base, c + 0x360));
  Pon(base, c + 0x454, Real(base, c + 0x454) - std::min(corto, 0.f) * std::min(mas * 10.f, 1.f) + aleja * (std::min(mas, .3f) + .5f * std::max(mas - .3f, 0.f)));
}
