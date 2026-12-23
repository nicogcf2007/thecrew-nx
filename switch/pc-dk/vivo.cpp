// Lo que el motor de la Switch pide a la consola, para jugar en el PC con el (objetivo thecrew-dk de app/CMakeLists.txt)
#include <cstddef>
#include <cstdint>
#include <cstdio>

#include <rex/filesystem.h>

#include "dkgl.h"
#include "fh1_dk_lsfg.h"

extern "C" {
char* fake_heap_end = reinterpret_cast<char*>(uintptr_t(8) << 30);
void RexSwitchPerfCount(unsigned) {}
void RexSwitchPerfPresentQuiesce(struct NWindow*) {}
bool RexSwitchPinCurrentThreadToCore(int) { return false; }
void RexSwitchSystemCoreDescribe(char* out, size_t n) { std::snprintf(out, n, "PC"); }
bool RexSwitchCoreIdleSample(int, unsigned long long*, unsigned long long*) { return false; }
}

// Sin generacion de fotogramas
namespace fh1::deko::lsfg {
bool Planned(bool) { return false; }
bool Active() { return false; }
float ShownFps() { return 0; }
int HoldFps() { return 0; }
double EstimatedGpuOverheadMs() { return 0; }
void Drain() {}
bool SubmitFrame(DkDevice, Presentacion&, const DkImage&, DkFence&, DkFence*) { return false; }
void Shutdown() {}
}  // namespace fh1::deko::lsfg

static const bool g_carpeta_lista = [] {
  dkgl::g_carpeta = (rex::filesystem::GetExecutableFolder() / "logs").string();
  return true;
}();
namespace fh1::nativo {
bool Activo() { return true; }
}  // namespace fh1::nativo
