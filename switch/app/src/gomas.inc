// Las ruedas de los Monster chocan, dentro de manejo.cpp. PC les pone ExternalTires (herramientas/pc_biblios.py) y la 360 no conoce ese campo: para ella la rueda es solo un rayo
// hacia abajo y la forma fisica se acaba en la carroceria, medio metro mas adentro. Dos cilindros por rueda, hijos de la lista de formas del coche: uno casi del tamano de la
// goma, para lo que se mueve (coches, bidones), y otro mas pequeno para lo fijo (paredes, postes), que no llega a los bordillos ni a las rampas: ahi sigue mandando el rayo
constexpr uint32_t kCoches = 0x004000AA, kMundo = 0x008000AA;  // lo que llevan en +12: el material de la carroceria y una marca nuestra
constexpr uint32_t kTablaVehiculo = 0x8217D1B0, kTablaCilindro = 0x821A5E04, kTablaLista = 0x821A5E94, kFijo = 5;
constexpr float kGomaCoches = .94f, kGomaMundo = .60f;
bool EsGoma(uint8_t* base, uint32_t f) { return f && REX_LOAD_U32(f) == kTablaCilindro && (REX_LOAD_U32(f + 12) == kCoches || REX_LOAD_U32(f + 12) == kMundo); }
struct Llanta { V3 sitio; float radio = 0, ancho = 0; };
Llanta LeeLlanta(uint8_t* base, uint32_t veh, uint32_t i) {
  const uint32_t rueda = REX_LOAD_U32(veh + 0x240) + i * kRueda, gomas = REX_LOAD_U32(veh + 0x23C), goma = gomas ? uint32_t(REX_LOAD_U32(gomas + 0xE0 * i + 0xCC)) : 0;
  return {Lee(base, rueda + 0x60), goma ? Real(base, goma + 0x3D8) : 0.f, Real(base, rueda + 0x1A0)};
}
// Los cilindros siguen a la suspension, y la caja de la lista los abarca
void Rueda(uint8_t* base, const Vehiculo& c) {
  const uint32_t cuerpo = REX_LOAD_U32(c.ctl + 0x18), lista = cuerpo ? uint32_t(REX_LOAD_U32(cuerpo + 0x10)) : 0;
  if (!lista || REX_LOAD_U32(lista) != kTablaLista) return;
  const uint32_t hijas = REX_LOAD_U32(lista + 24), n = REX_LOAD_U32(lista + 28);
  uint32_t k = 0;
  for (uint32_t j = 0; j < n && k < 8; ++j) {
    const uint32_t f = REX_LOAD_U32(hijas + 16 * j);
    if (!EsGoma(base, f)) continue;
    const Llanta l = LeeLlanta(base, c.veh, k++ / 2);
    if (l.radio < .3f) continue;
    const float r = l.radio * (REX_LOAD_U32(f + 12) == kCoches ? kGomaCoches : kGomaMundo), borde = Real(base, f + 16);
    Pon(base, f + 20, r - borde), Pon(base, f + 44, r), Pon(base, f + 60, r);
    for (const uint32_t v : {f + 32, f + 48}) {
      const bool derecha = Real(base, v) > Real(base, v == f + 32 ? f + 48 : f + 32);
      Pon(base, v, float(l.sitio.x) + (derecha ? 1 : -1) * (l.ancho - borde)), Pon(base, v + 4, float(l.sitio.y)), Pon(base, v + 8, float(l.sitio.z));
    }
    const float lejos[3] = {float(std::abs(l.sitio.x)) + l.ancho, float(std::abs(l.sitio.y)) + l.radio, float(std::abs(l.sitio.z)) + l.radio};
    for (int e = 0; e < 3; ++e)
      if (const float centro = std::abs(Real(base, lista + 64 + 4 * e)); Real(base, lista + 48 + 4 * e) < lejos[e] + centro) Pon(base, lista + 48 + 4 * e, lejos[e] + centro + .1f);
  }
}
