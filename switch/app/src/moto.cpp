// Las motos de Wild Run (herramientas/pc_moto.py) son para el juego coches de 40 cm de ancho: no se inclinan y su horquilla no gira. Aqui, al colocar cada
// pieza para dibujarla, se inclina el conjunto lo que pide la curva y se gira la direccion. La fisica y la camara siguen siendo las del coche.
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <iterator>

#include <rex/cvar.h>
#include <rex/kernel/xboxkrnl/video.h>
#include <rex/logging.h>

#include "thecrew_init.h"

REXCVAR_DEFINE_DOUBLE(thecrew_moto_inclina, 1.0, "The Crew", "Cuanto se inclina la moto en las curvas (0: nada; 1: lo que pide la velocidad)");
REXCVAR_DEFINE_BOOL(thecrew_moto_notas, false, "The Crew", "Pruebas: anotar lo que se inclina y gira la moto");

extern std::atomic<uint32_t> crew_interior_cuadro;  // camara.cpp

namespace {
struct V3 {
  double x = 0, y = 0, z = 0;
  V3 operator+(const V3& o) const { return {x + o.x, y + o.y, z + o.z}; }
  V3 operator-(const V3& o) const { return {x - o.x, y - o.y, z - o.z}; }
  V3 operator*(double k) const { return {x * k, y * k, z * k}; }
  double por(const V3& o) const { return x * o.x + y * o.y + z * o.z; }
  V3 cruz(const V3& o) const { return {y * o.z - z * o.y, z * o.x - x * o.z, x * o.y - y * o.x}; }
  double largo() const { return std::sqrt(por(*this)); }
};
V3 Gira(const V3& v, const V3& eje, double a) {
  const double c = std::cos(a), s = std::sin(a);
  return v * c + eje.cruz(v) * s + eje * (eje.por(v) * (1 - c));
}

// Las fichas son las de pc_moto.py: 256 numeros por moto. Medidas en metros desde el centro del coche: x a la derecha, y hacia delante, z hacia arriba
constexpr uint32_t kPrimera = 0x7E10000, kRuedas = 0x50, kPiezas = 0xE0;
enum { kBastidor, kFaro, kGuardabarros, kPiloto, kBasculante, kDeposito, kRetrovisores, kManillar, kHorquilla, kMotor, kAsiento, kDiscoD, kDiscoT, kCuantas };
struct Medidas {
  double lanzamiento;  // de la direccion, en radianes
  V3 buje;             // el centro de la rueda de delante
  double radio;        // de las ruedas
  bool fija;           // el faro y los retrovisores van en el carenado y no giran con el manillar
};
constexpr Medidas kMotos[] = {  // lo imprime pc_moto.py
    {0.419, {0, 0.755, 0.109}, 0.312, false},
    {0.436, {0, 0.725, 0.109}, 0.315, true},
    {0.448, {0, 0.741, 0.138}, 0.332, false},
    {0.506, {0, 0.781, 0.114}, 0.304, false},
    {0.416, {0, 0.723, 0.109}, 0.310, true},
    {0.487, {0, 0.790, 0.105}, 0.315, false},
    {0.437, {0, 0.745, 0.103}, 0.305, false},
    {0.422, {0, 0.759, 0.138}, 0.321, false},
    {0.419, {0, 0.721, 0.105}, 0.309, true},
    {0.502, {0, 0.762, 0.141}, 0.332, false},
    {0.413, {0, 0.718, 0.105}, 0.305, false},
    {0.403, {0, 0.716, 0.122}, 0.320, true},
    {0.506, {0, 0.866, 0.130}, 0.323, false},
    {0.456, {0, 0.751, 0.105}, 0.303, false},
    {0.493, {0, 0.715, 0.109}, 0.315, true},
    {0.416, {0, 0.723, 0.109}, 0.310, true},
};
constexpr double kSuelo = .215;                     // el suelo por debajo del centro
constexpr double kCubo = .18;                       // el juego pone las ruedas a 18 cm del centro y su malla va corrida otro tanto
constexpr double kGiro = .35, kGiroMaximo = .15;    // lo que gira el manillar de lo que giran las ruedas (las manos del piloto no se mueven)
constexpr double kInclinacion = .8, kTarda = .2;    // como mucho, en radianes; y lo que tarda, en segundos

struct Moto {
  V3 sitio, derecha{1, 0, 0}, delante{0, 1, 0}, arriba{0, 0, 1};
  double inclina = 0, gira = 0;                     // hacia la izquierda, en radianes
  std::chrono::steady_clock::time_point cuando{};
} g_motos[std::size(kMotos)];

bool Direccion(uint32_t pieza, bool fija) {
  return pieza == kGuardabarros || pieza == kDiscoD || pieza == kHorquilla || pieza == kManillar || (!fija && (pieza == kFaro || pieza == kRetrovisores));
}

bool Interior() {
  const uint32_t dentro = crew_interior_cuadro.load();
  return dentro && uint32_t(rex::kernel::xboxkrnl::VdSwapCount()) + 1 - dentro <= 3;
}

void Mide(Moto& moto, const V3& p, const V3& derecha, const V3& delante, const V3& arriba) {
  const auto ahora = std::chrono::steady_clock::now();
  const double dt = std::chrono::duration<double>(ahora - moto.cuando).count();
  const V3 paso = p - moto.sitio;
  if (dt < .002) return;
  if (dt > .7 || paso.largo() > 90 * dt + 2) {
    moto.inclina = 0;
  } else if (paso.largo() > 0) {  // sin moverse nada: el juego esta en pausa
    const double v = paso.por(delante) / dt, giro = moto.delante.cruz(delante).z / dt;
    const double pide = std::clamp(std::atan(v * giro / 9.81) * REXCVAR_GET(thecrew_moto_inclina), -kInclinacion, kInclinacion);
    moto.inclina += (pide - moto.inclina) * (1 - std::exp(-dt / kTarda));
    if (REXCVAR_GET(thecrew_moto_notas))
      REXLOG_INFO("[moto] {:.0f} km/h, gira {:.2f} rad/s, pide {:.2f}, inclinada {:.2f}, manillar {:.2f}", v * 3.6, giro, pide, moto.inclina, moto.gira);
  }
  moto.sitio = p, moto.derecha = derecha, moto.delante = delante, moto.arriba = arriba, moto.cuando = ahora;
}
}  // namespace

// Coloca(pieza, giro, sitio): +0x14 la ficha de la pieza; r4, derecha, delante, arriba y sitio (cuatro reales cada uno); r5, el sitio en parte entera y resto
extern "C" REX_FUNC(__cuerpo__sub_827F1980);
extern "C" REX_FUNC(__imp__sub_827F1980) {
  const uint32_t ficha = REX_LOAD_U32(ctx.r3.u32 + 0x14) - kPrimera, cual = ficha >> 8, pieza = (ficha & 0xFF) - kPiezas;
  if (cual >= std::size(kMotos)) [[likely]] return __cuerpo__sub_827F1980(ctx, base);
  const bool rueda = (ficha & 0xFF) - kRuedas < 8u;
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
  auto rota = [&](const V3& centro, const V3& alrededor, double a) {
    for (V3& e : eje) e = Gira(e, alrededor, a);
    p = centro + Gira(p - centro, alrededor, a);
  };
  if (!rueda && pieza == kBastidor) Mide(moto, p, eje[0], eje[1], eje[2]);
  if (rueda) {
    // de cada par se ve la primera. La malla gira alrededor del buje que no se ve, a 18 cm: se lleva al centro de la moto
    const bool delante = (ficha & 2) == 0;
    p = p - moto.derecha * kCubo;
    if (delante) {
      const double lado = eje[0].por(moto.derecha) < 0 ? -1 : 1, a = std::atan2(lado * eje[0].por(moto.delante), lado * eje[0].por(moto.derecha));
      if (!(ficha & 1)) moto.gira = std::clamp(a * kGiro, -kGiroMaximo, kGiroMaximo);
      rota(p, moto.arriba, -a);
      rota(p, moto.delante * direccion.y + moto.arriba * direccion.z, moto.gira);
    }
    rota(p - moto.arriba * medidas.radio, moto.delante, -moto.inclina);
    p = p + eje[0] * (kCubo / std::max(eje[0].largo(), 1e-3));
  } else {
    const V3 derecha = eje[0], delante = eje[1], arriba = eje[2];
    const V3 suelo = p - arriba * kSuelo;
    if (Direccion(pieza, medidas.fija)) rota(p + delante * buje.y + arriba * buje.z, delante * direccion.y + arriba * direccion.z, moto.gira);
    rota(suelo, delante, -moto.inclina);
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
  const V3 entero{std::trunc(p.x), std::trunc(p.y), std::trunc(p.z)};
  for (uint32_t i = 0; i < 3; ++i) pon(d + 16 * i, eje[i], 0.f);
  pon(d + 48, p, 1.f), pon(d + 64, entero, 0.f), pon(d + 80, p - entero, 0.f);
  ctx.r1.u64 = d, ctx.r4.u64 = d, ctx.r5.u64 = d + 64;
  __cuerpo__sub_827F1980(ctx, base);
  ctx.r1.u64 = pila;
}
extern "C" REX_FUNC(sub_827F1980) { __imp__sub_827F1980(ctx, base); }
