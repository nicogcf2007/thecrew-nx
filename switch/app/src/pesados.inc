// Los Monster Truck y los Drag de Wild Run, dentro de manejo.cpp. Su fisica es la del juego con las fichas de PC (herramientas/pc_biblios.py); aqui esta lo que
// en PC hace el programa y la 360 no tiene.
//  - Monster: con el stick se echa el morro abajo o arriba (en PC, 6 rad/s2 para los dos lados). En el aire, siempre; en el suelo, atras y con gas levanta las ruedas
//    de delante y adelante frenando las de atras, como mucho hasta un punto del que vuelve solo.
void Inclina(uint8_t* base, const Vehiculo& c, double dt) {
  const double k = REXCVAR_GET(thecrew_monster_inclina);
  if (k <= 0) return;
  const V3 derecha = Lee(base, c.veh + 0xE0), delante = Lee(base, c.veh + 0xF0), arriba = Lee(base, c.veh + 0x100);
  const uint32_t ruedas = REX_LOAD_U32(c.veh + 0x240);
  const auto peso = [&](uint32_t i) { return Real(base, ruedas + i * kRueda + 0x120); };
  const bool suelo_delante = peso(0) + peso(1) > 500.f, suelo_detras = peso(2) + peso(3) > 500.f;
  const Mando m = LeeMando();
  if (std::abs(m.y) < .35) return;
  const V3 angular = Lee(base, c.ctl + 1968);
  const double v = Lee(base, c.ctl + 1952).por(delante), cabeceo = std::asin(std::clamp(delante.z, -1., 1.)), ritmo = angular.por(derecha);
  double pide = -m.y * 6 * k, tope = 2.4;  // positivo: el morro sube
  if (suelo_delante || suelo_detras) {
    if (arriba.z < .4) return;
    // en el suelo, contra el peso: hasta unos 40 grados con el morro arriba y 25 abajo
    const bool alza = m.y < 0 && suelo_detras && m.gas > .4 && v > 1, clava = m.y > 0 && suelo_delante && m.freno > .4 && v > 5;
    if (!alza && !clava) return;
    pide *= 1.35, tope = std::max(0., alza ? (.7 - cabeceo) * 2.6 : (.42 + cabeceo) * 2.6);
  }
  if (std::abs(ritmo) >= tope && ritmo * pide > 0) return;
  Escribe(base, c.ctl + 1968, angular + derecha * std::clamp(pide * dt, -std::max(tope + ritmo, 0.), std::max(tope - ritmo, 0.)));
}

//  - Drag: los ruedines de detras. En PC son parte de la forma fisica del coche y es lo que para el morro; aqui solo se ven, el coche se empina 16 grados y se queda
//    apoyado en los bajos, sin peso en las ruedas que empujan. Si la punta se mete en el suelo, el suelo la empuja.
struct Ruedin { float delante, detras, y, z; };  // donde estan los ejes de cada Drag (para saber cual es) y la punta de sus ruedines, en el coche (herramientas/pc_monster.py)
constexpr Ruedin kRuedines[] = {{1.42f, -1.28f, -3.20f, 0.f},   {1.37f, -1.23f, -2.69f, -.08f}, {1.50f, -1.35f, -3.00f, -.08f}, {1.43f, -1.33f, -3.01f, -.08f}, {1.32f, -1.32f, -2.90f, -.04f},
                                {1.53f, -1.41f, -3.20f, -.09f}, {1.16f, -1.47f, -3.00f, 0.f},   {1.32f, -1.19f, -3.00f, .02f},  {1.33f, -1.39f, -2.96f, .05f},  {1.18f, -1.24f, -2.90f, -.02f}};
bool EsDrag(uint8_t* base, uint32_t veh) {  // por el apoyo de su aleron de atras, que no lleva nadie mas (herramientas/pc_aero.py)
  const uint32_t aire = REX_LOAD_U32(veh + 0x244), ejes = aire ? uint32_t(REX_LOAD_U32(aire + 0xC8)) : 0;
  return ejes && Real(base, ejes + 4) < -1.2f;
}
void Apoya(uint8_t* base, const Vehiculo& c, double dt) {
  if (!REXCVAR_GET(thecrew_drag_ruedines)) return;
  const uint32_t ruedas = REX_LOAD_U32(c.veh + 0x240), gomas = REX_LOAD_U32(c.veh + 0x23C);
  const double d0 = Real(base, ruedas + 0x64), d2 = Real(base, ruedas + 2 * kRueda + 0x64);
  const auto lejos = [&](const Ruedin& r) { return std::abs(r.delante - d0) + std::abs(r.detras - d2); };
  const Ruedin& r = *std::min_element(std::begin(kRuedines), std::end(kRuedines), [&](const Ruedin& a, const Ruedin& b) { return lejos(a) < lejos(b); });
  V3 suelo, normal;
  int pisa = 0;
  for (uint32_t i = 2; i < 4 && gomas; ++i) {
    const uint32_t w = REX_LOAD_U32(gomas + 0xE0 * i + 0xCC);  // la goma: +0x270 la normal del suelo, +0x280 donde pisa, +0x2A0 el peso
    if (w && Real(base, w + 0x2A0) > 1.f) suelo = suelo + Lee(base, w + 0x280), normal = normal + Lee(base, w + 0x270), ++pisa;
  }
  if (!pisa || normal.largo() < .5) return;
  suelo = suelo * (1. / pisa), normal = normal * (1. / normal.largo());
  const V3 derecha = Lee(base, c.veh + 0xE0), delante = Lee(base, c.veh + 0xF0), arriba = Lee(base, c.veh + 0x100);
  const double hundida = (suelo - Lee(base, c.veh + 0x110) - delante * r.y - arriba * r.z).por(normal);
  if (hundida <= 0 || hundida > 1) return;
  // la punta sale a 6 por segundo de lo que se ha metido, como mucho a 1 m/s. El peso del coche, a 14 cm por detras del medio; giro2 es su inercia entre su masa
  constexpr double kGiro2 = 1.9;
  const V3 lineal = Lee(base, c.ctl + 1952), angular = Lee(base, c.ctl + 1968), brazo = delante * (r.y + .14) + arriba * (r.z - .3);
  const double palanca = brazo.cruz(normal).por(derecha), va = lineal.por(normal) + angular.por(derecha) * palanca, falta = std::min(hundida * 6, 1.) - va;
  if (falta <= 0) return;
  const double empuje = std::min(falta / (1 + palanca * palanca / kGiro2), 40 * dt);
  Escribe(base, c.ctl + 1952, lineal + normal * empuje);
  Escribe(base, c.ctl + 1968, angular + derecha * (palanca * empuje / kGiro2));
}

//  - Monster hundido: el juego coloca los coches con el centro casi a ras de suelo. A los mas altos (el Hummer) les quedan las ruedas 1,5 m por debajo, no tocan nada y el
//    coche se queda sobre los bajos sin poder moverse, tambien al recolocarlo. Si esta quieto, derecho y sin peso en ninguna rueda, sube a 1,2 m/s hasta que apoyen
//    (como mucho 1,9 m, y no lo repite hasta que haya pisado)
void Saca(uint8_t* base, const Vehiculo& c, double dt) {
  struct Hundido { uint32_t veh = 0; double quieto = 0, sube = 0; };
  static Hundido todos[8];
  static uint32_t turno = 0;
  Hundido* h = std::find_if(std::begin(todos), std::end(todos), [&](const Hundido& x) { return x.veh == c.veh; });
  if (h == std::end(todos)) h = &todos[turno++ % 8], *h = {c.veh};
  if (EnElSuelo(base, c.veh)) return void(h->quieto = h->sube = 0);
  const V3 v = Lee(base, c.ctl + 1952);
  if (h->sube > 1.6 || Lee(base, c.veh + 0x100).z < .8) return;
  if (h->quieto < .3) return void(h->quieto = v.largo() < .6 ? h->quieto + dt : 0);
  h->sube += dt;
  Escribe(base, c.ctl + 1952, V3{0, 0, std::max(v.z, 1.2)});
}
