// Pruebas de Wild Run que la 360 no conocia: puntos por derrapar y por volar. Los guiones adaptados (herramientas/pc_guiones.py) ensenan el
// marcador con un bloque GetSpeed cuyo VarEntID no es un enlace, sino que puntos quiere; aqui se cuentan y se le dan, y con ellos acaba la mision.
#include <algorithm>
#include <array>
#include <bit>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <iterator>
#include <string>
#include <unordered_map>
#include <vector>

#include <fmt/format.h>

#include <rex/cvar.h>
#include <rex/logging.h>

#include "thecrew_init.h"

REXCVAR_DEFINE_BOOL(thecrew_retos_coge, true, "The Crew", "Pruebas: que las fichas de las arenas se cojan al pasar (sin ello se pueden mirar de cerca)");
REXCVAR_DEFINE_BOOL(thecrew_retos_notas, false, "The Crew", "Pruebas: anotar los puntos de derrape y de salto");

double crew_drag_valor(uint32_t que);  // manejo.cpp
void crew_drag_jugador(uint32_t coche);
void crew_drag_empieza();
bool crew_drag_otra();
int crew_drag_puntos();

extern "C" REX_FUNC(sub_82345DC8);  // la mision en marcha, otra vez desde la salida
extern "C" REX_FUNC(sub_8266BB30);  // busca una entidad por su numero
extern "C" REX_FUNC(sub_82DD9B50);
extern "C" REX_FUNC(sub_82360FF0);
extern "C" REX_FUNC(sub_835933B0);  // en que vistas sale un objeto dibujado (r4: mascara; 0, en ninguna)

namespace {
constexpr uint32_t kDerrape = 0x7D01, kAire = 0x7D02;  // PUNTOS en pc_guiones.py
constexpr uint32_t kDrag = 0x7D10, kDragFin = 0x7D1D;  // ACELERON en pc_guiones.py: lo lleva drag.inc
double g_drag = -99;  // cuando pregunto por ultima vez
struct Reto {
  uint32_t que = 0;          // 0: ninguno en marcha
  double puntos = 0, visto = -99, cuadro = 0, vuelo = 0;
  uint32_t nodo = 0;         // el coche del jugador
  float sitio[3]{};
  double donde = 0;          // cuando estaba en ese sitio
  float corre = 0, lado = 0, anda = 0;  // m/s; cuanto de ello va de lado (0 a 1); y m/s segun el sitio, para las notas
  float antes[3]{};          // donde estaba el cuadro anterior, para las fichas
  float suma = 0;            // lo que va de derrape o de salto, para las notas
} g;
double Ahora() { return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); }

// El vehiculo del jugador, como lo busca GetSpeed (82EDF8C0), del jugador de esta consola (+0x278 su numero): {entidad, nodo con la fisica en +0x84}
std::pair<uint32_t, uint32_t> Vehiculo(PPCContext& ctx, uint8_t* base) {
  PPCContext x = ctx;
  x.r1.u64 = (ctx.r1.u32 - 0x200) & ~15u;
  const uint32_t app = REX_LOAD_U32(0x83AFE088), jugadores = REX_LOAD_U32(app + 0x14D0);
  const uint32_t jugador = jugadores ? uint32_t(REX_LOAD_U32(jugadores + 0x308)) : 0, mundo = REX_LOAD_U32(app + 0x14CC), hueco = x.r1.u32 + 0x50;
  if (static uint32_t n = 0; (!jugador || !mundo) && n++ % 30 == 0) REXLOG_INFO("[retos] jugador {:X} mundo {:X}", jugador, mundo);
  if (!jugador || !mundo) return {};
  x.r3.u64 = hueco, x.r4.u64 = mundo + 0x80, x.r5.u64 = jugador + 0x278;
  sub_8266BB30(x, base);
  const uint32_t it = REX_LOAD_U32(hueco);
  if (static uint32_t n = 0; REXCVAR_GET(thecrew_retos_notas) && n++ % 30 == 0)
    REXLOG_INFO("[retos] jugador {:X} id {:08X}{:08X}, mundo {:X} fin {:X}, hallado {:X} -> {:X}", jugador, REX_LOAD_U32(jugador + 0x278), REX_LOAD_U32(jugador + 0x27C), mundo, REX_LOAD_U32(mundo + 0x84), it, it ? uint32_t(REX_LOAD_U32(it + 0x10)) : 0);
  if (!it || it == REX_LOAD_U32(mundo + 0x84)) return {};
  x.r3.u64 = REX_LOAD_U32(it + 0x10);
  sub_82DD9B50(x, base);
  const uint32_t v = x.r3.u32;
  if (!v) return {};
  sub_82360FF0(x, base);
  return {v, x.r3.u32};
}
}  // namespace

// Las fichas de las arenas: objetos que pone herramientas/pc_misiones.py con un numero 0x20000000 7Epppnnn, donde ppp son los puntos entre 100. El
// objeto solo da el sitio y los puntos; lo que se ve es una pieza fija del mapa (herramientas/pc_junta.py), que aqui se esconde fuera de la prueba y al cogerla
namespace {
struct Ficha {
  float sitio[3];
  int vale;
  bool cogida;
};
struct Pieza {
  uint32_t objeto, vistas;  // lo que se dibuja; en que vistas sale
  float sitio[3];
  bool fuera;               // escondida
};
std::vector<Ficha> g_fichas;
std::unordered_map<uint32_t, Pieza> g_piezas;  // por su instancia en el sector (48 bytes)
double g_busca = 0;
constexpr float kAlcance = 4.5f;  // metros; en PC, 4 alrededor de la ficha
// graphics\\vehicles\\wildrun\\ficha_793f3b6.xbg ... 793f3bd: los modelos que pone pc_junta.py, por la clave de su ruta
constexpr uint64_t kMallas[] = {0x7AAEE02DC717E193, 0x3DEC3FC3F2DD0803, 0x4FAA05A65CB13C8D, 0x72CE529080C68952, 0x08E8DA48697BD51D, 0x47CAB71B1B60544C, 0x83F662FAAB0BC647};
bool EsFicha(uint8_t* base, uint32_t i) {  // una instancia de un sector: lo que se dibuja en +0, el choque en +4
  const uint32_t objeto = REX_LOAD_U32(i), malla = objeto && !REX_LOAD_U32(i + 4) ? uint32_t(REX_LOAD_U32(objeto + 0x10)) : 0;
  return malla && std::find(std::begin(kMallas), std::end(kMallas), uint64_t(REX_LOAD_U64(malla + 0x18))) != std::end(kMallas);
}
void Viste(PPCContext& ctx, uint8_t* base, uint32_t i, Pieza& p, bool fuera) {
  p.fuera = fuera;
  if (REX_LOAD_U32(i) != p.objeto || !EsFicha(base, i)) return;  // el sector ya no esta
  PPCContext x = ctx;
  x.r1.u64 = (ctx.r1.u32 - 0x200) & ~15u;
  x.r3.u64 = p.objeto, x.r4.u64 = fuera ? 0 : p.vistas;
  sub_835933B0(x, base);
}
bool Toca(const Pieza& p) {  // se ve: es de una ficha de la prueba en marcha, sin coger
  return std::any_of(g_fichas.begin(), g_fichas.end(), [&](const Ficha& f) {
    return !f.cogida && std::hypot(f.sitio[0] - p.sitio[0], f.sitio[1] - p.sitio[1], f.sitio[2] - p.sitio[2]) < 1;
  });
}
void Repasa(PPCContext& ctx, uint8_t* base) {
  for (auto it = g_piezas.begin(); it != g_piezas.end();) {
    if (REX_LOAD_U32(it->first) != it->second.objeto || !EsFicha(base, it->first)) { it = g_piezas.erase(it); continue; }
    if (const bool fuera = !Toca(it->second); fuera != it->second.fuera) Viste(ctx, base, it->first, it->second, fuera);
    ++it;
  }
}
void Busca(PPCContext& ctx, uint8_t* base) {
  // las entidades del mundo, en una lista: siguiente en +0, numero en +8, entidad en +0x10
  const uint32_t mundo = REX_LOAD_U32(REX_LOAD_U32(0x83AFE088) + 0x14CC), fin = mundo ? uint32_t(REX_LOAD_U32(mundo + 0x84)) : 0;
  g_fichas.clear();
  uint32_t n = 0;
  for (uint32_t k = fin ? uint32_t(REX_LOAD_U32(fin)) : 0; k && k != fin && n < 200000; k = REX_LOAD_U32(k), ++n) {
    const uint32_t id = REX_LOAD_U32(k + 0xC), e = REX_LOAD_U32(k + 0x10);
    if (REX_LOAD_U32(k + 8) != 0x20000000 || id >> 24 != 0x7E || !e) continue;
    Ficha f{{}, int(id >> 12 & 0xFFF) * 100, false};
    for (int i = 0; i < 3; ++i) f.sitio[i] = std::bit_cast<float>(uint32_t(REX_LOAD_U32(e + 0x1B0 + 4 * i)));
    g_fichas.push_back(f);
  }
  Repasa(ctx, base);
  REXLOG_INFO("[retos] {} fichas entre {} entidades, {} de {} piezas a la vista", g_fichas.size(), n,
              std::count_if(g_piezas.begin(), g_piezas.end(), [](const auto& p) { return !p.second.fuera; }), g_piezas.size());
}
void Coge(PPCContext& ctx, uint8_t* base, uint32_t v, double t) {
  if (g_fichas.empty()) {
    if (t - g_busca < 2) return;
    g_busca = t;
    Busca(ctx, base);
  }
  float p[3], a[3];
  for (int i = 0; i < 3; ++i) p[i] = std::bit_cast<float>(uint32_t(REX_LOAD_U32(v + 0x1B0 + 4 * i))), a[i] = g.antes[i], g.antes[i] = p[i];
  float d2 = 0, d[3];
  for (int i = 0; i < 3; ++i) d[i] = p[i] - a[i], d2 += d[i] * d[i];
  if (d2 > 900) d2 = 0;  // ha aparecido en otro sitio
  for (Ficha& f : g_fichas) {
    if (f.cogida) continue;
    // lo mas cerca que ha pasado desde el cuadro anterior
    float u = 0;
    if (d2 > 0) for (int i = 0; i < 3; ++i) u += (f.sitio[i] - a[i]) * d[i] / d2;
    u = d2 > 0 ? std::clamp(u, 0.f, 1.f) : 1.f;
    float r = 0;
    for (int i = 0; i < 3; ++i) r += std::pow(a[i] + (p[i] - a[i]) * u - f.sitio[i], 2.f);
    if (r > kAlcance * kAlcance || !REXCVAR_GET(thecrew_retos_coge)) continue;
    f.cogida = true, g.puntos += f.vale;
    Repasa(ctx, base);
    if (REXCVAR_GET(thecrew_retos_notas)) REXLOG_INFO("[retos] ficha de {} puntos", f.vale);
  }
}

// Las piezas de los nueve sectores que hay alrededor del jugador. Solo se miran cuando un sector cambia o le entran piezas: lista en +0x964, cuantas en
// +0x968 (por 0x4000), por colocar en +0x980
void Sectores(PPCContext& ctx, uint8_t* base) {
  static std::array<std::array<uint32_t, 5>, 9> s_vistos{};
  const uint32_t mapa = REX_LOAD_U32(REX_LOAD_U32(0x83AFE088) + 0x14C8);
  bool nuevas = false;
  for (int k = 0; mapa && k < 9; ++k) {
    const uint32_t hueco = REX_LOAD_U32(mapa + 0x524 + 4 * k), carga = hueco ? uint32_t(REX_LOAD_U32(hueco + 4)) : 0, s = carga ? uint32_t(REX_LOAD_U32(carga + 0x40)) : 0;
    std::array<uint32_t, 5> v{s};
    if (s) v = {s, REX_LOAD_U32(s + 4), REX_LOAD_U32(s + 0x964), REX_LOAD_U32(s + 0x968), REX_LOAD_U32(s + 0x980)};
    if (v == s_vistos[k]) continue;
    s_vistos[k] = v;
    if (!v[2]) continue;
    const auto lee = [&](uint32_t o) { return std::bit_cast<float>(uint32_t(REX_LOAD_U32(s + o))); };
    const float centro[3] = {(REX_LOAD_U8(s + 4) * 8 + REX_LOAD_U8(s + 6)) * 768.f + 384, (REX_LOAD_U8(s + 5) * 8 + REX_LOAD_U8(s + 7)) * 768.f + 384, (lee(8) + lee(12)) / 2};
    for (uint32_t i = v[2], n = v[3] >> 14; n; --n, i += 48) {
      if (!EsFicha(base, i)) continue;
      const uint32_t objeto = REX_LOAD_U32(i);
      if (const auto it = g_piezas.find(i); it != g_piezas.end() && it->second.objeto == objeto) continue;
      const uint32_t ficha = REX_LOAD_U32(REX_LOAD_U32(REX_LOAD_U32(0x83BD69B0)) + 4 * REX_LOAD_U32(objeto + 0x1C));
      const uint32_t vistas = ficha ? uint32_t(REX_LOAD_U32(ficha + 28)) : 0;
      if (!vistas) { s_vistos[k] = {}; continue; }  // aun no ha salido a escena
      Pieza p{objeto, vistas, {}, false};
      for (int c = 0; c < 3; ++c) p.sitio[c] = centro[c] + float(int16_t(REX_LOAD_U16(i + 0x1E + 2 * c))) * (c < 2 ? 384.f : 1000.f) / 32767.f;
      g_piezas[i] = p, nuevas = true;
    }
  }
  if (!nuevas) return;
  Repasa(ctx, base);
  if (REXCVAR_GET(thecrew_retos_notas)) {
    const Pieza& p = g_piezas.begin()->second;
    REXLOG_INFO("[retos] {} piezas de fichas en los sectores; una en {:.1f} {:.1f} {:.1f}, vistas {:X}", g_piezas.size(), p.sitio[0], p.sitio[1], p.sitio[2], p.vistas);
  }
}
void Empieza(uint32_t que) {
  g_fichas.clear(), g_busca = 0;
  g.que = que, g.puntos = g.vuelo = 0, g.cuadro = Ahora(), g.suma = 0;
  REXLOG_INFO("[retos] empieza {}", que == kDerrape ? "el derrape" : "el vuelo");
}
// Un metodo de la fisica del vehiculo: 0x160 ruedas en el suelo, 0x19C velocidad en km/h
PPCContext Metodo(PPCContext& de, uint8_t* base, uint32_t f, uint32_t cual) {
  PPCContext ctx = de;
  ctx.r1.u64 = (de.r1.u32 - 0x200) & ~15u;
  ctx.r3.u64 = f;
  REX_CALL_INDIRECT_FUNC(REX_LOAD_U32(REX_LOAD_U32(f) + cual));
  return ctx;
}
}  // namespace

// En cada cuadro de una mision (piezas.cpp)
void crew_retos_cuadro(PPCContext& ctx, uint8_t* base) {
#if defined(_WIN32)
  void crew_retos_panel(PPCContext&, uint8_t*);
  crew_retos_panel(ctx, base);
#endif
  Sectores(ctx, base);
  const double t = Ahora();
  if (t - g_drag < 3) {
    const uint32_t nodo = Vehiculo(ctx, base).second, f = nodo ? uint32_t(REX_LOAD_U32(nodo + 0x84)) : 0;
    if (f) crew_drag_jugador(REX_LOAD_U32(f + 0xB8));
    if (crew_drag_otra()) {  // la ronda siguiente: los bloques del guion recuerdan por donde iban, asi que empieza como con Reintentar
      PPCContext x = ctx;
      x.r1.u64 = (ctx.r1.u32 - 0x200) & ~15u;
      x.r3.u64 = REX_LOAD_U32(0x83AFE088);
      sub_82345DC8(x, base);
    }
  }
  if (!g.que || t - g.visto > 5) return void(g.que = 0);
  const auto [v, nodo] = Vehiculo(ctx, base);
  const uint32_t f = v && nodo ? uint32_t(REX_LOAD_U32(nodo + 0x84)) : 0;
  g.nodo = nodo;
  if (static uint32_t n = 0; !f && REXCVAR_GET(thecrew_retos_notas) && n++ % 30 == 0) REXLOG_INFO("[retos] sin coche: {:X} {:X}", v, nodo);
  if (!f) return;
  const double dt = t - g.cuadro;
  g.cuadro = t;
  if (dt <= 0 || dt > 1) return;
  const int suelo = Metodo(ctx, base, f, 0x160).r3.s32;
  // Lo que corre lo dice el juego; lo que va de lado, hacia donde se ha movido en la ultima decima contra la matriz del coche (+0x180: derecha,
  // delante, arriba, sitio)
  g.corre = Metodo(ctx, base, f, 0x19C).f1.f64 / 3.6;
  if (t - g.donde > 0.1) {
    const auto lee = [&](uint32_t o) { return std::bit_cast<float>(uint32_t(REX_LOAD_U32(v + o))); };
    float d[3];
    for (int i = 0; i < 3; ++i) d[i] = lee(0x1B0 + 4 * i) - g.sitio[i], g.sitio[i] = lee(0x1B0 + 4 * i);
    const float r = std::hypot(d[0], d[1], d[2]);
    g.lado = r > 0.05f && r < 100 ? std::fabs(d[0] * lee(0x180) + d[1] * lee(0x184) + d[2] * lee(0x188)) / r : 0;
    g.anda = r / float(t - g.donde), g.donde = t;
  }
  const float corre = g.corre, resbala = g.corre * g.lado;
  if (g.que == kDerrape) {
    // de lado y con velocidad: mas de 2 m/s de resbalon yendo a mas de 30 km/h. Unos 100 puntos por segundo en un derrape corriente
    if (suelo && corre > 8 && resbala > 2) g.puntos += dt * std::min(resbala, 10.f) * std::min(corre, 40.f), g.suma += float(dt);
  } else {
    // en el aire: 250 por segundo a partir de medio segundo, y la mitad mas cuanto mas dura
    g.vuelo = suelo ? 0 : g.vuelo + dt;
    if (g.vuelo > 0.3 && corre > 3) g.puntos += dt * 250 * (1 + g.vuelo), g.suma += float(dt);
    Coge(ctx, base, v, t);
  }
  if (static uint32_t n = 0; REXCVAR_GET(thecrew_retos_notas) && n++ % 15 == 0)
    REXLOG_INFO("[retos] {:.0f} puntos; velocidad {:.1f} ({:.1f}), resbala {:.1f}, {} ruedas en el suelo de {}, {:.1f} s sumando", g.puntos, corre, g.anda, resbala, suelo, REX_LOAD_U32(REX_LOAD_U32(REX_LOAD_U32(f + 0xB8) + 0xDD4) + 0x24C), g.suma);
}
// En cada cuadro conduciendo (paquetes.cpp). Acabada la prueba, las fichas que quedan se van
void crew_retos_mapa(const PPCContext& de, uint8_t* base) {
  PPCContext ctx = de;
  Sectores(ctx, base);
  if (g_fichas.empty() || Ahora() - g.visto < 5) return;
  g_fichas.clear();
  Repasa(ctx, base);
}
int crew_retos_puntos() { return g.que ? int(g.puntos) : -1; }

extern "C" REX_FUNC(__imp__sub_82EDF8C0);
extern "C" REX_FUNC(sub_82EDF8C0) {
  const uint32_t que = REX_LOAD_U32(ctx.r3.u32 + 0x14);
  if (que >= kDrag && que < kDragFin) return void((g_drag = Ahora(), ctx.f1.f64 = crew_drag_valor(que)));
  if (que != kDerrape && que != kAire) return __imp__sub_82EDF8C0(ctx, base);
  if (g.que != que) Empieza(que);
  g.visto = Ahora();
  ctx.f1.f64 = std::floor(g.puntos);
}

// Los puntos con los que acaba la mision (bloque PointRace, metodo +0x54): los de derrapar o volar, que son los que ensena la pantalla final
extern "C" REX_FUNC(__imp__sub_82EC6AC0);
extern "C" REX_FUNC(sub_82EC6AC0) {
  __imp__sub_82EC6AC0(ctx, base);
  if (REXCVAR_GET(thecrew_retos_notas)) REXLOG_INFO("[retos] la mision da {} puntos, la prueba {}", ctx.f1.f64, crew_retos_puntos());
  if (g.que) ctx.f1.f64 = std::floor(g.puntos);
  else if (const int media = crew_drag_puntos(); media >= 0) ctx.f1.f64 = media;  // Drag: la media de la mejor ronda, en km/h
}

// Por donde va un guion: con las notas puestas queda escrito cada bloque que empieza o acaba (numero en +8)
namespace {
void Vuelca(uint8_t* base, const char* que, uint32_t a) {
  std::string s;
  for (uint32_t d = 0; d < 0x50; d += 4) s += fmt::format(" {:X}", uint32_t(REX_LOAD_U32(a + d)));
  REXLOG_INFO("[guion] {} {:08X}:{}", que, a, s);
}
}  // namespace
extern "C" REX_FUNC(__imp__sub_82EF04D0);
extern "C" REX_FUNC(sub_82EF04D0) {  // el bloque Start
  if (REXCVAR_GET(thecrew_retos_notas)) Vuelca(base, "empieza", ctx.r3.u32);
  g.que = 0;  // otra mision, o la misma otra vez: a contar de cero
  crew_drag_empieza();
  __imp__sub_82EF04D0(ctx, base);
}
extern "C" REX_FUNC(__imp__sub_82CBB7D8);
extern "C" REX_FUNC(sub_82CBB7D8) {  // un bloque acaba: si lleva puesto +0x34, dispara la salida
  if (REXCVAR_GET(thecrew_retos_notas)) Vuelca(base, "acaba", ctx.r3.u32);
  __imp__sub_82CBB7D8(ctx, base);
}

#if defined(_WIN32)
// Pruebas en el PC: con un archivo "panel" que lleve un numero, el panel de la mision (arriba a la izquierda) es de ese tipo
#include <cstdio>
namespace {
uint32_t g_hud[2]{};
int g_panel = -1;
}  // namespace
extern "C" REX_FUNC(sub_82CCBA10);  // avisa del tipo de panel
extern "C" REX_FUNC(__imp__sub_82D63AB0);
extern "C" REX_FUNC(sub_82D63AB0) {
  g_hud[0] = ctx.r3.u32, g_hud[1] = ctx.r4.u32;
  __imp__sub_82D63AB0(ctx, base);
}
void crew_retos_panel(PPCContext& ctx, uint8_t* base) {
  static int n = 0;
  if (!g_hud[0] || ++n % 4) return;
  FILE* f = std::fopen("panel", "r");
  int v = -1;
  if (f) {
    if (std::fscanf(f, "%x", &v) != 1) v = -1;
    std::fclose(f);
  }
  if (v == g_panel) return;
  g_panel = v;
  PPCContext x = ctx;
  x.r1.u64 = (ctx.r1.u32 - 0x200) & ~15u;
  x.r3.u64 = REX_LOAD_U32(0x83AFE088) + 0x2100, x.r4.u64 = uint32_t(v);
  sub_82CCBA10(x, base);
  REXLOG_INFO("[retos] panel de tipo {:X}", v);
}

// De donde sale el texto del panel: enlace -> bloque -> numero -> texto
extern "C" REX_FUNC(sub_8246DA98);
extern "C" REX_FUNC(sub_8246DB00);
extern "C" REX_FUNC(__imp__sub_82D66E58);
namespace {
uint32_t Destino(PPCContext& ctx, uint8_t* base, uint32_t mision, uint32_t enlace, uint32_t& extra) {
  PPCContext x = ctx;
  x.r1.u64 = (ctx.r1.u32 - 0x200) & ~15u;
  x.r3.u64 = mision, x.r4.u64 = enlace;
  sub_8246DA98(x, base);
  if (!x.r3.u32) return 1;
  const uint32_t t = REX_LOAD_U32(x.r3.u32 + 0x10);
  x.r3.u64 = mision, x.r4.u64 = t, x.r5.u64 = x.r1.u32 + 0x60;
  sub_8246DB00(x, base);
  extra = REX_LOAD_U32(x.r1.u32 + 0x60);
  return x.r3.u32;
}
}  // namespace
extern "C" REX_FUNC(sub_82D66E58) {
  if (REXCVAR_GET(thecrew_retos_notas)) {
    const uint32_t a = ctx.r3.u32, m = REX_LOAD_U32(a + 4);
    uint32_t e = 0;
    const uint32_t d = Destino(ctx, base, m, REX_LOAD_U32(a + 0x38), e);
    REXLOG_INFO("[panel] bloque {:X}, enlace {:X} -> {:X} (dato {:X})", REX_LOAD_U32(a + 8), REX_LOAD_U32(a + 0x38), d, e);
    if (d > 0x40000000) {
      Vuelca(base, "mensaje", d);
      uint32_t e2 = 0;
      for (uint32_t c = 0x8; c < 0x20; c += 4) {
        const uint32_t l = REX_LOAD_U32(d + c);
        if (!l || l > 0x100000) continue;
        const uint32_t v = Destino(ctx, base, m, l, e2);
        REXLOG_INFO("[panel]   +{:X} enlace {:X} -> {:X} (dato {:X})", c, l, v, e2);
        if (v > 0x40000000) Vuelca(base, "numero", v);
        if (e2 > 0x40000000) Vuelca(base, "dato", e2);
      }
    }
  }
  __imp__sub_82D66E58(ctx, base);
}
extern "C" REX_FUNC(__imp__sub_82EE1CF0);
extern "C" REX_FUNC(sub_82EE1CF0) {  // FromTextID: el texto de un numero
  const uint32_t sale = ctx.r3.u32, a = ctx.r4.u32;
  __imp__sub_82EE1CF0(ctx, base);
  if (!REXCVAR_GET(thecrew_retos_notas)) return;
  std::string t;
  const uint32_t n = REX_LOAD_U32(sale + 0x10), p = REX_LOAD_U32(sale + 0x14) >= 8 ? uint32_t(REX_LOAD_U32(sale)) : sale;
  for (uint32_t i = 0; i < n && i < 80; i++) t += char(REX_LOAD_U16(p + 2 * i));
  Vuelca(base, "texto", a);
  REXLOG_INFO("[panel] texto de {} letras: {}", n, t);
}
#endif
