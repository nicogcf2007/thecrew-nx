// Carga una shadercache_dksh.bin con el codigo del motor (CacheDkshFija) y busca en ella todas las claves de LISTA.
//   comprueba CACHE LISTA   -> sale con 0 si carga y no falta ninguna
#include <chrono>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <string>
#include <vector>
#include "fh1_dk_cache_dksh.h"
int main(int n, char** a) {
  if (n < 3) return 2;
  std::ifstream f(a[1], std::ios::binary | std::ios::ate); if (!f) { std::printf("no se abre %s\n", a[1]); return 2; }
  std::vector<uint8_t> b(size_t(f.tellg())); f.seekg(0); f.read(reinterpret_cast<char*>(b.data()), std::streamsize(b.size()));
  fh1::deko::CacheDkshFija c; std::string m; const auto t0 = std::chrono::steady_clock::now(); const size_t mb = b.size() >> 20;
  if (!c.Cargar(std::move(b), m)) { std::printf("NO CARGA: %s\n", m.c_str()); return 1; }
  const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
  std::ifstream l(a[2]); std::string s; size_t hay[3] = {}, falta[3] = {}, raros = 0;
  while (std::getline(l, s)) {
    unsigned long long k; int e, g; if (std::sscanf(s.c_str(), "%llx %d %d", &k, &e, &g) != 3) continue;
    const auto d = c.Buscar(k); if (d.empty()) { ++falta[g]; continue; }
    ++hay[g]; uint32_t w[7]; if (d.size() < 128) { ++raros; continue; } std::memcpy(w, d.data(), 28);
    // cabecera DKSH: "DKSH", tamano de cabecera, de control, de codigo, inicio y numero de programas, y el tipo (0 VS, 1 PS)
    uint32_t t = ~0u; if (w[4] + 4 <= d.size()) std::memcpy(&t, d.data() + w[4], 4);
    if (w[0] != 0x48534B44 || size_t(w[2]) + w[3] != d.size() || t != uint32_t(e)) ++raros;
  }
  std::printf("%zu entradas, %zu MB, cargada en %.0f ms; estan %zu/%zu/%zu, faltan %zu/%zu/%zu (grupos 0/1/2); raros %zu\n", c.size(), mb, ms, hay[0], hay[1], hay[2], falta[0], falta[1], falta[2], raros);
  return falta[0] + falta[1] + falta[2] + raros ? 1 : 0;
}
