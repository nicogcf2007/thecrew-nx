// Nombre y prioridad de los hilos del juego. Todos arrancan por 822C0000, con un objeto que lleva su nombre en +0x74. En la
// 360 el juego les da prioridades distintas y el sistema las cumple; en Horizon, sin esto, todos se turnan cada 10 ms a la
// misma (0x3B): el hilo que lee el mapa esperaba turno en cada lectura y el de dibujo competia con los trabajos de fondo.
#include <cstdlib>
#include <cstring>
#include <mutex>
#include <string>
#include <string_view>
#include <vector>

#include <rex/cvar.h>
#include <rex/logging.h>
#include <rex/ppc/context.h>
#include <rex/ppc/func.h>
#include <rex/system/xthread.h>

#include "prueba.h"

#if defined(__SWITCH__)
#include "src/core/threading_switch.h"
extern "C" {
#include <switch/result.h>
#include <switch/kernel/svc.h>
#include <switch/kernel/thread.h>
}
#endif

REXCVAR_DEFINE_STRING(thecrew_prioridades, "LoadingThread:38,GameFileMngThread:38,DecompressionThread:3A", "The Crew",
                      "Switch: prioridad (hex, de 2D a 3B; menos es antes) de los hilos del juego cuyo nombre empieza asi. "
                      "El resto queda en 3B, la unica que se reparte por turnos. Vacio: todos en 3B")
    .lifecycle(rex::cvar::Lifecycle::kInitOnly);
REXCVAR_DEFINE_STRING(thecrew_prioridades_b,
                      "RenderThread:39,Main:3A,CJobSchedulerTimeCritical:39,CJobSchedulerHigh:39,CJobSchedulerAboveNormal:3A",
                      "The Crew",
                      "Switch: reparto B. La prueba automatica lo pone y lo quita cada 20 s y se queda con el que da mas FPS")
    .lifecycle(rex::cvar::Lifecycle::kInitOnly);

extern "C" REX_FUNC(__imp__sub_822C0000);

namespace {
int Prioridad(std::string_view nombre, std::string_view r) {
  while (!r.empty()) {
    const size_t coma = r.find(',');
    const std::string_view uno = r.substr(0, coma);
    r = coma == std::string_view::npos ? std::string_view{} : r.substr(coma + 1);
    const size_t dos = uno.find(':');
    if (dos == std::string_view::npos || dos == 0 || !nombre.starts_with(uno.substr(0, dos))) continue;
    const int p = int(std::strtol(std::string(uno.substr(dos + 1)).c_str(), nullptr, 16));
    return p >= 0x2D && p <= 0x3B ? p : -1;
  }
  return -1;
}

// Hilos del reparto B: los que cambian de prioridad mientras el juego corre
struct Hilo {
  uint32_t mango;
  int prioridad;
};
std::mutex b_m;
std::vector<Hilo> b_hilos;
bool b_puesto = false;
void ApuntaB(std::string_view nombre) {
  static const std::string lista = REXCVAR_GET(thecrew_prioridades_b);
  const int p = Prioridad(nombre, lista);
  if (p < 0) return;
  uint32_t mango = 0;
#if defined(__SWITCH__)
  mango = threadGetCurHandle();
#endif
  const std::lock_guard<std::mutex> g(b_m);
  b_hilos.push_back({mango, p});
#if defined(__SWITCH__)
  if (b_puesto) svcSetThreadPriority(mango, p);
#endif
}
}  // namespace

namespace thecrew {
void RepartoB(bool pon) {
  const std::lock_guard<std::mutex> g(b_m);
  b_puesto = pon;
  int mal = 0;
#if defined(__SWITCH__)
  for (const Hilo& h : b_hilos) mal += R_FAILED(svcSetThreadPriority(h.mango, pon ? h.prioridad : 0x3B));
#endif
  REXLOG_INFO("[hilos] reparto {}: {} hilos, {} rechazados", pon ? "B" : "A", b_hilos.size(), mal);
}
void ApuntaPrincipal() { ApuntaB("Main"); }
}  // namespace thecrew

extern "C" REX_FUNC(sub_822C0000) {
  char nombre[33] = {};
  std::memcpy(nombre, base + ctx.r3.u32 + 0x74, 32);
  for (char& c : nombre) {
    if (c && (c < ' ' || c > '~')) c = 0;
  }
  auto* hilo = rex::system::XThread::GetCurrentThread();
  if (nombre[0] && hilo) {
    hilo->set_name(nombre);
    static const std::string lista = REXCVAR_GET(thecrew_prioridades);
    const int p = Prioridad(nombre, lista);
    if (p < 0) ApuntaB(nombre);
#if defined(__SWITCH__)
    if (p >= 0 && !RexSwitchSetCurrentThreadPriorityOk(p)) REXLOG_WARN("[hilos] {}: prioridad {:X} rechazada", nombre, p);
#endif
    REXLOG_INFO("[hilos] {}: prioridad del juego {}, en la Switch {:X}", nombre, hilo->priority(), p < 0 ? 0x3B : p);
  }
  __imp__sub_822C0000(ctx, base);
}
