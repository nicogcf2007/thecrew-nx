// El compilador de shaders del motor (fh1_dk_compilador.h) en el PC: no compila, mete el GLSL en un "DKSH" que dkgl.cpp
// entrega a OpenGL. Palabras: 0 DKSH, 1 cabecera, 2 control, 3 codigo, 4 programas, 5 cuantos, 6 etapa, 22 bytes de texto.
#include "fh1_dk_compilador.h"

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <mutex>
#include <thread>

namespace fh1::deko {
// CREW_TARDA_MS: cada compilacion tarda eso, en un hilo aparte, como en la consola (para probar las esperas)
static int Tarda() { static const int ms = [] { const char* s = std::getenv("CREW_TARDA_MS"); return s ? std::atoi(s) : 0; }(); return ms; }
static void Espera() { if (Tarda()) std::this_thread::sleep_for(std::chrono::milliseconds(Tarda())); }
struct Compilador::Datos {
  std::mutex m; std::condition_variable hay; std::deque<std::function<void()>> cola; bool fin = false; std::atomic<uint32_t> n{0};
  std::thread hilo{[this] { for (;;) { std::function<void()> f; { std::unique_lock<std::mutex> l(m); hay.wait(l, [&] { return fin || !cola.empty(); });
    if (fin) return; f = std::move(cola.front()); cola.pop_front(); } Espera(); f(); --n; } }};
  ~Datos() { { std::lock_guard<std::mutex> l(m); fin = true; } hay.notify_all(); hilo.join(); }
};
Compilador::Compilador() : datos_(Tarda() ? std::make_unique<Datos>() : nullptr) {}
Compilador::~Compilador() = default;
static Compilador::Resultado Envolver(uint32_t etapa, const std::string& glsl) {
  const uint32_t control = uint32_t((128 + glsl.size() + 255) & ~size_t(255));
  Compilador::Resultado r;
  r.dksh.assign(control + 256, 0);
  uint32_t c[32] = {0x48534B44, 24, control, 256, 24, 1, etapa};
  c[22] = uint32_t(glsl.size());
  std::memcpy(r.dksh.data(), c, sizeof(c));
  std::memcpy(r.dksh.data() + 128, glsl.data(), glsl.size());
  r.ok = true;
  return r;
}
Compilador::Resultado Compilador::Compilar(bool vertices, std::string glsl) { Espera(); return Envolver(vertices ? 0 : 1, glsl); }
Compilador::Resultado Compilador::CompilarGeometria(std::string glsl) { return Envolver(2, glsl); }
void Compilador::Encolar(bool vertices, std::string glsl, Hecho hecho, bool) {
  if (!datos_) return hecho(Envolver(vertices ? 0 : 1, glsl));
  ++datos_->n; { std::lock_guard<std::mutex> l(datos_->m); datos_->cola.push_back([=] { hecho(Envolver(vertices ? 0 : 1, glsl)); }); } datos_->hay.notify_one();
}
uint32_t Compilador::Pendientes() const { return datos_ ? datos_->n.load() : 0; }
}  // namespace fh1::deko
