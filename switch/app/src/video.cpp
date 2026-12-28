// Los videos del juego (Bink) se descodifican en dos imagenes que se turnan, en el hilo principal, y el hilo de dibujo copia cada
// una a su textura mas tarde. Si el juego va por debajo de los FPS del video descodifica varios cuadros seguidos y escribe en la
// imagen que aun se esta copiando: salen bloques verdes o negros. Aqui la descodificacion espera a que acabe la copia.
//
// Hasta la prueba 18 esperaba a cualquier copia apuntada, y cada cambio de video (los logotipos del arranque) paraba el juego 500 ms, el
// plazo entero, dos veces seguidas: 1) al destruir un video, el dibujo no hace sus copias: llama a la segunda funcion de la orden (82499D80,
// vacia) y nadie las tachaba; 2) las ordenes se reparten al acabar el cuadro (83579980 -> 83561078), asi que lo pedido en este mismo cuadro
// no se puede hacer mientras se espera. Ahora solo espera a la copia que de verdad estorba: de este video, de la imagen en la que va a
// escribir (Bink usa la contraria a FrameNum: 83A3DB00 y 83A35D48) y ya repartida.
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstring>
#include <mutex>
#include <thread>
#include <vector>

#include <rex/cvar.h>
#include <rex/logging.h>

#include "thecrew_init.h"

REXCVAR_DEFINE_BOOL(thecrew_video_espera, true, "The Crew", "Los videos no descodifican un cuadro nuevo hasta que se ha copiado el anterior");
REXCVAR_DEFINE_BOOL(thecrew_video_notas, false, "The Crew", "Pruebas: cuenta los planos de color copiados con huecos y lo que se espera");

namespace {
constexpr uint32_t kColaDibujo = 0x83BD48DC;  // puntero a la cola del hilo de dibujo: +4 hay hilo aparte, +5 en marcha
// Lo mas que se espera. Si se pasa, ese cuadro puede salir con bloques, pero el juego sigue
constexpr auto kPlazo = std::chrono::milliseconds(100);
constexpr auto kVieja = std::chrono::seconds(2);  // una copia de un video ya destruido: no se va a hacer
using Reloj = std::chrono::steady_clock;

// Copias pedidas que aun no se han hecho. El numero del plano (+8) no se repite nunca, su direccion si
struct Copia {
  uint32_t plano, imagen, puesto;  // puesto: por donde iba la cola al pedirla
  Reloj::time_point cuando;
};
std::mutex cerrojo;
std::vector<Copia> lista;
std::atomic<uint32_t> pendientes{0};

void Apunta(uint32_t plano, uint32_t imagen, uint32_t puesto) {
  std::lock_guard<std::mutex> l(cerrojo);
  const auto ahora = Reloj::now();
  std::erase_if(lista, [&](const Copia& c) { return ahora - c.cuando > kVieja; });
  lista.push_back({plano, imagen, puesto, ahora});
  pendientes.store(uint32_t(lista.size()), std::memory_order_release);
}
void Tacha(uint32_t plano, uint32_t imagen) {
  std::lock_guard<std::mutex> l(cerrojo);
  const auto i = std::find_if(lista.begin(), lista.end(), [&](const Copia& c) { return c.plano == plano && c.imagen == imagen; });
  if (i != lista.end()) lista.erase(i);
  pendientes.store(uint32_t(lista.size()), std::memory_order_release);
}

// Lo que va a escribir un BinkDoFrame: los planos de su video y la imagen que toca
struct Destino {
  uint32_t planos[4] = {}, cuantos = 0, imagen = 0;
  bool Estorba(const Copia& c, uint32_t repartidas) const {
    return c.imagen == imagen && int32_t(repartidas - c.puesto) >= 0 && std::find(planos, planos + cuantos, c.plano) != planos + cuantos;
  }
};
// bink +0xE0: sus imagenes, que estan en el video del juego (+0x18; +0x14 el propio bink; +0xB4 sus cuatro planos), con FrameNum en +0x14
Destino DestinoDe(uint8_t* base, uint32_t bink) {
  Destino d;
  const uint32_t imagenes = REX_LOAD_U32(bink + 0xE0), video = imagenes - 0x18;
  if (!imagenes || REX_LOAD_U32(video + 0x14) != bink) return d;
  d.imagen = REX_LOAD_U32(imagenes + 0x14) ^ 1;
  for (uint32_t i = 0; i < 4; ++i)
    if (const uint32_t p = REX_LOAD_U32(video + 0xB4 + 4 * i)) d.planos[d.cuantos++] = REX_LOAD_U32(p + 8);
  return d;
}
bool Estorba(const Destino& d, uint32_t repartidas) {
  std::lock_guard<std::mutex> l(cerrojo);
  return std::any_of(lista.begin(), lista.end(), [&](const Copia& c) { return d.Estorba(c, repartidas); });
}
thread_local bool al_momento = false;  // sin hilo de dibujo, la orden se hace dentro de la propia llamada
std::atomic<uint32_t> planos{0}, con_huecos{0}, esperas{0}, plazos{0}, us_esperados{0};
}  // namespace

// CopiaPlano(plano, imagen): la pone en la cola del hilo de dibujo
extern "C" REX_FUNC(sub_8355CFF0) {
  const uint32_t cola = REX_LOAD_U32(kColaDibujo);
  if (REX_LOAD_U8(cola + 5) && REX_LOAD_U8(cola + 4)) {
    // La cola: +8 cuantas ordenes se han puesto, +0xC cuantas se han repartido. Esta sera la siguiente
    return Apunta(REX_LOAD_U32(ctx.r3.u32 + 8), ctx.r4.u32, REX_LOAD_U32(cola + 8) + 1), __imp__sub_8355CFF0(ctx, base);
  }
  al_momento = true;
  __imp__sub_8355CFF0(ctx, base);
  al_momento = false;
}

// La orden, en el hilo de dibujo: +4 el plano (+0x10 ancho, +0x14 alto, +0x18 formato, +0x1C sus dos imagenes), +8 su numero, +0xC cual
extern "C" REX_FUNC(sub_8355CE30) {
  const uint32_t plano = REX_LOAD_U32(ctx.r3.u32 + 4), numero = REX_LOAD_U32(ctx.r3.u32 + 8), imagen = REX_LOAD_U32(ctx.r3.u32 + 0xC);
  __imp__sub_8355CE30(ctx, base);
  if (REXCVAR_GET(thecrew_video_notas) && imagen < 2 && REX_LOAD_U32(plano + 0x10) == 560) {
    // En los planos de color un 0 no es valido: es un hueco sin escribir
    const uint32_t ancho = REX_LOAD_U32(plano + 0x10), alto = REX_LOAD_U32(plano + 0x14), dir = REX_LOAD_U32(plano + 0x1C + 4 * imagen);
    bool huecos = false;
    for (uint32_t y = 0; y < alto && !huecos; ++y) huecos = std::memchr(REX_RAW_ADDR(dir + y * ((ancho + 255) & ~255u)), 0, ancho) != nullptr;
    con_huecos += huecos;
    if (++planos % 50 == 0) REXLOG_INFO("[video] {} planos de color copiados, {} con huecos; {} esperas, {} ms en total, {} sin acabar a tiempo", planos.load(), con_huecos.load(), esperas.load(), us_esperados.load() / 1000, plazos.load());
  }
  if (!al_momento) Tacha(numero, imagen);
}

// BinkDoFrame(bink)
extern "C" REX_FUNC(sub_83A1EC08) {
  if (REXCVAR_GET(thecrew_video_espera) && ctx.r3.u32 && pendientes.load(std::memory_order_acquire)) {
    const uint32_t cola = REX_LOAD_U32(kColaDibujo);
    const Destino d = DestinoDe(base, ctx.r3.u32);
    if (Estorba(d, REX_LOAD_U32(cola + 0xC))) {
      const auto t0 = Reloj::now();
      auto t = t0;
      do {
        std::this_thread::sleep_for(std::chrono::microseconds(200));
        t = Reloj::now();
      } while (Estorba(d, REX_LOAD_U32(cola + 0xC)) && t - t0 <= kPlazo);
      const auto us = std::chrono::duration_cast<std::chrono::microseconds>(t - t0);
      ++esperas;
      us_esperados += uint32_t(us.count());
      if (us > kPlazo) ++plazos;
      if (us > kPlazo / 2) REXLOG_INFO("[video] la copia anterior tarda: {} ms esperados{}", us.count() / 1000, us > kPlazo ? ", no se espera mas" : "");
    }
  }
  __imp__sub_83A1EC08(ctx, base);
}
