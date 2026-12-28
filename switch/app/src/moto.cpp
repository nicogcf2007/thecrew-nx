// Las motos de Wild Run (herramientas/pc_moto.py) son para el juego coches de 40 cm de ancho: no se inclinan y su horquilla no gira. Aqui, al colocar cada
// pieza para dibujarla, se inclina el conjunto lo que pide la curva y se gira la direccion. La fisica y la camara siguen siendo las del coche.
#include <algorithm>
#include <atomic>
#include <bit>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <iterator>

#include <rex/cvar.h>
#include <rex/kernel/xboxkrnl/video.h>
#include <rex/logging.h>

#include "moto.h"
#include "thecrew_init.h"

REXCVAR_DEFINE_DOUBLE(thecrew_moto_inclina, 1.0, "The Crew", "Cuanto se inclina la moto en las curvas (0: nada; 1: lo que pide la velocidad)");
REXCVAR_DEFINE_INT32(thecrew_tablero_espera_ms, 250, "The Crew", "En primera persona, lo que se espera como mucho a que se dibujen las peliculas del cuadro anterior (el juego: 30)");
REXCVAR_DEFINE_DOUBLE(thecrew_moto_tablero, .004, "The Crew", "Lo que se adelanta el tablero digital de la moto hacia el piloto, en metros (pegado a la pantalla se mezcla con ella)");
REXCVAR_DEFINE_BOOL(thecrew_moto_notas, false, "The Crew", "Pruebas: anotar lo que se inclina y gira la moto");

extern std::atomic<uint32_t> crew_interior_cuadro;  // camara.cpp

namespace {
using moto::Gira, moto::V3;

// Las fichas son las de pc_moto.py: 256 numeros por moto. Medidas en metros desde el centro del coche: x a la derecha, y hacia delante, z hacia arriba
constexpr uint32_t kPrimera = 0x7E10000, kRuedas = 0x50, kPiezas = 0xE0;
enum { kBastidor, kFaro, kGuardabarros, kPiloto, kBasculante, kDeposito, kRetrovisores, kManillar, kHorquilla, kMotor, kAsiento, kDiscoD, kDiscoT, kCuantas, kSinMalla = kCuantas };
struct Medidas {
  double lanzamiento;  // de la direccion, en radianes
  V3 buje;             // el centro de la rueda de delante
  double radio;        // de las ruedas
  bool fija;           // el faro y los retrovisores van en el carenado y no giran con el manillar
  uint32_t lleva;      // la pieza en la que va el tablero digital
  V3 tablero;          // y donde
};
constexpr Medidas kMotos[] = {  // lo imprime pc_moto.py
    {0.419, {0, 0.755, 0.109}, 0.312, false, kFaro, {0, 0.509, 0.823}},
    {0.436, {0, 0.725, 0.109}, 0.315, true, kFaro, {0.059, 0.542, 0.784}},
    {0.448, {0, 0.741, 0.138}, 0.332, false, kManillar, {0, 0.361, 0.991}},
    {0.506, {0, 0.781, 0.114}, 0.304, false, kManillar, {0, 0.319, 0.733}},
    {0.416, {0, 0.723, 0.109}, 0.310, true, kBastidor, {0.032, 0.579, 0.772}},
    {0.487, {0, 0.790, 0.105}, 0.315, false, kManillar, {0, 0.314, 0.857}},
    {0.437, {0, 0.745, 0.103}, 0.305, false, kManillar, {0.041, 0.423, 0.894}},
    {0.422, {0, 0.759, 0.138}, 0.321, false, kFaro, {0.018, 0.497, 0.964}},
    {0.419, {0, 0.721, 0.105}, 0.309, true, kFaro, {0, 0.635, 0.715}},
    {0.502, {0, 0.762, 0.141}, 0.332, false, kCuantas, {}},
    {0.413, {0, 0.718, 0.105}, 0.305, false, kFaro, {0, 0.386, 0.821}},
    {0.403, {0, 0.716, 0.122}, 0.320, true, kBastidor, {0, 0.59, 0.804}},
    {0.506, {0, 0.866, 0.130}, 0.323, false, kBastidor, {0, 0.184, 0.792}},
    {0.456, {0, 0.751, 0.105}, 0.303, false, kFaro, {0, 0.419, 0.928}},
    {0.493, {0, 0.715, 0.109}, 0.315, true, kCuantas, {}},
    {0.416, {0, 0.723, 0.109}, 0.310, true, kBastidor, {0.032, 0.579, 0.772}},
};
constexpr double kSuelo = .215;                     // el suelo por debajo del centro
constexpr double kCubo = .18;                       // el juego pone las ruedas a 18 cm del centro y su malla va corrida otro tanto
constexpr double kGiroMaximo = .15;                 // lo que gira el manillar como mucho (las manos del piloto no se mueven)
constexpr double kInclinacion = .8, kTarda = .2;    // como mucho, en radianes; y lo que tarda, en segundos

struct Moto {
  V3 sitio, derecha{1, 0, 0}, delante{0, 1, 0}, arriba{0, 0, 1};
  V3 frente{0, 1, 0};                               // como delante, pero segun las ruedas
  V3 puesta{0, 0, 1};                               // hacia arriba, ya inclinada
  double inclina = 0, gira = 0, levanta = 0;        // hacia la izquierda y con el morro arriba, en radianes
  double rapidez = 0;                               // m/s
  std::chrono::steady_clock::time_point cuando{};
} g_motos[std::size(kMotos)];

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

// Lo que se inclina lo dice la conduccion (manejo.cpp); sin ella (una moto parada en un taller), lo que pide la curva que hace
void Mide(Moto& moto, const V3& p, const V3& derecha, const V3& delante, const V3& arriba) {
  const auto ahora = std::chrono::steady_clock::now();
  const double dt = std::chrono::duration<double>(ahora - moto.cuando).count();
  const V3 paso = p - moto.sitio;
  if (dt < .002) return;
  const moto::Marcha m = moto::LeeMarcha();
  const double k = REXCVAR_GET(thecrew_moto_inclina);
  if (m.cuando && moto::Ahora() - m.cuando < 300) {
    moto.inclina = m.inclina * k, moto.levanta = m.levanta * k;
    moto.gira = std::clamp(m.direccion, -kGiroMaximo, kGiroMaximo);
  } else if (dt > .7 || paso.largo() > 90 * dt + 2) {
    moto.inclina = moto.levanta = moto.gira = 0;
  } else if (paso.largo() > 0) {  // sin moverse nada: el juego esta en pausa
    const double v = paso.por(delante) / dt, giro = moto.delante.cruz(delante).z / dt;
    const double pide = std::clamp(std::atan(v * giro / 9.81) * k, -kInclinacion, kInclinacion);
    moto.inclina += (pide - moto.inclina) * (1 - std::exp(-dt / kTarda)), moto.levanta = moto.gira = 0;
  }
  if (REXCVAR_GET(thecrew_moto_notas)) REXLOG_INFO("[moto] cuadro {} {} dt {:.3f} paso {:.3f} inclinada {:.2f}, levantada {:.2f}, manillar {:.2f}", uint32_t(rex::kernel::xboxkrnl::VdSwapCount()), int(&moto - g_motos), dt, paso.largo(), moto.inclina, moto.levanta, moto.gira);
  moto.rapidez = dt < .7 ? std::min(paso.largo() / dt, 120.) : 0;
  moto.sitio = p, moto.derecha = derecha, moto.delante = moto.frente = delante, moto.arriba = arriba, moto.cuando = ahora;
}
}  // namespace

// Coloca(pieza, giro, sitio): +0x14 la ficha de la pieza; r4, derecha, delante, arriba y sitio (cuatro reales cada uno); r5, el sitio en parte entera y resto
extern "C" REX_FUNC(__cuerpo__sub_827F1980);
extern "C" REX_FUNC(__imp__sub_827F1980) {
  uint32_t ficha = REX_LOAD_U32(ctx.r3.u32 + 0x14) - kPrimera, cual = ficha >> 8;
  bool tablero = false;
  if (cual >= std::size(kMotos)) [[likely]] {
    if (ficha + kPrimera - kTableros >= 0x20000 || !EsTablero(ficha + kPrimera)) [[likely]] return __cuerpo__sub_827F1980(ctx, base);
    auto real = [&](uint32_t d) { return double(std::bit_cast<float>(REX_LOAD_U32(ctx.r5.u32 + d))); };
    cual = DeQuien(real(0) + real(16), real(4) + real(20));
    if (cual >= std::size(kMotos)) return __cuerpo__sub_827F1980(ctx, base);
    tablero = true, ficha = kPiezas + kMotos[cual].lleva;
  }
  const uint32_t pieza = (ficha & 0xFF) - kPiezas;
  const bool rueda = (ficha & 0xFF) - kRuedas < 8u;
  if (pieza == kSinMalla) {
    // la pieza del piloto no se mueve: se mueven sus huesos
    const Moto& m = g_motos[cual];
    const double l = kMotos[cual].lanzamiento;
    moto::Colocada c{m.sitio, kMotos[cual].buje, {0, -std::sin(l), std::cos(l)}, m.inclina, m.levanta, m.gira, kSuelo};
    V3 z;
    double* const e[] = {&z.x, &z.y, &z.z};
    for (uint32_t i = 0; i < 3; ++i) *e[i] = std::bit_cast<float>(REX_LOAD_U32(ctx.r4.u32 + 32 + 4 * i));
    c.inclinada = z.por(m.arriba) < z.por(m.puesta), c.dentro = Interior();
    moto::MueveAlPiloto(ctx, base, ctx.r3.u32, cual, c);
    return __cuerpo__sub_827F1980(ctx, base);
  }
  if ((!rueda && pieza >= kCuantas) || REXCVAR_GET(thecrew_moto_inclina) <= 0) return __cuerpo__sub_827F1980(ctx, base);
  const Medidas& medidas = kMotos[cual];
  const V3 direccion{0, -std::sin(medidas.lanzamiento), std::cos(medidas.lanzamiento)}, &buje = medidas.buje;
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
  V3 eje[3] = {lee(giro), lee(giro + 16), lee(giro + 32)}, p = lee(sitio) + lee(sitio + 16);
  const V3 antes = p;
  const V3 sitio0 = tablero ? p - moto.derecha * medidas.tablero.x - moto.delante * medidas.tablero.y - moto.arriba * medidas.tablero.z : p;  // el centro de la moto: todas las piezas van colocadas desde el
  auto rota = [&](const V3& centro, const V3& alrededor, double a) {
    for (V3& e : eje) e = Gira(e, alrededor, a);
    p = centro + Gira(p - centro, alrededor, a);
  };
  // primero se levanta, alrededor de donde pisa la rueda que se queda en el suelo, y luego se inclina todo sobre la linea del suelo
  auto ladea = [&](const V3& centro, const V3& derecha, const V3& delante, const V3& arriba) {
    const V3 suelo = centro - arriba * kSuelo;
    rota(suelo + delante * (moto.levanta >= 0 ? -buje.y : buje.y), derecha, moto.levanta);
    rota(suelo, delante, -moto.inclina);
  };
  if (!rueda && !tablero && pieza == kBastidor) Mide(moto, p, eje[0], eje[1], eje[2]);
  if (rueda) {
    // de cada par se ve la primera. La malla gira alrededor del buje que no se ve, a 18 cm: se lleva al centro de la moto.
    // Las ruedas llegan antes que el bastidor, primero las de detras: su eje dice hacia donde mira la moto en este cuadro
    const bool delante = (ficha & 2) == 0;
    if (!delante) {
      const V3 d = eje[0] * ((eje[0].por(moto.derecha) < 0 ? -1 : 1) / std::max(eje[0].largo(), 1e-3));
      if (d.por(moto.derecha) > .5) moto.derecha = d, moto.frente = moto.arriba.cruz(d);
    }
    p = p - moto.derecha * kCubo;
    if (delante) {
      const double lado = eje[0].por(moto.derecha) < 0 ? -1 : 1, a = std::atan2(lado * eje[0].por(moto.frente), lado * eje[0].por(moto.derecha));
      rota(p, moto.arriba, -a);
      rota(p, moto.frente * direccion.y + moto.arriba * direccion.z, moto.gira);
    }
    ladea(p - moto.frente * (delante ? buje.y : -buje.y) + moto.arriba * (kSuelo - medidas.radio), moto.derecha, moto.frente, moto.arriba);
    p = p + eje[0] * (kCubo / std::max(eje[0].largo(), 1e-3));
  } else {
    const V3 derecha = tablero ? moto.derecha : eje[0], delante = tablero ? moto.delante : eje[1], arriba = tablero ? moto.arriba : eje[2];
    if (Direccion(pieza, medidas.fija)) rota(sitio0 + delante * buje.y + arriba * buje.z, delante * direccion.y + arriba * direccion.z, moto.gira);
    // las demas piezas cuelgan del bastidor y llegan ya inclinadas con el (inclinarlas otra vez las tumbaba el doble que a las ruedas)
    if (tablero) p = p + (arriba - delante) * (REXCVAR_GET(thecrew_moto_tablero) * .7071);
    // las que no tienen tablero digital llevan uno prestado: sin el, el juego no pone la pieza del piloto
    if (tablero && medidas.lleva == kCuantas)
      for (V3& e : eje) e = e * 1e-3;
    if (tablero || pieza == kBastidor || arriba.por(moto.arriba) >= arriba.por(moto.puesta)) ladea(sitio0, derecha, delante, arriba);
    if (pieza == kBastidor && !tablero) moto.puesta = eje[2];
    // El asiento lleva encima al piloto: desde sus ojos solo taparia el manillar
    if (pieza == kAsiento && Interior())
      for (V3& e : eje) e = e * 1e-3;
  }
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
// espera(suceso, ms) -> 1 si llego. Si no llega dos veces seguidas (cargando no se dibuja), vuelve a los 30 ms del juego
extern "C" REX_FUNC(__imp__sub_8397D708);
extern "C" REX_FUNC(sub_8397D708) {
  static int tarde = 0;
  const bool larga = ctx.r3.u32 == 0x83BD5CBC && Interior();
  if (larga && tarde < 2) ctx.r4.u64 = std::max(REXCVAR_GET(thecrew_tablero_espera_ms), 30);
  __imp__sub_8397D708(ctx, base);
  if (larga) tarde = (ctx.r3.u32 & 0xFF) ? 0 : tarde + 1;
}
