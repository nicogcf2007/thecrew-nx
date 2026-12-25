// Hasta donde se dibuja cada objeto. Un trabajo del juego (8363A1A8) mira cada objeto contra cada vista (la camara, las sombras...):
// si su distancia por el factor de la vista pasa de la distancia maxima del objeto, no se dibuja. Los factores los prepara 835D14B8:
// r4 -> +0 cuantas vistas, +4 sus camaras, +8 sus mascaras, +0x10 sus factores. Aqui se suben un poco: menos dibujos para el
// procesador y para la grafica. En la ciudad lo que falta es procesador, y casi todo se va en preparar dibujos: con
// "thecrew_distancia_auto" la distancia baja poco a poco solo mientras el juego no llega a 30 y vuelve a subir cuando sobra tiempo.
#include <algorithm>
#include <atomic>
#include <bit>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <string>

#include <fmt/format.h>

#include <rex/cvar.h>
#include <rex/kernel/xboxkrnl/video.h>
#include <rex/logging.h>

#include "thecrew_init.h"

REXCVAR_DEFINE_DOUBLE(thecrew_distancia, 1.0, "The Crew", "Distancia a la que se dejan de dibujar los objetos: 1 la de la 360, 0.8 un 20 % mas cerca");
REXCVAR_DEFINE_DOUBLE(thecrew_distancia_sombras, 1.0, "The Crew", "Lo mismo en las demas vistas (sombras y reflejos)");
REXCVAR_DEFINE_DOUBLE(thecrew_distancia_auto, 0.0, "The Crew", "Cuando el juego va lento, bajar la distancia de dibujo hasta este valor (0.7: un 30 % mas cerca); 0: nunca");
REXCVAR_DEFINE_DOUBLE(thecrew_distancia_cerca, 150.0, "The Crew", "Metros hasta los que la bajada automatica no quita nada (semaforos, farolas)");
REXCVAR_DEFINE_BOOL(thecrew_distancia_notas, false, "The Crew", "Pruebas: anotar las vistas y sus factores");

std::atomic<bool> crew_distancia_fija{false};  // relojes.cpp: mientras mide, siempre la minima
float crew_distancia_rebaja = 1, crew_distancia_cerca = 150;  // las usa cercania.inc
#if defined(_WIN32)
// Pruebas: con las notas, cuantos objetos se ven y cuantos quita la rebaja, por su distancia maxima (de 20 en 20 m)
bool crew_distancia_apunta = false;
static std::atomic<uint32_t> g_vistos[26], g_quitados[26], g_salvados[26];
void crew_distancia_objeto(float d, float maxima) {
  if (d > maxima) return;
  const uint32_t i = uint32_t(std::clamp(maxima / 20, 0.f, 25.f));
  if (static std::atomic<uint32_t> n{0}; maxima < 20 && ++n < 4000 && n % 7 == 0) REXLOG_INFO("[distancia] objeto a {:.2f} con maximo {:.2f}", d, maxima);
  ++g_vistos[i];
  if (d > maxima * crew_distancia_rebaja) ++(d <= crew_distancia_cerca ? g_salvados : g_quitados)[i];
}
#endif

namespace {
// Una vez por cuadro. Baja un 0.4 % por cuadro (del todo en unos 4 s) y sube la mitad de rapido, y solo tras un rato a 30. Si al
// subir vuelve a ir lento, espera cada vez mas antes de intentarlo de nuevo: asi no aparecen y desaparecen cosas sin parar.
double Regula(double minimo) {
  using R = std::chrono::steady_clock;
  static R::time_point antes = R::now();
  static uint32_t cuadro = 0, bien = 0, espera = 90, desde = 0, n = 0;
  static double d = 1, media = 33.3, suma = 0, tiempo = 0;
  static bool subiendo = false;
  const uint32_t c = uint32_t(rex::kernel::xboxkrnl::VdSwapCount());
  if (c == cuadro) return d;
  const R::time_point ahora = R::now();
  const double ms = std::chrono::duration<double, std::milli>(ahora - antes).count() / std::max(1u, std::min(c - cuadro, 4u));
  antes = ahora;
  cuadro = c;
  if (ms > 250) return d;  // una carga o una pausa no dice nada
  media += (std::min(ms, 100.0) - media) / 16;
  if (media > 36.5) {
    if (subiendo) espera = std::min(espera * 2, 1800u);  // subir no salio bien
    subiendo = false;
    bien = 0;
    d = std::max(minimo, d - 0.004);
  } else if (media < 34.5) {
    if (++bien > espera && d < 1) {
      subiendo = true;
      d = std::min(1.0, d + 0.002);
      if (d == 1) espera = 90, subiendo = false;
    }
  } else {
    bien = 0;
  }
  suma += d, tiempo += ms, ++n;
  if (c - desde >= 300) {
    REXLOG_INFO("[distancia] {:.2f} de media, {:.2f} ahora; {:.1f} ms por cuadro", suma / n, d, tiempo / n);
    desde = c, suma = tiempo = 0, n = 0;
  }
  return d;
}
}  // namespace

extern "C" REX_FUNC(__imp__sub_835D14B8);
extern "C" REX_FUNC(sub_835D14B8) {
  const uint32_t p = ctx.r4.u32, n = std::min(REX_LOAD_U32(p), 8u), f = REX_LOAD_U32(p + 0x10);
  double cerca = REXCVAR_GET(thecrew_distancia), otras = REXCVAR_GET(thecrew_distancia_sombras);
  if (const double minimo = REXCVAR_GET(thecrew_distancia_auto); minimo > 0.1 && minimo < 1) {
    const double d = crew_distancia_fija.load(std::memory_order_relaxed) ? minimo : Regula(minimo);
    cerca *= d, otras *= d;
    crew_distancia_rebaja = float(d), crew_distancia_cerca = float(REXCVAR_GET(thecrew_distancia_cerca));
  }
  static uint32_t vez = 0;
  const bool nota = REXCVAR_GET(thecrew_distancia_notas) && ++vez % 100 == 0;
#if defined(_WIN32)
  if (REXCVAR_GET(thecrew_distancia_notas)) {  // para comparar en la misma sesion: archivo "distancia" con los dos numeros
    if (FILE* x = std::fopen("distancia", "rb")) {
      double p = 0;  // el tercero, los metros de thecrew_distancia_cerca
      if (std::fscanf(x, "%lf %lf %lf", &cerca, &otras, &p) < 2) cerca = otras = 1;
      crew_distancia_rebaja = float(cerca), crew_distancia_cerca = float(p);
      std::fclose(x);
    }
  }
#endif
  if (!f || (cerca == 1.0 && otras == 1.0 && !nota)) return __imp__sub_835D14B8(ctx, base);
  uint32_t antes[8];
  std::string s;
  for (uint32_t i = 0; i < n; ++i) {
    antes[i] = REX_LOAD_U32(f + 4 * i);
    const float v = std::bit_cast<float>(antes[i]);
    if (nota) s += fmt::format(" {}: {:.3f} mascara {:X}", i, v, REX_LOAD_U32(REX_LOAD_U32(p + 8) + 4 * i));
    const double d = i ? otras : cerca;
    if (d > 0.1 && d != 1.0) REX_STORE_U32(f + 4 * i, std::bit_cast<uint32_t>(float(v / d)));
  }
#if defined(_WIN32)
  if (nota) {
    std::string h;
    for (uint32_t i = 0; i < 26; ++i)
      if (const uint32_t v = g_vistos[i].exchange(0)) h += fmt::format(" {}:{}/{}/{}", i * 20, v / 100, g_quitados[i].exchange(0) / 100, g_salvados[i].exchange(0) / 100);
    if (!h.empty()) REXLOG_INFO("[distancia] por distancia maxima, vistos/quitados/salvados por cuadro:{}", h);
    crew_distancia_apunta = true;
  }
#endif
  if (nota) REXLOG_INFO("[distancia] {} vistas, {:.2f} y {:.2f}:{}", n, cerca, otras, s);
  __imp__sub_835D14B8(ctx, base);
  for (uint32_t i = 0; i < n; ++i) REX_STORE_U32(f + 4 * i, antes[i]);
}
