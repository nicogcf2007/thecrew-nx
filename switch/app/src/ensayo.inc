// Pruebas en el PC, dentro de manejo.cpp: ensayos de conduccion en segundos del juego (el PC va cargado y los del reloj no valen).
// Un archivo "ensayo.txt" con lineas  KMH SEGUNDOS LT RT LX [SUBE [LY [BOTONES]]]  : cada una pone esa velocidad hacia delante (negativa: la que lleve) y, si se dice, la
// de subir en m/s (-99: nada), y mantiene los gatillos (0-255), el volante (-1..1; de 2 en adelante, los grados de deriva que busca, como lo haria un jugador, con
// 0,15 s de retraso) y los botones de letras (hexadecimal, como en XInput: 1000 A, 2000 B, 4000 X, 8000 Y). Una linea  opcion NOMBRE VALOR  cambia una opcion. Lo que pasa en cada paso de la fisica queda en "ensayo.csv".
#if defined(_WIN32)
#include <cstdio>
#include <vector>
}  // namespace
extern std::atomic<uint32_t> crew_muestra_cuadro;  // muestra.cpp
namespace {
namespace ensayo {
struct Orden { float kmh = -1, seg = 1, lt = 0, rt = 0, lx = 0, sube = -99, ly = 0; unsigned botones = 0; };
struct { std::vector<Orden> l; size_t i = 0; double queda = 0; uint32_t ctl = 0; bool nueva = false; } g;
std::atomic<uint64_t> g_pone{0};  // bit 32: hay ensayo; lt, rt y lx
FILE* g_csv = nullptr;
void Mando(uint8_t* e) {
  const uint64_t p = g_pone.load();
  if (!(p >> 32 & 1)) return;
  e[6] = uint8_t(p >> 24), e[7] = uint8_t(p >> 16), e[8] = uint8_t(p >> 8), e[9] = uint8_t(p), e[10] = uint8_t(p >> 48), e[11] = uint8_t(p >> 40), e[4] |= uint8_t(p >> 56 & 0xF0);
}
void Paso(uint8_t* base, const Vehiculo& c, double dt) {
  if (!c.veh || c.ancho < .1) return;
  static uint32_t n = 0;
  if (g.i >= g.l.size() && ++n % 16 == 0)
    if (FILE* f = std::fopen("ensayo.txt", "r")) {
      g.l.clear(), g.i = 0, g.ctl = c.ctl, g.nueva = true;
      for (char t[200]; std::fgets(t, sizeof t, f);) {
        Orden o;
        char que[100], cuanto[60];
        if (std::sscanf(t, "opcion %99s %59s", que, cuanto) == 2) {
          rex::cvar::SetFlagByName(que, cuanto);
          continue;
        }
        if (std::sscanf(t, "%f %f %f %f %f %f %f %x", &o.kmh, &o.seg, &o.lt, &o.rt, &o.lx, &o.sube, &o.ly, &o.botones) >= 2) g.l.push_back(o);
      }
      std::fclose(f), std::remove("ensayo.txt");
      if (g_csv) std::fclose(g_csv);
      if ((g_csv = std::fopen("ensayo.csv", "w")))
        std::fputs("orden,t,dt,v,lado,sube,gira,alabea,cabecea,volante,arriba,dz,fz,x,y,z,p0,p1,p2,p3,radio,ancho,batalla,nitro,marcha,rpm,suelto,par,tiempo,cuadro\n", g_csv);
      if (!g.l.empty()) g.queda = g.l[0].seg;
    }
  static uint32_t otro = 0;  // pasos seguidos de otro coche: el del ensayo ya no esta (lo ha cambiado el juego)
  if (g.i < g.l.size() && c.ctl != g.ctl && ++otro > 120) g.ctl = c.ctl;
  if (c.ctl == g.ctl) otro = 0;
  if (c.ctl != g.ctl || g.i >= g.l.size()) return;
  const Orden& o = g.l[g.i];
  const V3 derecha = Lee(base, c.veh + 0xE0), delante = Lee(base, c.veh + 0xF0), arriba = Lee(base, c.veh + 0x100), sitio = Lee(base, c.veh + 0x110);
  V3 lineal = Lee(base, c.ctl + 1952);
  if (g.nueva) {
    g.nueva = false;
    const int lx = std::abs(o.lx) >= 2 ? 0 : int(std::clamp(o.lx, -1.f, 1.f) * 32767), ly = int(std::clamp(o.ly, -1.f, 1.f) * 32767);
    g_pone = uint64_t(o.botones >> 8 & 0xF0) << 56 | uint64_t(uint16_t(ly)) << 40 | uint64_t(1) << 32 | uint64_t(uint8_t(o.lt)) << 24 | uint64_t(uint8_t(o.rt)) << 16 | uint16_t(lx);
    if (o.kmh >= 0) {
      const double r = std::hypot(delante.x, delante.y);
      lineal = V3{delante.x / r, delante.y / r, 0} * (o.kmh / 3.6) + V3{0, 0, o.kmh > 0 ? 0 : lineal.z};
      Escribe(base, c.ctl + 1968, V3{});
    }
    if (o.sube > -98) lineal.z = o.sube;
    Escribe(base, c.ctl + 1952, lineal);
  }
  if (std::abs(o.lx) >= 2) {
    static double visto[9]{};
    static size_t k = 0;
    const double antes = std::exchange(visto[k++ % 9], -std::atan2(lineal.por(derecha), std::max(lineal.por(delante), 1.)) * 57.3);
    const double falta = o.lx - antes;  // con el gas igual: mas si se queda corto, menos si se pasa
    const uint8_t gas = uint8_t(std::clamp(o.rt + std::copysign(8., o.lx) * falta, 40., 255.));
    g_pone = (g_pone.load() & ~uint64_t(0xFFFFFF)) | uint64_t(gas) << 16 | uint16_t(int(std::clamp(falta / 15, -1., 1.) * 32767));
  }
  if (g_csv) {
    const V3 w = Lee(base, c.ctl + 1968);
    const uint32_t r = REX_LOAD_U32(c.veh + 0x240);
    static double t = 0;
    t += dt;
    std::fprintf(g_csv, "%zu,%.4f,%.5f,%.3f,%.3f,%.3f,%.4f,%.4f,%.4f,%.3f,%.4f,%.4f,%.4f,%.2f,%.2f,%.3f,%.0f,%.0f,%.0f,%.0f,%.3f,%.2f,%.2f,0,%d,%.0f,%d,%.0f,%.3f,%u\n", g.i, t, dt, lineal.por(delante), lineal.por(derecha), lineal.z, w.por(arriba),
                 w.por(delante), w.por(derecha), Real(base, c.veh + 0xA4), arriba.z, derecha.z, delante.z, sitio.x, sitio.y, sitio.z, Real(base, r + 0x120), Real(base, r + kRueda + 0x120), Real(base, r + 2 * kRueda + 0x120),
                 Real(base, r + 3 * kRueda + 0x120), Real(base, r + 0x280), c.ancho, c.batalla, int(REX_LOAD_U32(REX_LOAD_U32(c.veh + 0x230) + 0xA8)) - 1,
                 Real(base, REX_LOAD_U32(c.veh + 0x228) + 0xC0) * 9.5493, int(REX_LOAD_U32(REX_LOAD_U32(c.veh + 0x22C) + 0xA4)), Real(base, REX_LOAD_U32(c.veh + 0x22C) + 0xD0), Real(base, REX_LOAD_U32(c.veh + 0x230) + 0x58), crew_muestra_cuadro.load());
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
