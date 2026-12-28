// La conduccion de lo que la 360 no tiene: las motos y los Monster Truck de Wild Run.
// La fisica del juego acaba cada paso en 83499608 (r3 el control del coche, f1 el tiempo): le da a Havok la velocidad (+1952) y el giro (+1968) nuevos.
//  - Las motos son para el juego un coche de 40 cm de ancho. Aqui se conducen como una moto: el stick pide una inclinacion, la moto tarda en tomarla y es
//    la inclinacion la que gira. El motor, los frenos, los choques y el suelo siguen siendo los del juego. Con el stick atras y gas se levanta la rueda.
//  - Los Monster y los Drag llevan la fisica del juego; lo que en PC pone el programa esta en pesados.inc.
#include <algorithm>
#include <array>
#include <atomic>
#include <bit>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <mutex>
#include <utility>

#include <rex/cvar.h>
#include <rex/logging.h>

#include "moto.h"
#include "thecrew_init.h"

REXCVAR_DEFINE_BOOL(thecrew_moto_fisica, true, "The Crew", "Las motos se conducen como motos: gira la inclinacion, no las ruedas");
REXCVAR_DEFINE_DOUBLE(thecrew_moto_agarre, 1.45, "The Crew", "Motos: cuanto gira cada grado de inclinacion (1: como una de verdad)");
REXCVAR_DEFINE_DOUBLE(thecrew_moto_embrague, 0.01, "The Crew", "Motos: inercia del embrague, que en la 360 es la de un coche (0,5) y no las deja acelerar");
REXCVAR_DEFINE_DOUBLE(thecrew_moto_patina, 1.0, "The Crew", "Motos: cuanto patina la rueda de atras al acelerar (1: lo que mas agarra; 0: sin limite)");
REXCVAR_DEFINE_DOUBLE(thecrew_monster_inclina, 1.0, "The Crew", "Monster Truck: fuerza con la que el stick levanta o baja el morro (0: nada; 1: como en PC)");
REXCVAR_DEFINE_BOOL(thecrew_drag_ruedines, true, "The Crew", "Drag: al levantar el morro se apoyan en los ruedines de detras, como en PC");
REXCVAR_DEFINE_BOOL(thecrew_manejo_notas, false, "The Crew", "Pruebas: anotar como van las motos y los Monster");

namespace moto {
namespace {
std::mutex g_cierra;
Marcha g_marcha;
std::atomic<uint64_t> g_mando[2]{};  // el estado del mando 1, como lo ve el juego
}  // namespace
Marcha LeeMarcha() {
  std::lock_guard<std::mutex> l(g_cierra);
  return g_marcha;
}
int64_t Ahora() { return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count(); }
}  // namespace moto

namespace {
using moto::Gira, moto::Marcha, moto::V3;
constexpr double kG = 9.81;

float Real(uint8_t* base, uint32_t d) { return std::bit_cast<float>(uint32_t(REX_LOAD_U32(d))); }
void Pon(uint8_t* base, uint32_t d, double f) { REX_STORE_U32(d, std::bit_cast<uint32_t>(float(f))); }
V3 Lee(uint8_t* base, uint32_t d) { return {Real(base, d), Real(base, d + 4), Real(base, d + 8)}; }
void Escribe(uint8_t* base, uint32_t d, const V3& v) { Pon(base, d, v.x), Pon(base, d + 4, v.y), Pon(base, d + 8, v.z); }

enum Clase { kCoche, kMoto, kMonster, kDrag };
bool EsDrag(uint8_t* base, uint32_t veh);
struct Vehiculo {
  uint32_t ctl = 0, veh = 0;
  Clase clase = kCoche;
  double ancho = 0, batalla = 2.7;
};
constexpr uint32_t kRueda = 0x3E0;  // lo que ocupa cada rueda en veh+0x240
Vehiculo Mira(uint8_t* base, uint32_t ctl) {
  const uint32_t x = REX_LOAD_U32(ctl + 624), veh = x ? uint32_t(REX_LOAD_U32(x + 0xDD8)) : 0, ruedas = veh ? uint32_t(REX_LOAD_U32(veh + 0x240)) : 0;
  if (!ruedas) return {};
  // las ruedas: el sitio (+0x60, delante a la derecha y a la izquierda, detras lo mismo) y el radio (+0x280). En el trafico estan a cero
  const V3 a = Lee(base, ruedas + 0x60), b = Lee(base, ruedas + kRueda + 0x60), c = Lee(base, ruedas + 2 * kRueda + 0x60);
  Vehiculo v{ctl, veh, kCoche, std::abs(a.x - b.x), std::clamp(std::abs(a.y - c.y), .9, 8.)};
  if (v.ancho > .15 && v.ancho < .55) v.clase = kMoto;
  else if (Real(base, ruedas + 0x280) > .6 && v.ancho > 2.2) v.clase = kMonster;
  else if (EsDrag(base, veh)) v.clase = kDrag;
  return v;
}
int EnElSuelo(uint8_t* base, uint32_t veh) {
  int n = 0;
  const uint32_t ruedas = REX_LOAD_U32(veh + 0x240);
  for (uint32_t i = 0; i < 4; ++i) n += Real(base, ruedas + i * kRueda + 0x120) > 1.f;  // el peso que lleva
  return n;
}

// Los gatillos y el stick izquierdo del mando 1. El stick, -1..1, sin la holgura del centro
struct Mando { double x = 0, y = 0, gas = 0, freno = 0; };
Mando LeeMando() {
  const uint64_t a = moto::g_mando[0].load(), b = moto::g_mando[1].load();
  Mando m;
  m.freno = double(a >> 8 & 0xFF) / 255, m.gas = double(a & 0xFF) / 255;
  const double x = int16_t(b >> 48) / 32767., y = int16_t(b >> 32) / 32767., r = std::hypot(x, y);
  if (r > .16) {
    const double k = std::min((r - .16) / .8, 1.) / r;
    m.x = std::clamp(x * k, -1., 1.), m.y = std::clamp(y * k, -1., 1.);
  }
  return m;
}

struct Estado {
  uint32_t veh = 0;
  double inclina = 0, ritmo = 0, levanta = 0, sube = 0;   // angulo y lo que cambia por segundo
  double direccion = 0, juego = 0;                        // la del manillar, y la que llevaba el juego en +0xA4
  double sin_stick = 0, fuera = 0;                        // segundos sin tocarlo y en el aire
} g;

// un muelle amortiguado hacia META, a pasos cortos
void Muelle(double& x, double& v, double meta, double w, double z, double dt) {
  for (double t = dt; t > 1e-6; t -= .005) {
    const double h = std::min(t, .005);
    v += (w * w * (meta - x) - 2 * z * w * v) * h, x += v * h;
  }
}

void Conduce(uint8_t* base, const Vehiculo& c, double dt) {
  if (g.veh != c.veh) g = {}, g.veh = c.veh;
  const V3 derecha = Lee(base, c.veh + 0xE0), delante = Lee(base, c.veh + 0xF0), arriba = Lee(base, c.veh + 0x100);
  V3 lineal = Lee(base, c.ctl + 1952), angular = Lee(base, c.ctl + 1968);
  const int suelo = EnElSuelo(base, c.veh);
  const double v = lineal.por(delante), rapidez = std::abs(v), agarre = std::max(REXCVAR_GET(thecrew_moto_agarre), .3);
  const Mando m = LeeMando();
  // sin tocar el stick un rato puede que conduzca el juego (al acabar una carrera): entonces manda su direccion
  g.sin_stick = std::abs(m.x) > .02 ? 0 : g.sin_stick + dt;
  double x = std::copysign(std::pow(std::abs(m.x), 1.35), m.x);
  if (g.sin_stick > 1 && std::abs(g.juego) > .2) x = -std::clamp(g.juego * 1.2, -1., 1.);
  g.fuera = suelo ? 0 : g.fuera + dt;
  const bool volcada = arriba.z < .35;

  // Inclinarse: lo que pide el stick, hasta 43 grados y nunca mas de lo que da un giro de 4 metros de radio
  constexpr double kMaxima = .75, kRadio = 4.;
  double pide = -x * std::min(kMaxima, std::atan(v * v / (agarre * kG * kRadio)));
  pide *= (1 - .3 * m.freno) * (1 - .65 * std::min(std::abs(g.levanta) / .45, 1.));
  if (!suelo || volcada) pide = 0;
  const double rapida = std::clamp((rapidez - 15) / 45, 0., 1.);
  Muelle(g.inclina, g.ritmo, pide, (std::abs(pide) < std::abs(g.inclina) ? 6.2 : 5.2) - 1.7 * rapida, .92, dt);
  g.inclina = std::clamp(g.inclina, -1., 1.);

  // Levantar la rueda: stick atras y gas (hasta unos 160 por hora); o la de atras, stick adelante y freno
  double alza = 0;
  if (suelo && !volcada) {
    if (m.y < -.4 && m.gas > .5 && v > 1.5 && v < 46) alza = .42 + .4 * (-m.y - .4);
    else if (m.y > .45 && m.freno > .6 && v > 5) alza = -.3 * std::min((v - 5) / 5, 1.);
    else if (m.gas > .85 && v > 2 && v < 14) alza = .045;
  } else {
    alza = g.fuera < 1.5 ? g.levanta - .25 * m.y * dt : 0;
  }
  Muelle(g.levanta, g.sube, alza, std::abs(alza) > std::abs(g.levanta) ? 3.6 : 5.5, 1., dt);

  // El giro que da esa inclinacion, y el manillar que le toca
  const double giro = agarre * kG * std::tan(g.inclina) / std::max(rapidez, .8) * (v < -.3 ? -1 : 1);
  const double lleva = std::clamp(giro, -v * v - 1.2, v * v + 1.2);
  g.direccion += (std::atan2(c.batalla * lleva, std::max(rapidez, 1.)) - g.direccion) * (1 - std::exp(-dt * 12));
  if (suelo && !volcada) {
    // la marcha gira con la moto, y lo que resbala de lado se frena con la goma
    lineal = Gira(lineal, arriba, lleva * dt);
    lineal = lineal - derecha * (lineal.por(derecha) * (1 - std::exp(-dt * 7)));
    angular = arriba * lleva + derecha * angular.por(derecha) + delante * (angular.por(delante) * std::exp(-dt * 9));
    Escribe(base, c.ctl + 1952, lineal);
    Escribe(base, c.ctl + 1968, angular);
  } else if (!volcada) {
    // en el aire no se retuerce
    angular = angular * std::exp(-dt * 1.5);
    Escribe(base, c.ctl + 1968, angular);
  }
  // El equilibrio: el chasis no se tumba ni trepa por los muros (lo que se ve inclinar es solo el dibujo). Mas alla de lo que da una cuesta, vuelve solo
  {
    const double sobra = [](double z, double tope) { return std::abs(z) > tope ? z - std::copysign(tope, z) : 0.; }(derecha.z, .3);
    const double morro = [](double z, double tope) { return std::abs(z) > tope ? z - std::copysign(tope, z) : 0.; }(delante.z, .62);
    if (sobra || morro || arriba.z < .3) {
      double rueda = arriba.z < 0 ? std::copysign(6., derecha.z) : 11 * sobra, cae = arriba.z < 0 ? 0 : -9 * morro;
      const double r0 = angular.por(delante), c0 = angular.por(derecha);
      if (sobra * r0 > 0) rueda = std::copysign(std::max(std::abs(rueda), std::abs(r0)), rueda);
      if (morro * c0 < 0) cae = std::copysign(std::max(std::abs(cae), std::abs(c0)), cae);
      if (sobra || arriba.z < .3) angular = angular + delante * (rueda - r0);
      if (morro) angular = angular + derecha * (cae - c0);
      Escribe(base, c.ctl + 1968, angular);
    }
  }
  Marcha n;
  n.inclina = g.inclina, n.levanta = g.levanta, n.direccion = g.direccion, n.velocidad = v, n.gas = m.gas, n.freno = m.freno, n.giro = lleva, n.derecha = derecha, n.delante = delante, n.arriba = arriba, n.cuando = moto::Ahora();
  {
    std::lock_guard<std::mutex> l(moto::g_cierra);
    moto::g_marcha = n;
  }
  if (static uint32_t k = 0; REXCVAR_GET(thecrew_manejo_notas) && ++k % 15 == 0)
    REXLOG_INFO("[moto] {:.0f} km/h, stick {:.2f} {:.2f}, inclinada {:.2f} de {:.2f}, gira {:.2f}, levanta {:.2f}, {} ruedas, dt {:.4f}", v * 3.6, m.x, m.y, g.inclina, pide, lleva, g.levanta, suelo, dt);
}

// Lo que va del motor al suelo. El embrague de la 360 pesa como el de un coche (0,5, y la moto entera 0,06): no la deja acelerar. Y la rueda no pasa de lo que
// mas agarra: al patinar del todo, la ayuda de traccion le quita el par y, con el eje bloqueado de las motos, se quedaba girando sola sin empujar nunca mas
void Traccion(uint8_t* base, const Vehiculo& c) {
  const uint32_t embrague = REX_LOAD_U32(c.veh + 0x22C), ejes = REX_LOAD_U32(c.veh + 0x238);
  if (embrague && Real(base, embrague + 0xB8) > .4f) Pon(base, embrague + 0xB8, REXCVAR_GET(thecrew_moto_embrague));
  const uint32_t trasero = ejes ? ejes + 0x170 : 0, gomas = trasero ? uint32_t(REX_LOAD_U32(trasero + 0xA4)) : 0;
  const double patina = REXCVAR_GET(thecrew_moto_patina);
  if (!gomas || patina <= 0) return;
  double tope = 0;
  for (uint32_t i = 0; i < 2; ++i) {
    const uint32_t goma = gomas + i * 0xF60;  // +290 a cuanto pasa el suelo, +10C cuanto ha de resbalar para agarrar mas, +3D8 el radio
    const double v = std::max(Real(base, goma + 0x290), 0.f), radio = Real(base, goma + 0x3D8);
    if (radio > .15) tope = std::max(tope, (v * (1 + patina * Real(base, goma + 0x10C)) + 3 * std::max(1 - v / 15, 0.)) / radio);
  }
  if (!(tope > 0) || Real(base, trasero + 0xD8) <= tope) return;
  Pon(base, trasero + 0x50, tope);
  for (uint32_t i = 0; i < 2; ++i) Pon(base, trasero + 0xD8 + 4 * i, tope), Pon(base, trasero + 0xE0 + 4 * i, tope), Pon(base, gomas + i * 0xF60 + 0x220, tope);
}

// Al aparecer, el juego deja el coche a la altura de uno normal. Con ruedas de 1,4 m queda medio metro metido en el suelo y el muelle lo tiraba 35 m hacia arriba (en la
// sede no paraba de rebotar, fuera del taller). Un coche que no se mueve sube despacio
void Posa(uint8_t* base, const Vehiculo& c) {
  const V3 v = Lee(base, c.ctl + 1952);
  if (v.z < 1.2 || std::hypot(v.x, v.y) > 1.5 || !EnElSuelo(base, c.veh)) return;
  Pon(base, c.ctl + 1952 + 8, 1.2);
  Escribe(base, c.ctl + 1968, Lee(base, c.ctl + 1968) * .5);
}

#include "pesados.inc"
#include "ensayo.inc"
}  // namespace

// El estado del mando 1 (como lo da XInput, en big endian): gatillos en +6 y +7, stick izquierdo en +8
void MotoMando(const uint8_t* e) {
#if defined(_WIN32)
  ensayo::Mando(const_cast<uint8_t*>(e));
#endif
  uint64_t a = 0, b = 0;
  for (int i = 0; i < 8; ++i) a = a << 8 | e[i], b = b << 8 | e[8 + i];
  moto::g_mando[0].store(a), moto::g_mando[1].store(b);
}

extern "C" REX_FUNC(__imp__sub_83499608);
extern "C" REX_FUNC(sub_83499608) {
  const uint32_t ctl = ctx.r3.u32;
  const double dt = ctx.f1.f64;
  if (static uint32_t n = 0; REXCVAR_GET(thecrew_manejo_notas) && ++n % 200 < 3) {
    const Vehiculo c = Mira(base, ctl);
    REXLOG_INFO("[manejo] {:08X} clase {} ancho {:.2f} batalla {:.2f} dt {:.4f} {:.4f}", ctl, int(c.clase), c.ancho, c.batalla, dt, ctx.f2.f64);
  }
  if (static uint32_t n = 0; REXCVAR_GET(thecrew_manejo_notas) && ++n % 6 == 0) {
    const Vehiculo c = Mira(base, ctl);
    const V3 v = c.veh ? Lee(base, ctl + 1952) : V3{}, delante = c.veh ? Lee(base, c.veh + 0xF0) : V3{}, derecha = c.veh ? Lee(base, c.veh + 0xE0) : V3{};
    if (c.clase == kCoche && v.largo() > 1) {
      const Mando m = LeeMando();
      REXLOG_INFO("[coche] {:08X} {:.0f} km/h, gas {:.2f} freno {:.2f} stick {:.2f}, volante {:.2f}, gira {:.2f}, deriva {:.0f} grados, {} ruedas", ctl, v.largo() * 3.6, m.gas, m.freno, m.x, Real(base, c.veh + 0xA4),
                  Lee(base, ctl + 1968).por(Lee(base, c.veh + 0x100)), std::atan2(v.por(derecha), std::abs(v.por(delante))) * 57.3, EnElSuelo(base, c.veh));
    }
  }
#if defined(_WIN32)
  ensayo::Paso(base, Mira(base, ctl), dt);
#endif
  if (const Vehiculo c = Mira(base, ctl); c.clase != kCoche && dt > 0 && dt < .5) {
    if (c.clase == kMoto) Traccion(base, c);
    if (c.clase == kMoto && REXCVAR_GET(thecrew_moto_fisica)) Conduce(base, c, dt);
    if (c.clase == kMonster) Inclina(base, c, dt), Saca(base, c, dt);
    if (c.clase != kCoche) Posa(base, c);
    if (c.clase == kDrag) Apoya(base, c, dt);
  }
  __imp__sub_83499608(ctx, base);
}

// La direccion del juego (+0xA4): la lleva de un paso a otro. A las ruedas de la moto les llega la que le toca a su giro
extern "C" REX_FUNC(__imp__sub_83499ED0);
extern "C" REX_FUNC(sub_83499ED0) {
  const uint32_t ctl = ctx.r3.u32;
  const Vehiculo c = Mira(base, ctl);
  const bool moto = c.clase == kMoto && c.veh == g.veh && REXCVAR_GET(thecrew_moto_fisica);
  if (moto) Pon(base, c.veh + 0xA4, g.juego);
  __imp__sub_83499ED0(ctx, base);
  if (moto) g.juego = Real(base, c.veh + 0xA4), Pon(base, c.veh + 0xA4, std::clamp(g.direccion / .55, -1., 1.));
}

// Las huellas y el polvo de cada rueda, 82461D38(r4 el estado de la rueda: +12 donde pisa, +48 y +49 si marca; r6 la matriz del coche): el juego deja dos
// rodadas a 18 cm de la moto. Se pasan las dos al centro y solo marca una
extern "C" REX_FUNC(__imp__sub_82461D38);
extern "C" REX_FUNC(sub_82461D38) {
  const uint32_t rueda = ctx.r4.u32, matriz = ctx.r6.u32;
  static std::array<std::pair<uint32_t, V3>, 8> corrida;  // lo que se movio la vez anterior: el juego mira cuanto avanza
  auto& c = corrida[rueda / 176 % corrida.size()];
  if (c.first == rueda) Escribe(base, rueda + 12, Lee(base, rueda + 12) - c.second);
  __imp__sub_82461D38(ctx, base);
  c.first = 0;
  const V3 derecha = Lee(base, matriz), sitio = Lee(base, rueda + 12);
  const double x = (sitio - Lee(base, matriz + 48)).por(derecha);
  if (std::abs(x) < .08 || std::abs(x) > .28 || !REXCVAR_GET(thecrew_moto_fisica)) return;
  c = {rueda, derecha * -x};
  Escribe(base, rueda + 12, sitio + c.second);
  if (x < 0) REX_STORE_U8(rueda + 48, 0), REX_STORE_U8(rueda + 49, 0);
}
