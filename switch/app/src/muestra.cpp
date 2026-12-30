// Solo PC: cuenta en que direcciones del programa pasa el tiempo cada hilo mientras conduce, para ordenar despues el codigo
// de la consola (herramientas/orden.py). thecrew_muestra_en=ARCHIVO: a partir del segundo thecrew_muestra_desde.
// Y los tirones, en megaciclos de procesador (el PC va lento y los milisegundos no dicen nada): ARCHIVO.cuadros lleva, por cuadro, su duracion y lo que gasta cada
// hilo (ARCHIVO.hilos dice cual es cada numero), y ARCHIVO.pilas, mientras exista un archivo "muestra.on" junto al juego, donde estaba cada uno y desde donde lo
// llamaron. Los lee herramientas/tirones.py
#if defined(_WIN32) && !defined(__SWITCH__)
#include <windows.h>
#include <psapi.h>
#include <tlhelp32.h>

#include <algorithm>
#include <atomic>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <memory>
#include <string>
#include <thread>
#include <unordered_map>
#include <vector>

#include <rex/cvar.h>

REXCVAR_DEFINE_STRING(thecrew_muestra_en, "", "The Crew", "PC: archivo donde apuntar en que direcciones pasa el tiempo cada hilo")
    .lifecycle(rex::cvar::Lifecycle::kInitOnly);
REXCVAR_DEFINE_INT32(thecrew_muestra_desde, 40, "The Crew", "PC: segundos desde el arranque hasta empezar a contar")
    .lifecycle(rex::cvar::Lifecycle::kInitOnly);

std::atomic<uint32_t> crew_muestra_cuadro{0};  // lo sube prueba.cpp al presentar

namespace {
constexpr size_t kPila = 32 << 10;
struct Hilo {
  HANDLE h = nullptr;
  std::string nombre;
  uint32_t numero = 0;
  uint64_t cpu = 0, ciclos = 0, cuadro = 0;  // los ciclos: en la ultima muestra y al empezar el cuadro
  std::unordered_map<uint32_t, uint32_t> cuenta;
};

uint64_t Cpu(HANDLE h) {
  FILETIME a, b, k, u;
  if (!GetThreadTimes(h, &a, &b, &k, &u)) return 0;
  return ((uint64_t(k.dwHighDateTime) << 32) | k.dwLowDateTime) + ((uint64_t(u.dwHighDateTime) << 32) | u.dwLowDateTime);
}
uint64_t Ciclos(HANDLE h) {
  uint64_t q = 0;
  QueryThreadCycleTime(h, &q);
  return q;
}

// Quien llamo a quien, a partir de una copia de la pila: el hilo ya corre otra vez, y buscar las tablas con el parado podria bloquearse
struct Pila {
  alignas(16) uint8_t memoria[kPila + (64 << 10)]{};  // de sobra detras: un marco cortado por el final lee ceros
  uint8_t* copia = memoria;
  CONTEXT c;
  uint64_t rsp = 0;
  size_t tam = 0;
  bool Toma(const Hilo& t) {
    c.ContextFlags = CONTEXT_CONTROL | CONTEXT_INTEGER;
    if (SuspendThread(t.h) == DWORD(-1)) return false;
    const bool bien = GetThreadContext(t.h, &c);
    MEMORY_BASIC_INFORMATION m;
    tam = 0;
    if (bien && VirtualQuery(reinterpret_cast<const void*>(c.Rsp), &m, sizeof m) && m.State == MEM_COMMIT && !(m.Protect & (PAGE_GUARD | PAGE_NOACCESS))) {
      rsp = c.Rsp, copia = memoria + (rsp & 15);  // los registros de 16 bytes se leen alineados
      tam = std::min<uint64_t>(uint64_t(m.BaseAddress) + m.RegionSize - rsp, kPila - 16) & ~size_t(7);
      std::memcpy(copia, reinterpret_cast<const void*>(rsp), tam);
    }
    ResumeThread(t.h);
    return bien;
  }
  void Mueve(DWORD64& r) const {
    if (r >= rsp && r < rsp + tam) r = r - rsp + uint64_t(copia);
  }
  template <class F>
  void Sube(F&& pon) {
    CONTEXT x = c;
    for (int n = 0; n < 40 && x.Rip; ++n) {
      pon(x.Rip);
      for (DWORD64* r : {&x.Rsp, &x.Rbp, &x.Rbx, &x.Rsi, &x.Rdi, &x.R12, &x.R13, &x.R14, &x.R15}) Mueve(*r);
      if (x.Rsp < uint64_t(copia) || x.Rsp + 256 > uint64_t(copia) + tam) return;
      DWORD64 modulo = 0;
      if (auto* f = RtlLookupFunctionEntry(x.Rip, &modulo, nullptr)) {
        void* datos = nullptr;
        DWORD64 marco = 0;
        RtlVirtualUnwind(UNW_FLAG_NHANDLER, modulo, x.Rip, f, &x, &datos, &marco, nullptr);
      } else {
        x.Rip = *reinterpret_cast<const DWORD64*>(x.Rsp), x.Rsp += 8;
      }
    }
  }
};

void Muestrea(std::string archivo, int desde) {
  std::this_thread::sleep_for(std::chrono::seconds(desde));
  SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_TIME_CRITICAL);
  const uint64_t base = uint64_t(GetModuleHandleW(nullptr));
  std::unordered_map<DWORD, Hilo> hilos;
  std::vector<Hilo*> activos;
  std::vector<std::pair<uint64_t, uint64_t>> modulos;  // los demas: 0xFF000000 y su numero en ARCHIVO.hilos
  auto lista = GetTickCount64(), nuevos = lista, escribe = lista + 10000;
  const auto pila = std::make_unique<Pila>();
  FILE* cuadros = std::fopen((archivo + ".cuadros").c_str(), "w");
  FILE* nombres = std::fopen((archivo + ".hilos").c_str(), "w");
  FILE* pilas = nullptr;
  if (!cuadros || !nombres) return;
  HMODULE m[400];
  DWORD hay = 0;
  if (EnumProcessModules(GetCurrentProcess(), m, sizeof m, &hay))
    for (DWORD i = 0; i < std::min<DWORD>(hay / sizeof *m, 400); ++i) {
      MODULEINFO d{};
      char n[200] = "";
      GetModuleInformation(GetCurrentProcess(), m[i], &d, sizeof d), GetModuleBaseNameA(GetCurrentProcess(), m[i], n, sizeof n);
      std::fprintf(nombres, "m%zu\t%s\n", modulos.size(), n);
      modulos.push_back({uint64_t(d.lpBaseOfDll), uint64_t(d.lpBaseOfDll) + d.SizeOfImage});
    }
  uint32_t cuadro = 0;
  LARGE_INTEGER fr, antes{}, previa{};
  QueryPerformanceFrequency(&fr);
  std::vector<uint32_t> trozo;
  uint32_t vuelta = 0;
  while (true) {
    const auto ahora = GetTickCount64();
    if (ahora >= lista) {  // cada segundo: los hilos que han trabajado algo
      lista = ahora + 1000;
      HANDLE f = INVALID_HANDLE_VALUE;
      THREADENTRY32 e{sizeof e};
      if (ahora >= nuevos) nuevos = ahora + 10000, f = CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD, 0);  // tarda unos ms: mientras, no hay muestras
      for (BOOL ok = f != INVALID_HANDLE_VALUE && Thread32First(f, &e); ok; ok = Thread32Next(f, &e)) {
        if (e.th32OwnerProcessID != GetCurrentProcessId() || e.th32ThreadID == GetCurrentThreadId()) continue;
        Hilo& t = hilos[e.th32ThreadID];
        if (!t.h) {
          t.h = OpenThread(THREAD_SUSPEND_RESUME | THREAD_GET_CONTEXT | THREAD_QUERY_INFORMATION, FALSE, e.th32ThreadID);
          t.numero = uint32_t(hilos.size()) - 1;
          PWSTR n = nullptr;
          if (t.h && SUCCEEDED(GetThreadDescription(t.h, &n)) && n) {
            for (PWSTR c = n; *c; ++c) t.nombre += *c < 128 ? char(*c) : '?';
            LocalFree(n);
          }
          std::fprintf(nombres, "%u\t%s\t%lu\n", t.numero, t.nombre.c_str(), e.th32ThreadID), std::fflush(nombres);
        }
      }
      if (f != INVALID_HANDLE_VALUE) CloseHandle(f);
      activos.clear();
      for (auto it = hilos.begin(); it != hilos.end(); ++it) {
        Hilo& t = it->second;
        if (!t.h) continue;
        const uint64_t c = Cpu(t.h);
        if (c > t.cpu + 50000) activos.push_back(&t);  // 5 ms en el ultimo segundo
        t.cpu = c;
      }
      const bool pide = GetFileAttributesA("muestra.on") != INVALID_FILE_ATTRIBUTES;
      if (pide && !pilas) pilas = std::fopen((archivo + ".pilas").c_str(), "wb"), pilas && std::setvbuf(pilas, nullptr, _IOFBF, 4 << 20);
      if (!pide && pilas) std::fclose(pilas), pilas = nullptr;
    }
    if (const uint32_t n = crew_muestra_cuadro.load(); n != cuadro) {
      LARGE_INTEGER q;
      QueryPerformanceCounter(&q);
      std::fprintf(cuadros, "%u\t%.2f", cuadro, antes.QuadPart ? double(q.QuadPart - antes.QuadPart) * 1e3 / double(fr.QuadPart) : 0.);
      for (auto& [id, t] : hilos) {
        if (!t.h) continue;
        const uint64_t c = Ciclos(t.h);
        if (t.cuadro && c > t.cuadro + 50000) std::fprintf(cuadros, "\t%u:%.2f", t.numero, double(c - t.cuadro) / 1e6);
        t.cuadro = c;
      }
      std::fputc('\n', cuadros);
      if (n % 32 == 0) std::fflush(cuadros);
      antes = q, cuadro = n;
    }
    ++vuelta;
    LARGE_INTEGER ya;
    QueryPerformanceCounter(&ya);
    const bool hueco = (ya.QuadPart - previa.QuadPart) * 1000 > fr.QuadPart;  // mas de 1 ms sin mirar: esos ciclos no son de donde esta ahora
    previa = ya;
    for (Hilo* t : activos) {
      const uint64_t q = Ciclos(t->h), gasta = q - t->ciclos;
      t->ciclos = q;
      if (gasta < 20000) continue;  // no ha corrido desde la muestra anterior: espera
      if (!pila->Toma(*t)) continue;
      if (pila->c.Rip >= base && pila->c.Rip < base + 0x20000000) ++t->cuenta[uint32_t(pila->c.Rip - base)];
      if (!pilas) continue;
      trozo.assign({crew_muestra_cuadro.load(), t->numero, uint32_t((hueco ? std::min<uint64_t>(gasta, 1000000) : gasta) >> 10), 0});
      pila->Sube([&](uint64_t a) {
        uint32_t r = 0xFFFFFFFF;
        if (a >= base && a < base + 0x20000000) r = uint32_t(a - base);
        else
          for (size_t i = 0; i < modulos.size(); ++i)
            if (a >= modulos[i].first && a < modulos[i].second) r = 0xFF000000 + uint32_t(i);
        trozo.push_back(r);
      });
      trozo[3] = uint32_t(trozo.size() - 4);
      std::fwrite(trozo.data(), 4, trozo.size(), pilas);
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
    LARGE_INTEGER q0, q;
    QueryPerformanceCounter(&q0);
    do {
      YieldProcessor();
      QueryPerformanceCounter(&q);
    } while ((q.QuadPart - q0.QuadPart) * 8000 < fr.QuadPart);  // 125 us entre vueltas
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
