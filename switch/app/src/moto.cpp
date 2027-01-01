// Las motos de Wild Run (herramientas/pc_moto.py) son para el juego coches de 40 cm de ancho: no se inclinan y su horquilla no gira. Aqui, al colocar cada
// pieza para dibujarla, se inclina el conjunto lo que pide la curva y se gira la direccion. La fisica y la camara siguen siendo las del coche.
#include <algorithm>
#include <atomic>
#include <bit>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <iterator>
#include <mutex>

#if defined(_WIN32)
#include <windows.h>
#endif

#include <rex/cvar.h>
#include <rex/kernel/xboxkrnl/video.h>
#include <rex/logging.h>

#include "limpia.h"
#include "moto.h"
#include "thecrew_init.h"

REXCVAR_DEFINE_DOUBLE(thecrew_moto_inclina, 1.0, "The Crew", "Cuanto se inclina la moto en las curvas (0: nada; 1: lo que pide la velocidad)");
REXCVAR_DEFINE_INT32(thecrew_tablero_espera_ms, 500, "The Crew", "En primera persona, lo que se espera como mucho a que se dibujen las peliculas del cuadro anterior (el juego: 30)");
REXCVAR_DEFINE_DOUBLE(thecrew_moto_tablero, .006, "The Crew", "Lo que se adelanta el tablero digital de la moto hacia el piloto, en metros (con menos de 5 mm, el de la S1000RR se hunde a medias en su reloj)");
REXCVAR_DEFINE_BOOL(thecrew_moto_notas, false, "The Crew", "Pruebas: anotar lo que se inclina y gira la moto");

extern std::atomic<uint32_t> crew_interior_cuadro;  // camara.cpp

namespace {
using moto::Gira, moto::V3;

// Las fichas son las de pc_moto.py: 256 numeros por moto. Medidas en metros desde el centro del coche: x a la derecha, y hacia delante, z hacia arriba
constexpr uint32_t kPrimera = 0x7E10000, kRuedas = 0x50, kPiezas = 0xE0;
enum { kBastidor, kFaro, kGuardabarros, kPiloto, kBasculante, kDeposito, kRetrovisores, kManillar, kHorquilla, kMotor, kAsiento, kDiscoD, kDiscoT, kCuantas, kSinMalla = kCuantas };
struct Medidas {
  double lanzamiento;  // de la direccion, en radianes
  V3 buje, trasero;    // el centro de la rueda de delante y el de la de detras
  V3 pivote;           // de donde cuelga el basculante
  double radio[2];     // de las ruedas
  bool fija;           // el faro y los retrovisores van en el carenado y no giran con el manillar
  uint32_t lleva;      // la pieza en la que va el tablero digital
  V3 tablero;          // y donde
};
constexpr Medidas kMotos[] = {  // lo imprime pc_moto.py
    {0.419, {0, 0.755, 0.109}, {0, -0.755, 0.128}, {0, -0.208, 0.207}, {0.303, 0.320}, false, kFaro, {0, 0.509, 0.823}},
    {0.436, {0, 0.725, 0.110}, {0, -0.725, 0.135}, {0, -0.151, 0.230}, {0.303, 0.329}, true, kFaro, {0.059, 0.542, 0.784}},
    {0.448, {0, 0.741, 0.138}, {0, -0.741, 0.138}, {0, -0.161, 0.276}, {0.330, 0.333}, false, kManillar, {0, 0.361, 0.991}},
    {0.506, {0, 0.781, 0.114}, {0, -0.781, 0.107}, {0, -0.296, 0.129}, {0.301, 0.307}, false, kManillar, {0, 0.319, 0.733}},
    {0.416, {0, 0.723, 0.109}, {0, -0.723, 0.125}, {0, -0.129, 0.238}, {0.303, 0.318}, true, kBastidor, {0.032, 0.579, 0.772}},
    {0.487, {0, 0.790, 0.105}, {0, -0.790, 0.138}, {0, -0.168, 0.206}, {0.303, 0.326}, false, kManillar, {0, 0.314, 0.857}},
    {0.437, {0, 0.745, 0.103}, {0, -0.745, 0.119}, {0, -0.150, 0.185}, {0.300, 0.309}, false, kManillar, {0.041, 0.423, 0.894}},
    {0.422, {0, 0.759, 0.138}, {0, -0.759, 0.118}, {0, -0.161, 0.259}, {0.331, 0.312}, false, kFaro, {0.018, 0.497, 0.964}},
    {0.419, {0, 0.721, 0.105}, {0, -0.721, 0.126}, {0, -0.183, 0.189}, {0.294, 0.324}, true, kFaro, {0, 0.635, 0.715}},
    {0.502, {0, 0.762, 0.140}, {0, -0.762, 0.135}, {0, -0.191, 0.284}, {0.330, 0.333}, false, kCuantas, {}},
    {0.413, {0, 0.718, 0.105}, {0, -0.718, 0.119}, {0, -0.148, 0.213}, {0.300, 0.311}, false, kFaro, {0, 0.386, 0.821}},
    {0.403, {0, 0.716, 0.121}, {0, -0.716, 0.131}, {0, -0.149, 0.236}, {0.306, 0.333}, true, kBastidor, {0, 0.59, 0.804}},
    {0.506, {0, 0.866, 0.130}, {0, -0.866, 0.130}, {0, -0.372, 0.132}, {0.311, 0.335}, false, kBastidor, {0, 0.184, 0.792}},
    {0.456, {0, 0.751, 0.106}, {0, -0.751, 0.115}, {0, -0.199, 0.216}, {0.291, 0.317}, false, kFaro, {0, 0.419, 0.928}},
    {0.493, {0, 0.715, 0.109}, {0, -0.715, 0.135}, {0, -0.207, 0.185}, {0.298, 0.333}, true, kCuantas, {}},
    {0.416, {0, 0.723, 0.109}, {0, -0.723, 0.125}, {0, -0.129, 0.238}, {0.303, 0.318}, true, kBastidor, {0.032, 0.579, 0.772}},
};
constexpr double kCubo = .18;                       // el juego pone las ruedas a 18 cm del centro
constexpr double kGiroMaximo = .15;                 // lo que gira el manillar como mucho; derrapando, el doble
constexpr double kRedonda = .075;                   // el redondeo de la goma
constexpr double kRecorre = .35, kRecorrido = .025; // cuanto de la suspension del juego se ve, y como mucho (m)
constexpr double kInclinacion = .8, kTarda = .2;    // como mucho, en radianes; y lo que tarda, en segundos

struct Moto {
  V3 sitio, derecha{1, 0, 0}, delante{0, 1, 0}, arriba{0, 0, 1};  // donde la pone el juego
  V3 guia[3]{{1, 0, 0}, {0, 1, 0}, {0, 0, 1}};      // lo mismo; si las ruedas llegan antes que el bastidor, girado con ellas
  V3 puesta[2]{{0, 1, 0}, {0, 0, 1}};               // delante y arriba, ya dibujada
  moto::Dibujo dibujo;
  double gira = 0;                                  // el manillar, en radianes
  double rapidez = 0;                               // m/s
  std::chrono::steady_clock::time_point cuando{};
  // el cuadro que se esta dibujando: que ha llegado ya (las ruedas, los bits 0 a 7; el bastidor, el 8), y donde
  uint32_t vistas = 0;
  std::chrono::steady_clock::time_point ultima{};
  V3 ruedas[8];
  double mide[2]{}, hunde[2]{};                     // lo que ha subido cada rueda respecto a su sitio en la moto: en este cuadro y en el anterior, que es con lo que se dibuja
  V3 bujes[2];                                      // donde se dibujan en la moto: delante y detras
  double basculante = 0;                            // y lo que gira el basculante
} g_motos[std::size(kMotos)];
std::mutex g_cierra;
moto::Dibujo g_dibujo;

bool Direccion(uint32_t pieza, bool fija) {
  return pieza == kGuardabarros || pieza == kDiscoD || pieza == kHorquilla || pieza == kManillar || (!fija && (pieza == kFaro || pieza == kRetrovisores));
}

// El tablero digital no es una pieza de la moto: cuelga de una sin malla (la del interior de los coches) y su ficha es la de PC
constexpr uint32_t kTableros = 0x7930000;
bool EsTablero(uint32_t f) {
  constexpr uint32_t k[] = {0x7939DED, 0x793A2DA, 0x793A117, 0x794184B, 0x7941743, 0x79415D0, 0x7941926, 0x7942E85, 0x7942AD7, 0x794AF4C, 0x794C26D, 0x794C26E};
  return std::find(std::begin(k), std::end(k), f) != std::end(k);
}
uint32_t DeQuien(double x, double y) {  // la moto que se ha colocado hace nada en ese sitio
  const auto ahora = std::chrono::steady_clock::now();
  uint32_t cual = ~0u;
  double cerca = 1;  // hasta 3 m, y lo que haya podido correr desde entonces: en un cuadro largo a 200 km/h son mas de 5
  for (uint32_t i = 0; i < std::size(kMotos); ++i) {
    const Moto& m = g_motos[i];
    const double dt = std::chrono::duration<double>(ahora - m.cuando).count(), lejos = (m.sitio - V3{x, y, m.sitio.z}).largo() / (3 + 1.5 * m.rapidez * dt);
    if (dt < .7 && lejos < cerca) cerca = lejos, cual = i;
  }
  return cual;
}

bool Interior() {
  const uint32_t dentro = crew_interior_cuadro.load();
  return dentro && uint32_t(rex::kernel::xboxkrnl::VdSwapCount()) + 1 - dentro <= 3;
}

// Las ruedas suben y bajan con la suspension del coche, y la horquilla y el basculante de la moto no iban con ellas. Ahora las ruedas se dibujan en su sitio de la
// moto y es el bastidor el que se coloca (alto y cabeceo) para que queden donde el juego las tiene; de lo que se mueve la suspension se ve una parte
void Suspende(Moto& moto, const Medidas& medidas) {
  double v[2];
  for (int k = 0; k < 2; ++k) moto.hunde[k] = moto.mide[k], v[k] = std::clamp(moto.hunde[k] * kRecorre, -kRecorrido, kRecorrido);
  moto.basculante = -v[1] / std::max(medidas.pivote.y - medidas.trasero.y, .3);
  moto.bujes[0] = medidas.buje + V3{0, -std::tan(medidas.lanzamiento), 1} * v[0];
  moto.bujes[1] = medidas.pivote + Gira(medidas.trasero - medidas.pivote, {1, 0, 0}, moto.basculante);
  const double a = medidas.buje.z + moto.hunde[0] - moto.bujes[0].z, b = medidas.trasero.z + moto.hunde[1] - moto.bujes[1].z;
  moto::Dibujo& d = moto.dibujo;
  d.cabeceo = std::atan2(a - b, medidas.buje.y - medidas.trasero.y), d.alto = (a + b) / 2;
  d.delantera = d.Nivela(moto.bujes[0]), d.trasera = d.Nivela(moto.bujes[1]);
  d.linea = (d.delantera.z - medidas.radio[0] + d.trasera.z - medidas.radio[1]) / 2 + kRedonda;
}

// Al llegar una rueda o el bastidor. Lo que se inclina lo dice la conduccion (manejo.cpp), y se lee una vez por cuadro: si entre la goma y la llanta cambiaba lo
// levantada que va la moto, se separaban. Un cuadro nuevo empieza al volver a llegar una pieza o tras un hueco
void Cuadro(Moto& moto, const Medidas& medidas, uint32_t pieza) {
  const auto ahora = std::chrono::steady_clock::now();
  if (moto.vistas >> pieza & 1 || ahora - moto.ultima > std::chrono::milliseconds(8)) {
    moto.vistas = 0;
    const moto::Marcha m = moto::LeeMarcha();
    if (m.cuando && moto::Ahora() - m.cuando < 300) {
      const double k = REXCVAR_GET(thecrew_moto_inclina), tope = kGiroMaximo * (1 + std::min(std::abs(m.deriva) / .25, 1.));
      moto.dibujo.inclina = m.inclina * k, moto.dibujo.levanta = m.levanta * k, moto.gira = std::clamp(m.direccion, -tope, tope);
    }
    Suspende(moto, medidas);
  }
  moto.vistas |= 1u << pieza, moto.ultima = ahora;
}
void MideRuedas(Moto& moto, const Medidas& medidas) {
  if (!(moto.vistas >> 8 & 1)) return;
  for (int k = 0; k < 2; ++k) {
    double z = 0;
    int n = 0;
    for (int i : {2 * k, 2 * k + 4})  // la llanta y la goma, a los dos lados
      if ((moto.vistas >> i & 3) == 3) z += (moto.ruedas[i] + moto.ruedas[i + 1] - moto.sitio * 2).por(moto.arriba) / 2, ++n;
    if (n) moto.mide[k] = std::clamp(z / n - (k ? medidas.trasero : medidas.buje).z, -.15, .15);
  }
}

// Al llegar el bastidor. Sin la conduccion (una moto parada en un taller), se inclina lo que pide la curva que hace
void Mide(Moto& moto, const V3& p, const V3& derecha, const V3& delante, const V3& arriba) {
  const auto ahora = std::chrono::steady_clock::now();
  const double dt = std::chrono::duration<double>(ahora - moto.cuando).count();
  const V3 paso = p - moto.sitio;
  const moto::Marcha m = moto::LeeMarcha();
  if (dt >= .002) {
    if (m.cuando && moto::Ahora() - m.cuando < 300) {
    } else if (dt > .7 || paso.largo() > 90 * dt + 2) {
      moto.dibujo.inclina = moto.dibujo.levanta = moto.gira = 0;
    } else if (paso.largo() > 0) {  // sin moverse nada: el juego esta en pausa
      const double v = paso.por(delante) / dt, giro = moto.delante.cruz(delante).z / dt;
      const double pide = std::clamp(std::atan(v * giro / 9.81) * REXCVAR_GET(thecrew_moto_inclina), -kInclinacion, kInclinacion);
      moto.dibujo.inclina += (pide - moto.dibujo.inclina) * (1 - std::exp(-dt / kTarda)), moto.dibujo.levanta = moto.gira = 0;
    }
    if (REXCVAR_GET(thecrew_moto_notas))
      REXLOG_INFO("[moto] cuadro {} {} dt {:.3f} paso {:.3f} inclinada {:.2f}, levantada {:.2f}, manillar {:.2f}, suspension {:.3f} {:.3f}, corregida {:.3f} rad y {:.3f} m", uint32_t(rex::kernel::xboxkrnl::VdSwapCount()),
                  int(&moto - g_motos), dt, paso.largo(), moto.dibujo.inclina, moto.dibujo.levanta, moto.gira, moto.hunde[0], moto.hunde[1], moto.dibujo.cabeceo, moto.dibujo.alto);
    moto.rapidez = dt < .7 ? std::min(paso.largo() / dt, 120.) : 0, moto.cuando = ahora;
  }
  moto.sitio = p, moto.derecha = moto.guia[0] = derecha, moto.delante = moto.guia[1] = delante, moto.arriba = moto.guia[2] = arriba;
}
#if defined(_WIN32)
// Pruebas: con un archivo "piezas.on" junto al juego, donde llega y donde se dibuja cada pieza queda en "piezas.csv"
FILE* Apunte() {
  static std::mutex m;
  std::lock_guard<std::mutex> l(m);
  static FILE* f = nullptr;
  static uint32_t n = 0;
  if (n++ % 256 == 0) {
    const bool pide = GetFileAttributesA("piezas.on") != INVALID_FILE_ATTRIBUTES;
    if (pide && !f) f = std::fopen("piezas.csv", "w");
    if (!pide && f) std::fclose(f), f = nullptr;
  }
  return f;
}
#endif
}  // namespace
#if defined(_WIN32)
FILE* crew_apunte_piezas() { return Apunte(); }
#endif

moto::Dibujo moto::LeeDibujo() {
  std::lock_guard<std::mutex> l(g_cierra);
  return g_dibujo;
}

// Coloca(pieza, giro, sitio): +0x14 la ficha de la pieza; r4, derecha, delante, arriba y sitio (cuatro reales cada uno); r5, el sitio en parte entera y resto
extern "C" REX_FUNC(__cuerpo__sub_827F1980);
extern "C" REX_FUNC(__imp__sub_827F1980) {
  uint32_t ficha = REX_LOAD_U32(ctx.r3.u32 + 0x14) - kPrimera, cual = ficha >> 8;
  bool tablero = false;
  if (cual >= std::size(kMotos)) [[likely]] {
#if defined(_WIN32)
    if (FILE* f = Apunte()) {
      std::fprintf(f, "%u,%x,%x", uint32_t(rex::kernel::xboxkrnl::VdSwapCount()), ficha + kPrimera, ctx.r3.u32);
      for (uint32_t i = 0; i < 8; ++i) std::fprintf(f, ",%.5f", std::bit_cast<float>(REX_LOAD_U32(ctx.r5.u32 + 4 * i)));
      for (uint32_t i = 0; i < 16; ++i) std::fprintf(f, ",%.6f", std::bit_cast<float>(REX_LOAD_U32(ctx.r4.u32 + 4 * i)));
      std::fputc(10, f);
    }
#endif
    crew_limpia_mira(ficha + kPrimera, base + ctx.r4.u32, base + ctx.r5.u32);
    if (ficha + kPrimera - kTableros >= 0x20000 || !EsTablero(ficha + kPrimera)) [[likely]] return __cuerpo__sub_827F1980(ctx, base);
    auto real = [&](uint32_t d) { return double(std::bit_cast<float>(REX_LOAD_U32(ctx.r5.u32 + d))); };
    cual = DeQuien(real(0) + real(16), real(4) + real(20));
    if (cual >= std::size(kMotos)) return __cuerpo__sub_827F1980(ctx, base);
    tablero = true, ficha = kPiezas + kMotos[cual].lleva;
  }
  const uint32_t pieza = (ficha & 0xFF) - kPiezas, rueda = (ficha & 0xFF) - kRuedas;
  if (rueda >= 8 && pieza >= kCuantas && pieza != kSinMalla) return __cuerpo__sub_827F1980(ctx, base);
  const Medidas& medidas = kMotos[cual];
  const V3 direccion{0, -std::sin(medidas.lanzamiento), std::cos(medidas.lanzamiento)};
  Moto& moto = g_motos[cual];
  auto lee = [&](uint32_t d) {
    V3 v;
    double* c[] = {&v.x, &v.y, &v.z};
    for (uint32_t i = 0; i < 3; ++i) {
      union { uint32_t u; float f; } x{REX_LOAD_U32(d + 4 * i)};
      *c[i] = x.f;
    }
    return v;
  };
  const uint32_t giro = ctx.r4.u32, sitio = ctx.r5.u32;
  V3 eje[3] = {lee(giro), lee(giro + 16), lee(giro + 32)};
  // lo que cuelga del bastidor llega ya dibujado con el, o de pie, como lo tiene el juego
  const auto lejos = [&](const V3& delante, const V3& arriba) { return (eje[1] - delante).largo() + (eje[2] - arriba).largo(); };
  const bool puesta = lejos(moto.puesta[0], moto.puesta[1]) <= lejos(moto.delante, moto.arriba);
  if (pieza == kSinMalla && !tablero) {
    // la pieza del piloto no se mueve: se mueven sus huesos
    moto::MueveAlPiloto(ctx, base, ctx.r3.u32, cual, {moto.sitio, medidas.buje, direccion, moto.gira, moto.dibujo, puesta, Interior()});
    return __cuerpo__sub_827F1980(ctx, base);
  }
  V3 p = lee(sitio) + lee(sitio + 16);
  const V3 antes = p;
#if defined(_WIN32)
  const V3 eje0[3] = {eje[0], eje[1], eje[2]};
#endif
  if (rueda < 8) {
    Cuadro(moto, medidas, rueda);
    const bool detras = rueda & 2;
    moto.ruedas[rueda] = p;
    MideRuedas(moto, medidas);
    V3 centro = moto.sitio, *const g = moto.guia;
    if (!(moto.vistas >> 8 & 1)) {
      // aun no se sabe donde esta el bastidor en este cuadro: el eje de las de detras dice hacia donde mira, y la rueda, donde
      const V3 d = eje[0] * ((eje[0].por(g[0]) < 0 ? -1 : 1) / std::max(eje[0].largo(), 1e-3));
      if (detras && d.por(g[0]) > .5) g[0] = d, g[1] = g[2].cruz(d), g[1] = g[1] * (1 / g[1].largo());
      const V3& b = detras ? medidas.trasero : medidas.buje;
      centro = p - g[0] * (rueda & 1 ? -kCubo : kCubo) - g[1] * b.y - g[2] * (b.z + moto.hunde[detras]);
    }
    // de cada par se ve la primera. Va al centro de la moto, con el eje recto (el juego la gira y la tumba como a la de un coche) y lo que haya rodado
    V3 suyo[3];
    for (int i = 0; i < 3; ++i) suyo[i] = {eje[i].por(g[0]), eje[i].por(g[1]), eje[i].por(g[2])};
    const V3 recto{suyo[0].x < 0 ? -1. : 1., 0, 0}, vuelta = suyo[0].cruz(recto);
    const double seno = vuelta.largo() / std::max(suyo[0].largo(), 1e-3);
    for (V3& e : suyo) {
      if (seno > 1e-6) e = Gira(e, vuelta * (1 / vuelta.largo()), std::asin(std::min(seno, 1.)));
      if (!detras) e = Gira(e, direccion, moto.gira);
      e = moto.dibujo.Eje(e);
    }
    const V3 q = moto.dibujo.Punto(moto.bujes[detras]);
    for (int i = 0; i < 3; ++i) eje[i] = g[0] * suyo[i].x + g[1] * suyo[i].y + g[2] * suyo[i].z;
    p = centro + g[0] * q.x + g[1] * q.y + g[2] * q.z;
  } else {
    const bool bastidor = pieza == kBastidor && !tablero;
    if (bastidor) Cuadro(moto, medidas, 8), Mide(moto, p, eje[0], eje[1], eje[2]), MideRuedas(moto, medidas);
    // sitio y ejes de la pieza en la moto. Todas van colocadas desde el centro, y el tablero, desde el suyo
    const V3 g[3] = {tablero ? moto.derecha : eje[0], tablero ? moto.delante : eje[1], tablero ? moto.arriba : eje[2]};
    V3 q = tablero ? medidas.tablero : V3{}, suyo[3] = {{1, 0, 0}, {0, 1, 0}, {0, 0, 1}};
    const V3 centro = p - g[0] * q.x - g[1] * q.y - g[2] * q.z;
    if (tablero)
      for (int i = 0; i < 3; ++i) suyo[i] = {eje[i].por(g[0]), eje[i].por(g[1]), eje[i].por(g[2])};
    if (Direccion(pieza, medidas.fija)) {
      q = medidas.buje + Gira(q - medidas.buje, direccion, moto.gira);
      for (V3& e : suyo) e = Gira(e, direccion, moto.gira);
    }
    if (pieza == kHorquilla || pieza == kGuardabarros || pieza == kDiscoD) q = q + moto.bujes[0] - medidas.buje;  // la horquilla se encoge con la rueda
    if (pieza == kBasculante) {
      q = medidas.pivote + Gira(q - medidas.pivote, {1, 0, 0}, moto.basculante);
      for (V3& e : suyo) e = Gira(e, {1, 0, 0}, moto.basculante);
    }
    if (tablero) q = q + V3{0, -.7071, .7071} * REXCVAR_GET(thecrew_moto_tablero);
    // La pantalla de la S1000RR (y la de policia) llega hasta debajo de la esfera de las vueltas, y por delante la tapaba (prueba 21): solo lo que asoma a su derecha
    if (tablero && (cual == 4 || cual == 15)) {
      q.x += .019;
      for (V3& e : suyo) e.x *= .66;
    }
    if (tablero || bastidor || !puesta) {
      q = moto.dibujo.Punto(q);
      for (V3& e : suyo) e = moto.dibujo.Eje(e);
    }
    for (int i = 0; i < 3; ++i) eje[i] = g[0] * suyo[i].x + g[1] * suyo[i].y + g[2] * suyo[i].z;
    p = centro + g[0] * q.x + g[1] * q.y + g[2] * q.z;
    if (bastidor) {
      moto.puesta[0] = eje[1], moto.puesta[1] = eje[2];
      std::lock_guard<std::mutex> l(g_cierra);
      g_dibujo = moto.dibujo;
    }
    // Las que no tienen tablero digital llevan uno prestado: sin el, el juego no pone la pieza del piloto. Y el asiento lleva encima al piloto: desde sus ojos solo taparia el manillar
    if ((tablero && medidas.lleva == kCuantas) || (pieza == kAsiento && Interior()))
      for (V3& e : eje) e = e * 1e-3;
  }
#if defined(_WIN32)
  if (FILE* f = Apunte())
    std::fprintf(f, "%u,%x,%x,%.5f,%.5f,%.5f,%.5f,%.5f,%.5f,%.5f,%.5f,%.5f,%.5f,%.5f,%.5f,%.5f,%.5f,%.5f,%.5f,%.5f,%.5f,%.5f,%.5f,%.5f,%.5f,%.5f,%.5f,%.4f,%.4f,%.4f\n", uint32_t(rex::kernel::xboxkrnl::VdSwapCount()), ficha, ctx.r3.u32, antes.x, antes.y, antes.z,
                 eje0[0].x, eje0[0].y, eje0[0].z, eje0[1].x, eje0[1].y, eje0[1].z, eje0[2].x, eje0[2].y, eje0[2].z, p.x, p.y, p.z, eje[0].x, eje[0].y, eje[0].z, eje[1].x, eje[1].y, eje[1].z, eje[2].x, eje[2].y, eje[2].z, moto.dibujo.inclina, moto.dibujo.levanta, moto.gira);
#endif
  // los datos nuevos van en la pila del juego, por debajo de lo que usa
  const uint64_t pila = ctx.r1.u64;
  const uint32_t d = (ctx.r1.u32 - 0x200) & ~15u;
  auto pon = [&](uint32_t a, const V3& v, float w) {
    const float c[] = {float(v.x), float(v.y), float(v.z), w};
    for (uint32_t i = 0; i < 4; ++i) {
      union { float f; uint32_t u; } x{c[i]};
      REX_STORE_U32(a + 4 * i, x.u);
    }
  };
  const V3 entero{std::floor(p.x), std::floor(p.y), std::floor(p.z)};
  for (uint32_t i = 0; i < 3; ++i) pon(d + 16 * i, eje[i], 0.f);
  // el sitio de la matriz es absoluto en unas piezas y corto en otras (el tablero): se le suma lo movido. Absoluto, sus dibujos saltaban de 8 en 8 mm
  pon(d + 48, lee(giro + 48) + (p - antes), 1.f), pon(d + 64, entero, 0.f), pon(d + 80, p - entero, 0.f);
  ctx.r1.u64 = d, ctx.r4.u64 = d, ctx.r5.u64 = d + 64;
  __cuerpo__sub_827F1980(ctx, base);
  ctx.r1.u64 = pila;
}
extern "C" REX_FUNC(sub_827F1980) { __imp__sub_827F1980(ctx, base); }

// Los tableros digitales son peliculas de Flash puestas en el mundo. Se dibujan en otro hilo, y antes de moverlas para el cuadro siguiente el juego espera a que
// ya no hagan falta, pero 30 ms como mucho. Con cuadros mas largos el tablero salia con el sitio del cuadro siguiente: un metro por delante de la moto a 60 km/h.
// espera(suceso, ms) -> 1 si llego. Si no llega dos veces seguidas (cargando no se dibuja), vuelve a los 30 ms del juego, pero lo reintenta cada poco: con cuadros
// de mas de 30 ms no volvia a llegar a tiempo nunca, y el tablero se quedaba para toda la partida saltando por delante de la moto y encima de los relojes
extern "C" REX_FUNC(__imp__sub_8397D708);
extern "C" REX_FUNC(sub_8397D708) {
  static uint32_t tarde = 0;
  const bool larga = ctx.r3.u32 == 0x83BD5CBC && Interior();
  if (larga && tarde % 24 < 2) ctx.r4.u64 = std::max(REXCVAR_GET(thecrew_tablero_espera_ms), 30);
  __imp__sub_8397D708(ctx, base);
  if (!larga) return;
  const bool llego = ctx.r3.u32 & 0xFF;
  tarde = llego ? 0 : tarde + 1;
  static uint32_t n = 0, malas = 0;
  malas += !llego;
  if (++n % 512) return;
  if (malas) REXLOG_INFO("[tablero] {} de las ultimas 512 esperas no llegaron", malas);
  malas = 0;
}
