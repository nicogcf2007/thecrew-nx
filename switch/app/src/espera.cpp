// El bucle principal del juego (822CD8B0) consulta el reloj sin parar hasta completar los 33 ms del cuadro. Aqui el hilo
// duerme casi todo ese tiempo y deja el nucleo a los demas; el ultimo milisegundo lo sigue esperando el juego.
#include <atomic>
#include <chrono>
#include <cstdint>

#include <rex/chrono/clock.h>
#include <rex/cvar.h>
#include <rex/thread.h>

#include "thecrew_init.h"

REXCVAR_DEFINE_BOOL(thecrew_pausa_gpu, true, "The Crew", "Dormir 100 us en cada vuelta de la espera a la GPU de Direct3D");
REXCVAR_DEFINE_BOOL(thecrew_pausa_cuadro, true, "The Crew", "Dormir en la espera de cuadro del juego en vez de consultar el reloj sin parar");

extern std::atomic<uint64_t> crew_pausa_us;  // relojes.cpp

extern "C" void crew_espera_cuadro(uint64_t limite) {
  if (!REXCVAR_GET(thecrew_pausa_cuadro)) return;
  using rex::chrono::Clock;
  const uint64_t ahora = Clock::QueryGuestTickCount(), frecuencia = Clock::guest_tick_frequency();
  if (limite <= ahora || !frecuencia) return;
  const int64_t us = int64_t((limite - ahora) * 1000000 / frecuencia);
  if (us < 1500 || us > 100000) return;
  crew_pausa_us.fetch_add(uint64_t(us), std::memory_order_relaxed);
  rex::thread::WaitUntil(std::chrono::steady_clock::now() + std::chrono::microseconds(us - 1000));
}

// Una vuelta de la espera a la GPU de Direct3D (en la 360, 32 db16cyc): aqui, una pausa que deja correr al hilo que la dibuja
extern "C" REX_FUNC(sub_8315A1E8) {
  if (REXCVAR_GET(thecrew_pausa_gpu)) {
    rex::thread::WaitUntil(std::chrono::steady_clock::now() + std::chrono::microseconds(100));
  }
  __imp__sub_8315A1E8(ctx, base);
}
