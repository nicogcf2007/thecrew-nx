// Los videos del juego (Bink) se descodifican en dos imagenes que se turnan, en el hilo principal, y el hilo de dibujo copia cada
// una a su textura mas tarde. Si el juego va por debajo de los FPS del video descodifica varios cuadros seguidos y escribe en la
// imagen que aun se esta copiando: salen bloques verdes o negros. Aqui la descodificacion espera a que acabe la copia.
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
constexpr auto kPlazo = std::chrono::milliseconds(500);  // por si una orden se pierde: el juego vacia la cola al cambiar de pantalla

// Copias en la cola que aun no se han hecho, por plano e imagen
std::mutex cerrojo;
std::vector<uint64_t> lista;
std::atomic<uint32_t> pendientes{0};

void Apunta(uint64_t copia) {
  std::lock_guard<std::mutex> l(cerrojo);
  lista.push_back(copia);
  pendientes.store(uint32_t(lista.size()), std::memory_order_release);
}
void Tacha(uint64_t copia) {
  std::lock_guard<std::mutex> l(cerrojo);
  const auto i = std::find(lista.begin(), lista.end(), copia);
  if (i != lista.end()) lista.erase(i);
  pendientes.store(uint32_t(lista.size()), std::memory_order_release);
}
void Olvida() {
  std::lock_guard<std::mutex> l(cerrojo);
  lista.clear();
  pendientes.store(0, std::memory_order_release);
}
thread_local bool al_momento = false;  // sin hilo de dibujo, la orden se hace dentro de la propia llamada
std::atomic<uint32_t> planos{0}, con_huecos{0}, esperas{0}, plazos{0}, us_esperados{0};
}  // namespace

// CopiaPlano(plano, imagen): la pone en la cola del hilo de dibujo
extern "C" REX_FUNC(sub_8355CFF0) {
  const uint32_t cola = REX_LOAD_U32(kColaDibujo);
  if (REX_LOAD_U8(cola + 5) && REX_LOAD_U8(cola + 4)) {
    Apunta(uint64_t(ctx.r3.u32) << 32 | ctx.r4.u32);
    return __imp__sub_8355CFF0(ctx, base);
  }
  al_momento = true;
  __imp__sub_8355CFF0(ctx, base);
  al_momento = false;
}

// La orden, en el hilo de dibujo: +4 el plano (+0x10 ancho, +0x14 alto, +0x18 formato, +0x1C sus dos imagenes), +0xC cual
extern "C" REX_FUNC(sub_8355CE30) {
  const uint32_t plano = REX_LOAD_U32(ctx.r3.u32 + 4), imagen = REX_LOAD_U32(ctx.r3.u32 + 0xC);
  __imp__sub_8355CE30(ctx, base);
  if (REXCVAR_GET(thecrew_video_notas) && imagen < 2 && REX_LOAD_U32(plano + 0x10) == 560) {
    // En los planos de color un 0 no es valido: es un hueco sin escribir
    const uint32_t ancho = REX_LOAD_U32(plano + 0x10), alto = REX_LOAD_U32(plano + 0x14), dir = REX_LOAD_U32(plano + 0x1C + 4 * imagen);
    bool huecos = false;
    for (uint32_t y = 0; y < alto && !huecos; ++y) huecos = std::memchr(REX_RAW_ADDR(dir + y * ((ancho + 255) & ~255u)), 0, ancho) != nullptr;
    con_huecos += huecos;
    if (++planos % 50 == 0) REXLOG_INFO("[video] {} planos de color copiados, {} con huecos; {} esperas, {} ms en total, {} sin acabar a tiempo", planos.load(), con_huecos.load(), esperas.load(), us_esperados.load() / 1000, plazos.load());
  }
  if (!al_momento) Tacha(uint64_t(plano) << 32 | imagen);
}

// BinkDoFrame(bink)
extern "C" REX_FUNC(sub_83A1EC08) {
  if (REXCVAR_GET(thecrew_video_espera) && pendientes.load(std::memory_order_acquire)) {
    const auto t0 = std::chrono::steady_clock::now();
    auto t = t0;
    while (pendientes.load(std::memory_order_acquire)) {
      std::this_thread::sleep_for(std::chrono::microseconds(200));
      t = std::chrono::steady_clock::now();
      if (t - t0 > kPlazo) {
        Olvida();
        ++plazos;
        break;
      }
    }
    ++esperas;
    us_esperados += uint32_t(std::chrono::duration_cast<std::chrono::microseconds>(t - t0).count());
  }
  __imp__sub_83A1EC08(ctx, base);
}
