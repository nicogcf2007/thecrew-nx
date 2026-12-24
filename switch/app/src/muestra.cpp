// Solo PC: cuenta en que direcciones del programa pasa el tiempo cada hilo mientras conduce, para ordenar despues el codigo
// de la consola (herramientas/orden.py). thecrew_muestra_en=ARCHIVO: a partir del segundo thecrew_muestra_desde.
#if defined(_WIN32) && !defined(__SWITCH__)
#include <windows.h>
#include <tlhelp32.h>

#include <cstdint>
#include <cstdio>
#include <string>
#include <thread>
#include <unordered_map>
#include <vector>

#include <rex/cvar.h>

REXCVAR_DEFINE_STRING(thecrew_muestra_en, "", "The Crew", "PC: archivo donde apuntar en que direcciones pasa el tiempo cada hilo")
    .lifecycle(rex::cvar::Lifecycle::kInitOnly);
REXCVAR_DEFINE_INT32(thecrew_muestra_desde, 40, "The Crew", "PC: segundos desde el arranque hasta empezar a contar")
    .lifecycle(rex::cvar::Lifecycle::kInitOnly);

namespace {
struct Hilo {
  HANDLE h = nullptr;
  std::string nombre;
  uint64_t cpu = 0;
  bool activo = false;
  std::unordered_map<uint32_t, uint32_t> cuenta;
};

uint64_t Cpu(HANDLE h) {
  FILETIME a, b, k, u;
  if (!GetThreadTimes(h, &a, &b, &k, &u)) return 0;
  return ((uint64_t(k.dwHighDateTime) << 32) | k.dwLowDateTime) + ((uint64_t(u.dwHighDateTime) << 32) | u.dwLowDateTime);
}

void Muestrea(std::string archivo, int desde) {
  std::this_thread::sleep_for(std::chrono::seconds(desde));
  SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_TIME_CRITICAL);
  const uint64_t base = uint64_t(GetModuleHandleW(nullptr));
  std::unordered_map<DWORD, Hilo> hilos;
  std::vector<Hilo*> activos;
  auto lista = GetTickCount64(), escribe = lista + 10000;
  while (true) {
    const auto ahora = GetTickCount64();
    if (ahora >= lista) {  // cada segundo: los hilos que han trabajado algo
      lista = ahora + 1000;
      HANDLE f = CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD, 0);
      THREADENTRY32 e{sizeof e};
      for (BOOL ok = Thread32First(f, &e); ok; ok = Thread32Next(f, &e)) {
        if (e.th32OwnerProcessID != GetCurrentProcessId() || e.th32ThreadID == GetCurrentThreadId()) continue;
        Hilo& t = hilos[e.th32ThreadID];
        if (!t.h) {
          t.h = OpenThread(THREAD_SUSPEND_RESUME | THREAD_GET_CONTEXT | THREAD_QUERY_INFORMATION, FALSE, e.th32ThreadID);
          PWSTR n = nullptr;
          if (t.h && SUCCEEDED(GetThreadDescription(t.h, &n)) && n) {
            for (PWSTR c = n; *c; ++c) t.nombre += *c < 128 ? char(*c) : '?';
            LocalFree(n);
          }
        }
      }
      CloseHandle(f);
      activos.clear();
      for (auto& [id, t] : hilos) {
        if (!t.h) continue;
        const uint64_t c = Cpu(t.h);
        if (c > t.cpu + 50000) activos.push_back(&t);  // 5 ms en el ultimo segundo
        t.cpu = c;
      }
    }
    for (Hilo* t : activos) {
      alignas(16) CONTEXT c;
      c.ContextFlags = CONTEXT_CONTROL;
      if (SuspendThread(t->h) == DWORD(-1)) continue;
      const BOOL bien = GetThreadContext(t->h, &c);
      ResumeThread(t->h);
      if (bien && c.Rip >= base && c.Rip < base + 0x20000000) ++t->cuenta[uint32_t(c.Rip - base)];
    }
    if (ahora >= escribe) {
      escribe = ahora + 10000;
      if (FILE* f = std::fopen(archivo.c_str(), "w")) {
        for (auto& [id, t] : hilos) {
          for (auto& [a, n] : t.cuenta) std::fprintf(f, "%s\t%x\t%u\n", t.nombre.c_str(), a, n);
        }
        std::fclose(f);
      }
    }
    LARGE_INTEGER q0, q, fr;
    QueryPerformanceFrequency(&fr);
    QueryPerformanceCounter(&q0);
    do {
      YieldProcessor();
      QueryPerformanceCounter(&q);
    } while ((q.QuadPart - q0.QuadPart) * 10000 < fr.QuadPart);  // 100 us entre vueltas
  }
}
}  // namespace

namespace thecrew {
void IniciaMuestra() {
  const std::string archivo = REXCVAR_GET(thecrew_muestra_en);
  if (!archivo.empty()) std::thread(Muestrea, archivo, REXCVAR_GET(thecrew_muestra_desde)).detach();
}
}  // namespace thecrew
#endif
