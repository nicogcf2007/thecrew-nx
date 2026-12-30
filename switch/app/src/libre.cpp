// Camara libre. El juego trae entera la que usaban para las fotos y videos de promocion (CameraMarketing: volar, zoom, hora del dia
// y camara lenta) pero nadie la crea y sus controles no estan en los datos. Aqui se crea, se pone en lugar de la normal y se mueve:
//   pulsar los dos sticks: poner o quitar        stick izquierdo: volar          stick derecho: mirar
//   ZR / ZL: subir / bajar                      L / R: alejar / acercar         B (Nintendo, el de abajo): mas deprisa
//   cruceta izquierda / derecha: hora del dia   cruceta arriba: parar el tiempo o seguir
//   cruceta abajo: a camara lenta               A (Nintendo, el de la derecha): quitarla
#include <algorithm>
#include <atomic>
#include <bit>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>

#include <rex/cvar.h>
#include <rex/logging.h>

#include "thecrew_init.h"

// Para el motor: con la camara libre no se dibuja el marcador
std::atomic<bool> crew_sin_marcador{false};

REXCVAR_DEFINE_BOOL(thecrew_camara_libre, true, "The Crew", "Pulsar los dos sticks a la vez al conducir pone y quita la camara libre (volar, zoom, hora, tiempo parado)");
REXCVAR_DEFINE_BOOL(thecrew_libre_notas, false, "The Crew", "Pruebas: anotar lo que hace la camara libre");

#if defined(_WIN32)
void crew_prueba_llega(PPCContext& ctx, uint8_t* base);  // piezas.cpp
#endif

namespace {
using Reloj = std::chrono::steady_clock;
uint32_t g_libre = 0;                // la camara libre del juego
std::atomic<uint32_t> g_gestor{0};   // la normal mientras esta puesta la libre; 0: no lo esta
std::atomic<int64_t> g_conduce{0};   // ultimo cuadro de la camara de conducir
std::atomic<uint32_t> g_pulsa{0};    // los dos sticks pulsados y sin atender
std::atomic<uint64_t> g_mando[2]{};  // el mando 1 mientras esta puesta: el juego no lo ve

int64_t Ahora() { return std::chrono::duration_cast<std::chrono::milliseconds>(Reloj::now().time_since_epoch()).count(); }
float Real(uint8_t* base, uint32_t d) { return std::bit_cast<float>(uint32_t(REX_LOAD_U32(d))); }
void Pon(uint8_t* base, uint32_t d, float f) { REX_STORE_U32(d, std::bit_cast<uint32_t>(f)); }
float Eje(uint64_t v) {
  const float f = float(int16_t(uint16_t(v))) / 32767.f;
  return std::abs(f) < 0.2f ? 0.f : (f - std::copysign(0.2f, f)) / 0.8f;
}
}  // namespace

// Con el estado del mando 1 (como lo da XInput, en big endian) antes de que lo vea el juego
void LibreMando(uint8_t* e) {
  if (!REXCVAR_GET(thecrew_camara_libre)) return;
  const uint32_t b = uint32_t(e[4]) << 8 | e[5];
  // Los dos sticks a la vez. Uno solo tiene otra funcion en el juego, asi que le llega 0,2 s mas tarde
  static bool antes = false;
  static int64_t desde = 0;
  const uint32_t palos = b & 0xC0;
  if (!palos) desde = 0, antes = false;
  if (palos && !desde) desde = Ahora();
  if (palos == 0xC0 && !antes && (g_gestor.load() || Ahora() - g_conduce.load() < 1000)) antes = true, g_pulsa.store(1);
  if (antes || Ahora() - desde < 200) e[5] &= 0x3F;
  static bool suelta = false;  // al salir, lo que siga pulsado no llega al juego hasta soltarlo
  if (!g_gestor.load()) {
    suelta = suelta && (b & 0xF3CF) != 0;
    if (suelta) e[4] = e[5] = 0;
    return;
  }
  suelta = true;
  uint64_t v[2];
  std::memcpy(v, e, 16);
  g_mando[0].store(std::byteswap(v[0]));
  g_mando[1].store(std::byteswap(v[1]));
  std::memset(e + 4, 0, 12);
}

extern "C" REX_FUNC(__imp__sub_822DAC90);  // reservar(bytes, alineacion)
extern "C" REX_FUNC(__imp__sub_8270F268);  // constructor
extern "C" REX_FUNC(__imp__sub_82721DF8);  // empieza(esta, camara)
extern "C" REX_FUNC(__imp__sub_8271BAB0);  // cuadro(esta, camara, dt)
extern "C" REX_FUNC(__imp__sub_82710628);  // termina(esta, camara)

// Cuadro de la camara normal: (gestor, camara, dt). Lo llama por su tabla quien dibuja la vista
#if defined(_WIN32)
// Pruebas en el PC: un archivo "hora" con la hora del dia en segundos la deja fija
extern "C" REX_FUNC(__imp__sub_827EFB80);
static void PruebaHora(const PPCContext& ctx, uint8_t* base) {
  static float hora = -1;
  static uint32_t n = 0;
  if (++n % 32 == 1) {
    hora = -1;
    if (FILE* f = std::fopen("hora", "r")) {
      if (std::fscanf(f, "%f", &hora) != 1) hora = -1;
      std::fclose(f);
    }
  }
  const uint32_t app = REX_LOAD_U32(0x83AFE088), mundo = app ? uint32_t(REX_LOAD_U32(app + 5404)) : 0;
  if (hora < 0 || !mundo) return;
  PPCContext x = ctx;
  x.r3.u64 = mundo + 736, x.f1.f64 = hora, x.f2.f64 = 1;
  __imp__sub_827EFB80(x, base);
}
#endif
void crew_sirena_cuadro(const PPCContext& ctx, uint8_t* base);  // sirena.cpp
extern "C" REX_FUNC(__imp__sub_827234E0);
extern "C" REX_FUNC(sub_827234E0) {
  const uint32_t gestor = ctx.r3.u32, camara = ctx.r4.u32;
  auto llama = [&](PPCFunc* f, uint32_t r3, uint32_t r4) {
    PPCContext x = ctx;
    x.r3.u64 = r3;
    x.r4.u64 = r4;
    f(x, base);
    return x.r3.u32;
  };
  g_conduce.store(Ahora());
  crew_sirena_cuadro(ctx, base);
#if defined(_WIN32)
  PruebaHora(ctx, base);
  if (static uint32_t vez = 0; ++vez % 8 == 0) crew_prueba_llega(ctx, base);
#endif
  const bool cambia = g_pulsa.exchange(0) != 0;
  // De la camara: +0xB0 sitio, +0xCC giro (0 mira a +Y), +0xD0 inclinacion, +0xD8 campo de vision, +0x104 hora, +0x108 paso del tiempo
  static float sitio[3], giro, sube, campo, hora, tiempo;
  static uint32_t botones;
  static Reloj::time_point reloj;
  bool sale = false;
  if (cambia && !g_gestor.load()) {
    if (!g_libre) {
      g_libre = llama(__imp__sub_822DAC90, 0x140, 0);
      if (g_libre) llama(__imp__sub_8270F268, g_libre, 0);
    }
    if (g_libre) {
      llama(__imp__sub_82721DF8, g_libre, camara);
      for (int i = 0; i < 3; ++i) sitio[i] = Real(base, g_libre + 0xB0 + 4 * i);
      giro = Real(base, g_libre + 0xCC), campo = Real(base, g_libre + 0xD8);
      hora = Real(base, g_libre + 0x104), tiempo = Real(base, g_libre + 0x108);
      sube = 0, botones = ~0u, reloj = Reloj::now();
      g_mando[0].store(0), g_mando[1].store(0);
      g_gestor.store(gestor);
      crew_sin_marcador.store(true);
    }
  } else if (cambia) {
    sale = true;
  }
  if (g_gestor.load() != gestor) return __imp__sub_827234E0(ctx, base);

  const uint64_t m0 = g_mando[0].load(), m1 = g_mando[1].load();
  const uint32_t b = uint32_t(m0 >> 16) & 0xFFFF, nuevos = b & ~botones;
  botones = b;
  const auto ya = Reloj::now();
  const float s = std::min(std::chrono::duration<float>(ya - reloj).count(), 0.2f);
  reloj = ya;
  const float lt = float(m0 >> 8 & 0xFF) / 255.f, rt = float(m0 & 0xFF) / 255.f;
  const float lx = Eje(m1 >> 48), ly = Eje(m1 >> 32), rx = Eje(m1 >> 16), ry = Eje(m1);
  giro -= rx * std::abs(rx) * 2.f * campo * s;
  sube = std::clamp(sube + ry * std::abs(ry) * 1.6f * campo * s, -1.5f, 1.5f);
  const float v = (b & 0x1000 ? 60.f : 12.f) * s, cs = std::cos(sube);
  const float ade[3] = {-std::sin(giro) * cs, std::cos(giro) * cs, std::sin(sube)}, lado[3] = {std::cos(giro), std::sin(giro), 0.f};
  for (int i = 0; i < 3; ++i) sitio[i] += (ade[i] * ly + lado[i] * lx) * v;
  sitio[2] += (rt - lt) * v;
  campo = std::clamp(campo + ((b & 0x100 ? 1.f : 0.f) - (b & 0x200 ? 1.f : 0.f)) * 0.7f * s, 0.15f, 1.9f);
  hora += ((b & 8 ? 1.f : 0.f) - (b & 4 ? 1.f : 0.f)) * 5400.f * s;
  hora = hora < 0 ? hora + 86400.f : hora >= 86400.f ? hora - 86400.f : hora;
  constexpr float kParado = 0.001f;  // con 0 exacto el juego divide entre cero y la imagen queda en negro
  if (nuevos & 1) tiempo = tiempo > kParado ? kParado : 1.f;
  if (nuevos & 2) tiempo = tiempo == 0.25f ? 1.f : 0.25f;
  if (nuevos & 0x2000) sale = true;
  for (int i = 0; i < 3; ++i) Pon(base, g_libre + 0xB0 + 4 * i, sitio[i]);
  Pon(base, g_libre + 0xCC, giro), Pon(base, g_libre + 0xD0, sube), Pon(base, g_libre + 0xD8, campo);
  Pon(base, g_libre + 0x104, hora), Pon(base, g_libre + 0x108, tiempo);
  if (sale) {
    llama(__imp__sub_82710628, g_libre, camara);
    g_gestor.store(0);
    crew_sin_marcador.store(false);
    return __imp__sub_827234E0(ctx, base);
  }
  ctx.r3.u64 = g_libre;
  __imp__sub_8271BAB0(ctx, base);
  if (REXCVAR_GET(thecrew_libre_notas)) {
    static uint32_t n = 0;
    auto f = [&](uint32_t d) { return Real(base, camara + d); };
    if (++n % 10 == 1) {
      REXLOG_INFO("[libre] sitio {:.1f} {:.1f} {:.1f} giro {:.2f} sube {:.2f} campo {:.2f} hora {:.0f} tiempo {:.2f} | juego: {:.1f} {:.1f} {:.1f} mira {:.2f} {:.2f} {:.2f} | botones {:04X}",
                  sitio[0], sitio[1], sitio[2], giro, sube, campo, hora, tiempo, f(0x410), f(0x414), f(0x418), f(0x41C) - f(0x410),
                  f(0x420) - f(0x414), f(0x424) - f(0x418), b);
    }
  }
}
