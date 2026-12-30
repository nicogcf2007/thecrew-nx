// La prueba de acelerones de Wild Run (Drag), dentro de manejo.cpp. El guion (herramientas/pc_guiones.py, acelerones) avisa de cada paso y pregunta que ensenar con bloques
// GetSpeed que llevan uno de estos numeros en vez de un enlace; retos.cpp los trae aqui. Como en PC, segun sus fichas y sus textos: se calientan los neumaticos (zona buena de
// 42 a 67 grados), se sale con el semaforo en verde (0,2 s perfecto y 0,8 s bien; empuja 2 o medio segundo) y se cambia a mano en su momento. Cuenta la mejor de tres rondas.
namespace drag {
double Rojo(uint8_t* base, uint32_t motor) { return Real(base, motor + 0x10C); }  // rad/s donde empieza la zona roja
enum : uint32_t { kAviso = 0x7D10, kTexto, kTiempo, kGrados, kRonda, kHechas, kSuena, kCambio, kCalienta, kSemaforo, kVerde, kMeta, kOtra, kFin };
constexpr int kRondas = 3;
constexpr double kParacaidas = 65;  // metros en los que para despues de la meta: la valla de Chicago esta a 84
constexpr double kTarde = .8;  // segundos en el corte sin que el jugador cambie
enum Fase { kNada, kCalentando, kEsperando, kCorriendo, kAcabada };
struct Aviso { int tipo = 0, texto = 0; double tiempo = 0; };  // 1: texto; 2: texto y tiempo; 3: texto y grados
struct Estado {
  uint32_t coche = 0;     // el del jugador (ctl+624)
  Fase fase = kNada;
  int64_t visto = 0;      // cuando pregunto el guion por ultima vez
  double grados = 20, pisado = 0, tiempo = 0, metros = 0, empuja = 0, fuerza = 0, tope = 0, edad = 0, cortado = 0, frena = 0;
  int rueda = 0, salida = 0, hechas = 0, marcha = 0, suena = 0, cambio = 0;  // calidades: 1 mal, 2 bien, 3 perfecto
  double ultimo = 0, mejor = 0, media = 0;
  std::deque<Aviso> cola;
  Aviso muestra;
  int64_t cuando = 0;     // desde cuando
  bool arriba = false;    // el stick derecho
  bool otra = false, sigue = false;  // hay que volver a la salida; y la mision que empieza es otra ronda
};
Estado d;
std::mutex g_llave;
std::atomic<uint64_t> g_manual{0};  // el vehiculo que no cambia solo: ctl y ctl+624
std::atomic<bool> g_sube{false};    // con el cambio automatico puesto, el juego no atiende al stick derecho: la marcha que pide el jugador
int Zona(double grados) { return grados >= 42 && grados <= 67 ? 3 : grados >= 25 && grados <= 85 ? 2 : 1; }
int Elige(int calidad, int mal, int bien, int perfecto) { return calidad == 3 ? perfecto : calidad == 2 ? bien : mal; }
void Dice(int tipo, int texto, double tiempo = 0) { d.cola.push_back({tipo, texto, tiempo}); }

void Sale(int calidad) {
  d.salida = calidad;
  d.empuja = calidad == 3 ? 2 : calidad == 2 ? .5 : 0, d.fuerza = calidad == 3 ? 5 : 4;
  Dice(1, Elige(calidad, 39017, 39019, 39016));
  REXLOG_INFO("[drag] salida {} a los {:.2f} s, gas pisado hace {:.2f} s", calidad, d.tiempo, d.pisado);
}
double Valor(uint32_t que) {
  std::lock_guard<std::mutex> l(g_llave);
  const int64_t t = moto::Ahora();
  d.visto = t;
  switch (que) {
    case kAviso:
      if (!d.cola.empty()) return t - d.cuando >= (d.muestra.tipo == 2 ? 2100 : d.muestra.tipo == 1 ? 1200 : 0) ? d.cola.front().tipo : 0;
      return d.fase == kCalentando && t - d.cuando >= (d.muestra.tipo == 3 ? 900 : 1800) ? 3 : 0;
    case kTexto:
      if (t - d.cuando < 80) return d.muestra.texto;  // por si lo lee dos veces
      d.cuando = t;
      if (d.cola.empty()) d.muestra = {3, Elige(Zona(d.grados), 38594, 38595, 38593)};
      else d.muestra = d.cola.front(), d.cola.pop_front();
      return d.muestra.texto;
    case kTiempo: return d.muestra.tiempo;
    case kGrados: return std::floor(d.grados);
    case kRonda: return std::min(d.hechas + 1, kRondas);
    case kHechas: return d.hechas;
    case kSuena: return d.suena;
    case kCambio: d.suena = 0; return d.cambio + 1;
    case kCalienta:
      if (d.fase == kNada || d.fase == kAcabada) d.fase = kCalentando, d.grados = 20, d.rueda = d.salida = 0, d.cola.clear(), Dice(1, 38609);
      return 0;
    case kSemaforo:
      if (d.fase == kCalentando) {
        d.fase = kEsperando, d.rueda = Zona(d.grados), d.cola.clear();
        Dice(1, Elige(d.rueda, 39018, 39020, 39015)), Dice(1, 39054);
        REXLOG_INFO("[drag] ronda {}: neumaticos a {:.0f} grados, calidad {}", d.hechas + 1, d.grados, d.rueda);
      }
      return d.rueda;
    case kVerde:
      if (d.fase == kEsperando) {
        REXLOG_INFO("[drag] verde");
        d.fase = kCorriendo, d.tiempo = d.metros = d.empuja = d.tope = d.cortado = 0, d.marcha = 0, d.cola.clear();
        if (d.pisado > 0) Sale(d.pisado > .25 ? 1 : 3);  // a fondo desde antes: no vale; por un pelo, si
      }
      return 0;
    case kMeta:
      if (d.fase == kCorriendo) {
        d.fase = kAcabada, d.ultimo = d.tiempo, ++d.hechas, d.cola.clear();
        if (d.mejor <= 0 || d.ultimo < d.mejor) d.mejor = d.ultimo, d.media = d.ultimo > 0 ? d.metros / d.ultimo * 3.6 : 0;
        Dice(2, 38716, d.ultimo), Dice(2, 38712, d.mejor);
        REXLOG_INFO("[drag] ronda {}: {:.3f} s, {:.0f} m; la mejor, {:.3f} s", d.hechas, d.ultimo, d.metros, d.mejor);
      }
      return 0;
    case kOtra:
      if (d.fase == kAcabada && d.hechas < kRondas && !d.sigue) d.otra = d.sigue = true;
      return 0;
  }
  return 0;
}
void Empieza() {
  Estado e;
  if (d.sigue) e.coche = d.coche, e.hechas = d.hechas, e.ultimo = d.ultimo, e.mejor = d.mejor, e.media = d.media;
  d = e, g_manual = 0;
}
#if defined(_WIN32)
// Pruebas en el PC: un archivo "drag.txt" con "PMA" conduce solo, una letra por ronda: P lo hace bien, B regular, M mal y A sin tocar el cambio (stick derecho arriba)
std::atomic<uint64_t> g_pone{0};  // bit 63: conduce; stick derecho, gas y volante
void PonMando(uint8_t* e) {
  const uint64_t p = g_pone.load();
  if (p >> 63) e[14] = uint8_t(p >> 40), e[15] = uint8_t(p >> 32), e[6] = 0, e[7] = uint8_t(p >> 16), e[8] = uint8_t(p >> 8), e[9] = uint8_t(p);
}
void Piloto(uint8_t* base, const Vehiculo& c, double dt) {
  static char plan[20] = "";
  if (static uint32_t n = 0; n++ % 60 == 0) {
    *plan = 0;
    if (FILE* f = std::fopen("drag.txt", "r")) std::fscanf(f, "%19s", plan), std::fclose(f);
  }
  static V3 desde, hacia;
  static double pulsa = 0;
  if (!*plan) return g_pone.store(0);
  if (d.fase == kNada || d.fase == kAcabada) return g_pone.store(0);
  if (*plan == '3') d.hechas = std::max(d.hechas, kRondas - 1);  // "3P": solo la ultima ronda
  const char q = plan[std::min<size_t>(d.hechas, std::strlen(plan) - 1)];
  const V3 sitio = Lee(base, c.veh + 0x110), delante = Lee(base, c.veh + 0xF0);
  double gas = 0, volante = 0;
  if (d.fase == kCalentando) gas = q == 'M' ? 0 : q == 'B' ? (d.grados < 33 ? 1 : .33) : d.grados < 52 ? 1 : .33;
  if (d.fase == kCorriendo) {
    if (d.tiempo <= 0) desde = sitio, hacia = delante, pulsa = 0;
    gas = d.tiempo > (q == 'M' ? 1.2 : q == 'B' ? .5 : .05) ? 1 : 0;
    const V3 lado{hacia.y, -hacia.x, 0};
    const double fuera = (sitio - desde).por(lado), tuerce = delante.por(lado);
    volante = std::clamp(-fuera * .02 - tuerce * 1.5, -.4, .4);
    pulsa -= dt;
    const uint32_t motor = REX_LOAD_U32(c.veh + 0x228);
    if (q != 'A' && d.tiempo > .6 && pulsa < -.5 && Real(base, motor + 0xC0) > (q == 'P' ? .955 : q == 'B' ? .9 : .7) * Rojo(base, motor)) pulsa = .15;
  }
  g_pone = uint64_t(1) << 63 | uint64_t(pulsa > 0 ? 0x7FFF : 0) << 32 | uint64_t(gas * 255) << 16 | uint16_t(int16_t(volante * 32767));
}
#endif
void Paso(uint8_t* base, uint32_t ctl, double dt) {
  std::lock_guard<std::mutex> l(g_llave);
  if (d.fase == kNada || moto::Ahora() - d.visto > 3000) {  // no hay prueba, o la han dejado
    g_manual = 0;
#if defined(_WIN32)
    g_pone = 0;
#endif
    return;
  }
  if (REX_LOAD_U32(ctl + 624) != d.coche) return;
  const Vehiculo c = Mira(base, ctl);
  if (!c.veh) return;
  if (d.fase == kAcabada) {  // pasada la meta, el paracaidas: a 500 km/h la pista se acaba enseguida
    g_manual = 0;
    const V3 delante = Lee(base, c.veh + 0xF0), lineal = Lee(base, c.ctl + 1952);
    const double v = lineal.por(delante);
    if (static uint32_t n = 0; REXCVAR_GET(thecrew_manejo_notas) && ++n % 30 == 0) REXLOG_INFO("[drag] fase 4, frena: {:.1f} m/s, a {:.0f} m de la salida", v, d.metros);
    d.metros += std::max(v, 0.) * dt;
    if (d.frena <= 0) d.frena = std::max(v * v / (2 * kParacaidas), 15.);
    if (v > 3) Escribe(base, c.ctl + 1952, lineal - delante * std::min(d.frena * dt, v - 2));
    return;
  }
  const Mando m = LeeMando();
  // el cambio lo lleva el jugador, tambien si en las opciones lo tiene automatico; si se queda en el corte, cambia solo, tarde y mal
  const int stick = int16_t(moto::g_mando[1].load());
  if (stick > 20000 && !d.arriba) d.arriba = true, g_sube = d.fase == kCorriendo;
  if (stick < 12000) d.arriba = false;
  g_manual = d.fase == kCorriendo && REXCVAR_GET(thecrew_drag_manual) && d.cortado < kTarde ? uint64_t(c.ctl) << 32 | d.coche : 0;
#if defined(_WIN32)
  Piloto(base, c, dt);
#endif
  d.pisado = m.gas > .85 ? d.pisado + dt : 0;
  if (static uint32_t n = 0; REXCVAR_GET(thecrew_manejo_notas) && (++n % 30 == 0)) {
    const uint32_t motor = REX_LOAD_U32(c.veh + 0x228);
    REXLOG_INFO("[drag] fase {} gas {:.2f} grados {:.0f}, {:.0f} vueltas de {:.0f}, marcha {}, automatico {}, {:.1f} m/s, {:.2f} s, {:.0f} m, dt {:.4f}", int(d.fase), m.gas, d.grados, Real(base, motor + 0xC0) * 9.549,
                Rojo(base, motor) * 9.549, int(REX_LOAD_U32(REX_LOAD_U32(c.veh + 0x230) + 0xA8)) - 1, REX_LOAD_U8(c.ctl + 992), Lee(base, c.ctl + 1952).largo(), d.tiempo, d.metros, dt);
  }
  if (d.fase == kCalentando) d.grados = std::clamp(d.grados + (m.gas * 30 - 10) * dt, 15., 110.);
  if (d.fase != kCorriendo) return;
  const V3 delante = Lee(base, c.veh + 0xF0), lineal = Lee(base, c.ctl + 1952);
  const double v = lineal.por(delante);
  d.tiempo += dt, d.metros += std::max(v, 0.) * dt;
  if (!d.salida && (d.pisado > 0 || d.tiempo > 2)) Sale(d.tiempo <= .2 ? 3 : d.tiempo <= .8 ? 2 : 1);
  // el cambio: a cuantas vueltas iba justo antes, contra las de la zona roja
  const uint32_t motor = REX_LOAD_U32(c.veh + 0x228), caja = REX_LOAD_U32(c.veh + 0x230);
  const double vueltas = Real(base, motor + 0xC0) / std::max(Rojo(base, motor), 100.);
  const int marcha = int(REX_LOAD_U32(caja + 0xA8)) - 1;
  if (d.marcha > 0 && marcha == d.marcha + 1 && m.gas > .3 && (!REX_LOAD_U8(c.ctl + 992) || d.cortado > kTarde / 2)) {
    const int q = d.tope >= .93 && d.cortado < .35 ? 3 : d.tope >= .85 && d.cortado < .6 ? 2 : 1;
    d.cambio = q, d.suena = 1;
    if (q > 1) d.empuja = std::max(d.empuja, q == 3 ? .6 : .35), d.fuerza = q == 3 ? 5 : 4;
    Dice(1, Elige(q, 38594, 38595, 38593));
    REXLOG_INFO("[drag] cambio a {}: {:.2f} de la zona roja, {:.2f} s en el corte, calidad {}", marcha, d.tope, d.cortado, q);
    d.tope = d.cortado = 0;
  } else if (d.edad += dt; vueltas >= d.tope || d.edad > .5) d.tope = vueltas, d.edad = 0;  // lo mas alto de este medio segundo: al cambiar ya han bajado
  if (marcha == d.marcha) d.cortado = vueltas > .985 ? d.cortado + dt : std::max(d.cortado - dt, 0.);
  d.marcha = marcha;
  const double k = REXCVAR_GET(thecrew_drag_ventaja);
  double a = 0;
  if (d.empuja > 0) d.empuja -= dt, a += d.fuerza;
  if (d.tiempo < 4) a += d.rueda == 3 ? 1.2 : d.rueda == 1 ? -1.2 : 0;  // los neumaticos calientes agarran mas al arrancar
  if (a && k > 0 && m.gas > .5 && v > .5 && EnElSuelo(base, c.veh) >= 2) Escribe(base, c.ctl + 1952, lineal + delante * (a * k * dt));
}
}  // namespace drag
