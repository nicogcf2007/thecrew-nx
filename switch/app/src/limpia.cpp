// Los limpiaparabrisas de PC. Los coches de la 360 no tienen ni la pieza ni el hueco: las mallas van en datos/limpia.bin (herramientas/pc_limpia.py, de la
// copia de PC) y las dibuja el motor cuando llueve (fh1_dk_lluvia.cpp). Aqui se apunta donde pone el juego la carroceria de cada coche y, con la camara del
// mismo cuadro, como la ve el que mira; el motor coge la del cuadro que esta dibujando, por la camara.
#include <algorithm>
#include <atomic>
#include <bit>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <mutex>
#include <thread>
#include <vector>

#include <rex/cvar.h>
#include <rex/logging.h>

#include <rex/kernel/xboxkrnl/video.h>
#include "limpia.h"
#include "rociada.h"
#include "thecrew_init.h"

REXCVAR_DEFINE_BOOL(thecrew_limpiaparabrisas, true, "The Crew", "Limpiaparabrisas de la version de PC cuando llueve (datos/limpia.bin)");

std::atomic<uint64_t> crew_limpia_filtro[64];
extern std::atomic<uint32_t> crew_interior_cuadro;  // camara.cpp

namespace {
struct Pieza {
  uint32_t cual;
  double r[3][3], p[2][3];  // ejes: derecha, delante y arriba; el sitio, en entero y resto
};
struct Archivo {
  std::vector<uint8_t> bytes;
  const uint32_t* pares = nullptr;
  uint32_t cuantas = 0, limpias = 0;
  const uint8_t *cabezas = nullptr, *vertices = nullptr;
};
std::atomic<const Archivo*> g_archivo{nullptr};
std::mutex g_cierra;
Pieza g_piezas[24];
uint32_t g_cuantas = 0, g_vista = 0;
crew::VistaLimpia g_vistas[8];
// El ultimo coche visto. Los trabajos del juego colocan las piezas cuando pueden: en la consola, a menudo despues de que se lea la camara, y ese cuadro salia sin
// limpiaparabrisas y con todas las gotas de vuelta en el cristal (parpadeaban desde dentro, prueba 20). El coche apenas se mueve respecto a la camara de un cuadro a otro.
crew::VistaLimpia g_ultima;
uint32_t g_falta = 0, g_faltas = 0, g_camaras = 0;
constexpr uint32_t kAguanta = 12;  // cuadros

// Desde dentro la camara va fija al coche. Pero la pieza que llega con ella puede ser de un cuadro antes o despues: a 100 km/h, un metro, y los limpiaparabrisas
// saltaban hacia arriba o se metian en el cristal (prueba 21). Se guarda donde va la camara en el coche, y a cada sitio nuevo se le quita el paso de mas o de menos
struct Dentro {
  bool hay = false;
  uint32_t cual = 0, malos = 0;
  double sitio[3] = {};                 // de la camara a la pieza, en los ejes del coche
  double antes[3] = {}, pasos[3][3] = {};  // donde estaba el coche, y lo que ha andado en los ultimos cuadros (en el mundo)
} g_dentro;

double Largo(const double* v) { return std::sqrt(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]); }

// d: de la camara a la pieza, en el mundo. Lo corrige; false si no puede ser el coche en el que se va
bool Asienta(const Pieza& p, double (&d)[3]) {
  Dentro& g = g_dentro;
  double s[3], paso[3];
  const auto Al = [&p](const double* v, double* sale) {
    for (uint32_t i = 0; i < 3; ++i) sale[i] = v[0] * p.r[i][0] + v[1] * p.r[i][1] + v[2] * p.r[i][2];
  };
  Al(d, s);
  for (uint32_t k = 0; k < 3; ++k) paso[k] = p.p[0][k] + p.p[1][k] - g.antes[k];
  if (!g.hay || g.cual != p.cual || g.malos > 45 || Largo(paso) > 60) {
    if (Largo(s) > 4) return false;  // otro coche
    g = {}, g.hay = true, g.cual = p.cual;
    std::copy_n(s, 3, g.sitio);
    for (uint32_t k = 0; k < 3; ++k) g.antes[k] = p.p[0][k] + p.p[1][k];
    return true;
  }
  double mejor[3], menos = 1e9;
  const auto Prueba = [&](const double* mundo, double signo) {
    double q[3], falta = 0;
    Al(mundo, q);
    for (uint32_t i = 0; i < 3; ++i) q[i] = s[i] + signo * q[i], falta += (q[i] - g.sitio[i]) * (q[i] - g.sitio[i]);
    if (falta < menos) menos = falta, std::copy_n(q, 3, mejor);
  };
  Prueba(paso, 0);
  const double dos[3] = {paso[0] + g.pasos[0][0], paso[1] + g.pasos[0][1], paso[2] + g.pasos[0][2]};
  for (const double signo : {-1., 1.}) {
    Prueba(paso, signo), Prueba(dos, signo);
    for (const auto& a : g.pasos) Prueba(a, signo);
  }
  menos = std::sqrt(menos);
  if (Largo(s) > 8 && menos > 1.5) return false;
  std::copy_n(g.pasos[1], 3, g.pasos[2]), std::copy_n(g.pasos[0], 3, g.pasos[1]), std::copy_n(paso, 3, g.pasos[0]);
  for (uint32_t k = 0; k < 3; ++k) g.antes[k] = p.p[0][k] + p.p[1][k];
  // Lo que queda es el cabeceo de la camara (unos centimetros) o, si es mas, un dato malo: no se le hace caso, salvo que se repita (otra vista)
  if (menos > .25) ++g.malos;
  else {
    g.malos = 0;
    // parado no hay cuadro que valga: es el bueno
    const double parte = Largo(paso) < .02 ? 1 : .3;
    for (uint32_t i = 0; i < 3; ++i) g.sitio[i] += (mejor[i] - g.sitio[i]) * parte;
  }
  for (uint32_t k = 0; k < 3; ++k) d[k] = g.sitio[0] * p.r[0][k] + g.sitio[1] * p.r[1][k] + g.sitio[2] * p.r[2][k];
  return true;
}

float Real(const uint8_t* p) {
  uint32_t u;
  std::memcpy(&u, p, 4);
  return std::bit_cast<float>(std::byteswap(u));
}

void Lee(std::filesystem::path ruta) {
  static Archivo a;
  FILE* f = std::fopen(ruta.string().c_str(), "rb");
  if (!f) {
    REXLOG_INFO("[limpia] sin {}: no hay limpiaparabrisas", ruta.string());
    return;
  }
  std::fseek(f, 0, SEEK_END);
  const long n = std::ftell(f);
  std::fseek(f, 0, SEEK_SET);
  a.bytes.resize(n > 0 ? size_t(n) : 0);
  const bool bien = n >= 16 && std::fread(a.bytes.data(), 1, a.bytes.size(), f) == a.bytes.size();
  std::fclose(f);
  uint32_t c[4] = {};
  if (bien) std::memcpy(c, a.bytes.data(), 16);
  const uint64_t cabezas = 16 + 8ull * c[2], vertices = cabezas + 136ull * c[3];
  if (!bien || c[0] != 0x504D494C || c[1] != 1 || c[2] > 0x10000 || c[3] > 0x10000 || vertices > a.bytes.size()) {
    REXLOG_ERROR("[limpia] {} no vale", ruta.string());
    return;
  }
  a.pares = reinterpret_cast<const uint32_t*>(a.bytes.data() + 16), a.cuantas = c[2], a.limpias = c[3];
  a.cabezas = a.bytes.data() + cabezas, a.vertices = a.bytes.data() + vertices;
  for (uint32_t i = 0; i < a.limpias; ++i) {
    uint32_t v[2];
    std::memcpy(v, a.cabezas + 136 * i + 128, 8);
    if (vertices + 8 * (uint64_t(v[0]) + v[1]) > a.bytes.size()) return;
  }
  for (uint32_t i = 0; i < a.cuantas; ++i)
    if (a.pares[2 * i + 1] >= a.limpias) return;
  g_archivo.store(&a, std::memory_order_release);
  for (uint32_t i = 0; i < a.cuantas; ++i) {
    const uint32_t k = crew::LimpiaSitio(a.pares[2 * i]);
    crew_limpia_filtro[k >> 6].fetch_or(1ull << (k & 63), std::memory_order_relaxed);
  }
  REXLOG_INFO("[limpia] {} carrocerias, {} limpiaparabrisas", a.cuantas, a.limpias);
}
}  // namespace

void crew_limpia_abre(const std::filesystem::path& ruta) {
  // Sin detach(): en la Switch no existe (std::system_error, «Function not implemented») y el juego se cerraba al abrirlo. Se deja vivo hasta el final
  static std::thread* hilo = nullptr;
  if (REXCVAR_GET(thecrew_limpiaparabrisas) && !hilo) hilo = new std::thread(Lee, ruta);
}

// Desde Coloca (moto.cpp), solo si pasa el filtro. giro: derecha, delante y arriba (cuatro reales cada uno); sitio: parte entera y resto
void crew_limpia_pieza(uint32_t ficha, const uint8_t* giro, const uint8_t* sitio) {
  const Archivo* a = g_archivo.load(std::memory_order_acquire);
  if (!a) return;
  uint32_t i = 0, j = a->cuantas;
  while (i < j) {
    const uint32_t m = (i + j) / 2;
    if (a->pares[2 * m] < ficha) i = m + 1; else j = m;
  }
  if (i >= a->cuantas || a->pares[2 * i] != ficha) return;
  Pieza p;
  p.cual = a->pares[2 * i + 1];
  for (uint32_t e = 0; e < 3; ++e)
    for (uint32_t k = 0; k < 3; ++k) p.r[e][k] = Real(giro + 16 * e + 4 * k);
  for (uint32_t e = 0; e < 2; ++e)
    for (uint32_t k = 0; k < 3; ++k) p.p[e][k] = Real(sitio + 16 * e + 4 * k);
  std::lock_guard<std::mutex> l(g_cierra);
  if (g_cuantas < std::size(g_piezas)) g_piezas[g_cuantas++] = p;
}

// La camara del cuadro, con las piezas ya puestas (oclusion.cpp). datos: derecha, arriba y detras (cuatro reales cada uno), y en +0x48 su sitio
void crew_limpia_camara(const uint8_t* datos) {
  const float aqui[3] = {Real(datos + 0x48), Real(datos + 0x4C), Real(datos + 0x50)};
  crew_rociada_camara(aqui);
  std::lock_guard<std::mutex> l(g_cierra);
  if (!g_archivo.load(std::memory_order_relaxed)) return;
  double e[3][3], c[3], d[3] = {}, cerca = 15;
  for (uint32_t i = 0; i < 3; ++i) {
    c[i] = Real(datos + 0x48 + 4 * i);
    for (uint32_t k = 0; k < 3; ++k) e[i][k] = Real(datos + 16 * i + 4 * k);
  }
  const Pieza* mejor = nullptr;
  for (uint32_t i = 0; i < g_cuantas; ++i) {
    double q[3];
    for (uint32_t k = 0; k < 3; ++k) q[k] = (g_piezas[i].p[0][k] - c[k]) + g_piezas[i].p[1][k];
    const double lejos = std::sqrt(q[0] * q[0] + q[1] * q[1] + q[2] * q[2]);
    if (lejos < cerca) cerca = lejos, mejor = &g_piezas[i], std::copy_n(q, 3, d);
  }
  static uint32_t s_corregidos = 0;
  if (const uint32_t en = crew_interior_cuadro.load(); en && uint32_t(rex::kernel::xboxkrnl::VdSwapCount()) + 1 - en <= 3) {
    const double era[3] = {d[0], d[1], d[2]};
    if (mejor && !Asienta(*mejor, d)) mejor = nullptr;
    if (mejor && std::hypot(era[0] - d[0], era[1] - d[1], era[2] - d[2]) > .1) ++s_corregidos;
  } else g_dentro.hay = false;
  g_cuantas = 0;
  crew::VistaLimpia& v = g_vistas[g_vista++ % std::size(g_vistas)];
  v.hay = mejor != nullptr, v.vez = g_vista;
  for (uint32_t i = 0; i < 3; ++i) {
    v.camara[i] = float(c[i]);
    for (uint32_t k = 0; k < 3; ++k) v.ejes[3 * i + k] = float(e[i][k]);
  }
  if (++g_camaras % 3000 == 0) REXLOG_INFO("[limpia] {} de {} cuadros sin la pieza colocada a tiempo; {} corregidos desde dentro", g_faltas, g_camaras, s_corregidos);
  if (!mejor) {
    if (!g_ultima.hay || ++g_falta > kAguanta) return;
    ++g_faltas;
    // Un salto de la camara (otra vista, un cambio de coche): lo de antes ya no vale
    float salto = 0;
    for (uint32_t i = 0; i < 3; ++i) salto += std::fabs(g_ultima.camara[i] - v.camara[i]);
    if (salto > 12) return void(g_ultima.hay = false);
    v.hay = true, v.cual = g_ultima.cual;
    std::memcpy(v.m, g_ultima.m, sizeof(v.m));
    std::copy_n(v.camara, 3, g_ultima.camara);
    return;
  }
  g_falta = 0;
  v.cual = mejor->cual;
  for (uint32_t i = 0; i < 3; ++i) {
    for (uint32_t k = 0; k < 3; ++k)
      v.m[i][k] = float(e[i][0] * mejor->r[k][0] + e[i][1] * mejor->r[k][1] + e[i][2] * mejor->r[k][2]);
    v.m[i][3] = float(e[i][0] * d[0] + e[i][1] * d[1] + e[i][2] * d[2]);
  }
  g_ultima = v;
}

// c: la camara con la que se dibuja, un eje del mundo por fila visto por ella y su sitio (RenderDk::lluvia_camara_)
bool crew_limpia_lee(const float* c, crew::VistaLimpia& sale, crew::MallaLimpia& malla) {
  const Archivo* a = g_archivo.load(std::memory_order_acquire);
  if (!a) return false;
  {
    std::lock_guard<std::mutex> l(g_cierra);
    const crew::VistaLimpia* cual = nullptr;
    float mejor = 6;
    for (const crew::VistaLimpia& v : g_vistas) {
      if (!v.vez) continue;
      float s = 0;
      for (uint32_t i = 0; i < 3; ++i) {
        s += std::fabs(v.camara[i] - c[4 * i + 3]);
        for (uint32_t k = 0; k < 3; ++k) s += std::fabs(v.ejes[3 * k + i] - c[4 * i + k]);
      }
      if (s < mejor - 1e-5f || (cual && s < mejor + 1e-5f && v.vez > cual->vez)) mejor = s, cual = &v;
    }
    if (!cual || !cual->hay) return false;
    sale = *cual;
    sale.lejos = mejor;
  }
  const uint8_t* const p = a->cabezas + 136 * sale.cual;
  uint32_t v[2];
  std::memcpy(malla.datos, p, 128), std::memcpy(v, p + 128, 8);
  malla.vertices = a->vertices + 8 * size_t(v[0]), malla.cuantos = v[1];
  return true;
}
