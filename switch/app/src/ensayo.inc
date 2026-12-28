// Pruebas en el PC, dentro de manejo.cpp: ensayos de conduccion en segundos del juego (el PC va cargado y los del reloj no valen).
// Un archivo "ensayo.txt" con lineas  KMH SEGUNDOS LT RT LX [SUBE [LY]]  : cada una pone esa velocidad hacia delante (negativa: la que lleve) y, si se dice, la
// de subir en m/s (-99: nada), y mantiene los gatillos (0-255) y el volante (-1..1). Lo que pasa en cada paso de la fisica queda en "ensayo.csv".
#if defined(_WIN32)
#include <cstdio>
#include <vector>
namespace ensayo {
struct Orden { float kmh = -1, seg = 1, lt = 0, rt = 0, lx = 0, sube = -99, ly = 0; };
struct { std::vector<Orden> l; size_t i = 0; double queda = 0; uint32_t ctl = 0; bool nueva = false; } g;
std::atomic<uint64_t> g_pone{0};  // bit 32: hay ensayo; lt, rt y lx
FILE* g_csv = nullptr;
void Mando(uint8_t* e) {
  const uint64_t p = g_pone.load();
  if (!(p >> 32 & 1)) return;
  e[6] = uint8_t(p >> 24), e[7] = uint8_t(p >> 16), e[8] = uint8_t(p >> 8), e[9] = uint8_t(p), e[10] = uint8_t(p >> 48), e[11] = uint8_t(p >> 40);
}
void Paso(uint8_t* base, const Vehiculo& c, double dt) {
  if (!c.veh || c.ancho < .1) return;
  static uint32_t n = 0;
  if (g.i >= g.l.size() && ++n % 16 == 0)
    if (FILE* f = std::fopen("ensayo.txt", "r")) {
      g.l.clear(), g.i = 0, g.ctl = c.ctl, g.nueva = true;
      for (char t[200]; std::fgets(t, sizeof t, f);) {
        Orden o;
        if (std::sscanf(t, "%f %f %f %f %f %f %f", &o.kmh, &o.seg, &o.lt, &o.rt, &o.lx, &o.sube, &o.ly) >= 2) g.l.push_back(o);
      }
      std::fclose(f), std::remove("ensayo.txt");
      if (g_csv) std::fclose(g_csv);
      if ((g_csv = std::fopen("ensayo.csv", "w")))
        std::fputs("orden,t,dt,v,lado,sube,gira,alabea,cabecea,volante,arriba,dz,fz,x,y,z,p0,p1,p2,p3,radio,ancho,batalla,nitro,marcha,rpm,suelto,par,tiempo\n", g_csv);
      if (!g.l.empty()) g.queda = g.l[0].seg;
    }
  if (c.ctl != g.ctl || g.i >= g.l.size()) return;
  const Orden& o = g.l[g.i];
  const V3 derecha = Lee(base, c.veh + 0xE0), delante = Lee(base, c.veh + 0xF0), arriba = Lee(base, c.veh + 0x100), sitio = Lee(base, c.veh + 0x110);
  V3 lineal = Lee(base, c.ctl + 1952);
  if (g.nueva) {
    g.nueva = false;
    const int lx = int(std::clamp(o.lx, -1.f, 1.f) * 32767), ly = int(std::clamp(o.ly, -1.f, 1.f) * 32767);
    g_pone = uint64_t(uint16_t(ly)) << 40 | uint64_t(1) << 32 | uint64_t(uint8_t(o.lt)) << 24 | uint64_t(uint8_t(o.rt)) << 16 | uint16_t(lx);
    if (o.kmh >= 0) {
      const double r = std::hypot(delante.x, delante.y);
      lineal = V3{delante.x / r, delante.y / r, 0} * (o.kmh / 3.6) + V3{0, 0, o.kmh > 0 ? 0 : lineal.z};
      Escribe(base, c.ctl + 1968, V3{});
    }
    if (o.sube > -98) lineal.z = o.sube;
    Escribe(base, c.ctl + 1952, lineal);
  }
  if (g_csv) {
    const V3 w = Lee(base, c.ctl + 1968);
    const uint32_t r = REX_LOAD_U32(c.veh + 0x240);
    static double t = 0;
    t += dt;
    std::fprintf(g_csv, "%zu,%.4f,%.5f,%.3f,%.3f,%.3f,%.4f,%.4f,%.4f,%.3f,%.4f,%.4f,%.4f,%.2f,%.2f,%.3f,%.0f,%.0f,%.0f,%.0f,%.3f,%.2f,%.2f,0,%d,%.0f,%d,%.0f,%.3f\n", g.i, t, dt, lineal.por(delante), lineal.por(derecha), lineal.z, w.por(arriba),
                 w.por(delante), w.por(derecha), Real(base, c.veh + 0xA4), arriba.z, derecha.z, delante.z, sitio.x, sitio.y, sitio.z, Real(base, r + 0x120), Real(base, r + kRueda + 0x120), Real(base, r + 2 * kRueda + 0x120),
                 Real(base, r + 3 * kRueda + 0x120), Real(base, r + 0x280), c.ancho, c.batalla, int(REX_LOAD_U32(REX_LOAD_U32(c.veh + 0x230) + 0xA8)) - 1,
                 Real(base, REX_LOAD_U32(c.veh + 0x228) + 0xC0) * 9.5493, int(REX_LOAD_U32(REX_LOAD_U32(c.veh + 0x22C) + 0xA4)), Real(base, REX_LOAD_U32(c.veh + 0x22C) + 0xD0), Real(base, REX_LOAD_U32(c.veh + 0x230) + 0x58));
  }
  if ((g.queda -= dt) <= 0) {
    if (++g.i < g.l.size()) g.queda = g.l[g.i].seg, g.nueva = true;
    else {
      g_pone = 0;
      if (g_csv) std::fclose(g_csv), g_csv = nullptr;
      if (FILE* f = std::fopen("ensayo.fin", "w")) std::fclose(f);
    }
  }
}
}  // namespace ensayo
#endif
