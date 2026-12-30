// El piloto de las motos de Wild Run. Su malla (herramientas/pc_piloto.py, malla) lleva los huesos de PC y va en la pieza sin malla de la que cuelga el tablero
// (ficha +0xED). La 360 no tiene sus animaciones: aqui se calcula la postura en cada cuadro y se escribe la matriz de cada hueso.
// Las medidas, desde el centro de la moto: x a la derecha, y hacia delante, z hacia arriba.
#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstdint>
#include <iterator>
#include <string_view>
#include <vector>

#include <rex/cvar.h>
#include <rex/logging.h>

#include "moto.h"
#include "thecrew_init.h"

REXCVAR_DEFINE_BOOL(thecrew_piloto, true, "The Crew", "El piloto de las motos se mueve: se inclina, apoya el pie al parar y sujeta el manillar");
REXCVAR_DEFINE_BOOL(thecrew_piloto_notas, false, "The Crew", "Pruebas: anotar la postura del piloto");
REXCVAR_DEFINE_STRING(thecrew_piloto_prueba, "", "The Crew", "Pruebas: postura fija; inclina, levanta, manillar, km/h, parado (0-1)");

extern "C" REX_FUNC(__imp__sub_83640B78);
extern "C" REX_FUNC(__imp__sub_82751E40);
extern "C" REX_FUNC(__imp__sub_8275A4A8);
extern "C" REX_FUNC(__imp__sub_83645278);
extern "C" REX_FUNC(__imp__sub_836615A8);

namespace {
using moto::Gira, moto::V3;
constexpr double kPi = 3.14159265358979, kGrado = kPi / 180;

constexpr uint32_t Nombre(std::string_view s) {  // CRC-32, como los nombres de los nodos
  uint32_t c = ~0u;
  for (char x : s) {
    c ^= uint8_t(x);
    for (int i = 0; i < 8; ++i) c = c & 1 ? c >> 1 ^ 0xEDB88320u : c >> 1;
  }
  return ~c;
}

struct M3 {  // por columnas
  V3 x{1, 0, 0}, y{0, 1, 0}, z{0, 0, 1};
  V3 operator*(const V3& v) const { return x * v.x + y * v.y + z * v.z; }
  M3 operator*(const M3& o) const { return {*this * o.x, *this * o.y, *this * o.z}; }
  M3 vuelta() const { return {{x.x, y.x, z.x}, {x.y, y.y, z.y}, {x.z, y.z, z.z}}; }
};
V3 Uno(const V3& v) { return v * (1 / std::max(v.largo(), 1e-9)); }
M3 Eje(const V3& e, double grados) {
  const V3 u = Uno(e);
  return {Gira({1, 0, 0}, u, grados * kGrado), Gira({0, 1, 0}, u, grados * kGrado), Gira({0, 0, 1}, u, grados * kGrado)};
}
M3 Marco(const V3& a0, const V3& b0) {  // base con a y con b lo mas parecido posible
  const V3 a = Uno(a0), b = Uno(b0 - a * a.por(b0));
  return {a, b, a.cruz(b)};
}
M3 Lleva(const V3& a, const V3& b, const V3& a2, const V3& b2) { return Marco(a2, b2) * Marco(a, b).vuelta(); }
M3 Medio(const M3& q, double k) {  // la parte k de un giro
  const double c = std::clamp((q.x.x + q.y.y + q.z.z - 1) / 2, -1., 1.), g = std::acos(c);
  return g < 2e-4 ? M3{} : Eje({q.y.z - q.z.y, q.z.x - q.x.z, q.x.y - q.y.x}, g / kGrado * k);
}
double Suave(double a, double b, double x) { x = std::clamp((x - a) / (b - a), 0., 1.); return x * x * (3 - 2 * x); }

// Los huesos que tienen algo que hacer; los demas siguen a su padre
enum Tronco { kCadera, kLomo, kLomo1, kLomo2, kCuello, kCabeza, kTronco };
constexpr uint32_t kDelTronco[] = {Nombre("Hips"), Nombre("Spine"), Nombre("Spine1"), Nombre("Spine2"), Nombre("Neck"), Nombre("head")};
enum Lado { kHombro, kBrazo, kAntebrazo, kMuneca, kMano, kIndice, kMenique, kCorazon, kPulgar1, kPulgar2, kPulgar3, kMuslo, kPierna, kPie, kPunta, kDedos, kLado = kDedos + 12 };
constexpr uint32_t kDelLado[2][kLado] = {
#define LADO(L) {Nombre(L "Shoulder"), Nombre(L "Arm"), Nombre(L "ForeArm"), Nombre(L "ForeArmRoll"), Nombre(L "Hand"), Nombre(L "InHandIndex"), Nombre(L "InHandPinky"), \
  Nombre(L "HandMiddle1"), Nombre(L "HandThumb1"), Nombre(L "HandThumb2"), Nombre(L "HandThumb3"), Nombre(L "UpLeg"), Nombre(L "Leg"), Nombre(L "Foot"), Nombre(L "ToeBase"), \
  Nombre(L "HandIndex1"), Nombre(L "HandIndex2"), Nombre(L "HandIndex3"), Nombre(L "HandMiddle1"), Nombre(L "HandMiddle2"), Nombre(L "HandMiddle3"), \
  Nombre(L "HandRing1"), Nombre(L "HandRing2"), Nombre(L "HandRing3"), Nombre(L "HandPinky1"), Nombre(L "HandPinky2"), Nombre(L "HandPinky3")}
    LADO("Left"), LADO("Right")};
#undef LADO

struct Sitio { V3 cadera, puno, estribo; };  // lo imprime pc_moto.py
constexpr Sitio kSitios[] = {
    {{0, -.28, .679}, {.340, .372, .836}, {.225, -.348, .271}}, {{0, -.36, .690}, {.293, .395, .670}, {.225, -.410, .298}},
    {{0, -.32, .842}, {.360, .281, 1.016}, {.225, -.118, .355}}, {{0, -.40, .550}, {.352, .205, .808}, {.225, .072, .170}},
    {{0, -.32, .700}, {.279, .413, .715}, {.225, -.377, .295}}, {{0, -.44, .673}, {.354, .284, .911}, {.225, -.284, .226}},
    {{0, -.28, .710}, {.319, .330, .872}, {.225, -.335, .270}}, {{0, -.52, .715}, {.360, .255, .962}, {.225, -.333, .298}},
    {{0, -.36, .701}, {.302, .461, .692}, {.225, -.399, .294}}, {{0, -.40, .828}, {.339, .213, 1.041}, {.225, -.156, .364}},
    {{0, -.52, .807}, {.317, .312, .821}, {.225, -.385, .259}}, {{0, -.44, .767}, {.302, .453, .737}, {.225, -.395, .304}},
    {{0, -.36, .587}, {.360, .201, .921}, {.225, .101, .195}}, {{0, -.28, .757}, {.319, .295, .929}, {.225, -.323, .300}},
    {{0, -.40, .630}, {.284, .305, .761}, {.225, -.408, .246}}, {{0, -.32, .700}, {.279, .413, .715}, {.225, -.377, .295}},
};

struct Hueso { V3 p, t; M3 q; int padre = -1; };  // en reposo; y ahora
struct Pide {             // la postura, ya suavizada
  double torso = 20, mira = 18;       // grados hacia delante; lo que la cabeza levanta la vista
  double ladea = 0, vuelve = 0;       // del tronco y de la cabeza respecto a la moto, en grados (hacia la izquierda)
  double tuerce = 0;                  // hacia donde mira
  double pie = 0;                     // 1: el derecho en el suelo
  double anda = 0, paso = 0;          // 1: los dos, andando hacia atras; y por donde va el paso (en vueltas)
  double abre = 0;                    // la rodilla de dentro de la curva (con el signo de la inclinacion)
  double manillar = 0;                // radianes
  V3 cadera;
};
struct Piloto {
  uint32_t s = 0, nodos = 0, cual = 0;  // el esqueleto del juego, su lista de nodos y de que moto es
  std::vector<Hueso> h;
  std::vector<int> de;                // hueso de cada matriz
  int tronco[kTronco], lado[2][kLado];
  double base = 20;                   // lo que tiene que echarse para llegar al manillar
  bool visto = false;                 // conducida alguna vez: en los talleres no lleva a nadie
  int64_t cuando = 0;
  double velocidad = 0, tira = 0, gas = 0, freno = 0, parado = 0, reloj = 0, alto = 0, sube = 0, asiento = 0, espera = 0, anda = 0;
  Pide ve;
} g_pilotos[8];                       // el juego tiene varias copias de la misma moto a la vez

// dos huesos hasta la meta, con el codo o la rodilla hacia el polo; giros de los dos
void Extremidad(const Hueso& a, const Hueso& b, const Hueso& c, V3 meta, const V3& polo, const V3& eje, M3& qa, M3& qb) {
  const double u = (b.p - a.p).largo(), v = (c.p - b.p).largo();
  V3 d = meta - a.t;
  const double D = std::clamp(d.largo(), std::abs(u - v) * 1.02, .997 * (u + v));
  d = Uno(d);
  const double x = (u * u - v * v + D * D) / (2 * D), h = std::sqrt(std::max(u * u - x * x, 0.));
  const V3 p = Uno(polo - d * d.por(polo)), m = d * x + p * h, f = d * D, n = Uno(m.cruz(f - m));
  qa = Lleva(b.p - a.p, eje, m, n), qb = Lleva(c.p - b.p, eje, f - m, n);
}

void Postura(Piloto& p, const Sitio& s, const Pide& k, const V3& buje, const V3& direccion) {
  auto& h = p.h;
  const V3 X{1, 0, 0}, Y{0, 1, 0}, Z{0, 0, 1};
  M3 tronco[kTronco];
  const double cae[] = {.45, .75, 1, 1.12, 1.12, 1.12}, parte[] = {.15, .45, .8, 1, 1, 1};
  for (int i = 0; i < kTronco; ++i) {
    const double cabeza = i == kCuello ? .5 : i == kCabeza ? 1 : 0;
    tronco[i] = Eje(Z, k.tuerce * (.25 * parte[i] + .75 * cabeza)) * Eje(Y, -(k.ladea * parte[i] + k.vuelve * cabeza)) * Eje(X, -k.torso * cae[i] + k.mira * cabeza);
  }
  M3 pierna[2], antebrazo[2], mano[2];
  const auto indice = [&](const int* l, int n) { return n < kLado && l[n] >= 0; };
  for (size_t i = 0; i < h.size(); ++i) {
    Hueso& e = h[i];
    if (e.padre < 0) { e.q = {}, e.t = e.p; continue; }
    const Hueso& a = h[e.padre];
    e.q = a.q, e.t = a.t + a.q * (e.p - a.p);
    for (int j = 0; j < kTronco; ++j)
      if (p.tronco[j] == int(i)) e.q = tronco[j];
    if (p.tronco[kCadera] == int(i)) e.t = k.cadera;
    for (int L = 0; L < 2; ++L) {
      const double sg = L ? 1 : -1;
      const int* l = p.lado[L];
      const auto m = [&](double x, double y, double z) { return V3{sg * x, y, z}; };
      const int yo = int(std::find(l, l + kLado, int(i)) - l);
      if (yo == kLado) continue;
      const auto hueso = [&](int n) -> const Hueso& { return h[l[n]]; };
      const V3 ancho = hueso(kIndice).p - hueso(kMenique).p, largo = hueso(kCorazon).p - hueso(kMano).p;
      const double suelo = L ? std::max(k.pie, k.anda) : k.anda;
      if (yo == kHombro) e.q = Eje(Z, sg * 14) * e.q;
      else if (yo == kMuslo) {
        const double dentro = std::max(0., -sg * k.abre), fuera = std::max(0., sg * k.abre);  // la de dentro se abre y la de fuera abraza el deposito
        const V3 en{sg * s.estribo.x, s.estribo.y, s.estribo.z}, abajo{sg * .33, std::min(k.cadera.y + .16, .02), -.215 + .105};
        V3 meta = en + (abajo - en) * suelo;
        if (k.anda > 0) {  // el que empuja se queda donde pisa mientras la moto va hacia atras (medio paso, 38 cm); el otro vuelve por el aire
          double t = k.paso + (L ? .5 : 0);
          t -= std::floor(t);
          meta.y += k.anda * (t < .5 ? -.19 + .76 * t : .19 - .76 * (t - .5)), meta.z += k.anda * (t < .5 ? 0 : .07 * std::sin((t - .5) * 2 * kPi));
        }
        meta.z += .05 * std::sin(suelo * kPi), meta.x += sg * .06 * std::sin(suelo * kPi);
        const V3 polo = m(.16 + 1.1 * dentro - .12 * fuera, 1, .35) * (1 - suelo) + m(.4, 1, .1) * suelo;
        Extremidad(e, hueso(kPierna), hueso(kPie), meta, polo, V3{-1, 0, 0}, e.q, pierna[L]);
      } else if (yo == kPierna) e.q = pierna[L];
      else if (yo == kPie) e.q = Eje(Z, -sg * (8 + 6 * suelo)) * Eje(X, -6 * (1 - suelo));
      else if (yo == kPunta) e.q = Eje(X, 8 * (1 - suelo)) * e.q;
      else if (yo == kBrazo) {
        V3 meta{sg * (s.puno.x + .005), s.puno.y - .085, s.puno.z + .035};
        meta = buje + Gira(meta - buje, direccion, k.manillar);
        const V3 A = hueso(kAntebrazo).p - e.p, B = hueso(kMano).p - hueso(kAntebrazo).p;
        Extremidad(e, hueso(kAntebrazo), hueso(kMano), meta, m(.5, -.3, -.55), Uno(A.cruz(B)), e.q, antebrazo[L]);
        const M3 gira{Gira(X, direccion, k.manillar), Gira(Y, direccion, k.manillar), Gira(Z, direccion, k.manillar)};
        mano[L] = gira * Lleva(largo, ancho, m(.03, 1, -.32), m(-1, .3, 0));  // dedos hacia delante y algo abajo; el indice, hacia dentro
      } else if (yo == kAntebrazo) e.q = antebrazo[L];
      else if (yo == kMuneca) e.q = Medio(mano[L] * antebrazo[L].vuelta(), .5) * antebrazo[L];
      else if (yo == kMano) e.q = mano[L];
      else if (yo == kPulgar1) e.q = mano[L] * Lleva(largo, ancho, m(.03, 1, -.32), m(-1, .3, 0)).vuelta() * Lleva(hueso(kPulgar2).p - e.p, largo, m(-.55, .75, -.5), m(.6, .8, 0));  // por debajo del puno
      else if (yo == kPulgar2 && indice(l, kPulgar3)) e.q = mano[L] * Lleva(largo, ancho, m(.03, 1, -.32), m(-1, .3, 0)).vuelta() * Lleva(hueso(kPulgar3).p - e.p, largo, m(-.1, 1, -.45), m(1, .3, 0));
      // los dedos, cerrados: los del corazon comparten numero con el nudillo
      for (int d = 0; d < 12; ++d)
        if (l[kDedos + d] == int(i)) {
          constexpr double cierra[] = {50, 75, 40};
          e.q = Eje(mano[L] * ancho, sg * cierra[d % 3]) * a.q;
        }
    }
  }
}

double Lee(uint8_t* base, uint32_t d) { return std::bit_cast<float>(REX_LOAD_U32(d)); }
V3 Lee3(uint8_t* base, uint32_t d) { return {Lee(base, d), Lee(base, d + 4), Lee(base, d + 8)}; }

// los huesos en reposo, de los nodos que ha montado el juego (160 bytes: nombre, matriz local en +16 y padre en +144)
bool Prepara(uint8_t* base, Piloto& p, uint32_t s, uint32_t cual) {
  const Sitio& sitio = kSitios[cual];
  const uint32_t nodos = REX_LOAD_U32(s + 28), n = REX_LOAD_U32(s + 36), mapa = REX_LOAD_U32(s + 60), cuantas = REX_LOAD_U32(s + 64) >> 14;
  if (!nodos || n < 100 || n > 400 || !mapa || !cuantas || cuantas > 256) return false;
  p = {}, p.s = s, p.nodos = nodos, p.cual = cual;
  std::fill(std::begin(p.tronco), std::end(p.tronco), -1);
  for (auto& l : p.lado) std::fill(std::begin(l), std::end(l), -1);
  p.h.resize(n);
  std::vector<M3> giro(n);
  for (uint32_t i = 0; i < n; ++i) {
    const uint32_t d = nodos + 160 * i, nombre = REX_LOAD_U32(d);
    const M3 r{Lee3(base, d + 16), Lee3(base, d + 32), Lee3(base, d + 48)};
    const V3 t = Lee3(base, d + 64);
    const int padre = int(REX_LOAD_U32(d + 144));
    if (padre >= int(i)) return false;
    p.h[i].padre = padre;
    giro[i] = padre < 0 ? r : giro[padre] * r, p.h[i].p = padre < 0 ? t : p.h[padre].p + giro[padre] * t;
    for (int j = 0; j < kTronco; ++j)
      if (kDelTronco[j] == nombre) p.tronco[j] = int(i);
    for (int L = 0; L < 2; ++L)
      for (int j = 0; j < kLado; ++j)
        if (kDelLado[L][j] == nombre) p.lado[L][j] = int(i);
  }
  for (int j : p.tronco) if (j < 0) return false;
  for (auto& l : p.lado) for (int j : l) if (j < 0) return false;
  for (uint32_t i = 0; i < cuantas; ++i) p.de.push_back(std::min(REX_LOAD_U32(mapa + 4 * i), n - 1));
  // cuanto se echa hacia delante: con los brazos casi estirados, como en PC
  const auto brazo = (p.h[p.lado[0][kAntebrazo]].p - p.h[p.lado[0][kBrazo]].p).largo() + (p.h[p.lado[0][kMano]].p - p.h[p.lado[0][kAntebrazo]].p).largo();
  double mejor = 9;
  for (double g = 0; g < 66; g += 1) {
    Pide k;
    k.torso = g, k.mira = .9 * g, k.cadera = sitio.cadera;
    Postura(p, sitio, k, {}, {0, 0, 1});
    const double falta = std::abs((p.h[p.lado[0][kBrazo]].t - V3{-sitio.puno.x - .005, sitio.puno.y - .085, sitio.puno.z + .035}).largo() / brazo - .87);
    if (falta < mejor) mejor = falta, p.base = g;
  }
  p.ve.torso = p.base, p.ve.mira = .9 * p.base, p.ve.cadera = sitio.cadera;
  REXLOG_INFO("[piloto] {:08X} moto {}: {} nodos, {} huesos, {} grados hacia delante", s, cual, n, cuantas, p.base);
  return true;
}
}  // namespace

// Las mallas con huesos solo llevan sus matrices en las piezas mecanicas grandes; la del piloto tambien las necesita
extern "C" REX_FUNC(sub_8275A4A8) {
  const uint32_t entidad = ctx.r3.u32;
  __imp__sub_8275A4A8(ctx, base);
  if (ctx.r3.u32 || !entidad) return;
  const uint32_t f = REX_LOAD_U32(entidad + 0x14) - 0x7E10000;
  if (f < 256 * std::size(kSitios) && (f & 0xFF) == 0xED) ctx.r3.u64 = entidad;
}

void moto::MueveAlPiloto(PPCContext& ctx, uint8_t* base, uint32_t entidad, uint32_t cual, const Colocada& c) {
  if (cual >= std::size(kSitios) || !REXCVAR_GET(thecrew_piloto)) return;
  const uint32_t s = REX_LOAD_U32(entidad + 292);
  if (!s) return;
  PPCContext x = ctx;
  x.r1.u64 = (ctx.r1.u32 - 0x400) & ~15u;
  x.r3.u64 = s;
  __imp__sub_82751E40(x, base);  // monta los nodos si aun no lo ha hecho
  Piloto* este = std::find_if(std::begin(g_pilotos), std::end(g_pilotos), [&](const Piloto& o) { return o.s == s; });
  if (este == std::end(g_pilotos)) este = std::min_element(std::begin(g_pilotos), std::end(g_pilotos), [](const Piloto& a, const Piloto& b) { return a.cuando < b.cuando; });
  Piloto& p = *este;
  const Sitio& sitio = kSitios[cual];
  if (int32_t(REX_LOAD_U32(s + 52)) == -1) return;
  if ((p.s != s || p.cual != cual || p.nodos != REX_LOAD_U32(s + 28)) && !Prepara(base, p, s, cual)) return;

  const Marcha m = LeeMarcha();
  const int64_t ahora = Ahora();
  const double dt = std::clamp((ahora - p.cuando) / 1000., 0., .1);
  const bool viva = m.cuando && ahora - m.cuando < 300;
  if (viva) p.visto = true;
  p.cuando = ahora;
  const auto sigue = [&](double& v, double meta, double tarda) { v += (meta - v) * (1 - std::exp(-dt / tarda)); };
  if (viva && dt > 0) {
    // el tiron y la frenada, de la velocidad de verdad
    sigue(p.tira, std::clamp((m.velocidad - p.velocidad) / dt, -12., 12.), .22), p.velocidad = m.velocidad;
    sigue(p.gas, m.gas, .15), sigue(p.freno, m.freno, .12);
    const bool quieta = std::abs(m.velocidad) < 1.6 && m.gas < .15;
    p.anda = std::clamp(p.anda + (m.empuja > .15 ? dt / .25 : -dt / .3), 0., 1.);
    p.parado = std::clamp(p.parado + (quieta ? dt / .45 : -dt / .3), 0., 1.);
    p.reloj += dt;
    p.espera = p.parado >= 1 && p.anda <= 0 ? p.espera + dt : 0;
    // el cuerpo va sobre el asiento como sobre un muelle: se levanta en los saltos y se encoge al caer
    const double z = c.sitio.z;
    if (std::abs(z - p.asiento) > 3) p.alto = z, p.sube = 0;
    const double vz = std::clamp((z - p.asiento) / dt, -30., 30.);
    p.asiento = z;
    for (double t = dt; t > 1e-6; t -= .005) {
      const double h = std::min(t, .005);
      p.sube += (-190 * (p.alto - z) - 14 * (p.sube - vz)) * h, p.alto += p.sube * h;
    }
    p.alto = std::clamp(p.alto, z - .12, z + .12);
  }
  Dibujo dibujo = c.dibujo;
  double &inclina = dibujo.inclina, &levanta = dibujo.levanta, manillar = c.gira, v = std::abs(p.velocidad), parado = p.parado;
  if (const std::string t = REXCVAR_GET(thecrew_piloto_prueba); !t.empty()) {
    double kmh = 0;
    if (std::sscanf(t.c_str(), "%lf,%lf,%lf,%lf,%lf", &inclina, &levanta, &manillar, &kmh, &parado) == 5) v = kmh / 3.6;
  }
  const double grados = inclina / kGrado, pesa = std::clamp(p.alto - p.asiento, -.12, .12), agacha = Suave(33, 70, v), quieto = Suave(0, 1, parado);
  Pide k;
  k.torso = p.base + 12 * agacha - 7 * quieto + std::clamp(p.tira, -8., 8.) * (p.tira > 0 ? .9 : .7) + .55 * levanta / kGrado + 90 * std::max(0., -pesa) + 40 * std::max(0., pesa) + .5 * std::sin(p.reloj * 1.7);
  k.torso = std::clamp(k.torso, -4., 74.);
  k.mira = std::clamp(1.12 * k.torso - 5 - levanta / kGrado * .8, -10., 72.);
  k.ladea = -.22 * grados, k.vuelve = -.5 * grados, k.tuerce = std::clamp(grados * .45, -20., 20.);
  k.abre = std::clamp(inclina / .6, -1., 1.) * (1 - quieto), k.pie = quieto, k.manillar = manillar;
  k.anda = std::min(Suave(0, 1, p.anda), 1.), k.paso = m.camina / .76, k.torso += 9 * k.anda;  // se echa algo hacia delante para empujar
  k.cadera = sitio.cadera + V3{-.07 * std::clamp(inclina / .6, -1., 1.) + .02 * quieto, -.05 * agacha - .04 * std::clamp(levanta / .5, 0., 1.), std::clamp(pesa, -.015, .1) - .012 * std::abs(k.abre)};
  // parado un rato mira a los lados, como en PC
  if (const double t = std::fmod(p.espera - 2.5, 13.); p.espera > 2.5)
    k.tuerce += 58 * Suave(0, .8, t) * (1 - Suave(2.6, 3.5, t)) - 46 * Suave(6.5, 7.3, t) * (1 - Suave(9, 9.9, t));
  // nada cambia de golpe
  Pide& e = p.ve;
  if (dt <= 0 || dt >= .1) e = k;
  sigue(e.torso, k.torso, .12), sigue(e.mira, k.mira, .1), sigue(e.ladea, k.ladea, .1), sigue(e.vuelve, k.vuelve, .1), sigue(e.tuerce, k.tuerce, .15), sigue(e.abre, k.abre, .15);
  e.pie = k.pie, e.anda = k.anda, e.paso = k.paso, e.manillar = k.manillar, sigue(e.cadera.x, k.cadera.x, .12), sigue(e.cadera.y, k.cadera.y, .15), sigue(e.cadera.z, k.cadera.z, .04);
  if (!std::isfinite(e.torso + e.cadera.z)) e = k;
  Postura(p, sitio, e, c.buje, c.direccion);

  // donde lo guarda el juego: un sitio para escribir y otro que lee la grafica (829A2158)
  x = ctx, x.r1.u64 = (ctx.r1.u32 - 0x400) & ~15u;
  x.r3.u64 = 0x83BD6F38u + 28, x.r4.u64 = s + 52, x.r5.u64 = 1;
  __imp__sub_83640B78(x, base);
  const uint32_t sale = REX_LOAD_U32(x.r3.u32 + 4), caben = REX_LOAD_U32(x.r3.u32 + 8) >> 14;
  if (!sale) return;
  // cada objeto que se dibuja apunta a esas matrices; los creados despues que ellas no lo saben
  for (uint32_t i = 0, n = REX_LOAD_U32(s + 72) >> 14; i < n; ++i) {
    const uint32_t objeto = REX_LOAD_U32(REX_LOAD_U32(s + 68) + 4 * i), suyo = objeto ? REX_LOAD_U32(objeto + 20) : 0;
    if (!suyo || int32_t(REX_LOAD_U32(suyo + 28)) == -1) continue;
    x = ctx, x.r1.u64 = (ctx.r1.u32 - 0x400) & ~15u;
    x.r3.u64 = 0x83BD698Cu + 28, x.r4.u64 = suyo + 28;
    __imp__sub_83645278(x, base);
    if (!x.r3.u32 || REX_LOAD_U32(x.r3.u32 + 4) == REX_LOAD_U32(s + 52)) continue;
    if (static int veces = 0; veces++ < 20) REXLOG_INFO("[piloto] {:08X} objeto {}: matrices {:08X} en vez de {:08X}", s, i, REX_LOAD_U32(x.r3.u32 + 4), REX_LOAD_U32(s + 52));
    x = ctx, x.r1.u64 = (ctx.r1.u32 - 0x400) & ~15u;
    x.r3.u64 = 0x83BD698Cu + 28, x.r4.u64 = suyo + 28, x.r5.u64 = 1;
    __imp__sub_836615A8(x, base);
    REX_STORE_U64(x.r3.u32 + 4, REX_LOAD_U64(s + 52));
  }
  const bool escondido = c.dentro || !p.visto;
  const auto pon = [&](uint32_t d, const V3& a, float w) {
    const float f[] = {float(a.x), float(a.y), float(a.z), w};
    for (uint32_t i = 0; i < 4; ++i) REX_STORE_U32(d + 4 * i, std::bit_cast<uint32_t>(f[i]));
  };
  for (uint32_t i = 0; i < std::min<uint32_t>(caben, p.de.size()); ++i) {
    const Hueso& b = p.h[p.de[i]];
    M3 q = b.q;
    V3 t = b.t - q * b.p;
    // con la moto: primero se levanta y luego se inclina, como sus piezas
    if (!c.inclinada) {
      t = dibujo.Punto(t);
      q = {dibujo.Eje(q.x), dibujo.Eje(q.y), dibujo.Eje(q.z)};
    }
    const double k1 = escondido ? 0 : 1;
    pon(sale + 64 * i, q.x * k1, 0), pon(sale + 64 * i + 16, q.y * k1, 0), pon(sale + 64 * i + 32, q.z * k1, 0), pon(sale + 64 * i + 48, escondido ? sitio.cadera : t, 1);
  }
  if (static uint32_t n = 0; REXCVAR_GET(thecrew_piloto_notas) && ++n % 30 == 0)
    REXLOG_INFO("[piloto] {:.0f} km/h torso {:.0f} ladea {:.0f} tira {:.1f} pesa {:.3f} pie {:.2f} levanta {:.2f} inclina {:.2f} ({}) caben {}", v * 3.6, e.torso, e.ladea, p.tira, pesa, e.pie, levanta, inclina, c.inclinada, caben);
}
