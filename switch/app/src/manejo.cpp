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
#include <cstdlib>
#include <cstring>
#include <deque>
#include <mutex>
#include <utility>

#include <rex/cvar.h>
#include <rex/logging.h>

#include "moto.h"
#include "rociada.h"
#include "thecrew_init.h"

REXCVAR_DEFINE_DOUBLE(thecrew_monster_eje, 1.6, "The Crew", "Lo deprisa que suben y bajan, como mucho, las ruedas y los ejes de los Monster Truck respecto al coche, en m/s (0: como los deja el juego)");
REXCVAR_DEFINE_BOOL(thecrew_moto_fisica, true, "The Crew", "Las motos se conducen como motos: gira la inclinacion, no las ruedas");
REXCVAR_DEFINE_DOUBLE(thecrew_moto_agarre, 1.75, "The Crew", "Motos: cuanto gira cada grado de inclinacion (1: como una de verdad)");
REXCVAR_DEFINE_DOUBLE(thecrew_moto_derrape, 1.0, "The Crew", "Motos: cuanto derrapan con el freno de mano, o con gas a fondo y el stick a tope (0: nada; 1: hasta unos 40 grados)");
REXCVAR_DEFINE_DOUBLE(thecrew_moto_pies, 5.0, "The Crew", "Motos: a cuantos km/h va hacia atras el piloto, empujando con los pies (0: marcha atras de motor, como un coche)");
REXCVAR_DEFINE_DOUBLE(thecrew_moto_invertido, .2, "The Crew", "Motos: cuanto se levanta la rueda de atras al frenar a fondo con el stick adelante del todo, en radianes (0: nunca)");
REXCVAR_DEFINE_DOUBLE(thecrew_encarrila, 0.0, "The Crew", "Mantener B (la A de la Switch) recoloca el vehiculo: solo si se pulsa a menos de estos km/h (0: como el juego)");
REXCVAR_DEFINE_DOUBLE(thecrew_moto_endereza, .1, "The Crew", "Motos: cuanto se endereza en una curva al frenar a fondo (0: nada, gira igual que sin freno; .3: gira un tercio menos)");
REXCVAR_DEFINE_DOUBLE(thecrew_moto_morro, 3.0, "The Crew", "Motos: lo que baja el morro como mucho al frenar, en grados respecto al suelo");
REXCVAR_DEFINE_DOUBLE(thecrew_moto_embrague, 0.01, "The Crew", "Motos: inercia del embrague, que en la 360 es la de un coche (0,5) y no las deja acelerar");
REXCVAR_DEFINE_DOUBLE(thecrew_moto_patina, 1.0, "The Crew", "Motos: cuanto patina la rueda de atras al acelerar (1: lo que mas agarra; 0: sin limite)");
REXCVAR_DEFINE_DOUBLE(thecrew_monster_inclina, 1.0, "The Crew", "Monster Truck: fuerza con la que el stick levanta o baja el morro (0: nada; 1: como en PC)");
REXCVAR_DEFINE_BOOL(thecrew_drag_ruedines, true, "The Crew", "Drag: al levantar el morro se apoyan en los ruedines de detras, como en PC");
REXCVAR_DEFINE_DOUBLE(thecrew_drag_ventaja, 1.0, "The Crew", "Drag: cuanto ayudan los neumaticos calientes, la buena salida y el cambio a tiempo (0: nada)");
REXCVAR_DEFINE_BOOL(thecrew_monster_ruedas, true, "The Crew", "Monster Truck: las ruedas chocan con los coches y las paredes, como en PC (vale para los que aparezcan despues)");
REXCVAR_DEFINE_DOUBLE(thecrew_drift_ayuda, 1.0, "The Crew", "Drift: la ayuda que endereza el coche a partir de 10 grados de deriva, como en PC (0: nada)");
REXCVAR_DEFINE_DOUBLE(thecrew_drift_embrague, 0.95, "The Crew", "Drift: inercia del embrague (la ficha de PC; en la 360, 0,5 para todos)");
REXCVAR_DEFINE_BOOL(thecrew_drag_manual, true, "The Crew", "Drag: las marchas las cambia el jugador, como en PC, tambien con el cambio automatico puesto");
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

// Lo que el juego le pide al vehiculo, con los botones ya traducidos (834B6128): +4 gas, +8 freno, +32 freno de mano (X; la Y de la Switch)
uint32_t Ordenes(uint8_t* base, uint32_t ctl) {
  const uint32_t x = REX_LOAD_U32(ctl + 624), o = x ? uint32_t(REX_LOAD_U32(x + 0xDD0)) : 0;
  return o ? o + 0x48 : 0;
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
  double deriva = 0, cruza = 0, llevaba = 0;              // derrapando: lo que mira hacia dentro de por donde va, lo que cambia por segundo y la rapidez del paso anterior
  int abierta = 0;                                        // hacia donde derrapa desde que se piso el freno de mano (1, izquierda): con gas y el stick sigue; 0, no derrapa
  double desliza = 0;                                     // y desde hace cuantos segundos
  bool pisado = false;                                    // el freno de mano, en el paso anterior
  double empuja = 0;                                      // segundos parada con el freno pisado: a las tres decimas, el piloto la lleva hacia atras con los pies
  double camina = 0;                                      // los metros que lleva asi
  uint32_t quieta = 0;                                    // ctl+624 de la moto que va hacia atras con los pies
  double cuesta = 0, peralte = 0;                         // lo que sube el suelo hacia delante y hacia la derecha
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
  const double v = lineal.por(delante), rapidez = std::hypot(v, lineal.por(derecha)), agarre = std::max(REXCVAR_GET(thecrew_moto_agarre), .3);
  const Mando m = LeeMando();
  const uint32_t ordenes = Ordenes(base, c.ctl);
  const bool mano = ordenes && Real(base, ordenes + 32) > .5f;
  // sin tocar el stick un rato puede que conduzca el juego (al acabar una carrera): entonces manda su direccion
  g.sin_stick = std::abs(m.x) > .02 ? 0 : g.sin_stick + dt;
  double x = std::copysign(std::pow(std::abs(m.x), 1.35), m.x);
  if (g.sin_stick > 1 && std::abs(g.juego) > .2) x = -std::clamp(g.juego * 1.2, -1., 1.);
  g.fuera = suelo ? 0 : g.fuera + dt;
  const bool volcada = arriba.z < .35;

  // Inclinarse: lo que pide el stick, hasta 43 grados y nunca mas de lo que da un giro de 4 metros de radio
  constexpr double kMaxima = .75, kRadio = 4.;
  double pide = -x * std::min(kMaxima, std::atan(v * v / (agarre * kG * kRadio)));
  pide *= (1 - std::clamp(REXCVAR_GET(thecrew_moto_endereza), 0., 1.) * m.freno) * (1 - .65 * std::min(std::abs(g.levanta) / .45, 1.));
  if (!suelo || volcada) pide = 0;
  const double rapida = std::clamp((rapidez - 15) / 45, 0., 1.);
  Muelle(g.inclina, g.ritmo, pide, (std::abs(pide) < std::abs(g.inclina) ? 6.2 : 5.2) - 1.7 * rapida, .92, dt);
  g.inclina = std::clamp(g.inclina, -1., 1.);

  // Levantar la rueda: stick atras y gas, a cualquier velocidad, y ya arriba se queda mientras no se suelte uno de los dos; o la de atras, stick adelante y freno
  double alza = 0;
  if (suelo && !volcada) {
    const bool sigue = g.levanta > .2;
    if (m.y < (sigue ? -.25 : -.4) && m.gas > (sigue ? .15 : .5) && v > 1.5) alza = .42 + .4 * std::max(-m.y - .4, -.1);
    else if (m.y > .75 && m.freno > .7 && v > 6) alza = -REXCVAR_GET(thecrew_moto_invertido) * std::min((v - 6) / 6, 1.);
    else if (m.gas > .85 && v > 2 && v < 14) alza = .045;
  } else {
    alza = g.fuera < 1.5 ? g.levanta - .25 * m.y * dt : 0;
  }
  Muelle(g.levanta, g.sube, alza, std::abs(alza) > std::abs(g.levanta) ? 3.6 : 5.5, 1., dt);

  // Derrapar: la moto mira hacia dentro de la curva mas de lo que gira. Un toque al freno de mano con el stick a un lado la cruza hacia ese lado, de 22 a 40 grados segun
  // el stick; al soltarlo, con gas y el stick hacia dentro sigue cruzada (hasta 28), y sin gas o con el stick al centro o al otro lado se endereza. Con gas a fondo y el
  // stick a tope, sin freno de mano, unos 12. En PC (SlipAngle) la goma aguanta 20 o 30 grados, y con el freno de mano, los que sean
  const double lado = -x, derrape = std::max(REXCVAR_GET(thecrew_moto_derrape), 0.), tope = std::min((v - 4) / 5, 1.);
  double quiere = 0;
  if (!suelo || volcada || v < 4 || std::abs(g.levanta) > .15 || (!mano && g.desliza > .4 && std::abs(g.deriva) < .05)) g.abierta = 0;
  else if (mano && ((!g.abierta && !g.pisado) || (std::abs(g.deriva) < .15 && lado * g.abierta < -.3))) g.abierta = std::abs(lado) > .1 ? (lado < 0 ? -1 : 1) : std::abs(g.inclina) > .1 ? (g.inclina < 0 ? -1 : 1) : 0, g.desliza = 0;
  g.pisado = mano;
  if (g.abierta) {
    // No se queda cruzada para siempre: la goma vuelve a agarrar, al segundo y medio con gas y a los dos y medio con el freno de mano (prueba 21: «literal deslizandome de lado»)
    const double queda = std::clamp(1 - (g.desliza - (mano ? 2.5 : 1.5)) / 1.2, 0., 1.);
    const double dentro = std::clamp(lado * g.abierta, -1., 1.);
    g.desliza += dt;
    if (mano) quiere = g.abierta * std::max(.38 + .32 * dentro, 0.) * tope * queda;
    else if (m.gas > .25 && dentro > .1) quiere = g.abierta * (.2 + .3 * dentro) * (.45 + .55 * m.gas) * tope * queda;
  } else if (suelo && !volcada && v > 7 && std::abs(g.levanta) < .15 && m.gas > .9 && std::abs(m.x) > .85) {
    quiere = (lado < 0 ? -1 : 1) * .21 * std::clamp((50 - v) / 15, 0., 1.);
  }
  Muelle(g.deriva, g.cruza, quiere * derrape, std::abs(quiere) > std::abs(g.deriva) ? (mano ? 7 : 5.5) : 3.6, 1., dt);
  g.deriva = std::clamp(g.deriva, -.85, .85);
  if (!suelo || volcada) g.deriva = g.cruza = 0;

  // Hacia atras: una moto no tiene marcha atras. Parada y con el freno pisado, el piloto la empuja con los pies. El juego pondria la marcha atras y daria gas con el gatillo del
  // freno: se le esconde (834B6128, abajo) y se queda en punto muerto, al ralenti
  const double pies = std::max(REXCVAR_GET(thecrew_moto_pies), 0.) / 3.6;
  double atras = 0;
  g.quieta = pies > 0 && suelo && !volcada && m.gas < .1 && v < (g.quieta ? 2. : 1.) ? REX_LOAD_U32(c.ctl + 624) : 0;
  g.empuja = g.quieta && m.freno > .2 ? g.empuja + dt : 0;
  if (g.empuja > .3) atras = pies * std::min(.45 + .55 * m.freno, 1.) * (1 + .25 * std::sin(g.camina * 14)), g.camina += std::max(-v, 0.) * dt;  // a tirones, uno por paso

  // El giro que da esa inclinacion, y el manillar que le toca (derrapando, hacia fuera)
  const double giro = agarre * kG * std::tan(g.inclina) / std::max(rapidez, .8) * (v < -.3 ? -1 : 1);
  const double lleva = std::clamp(giro, -v * v - 1.2, v * v + 1.2);
  g.direccion += (std::atan2(c.batalla * lleva, std::max(rapidez, 1.)) - .8 * g.deriva - g.direccion) * (1 - std::exp(-dt * 12));
  if (suelo && !volcada) {
    // la marcha gira con la moto, y lo que resbala de lado se frena con la goma
    lineal = Gira(lineal, arriba, lleva * dt);
    const double cruzada = rapidez * std::sin(g.deriva), sobra = (lineal.por(derecha) - cruzada) * (1 - std::exp(-dt * (g.deriva ? 12 : 7)));
    lineal = lineal - derecha * sobra;
    if (std::abs(g.deriva) > .05 && m.freno < .1) {
      // la goma cruzada frena, pero no tanto como la rueda bloqueada de un coche: 7,5 m/s cada segundo con el freno de mano, y con gas, segun lo cruzada que va
      const double frena = mano ? 7.5 : 1.5 + 6 * std::abs(std::sin(g.deriva)) + 3 * (1 - m.gas), va = std::hypot(lineal.por(delante), lineal.por(derecha)), minimo = std::min(g.llevaba - frena * dt, 70.);
      if (va < minimo && va > 3) lineal = lineal + (delante * lineal.por(delante) + derecha * lineal.por(derecha)) * (minimo / va - 1);
    }
    double cabecea = angular.por(derecha), rueda = angular.por(delante) * std::exp(-dt * 9);
    // El suelo que pisa, segun lo que se ha encogido cada rueda (delante a la derecha y a la izquierda, y detras): con un eje en el aire no se sabe, y vale lo ultimo
    const double morro = std::asin(std::clamp(delante.z, -1., 1.)), ladeo = std::asin(std::clamp(derecha.z, -1., 1.)), sigue = 1 - std::exp(-dt * 12);
    const uint32_t ruedas = REX_LOAD_U32(c.veh + 0x240);
    double alto[4];
    bool pisa[4];
    for (uint32_t i = 0; i < 4; ++i) alto[i] = Real(base, ruedas + i * kRueda + 0x68), pisa[i] = Real(base, ruedas + i * kRueda + 0x120) > 1.f;
    const bool largo = (pisa[0] || pisa[1]) && (pisa[2] || pisa[3]), ancho = (pisa[0] || pisa[2]) && (pisa[1] || pisa[3]), cruza = std::abs(g.deriva) > .04;
    if (largo) g.cuesta += (morro + (alto[0] + alto[1] - alto[2] - alto[3]) / 2 / c.batalla - g.cuesta) * sigue;
    if (ancho) g.peralte += (ladeo + (alto[0] + alto[2] - alto[1] - alto[3]) / 2 / std::max(c.ancho, .3) - g.peralte) * sigue;
    // La fisica es la de un coche. Al frenar levantaba las ruedas de atras y el morro bajaba 8 grados: con una batalla de 1,5 m el peso se va delante, pero la moto no
    // se clava. Y en las curvas y los derrapes las gomas la tumbaban hacia fuera, hasta 10 grados menos de lo que se inclina
    const double limite = REXCVAR_GET(thecrew_moto_morro) * .01745;
    if (largo || m.freno >= .1 || mano || cruza) {
      const double baja = g.cuesta - morro;  // lo que le queda por bajar, a lo sumo en una decima
      cabecea = std::max(cabecea, (baja - limite) * (baja > limite ? 8 : 10));
    }
    if (ancho || cruza) {
      const double sube = ladeo - g.peralte, tope = limite * .7;
      rueda = std::clamp(rueda, (sube - tope) * (sube > tope ? 8 : 10), (sube + tope) * (sube < -tope ? 8 : 10));
    }
    angular = arriba * (lleva + g.cruza) + derecha * cabecea + delante * rueda;
    if (g.empuja > 0) {
      // si ya rodaba hacia atras mas deprisa (una cuesta, un golpe), la frena con los pies hasta su paso: 4 m/s cada segundo
      const double falta = (-atras - lineal.por(delante)) * (1 - std::exp(-dt * 9));
      lineal = lineal + delante * std::min(falta, 4 * dt + (v > -pies - .5 ? 1. : 0.));
    }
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
  g.llevaba = std::hypot(lineal.por(delante), lineal.por(derecha));
  Marcha n;
  n.deriva = g.deriva, n.inclina = g.inclina, n.levanta = g.levanta, n.direccion = g.direccion, n.velocidad = v, n.gas = m.gas, n.freno = m.freno, n.giro = lleva, n.empuja = atras > 0 ? std::max(-v, 0.) : 0, n.camina = g.camina, n.derecha = derecha, n.delante = delante, n.arriba = arriba, n.cuando = moto::Ahora();
  {
    std::lock_guard<std::mutex> l(moto::g_cierra);
    moto::g_marcha = n;
  }
  if (static uint32_t k = 0; REXCVAR_GET(thecrew_manejo_notas) && ++k % 15 == 0)
    REXLOG_INFO("[moto] {:.0f} km/h, stick {:.2f} {:.2f}, inclinada {:.2f} de {:.2f}, gira {:.2f}, levanta {:.2f}, deriva {:.2f}, {} ruedas, marcha {}, motor {:.0f} de {:.0f}, dt {:.4f}", v * 3.6, m.x, m.y, g.inclina, pide, lleva, g.levanta, g.deriva, suelo, int(REX_LOAD_U32(REX_LOAD_U32(c.veh + 0x230) + 0xA8)) - 1, Real(base, REX_LOAD_U32(c.veh + 0x228) + 0xC0), Real(base, REX_LOAD_U32(c.veh + 0x228) + 0x10C), dt);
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

// El cambio automatico. Si el coche pierde la velocidad de golpe con el gas a fondo, la caja se queda en la marcha larga: el embrague patina, el motor no baja de vueltas y
// nunca reduce (prueba 21: un minuto parado en cuarta, a fondo). La caja es +0x230 y lleva en +0xA8 la marcha: 0 atras, 1 punto muerto, 2 la primera. Casi parado, con
// gas y con las ruedas de atras sin girar tampoco, se pone la que toca, como hace el juego al arrancar (834D50DC)
double Vueltas(uint8_t* base, uint32_t veh) {  // las ruedas de atras, en m/s
  const uint32_t ejes = REX_LOAD_U32(veh + 0x238), gomas = ejes ? uint32_t(REX_LOAD_U32(ejes + 0x170 + 0xA4)) : 0;
  return gomas ? std::abs(Real(base, ejes + 0x170 + 0xD8) * Real(base, gomas + 0x3D8)) : 0;
}
void Reduce(uint8_t* base, const Vehiculo& c, double dt) {
  static struct { uint32_t veh = 0; double lento = 0, plano = 0, motor = 0; } todos[16];
  auto& a = todos[c.veh >> 4 & 15];
  if (a.veh != c.veh) a = {c.veh};
  const uint32_t caja = REX_LOAD_U32(c.veh + 0x230), ordenes = Ordenes(base, c.ctl);
  if (!caja || !ordenes || !REX_LOAD_U8(ordenes + 84)) return;
  const int marcha = int(REX_LOAD_U32(caja + 0xA8));
  const double v = Lee(base, c.ctl + 1952).por(Lee(base, c.veh + 0xF0)), rueda = std::max(std::abs(v), Vueltas(base, c.veh));
  // Y las motos: el motor de algunas (la Panigale) no pasa del 90 % de sus vueltas y la caja no cambia hasta mas arriba: iban siempre en primera, hasta a 300 km/h. Si se
  // queda clavado ahi arriba con gas, se sube una. +0xB0, cuantas tiene, con la de atras y el punto muerto
  if (const uint32_t motor = REX_LOAD_U32(c.veh + 0x228); c.clase == kMoto && motor) {
    const double va = Real(base, motor + 0xC0), tope = Real(base, motor + 0x10C);
    a.plano = va > .85 * tope && std::abs(va - a.motor) < .004 * tope && v > 8 && marcha >= 2 && Real(base, ordenes + 4) > .4f ? a.plano + dt : 0, a.motor = va;
    if (a.plano > .2 && marcha + 1 < int(REX_LOAD_U32(caja + 0xB0))) {
      a.plano = 0;
      REX_STORE_U32(caja + 0xA8, marcha + 1);
      if (REXCVAR_GET(thecrew_manejo_notas)) REXLOG_INFO("[caja] moto a {:.0f} km/h: sube a {} de {}", v * 3.6, marcha, int(REX_LOAD_U32(caja + 0xB0)) - 2);
      return;
    }
  }
  const int debe = rueda < 5 ? 2 : rueda < 9 ? 3 : 99;
  if (marcha <= debe || marcha > 12 || v < -1 || Real(base, ordenes + 4) < .3f) return void(a.lento = 0);
  if ((a.lento += dt) < .5) return;
  a.lento = 0;
  REX_STORE_U32(caja + 0xA8, debe);
  static uint32_t n = 0;
  if (++n < 200) REXLOG_INFO("[caja] atascada en {} a {:.0f} km/h: a {}", marcha - 1, v * 3.6, debe - 1);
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
#include "gomas.inc"
#include "drag.inc"
#include "drift.inc"
#include "ensayo.inc"
}  // namespace

// El estado del mando 1 (como lo da XInput, en big endian): gatillos en +6 y +7, stick izquierdo en +8
void MotoMando(const uint8_t* e) {
#if defined(_WIN32)
  ensayo::Mando(const_cast<uint8_t*>(e));
  drag::PonMando(const_cast<uint8_t*>(e));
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
      REXLOG_INFO("[coche] {:08X} {:.0f} km/h, gas {:.2f} freno {:.2f} stick {:.2f}, volante {:.2f}, gira {:.2f}, deriva {:.0f} grados, {} ruedas, marcha {}", ctl, v.largo() * 3.6, m.gas, m.freno, m.x, Real(base, c.veh + 0xA4),
                  Lee(base, ctl + 1968).por(Lee(base, c.veh + 0x100)), std::atan2(v.por(derecha), std::abs(v.por(delante))) * 57.3, EnElSuelo(base, c.veh), int(REX_LOAD_U32(REX_LOAD_U32(c.veh + 0x230) + 0xA8)) - 1);
    }
  }
#if defined(_WIN32)
  ensayo::Paso(base, Mira(base, ctl), dt);
#endif
  if (const Vehiculo c = Mira(base, ctl); g.quieta && c.clase != kMoto && REX_LOAD_U32(ctl + 624) == g.quieta) g.quieta = 0;  // un coche en la memoria de la moto que habia: que frene
  if (const Vehiculo c = Mira(base, ctl); c.clase == kCoche && c.ancho > 1 && dt > 0 && dt < .5) {
    if (EsDrift(base, ctl)) Endereza(base, c, dt);
  } else if (c.clase != kCoche && dt > 0 && dt < .5) {
    if (c.clase == kMoto) Traccion(base, c);
    if (c.clase == kMoto && REXCVAR_GET(thecrew_moto_fisica)) Conduce(base, c, dt);
    if (c.clase == kMonster) Inclina(base, c, dt), Saca(base, c, dt), Rueda(base, c);
    if (c.clase != kCoche) Posa(base, c);
    if (c.clase == kDrag) Apoya(base, c, dt);
  }
  if (dt > 0 && dt < .5) {
    drag::Paso(base, ctl, dt);
    if (const Vehiculo c = Mira(base, ctl); c.veh && c.clase != kDrag) Reduce(base, c, dt);
  }
  __imp__sub_83499608(ctx, base);
}

// La forma fisica de un vehiculo se monta en 834B8048: los .hkx de sus piezas, en la lista de +3548, y dos cajas a medida. Antes de cada caja pregunta aqui lo que abulta la
// carroceria, con las piezas ya puestas y la lista aun sin cerrar (lo ultimo que pone es +3540): es cuando se anaden las ruedas de los Monster (gomas.inc)
extern "C" REX_FUNC(sub_8374AE40);  // cilindro(memoria, extremo, extremo, radio, borde)
extern "C" REX_FUNC(sub_82915DD8);  // hueco nuevo en una lista
extern "C" REX_FUNC(__imp__sub_834A7830);
extern "C" REX_FUNC(sub_834A7830) {
  const uint32_t yo = ctx.r3.u32;
  __imp__sub_834A7830(ctx, base);
  if (REX_LOAD_U32(yo) != kTablaVehiculo || REX_LOAD_U32(yo + 3540) || !REXCVAR_GET(thecrew_monster_ruedas)) return;
  const uint32_t veh = REX_LOAD_U32(yo + 3544), ruedas = veh ? uint32_t(REX_LOAD_U32(veh + 0x240)) : 0;
  if (!ruedas) return;
  uint32_t n = REX_LOAD_U32(yo + 3552) >> 14;
  for (uint32_t i = 0; i < n; ++i)
    if (EsGoma(base, REX_LOAD_U32(REX_LOAD_U32(yo + 3548) + 4 * i))) return;
  // aun no se sabe donde van (Rueda las coloca en el primer paso), pero si lo que miden
  const float radio = Real(base, ruedas + 0x280), ancho = Real(base, ruedas + 0x1A0);
  if (!(radio > .6f && radio < 2.f && ancho > .25f && ancho < 1.f)) return;
  PPCContext x = ctx;
  const uint32_t pila = x.r1.u32 = (ctx.r1.u32 - 0x200) & ~15u;
  const auto llama = [&](auto* f) { f(x, base); return x.r3.u32; };
  for (int i = 0; i < 8; ++i) {
    const V3 sitio{i / 2 & 1 ? -1.4 : 1.4, i < 4 ? 1.4 : -1.4, -.5};
    const float grande = radio * (i & 1 ? kGomaMundo : kGomaCoches), borde = .05f;
    const uint32_t monton = REX_LOAD_U32(REX_LOAD_U32(REX_LOAD_U32(ctx.r13.u32) + 4) + 44);
    x.r3.u64 = monton, x.r4.u64 = 96;
    [base, monton](PPCContext& ctx) { REX_CALL_INDIRECT_FUNC(REX_LOAD_U32(REX_LOAD_U32(monton) + 4)); }(x);
    const uint32_t f = x.r3.u32;
    if (!f) return;
    for (int s = 0; s < 2; ++s) Escribe(base, pila + 0x80 + 16 * s, {sitio.x + (s ? -1 : 1) * (ancho - borde), sitio.y, sitio.z}), Pon(base, pila + 0x8C + 16 * s, 0);
    x.r3.u64 = f, x.r4.u64 = pila + 0x80, x.r5.u64 = pila + 0x90, x.f1.f64 = grande - borde, x.f2.f64 = borde;
    llama(sub_8374AE40);
    REX_STORE_U32(f + 12, i & 1 ? kMundo : kCoches);
    n = REX_LOAD_U32(yo + 3552) >> 14;
    x.r3.u64 = yo + 3548, x.r4.u64 = REX_LOAD_U32(yo + 3548) + 4 * n, x.r5.u64 = 1;
    REX_STORE_U32(llama(sub_82915DD8), f);
  }
  REXLOG_INFO("[monster] {:08X}: ruedas de {:.2f} m que chocan, {} formas", yo, radio, REX_LOAD_U32(yo + 3552) >> 14);
}

// Si dos formas chocan entre si. Se llama mucho: lo primero, si el juego ya ha dicho que no
bool Sobra(uint8_t* base, uint32_t goma, uint32_t otro) {  // otro: el hkpCdBody de lo que toca
  if (goma != kCoches && goma != kMundo) return false;
  while (const uint32_t padre = REX_LOAD_U32(otro + 12)) otro = padre;
  if (REX_LOAD_U8(otro + 24) != 1) return goma == kMundo;
  const bool fijo = REX_LOAD_U8(otro + int8_t(REX_LOAD_U8(otro + 16)) + 232) == kFijo;
  return fijo != (goma == kMundo);
}
uint32_t Material(uint8_t* base, uint32_t caja, uint32_t clave) {  // de la hija CLAVE de una lista de formas
  if (!caja || REX_LOAD_U32(caja) != kTablaLista - 32 || clave >= uint32_t(REX_LOAD_U32(caja + 12))) return 0;
  return REX_LOAD_U32(REX_LOAD_U32(REX_LOAD_U32(caja + 8) + 16 * clave) + 12);
}
extern "C" REX_FUNC(__imp__sub_834BE078);
extern "C" REX_FUNC(sub_834BE078) {
  const uint32_t sale = ctx.r3.u32, a = ctx.r6.u32, b = ctx.r7.u32, ca = ctx.r8.u32, cb = ctx.r9.u32, ka = ctx.r10.u32, kb = REX_LOAD_U32(ctx.r1.u32 + 84);
  __imp__sub_834BE078(ctx, base);
  if (REX_LOAD_U8(sale) && (Sobra(base, Material(base, ca, ka), b) || Sobra(base, Material(base, cb, kb), a))) REX_STORE_U8(sale, 0);
}
extern "C" REX_FUNC(__imp__sub_834BE1F0);
extern "C" REX_FUNC(sub_834BE1F0) {
  const uint32_t sale = ctx.r3.u32, a = ctx.r6.u32, b = ctx.r7.u32, cb = ctx.r8.u32, kb = ctx.r9.u32;
  __imp__sub_834BE1F0(ctx, base);
  if (!REX_LOAD_U8(sale)) return;
  const uint32_t forma = REX_LOAD_U32(a);
  if (Sobra(base, Material(base, cb, kb), a) || (EsGoma(base, forma) && Sobra(base, REX_LOAD_U32(forma + 12), b))) REX_STORE_U8(sale, 0);
}

// Las ordenes que lleva un vehiculo (+84 cambio automatico, +48 marchas que se piden): es lo primero que pide la caja de cambios en cada paso (834D4B70), con
// el automatico ya copiado en +992
extern "C" REX_FUNC(__imp__sub_834B6128);
extern "C" REX_FUNC(sub_834B6128) {
  const uint64_t m = drag::g_manual.load(std::memory_order_relaxed);
  const bool toca = m && uint32_t(m) == ctx.r3.u32 && REX_LOAD_U8(uint32_t(m >> 32) + 992);
  const uint32_t de = ctx.r3.u32;
  __imp__sub_834B6128(ctx, base);
  if (g.quieta && de == g.quieta && ctx.r3.u32) Pon(base, ctx.r3.u32 + 8, 0);  // la moto que va hacia atras con los pies: sin freno, que parada lo toma por marcha atras
  if (!toca) return;
  REX_STORE_U8(uint32_t(m >> 32) + 992, 0);
  if (ctx.r3.u32 && drag::g_sube.exchange(false)) REX_STORE_U32(ctx.r3.u32 + 48, 1);
}

// El juego la pide entre la caja de cambios (834D4B70) y las ruedas: en punto muerto la caja las frena, y a la moto que va hacia atras con los pies se le sueltan. Gas en
// +0xA8, freno en +0xAC y freno de mano en +0xB0
extern "C" REX_FUNC(__imp__sub_834B59E8);
extern "C" REX_FUNC(sub_834B59E8) {
  if (const uint32_t de = ctx.r3.u32; g.quieta && de == g.quieta && g.empuja > .3)
    for (uint32_t i = 0xA8; i <= 0xB0; i += 4) Pon(base, REX_LOAD_U32(de + 0xDD8) + i, 0);
  __imp__sub_834B59E8(ctx, base);
}

// Para los guiones (retos.cpp)
double crew_drag_valor(uint32_t que) { return drag::Valor(que); }
void crew_drag_jugador(uint32_t coche) { std::lock_guard<std::mutex> l(drag::g_llave); drag::d.coche = coche; }
void crew_drag_empieza() { std::lock_guard<std::mutex> l(drag::g_llave); drag::Empieza(); }
bool crew_drag_otra() { std::lock_guard<std::mutex> l(drag::g_llave); return std::exchange(drag::d.otra, false); }
int crew_drag_puntos() { std::lock_guard<std::mutex> l(drag::g_llave); return drag::d.hechas ? int(drag::d.media) : -1; }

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

// Donde se dibuja una rueda, 83414990(donde lo deja, el vehiculo, su goma, la rueda): a la altura de +0x68. La fisica llama al original
extern "C" REX_FUNC(__imp__sub_83414990);
extern "C" REX_FUNC(sub_83414990) {
  const uint32_t goma = ctx.r5.u32, rueda = ctx.r6.u32;
  __imp__sub_83414990(ctx, base);
  if (rueda && Real(base, goma + 0x3D8) > .6f) Alisa(base, rueda, ctx.r3.u32 + 8);
}

// Las huellas y el polvo de cada rueda, 82461D38(r4 el estado de la rueda: +12 donde pisa, +48 y +49 si marca; r6 la matriz del coche): el juego deja dos
// rodadas a 18 cm de la moto. Se pasan las dos al centro y solo marca una
extern "C" REX_FUNC(__imp__sub_82461D38);
extern "C" REX_FUNC(sub_82461D38) {
  const uint32_t rueda = ctx.r4.u32, matriz = ctx.r6.u32;
  static std::array<std::pair<uint32_t, V3>, 8> corrida;  // lo que se movio la vez anterior: el juego mira cuanto avanza
  auto& c = corrida[rueda / 176 % corrida.size()];
  const float pisa[3] = {Real(base, rueda + 12), Real(base, rueda + 16), Real(base, rueda + 20)};
  crew_rociada_rueda(rueda, pisa);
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

// Mantener B (la A de la Switch) ocho decimas recoloca el vehiculo: pantalla en negro y parado. Con la policia en marcha ([app+1568]+4A) el juego solo lo permite a menos de
// 20 km/h; sin conexion casi nunca lo esta y vale a cualquier velocidad. Asi se queda; thecrew_encarrila le pone un tope de velocidad. No es el boton del freno de mano (X).
// si se puede recolocar(f1, los km/h al pulsar; mientras se mantiene, 0). La llaman directamente: va en ENVUELVE (herramientas/engancha.py)
extern "C" REX_FUNC(__cuerpo__sub_82ABEDB0);
extern "C" REX_FUNC(__imp__sub_82ABEDB0) {
  const double tope = REXCVAR_GET(thecrew_encarrila);
  if (tope > 0 && ctx.f1.f64 > tope) return void(ctx.r3.u64 = 0);
  __cuerpo__sub_82ABEDB0(ctx, base);
}
extern "C" REX_FUNC(sub_82ABEDB0) { __imp__sub_82ABEDB0(ctx, base); }
