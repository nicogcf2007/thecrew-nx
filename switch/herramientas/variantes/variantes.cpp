// Escribe el GLSL de todas las variantes de shader que el motor puede pedir (RenderDk::ShaderDe), con el mismo codigo que el motor:
//   variantes PAQUETE CARPETA LISTA [recetas.txt ...]
// CARPETA/CLAVE.glsl (si no hay ya CLAVE.dksh) y en LISTA una linea "CLAVE etapa grupo HASH". Grupos: 0 las genericas, con las que
// siempre se puede dibujar; 1 las genericas rapidas (alfa y Z temprana fijas); 2 las recetas vistas en partidas.
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <map>
#include "fh1_dk_cache_dksh.h"
#include "fh1_dk_shaders.h"
using namespace fh1::deko; namespace fs = std::filesystem;
int main(int n, char** a) {
  PaqueteGlsl p; std::string m; if (n < 4 || !p.Cargar(fs::path(a[1]), m)) { std::printf("paquete: %s\n", m.c_str()); return 1; }
  const bool pc = std::string(a[2]) == "--pc"; CacheDksh cp;  // --pc SALIDA: las genericas como las guarda la capa del PC (compilador_pc.cpp)
  fs::path d = a[2]; std::ofstream l(pc ? "nul" : a[3], std::ios::binary); std::map<uint64_t, int> v; size_t c[3] = {}, malos = 0; uint64_t bytes = 0;
  auto pon = [&](bool vs, int g, uint64_t h, const std::string& t) {
    const uint64_t k = Fnv1a64(t); if (!v.emplace(k, g).second) return;
    ++c[g]; if (pc) { if (g) return; const uint32_t q = uint32_t((128 + t.size() + 255) & ~size_t(255)); std::vector<uint8_t> b(q + 256);
      uint32_t w[32] = {0x48534B44, 24, q, 256, 24, 1, vs ? 0u : 1u}; w[22] = uint32_t(t.size()); std::memcpy(b.data(), w, 128); std::memcpy(b.data() + 128, t.data(), t.size()); cp.Anadir({k, 0, 0}, std::move(b)); return; }
    char s[96]; std::snprintf(s, sizeof s, "%016llX", (unsigned long long)k);
    if (!fs::exists(d / (std::string(s) + ".dksh"))) { std::ofstream f(d / (std::string(s) + ".glsl"), std::ios::binary); f.write(t.data(), t.size()); bytes += t.size(); }
    std::snprintf(s, sizeof s, "%016llX %d %d %016llX\n", (unsigned long long)k, vs ? 0 : 1, g, (unsigned long long)h); l << s; };
  auto base = [&](const PaqueteGlsl::Entrada& e) { std::string t = p.Glsl(e), r; if (t.empty()) { ++malos; return t; }
    if (e.vertices()) { std::string x; r = RemapearEntradas(t, &x); if (!x.empty()) { ++malos; return std::string(); } return r; } return t; };
  using C = ConstanteEspecializacion;
  for (int g = 0; g < 2; ++g) for (const auto& e : p.entradas()) {
    const std::string t = base(e); if (t.empty()) continue; const auto q = ConstantesDeclaradas(t);
    auto haz = [&](std::initializer_list<C> x) { pon(e.vertices(), g, e.hash, Variante(t, q, std::span<const C>(x.begin(), x.size()))); };
    if (e.vertices()) { if (!g) { haz({{908, 0}}); haz({{908, 0}, {905, 0}}); } }
    else if (!g) haz({{908, 0}, {903, 0}, {909, 0}});
    else for (uint32_t f : {8u, 7u}) for (uint32_t z : {0u, 1u}) haz({{908, 0}, {903, f}, {909, z}});
  }
  for (int i = 4; i < n; ++i) { std::ifstream f(a[i]); std::string s; while (std::getline(f, s)) {
    char et; unsigned long long h; int k = 0; if (std::sscanf(s.c_str(), "%c %llx %n", &et, &h, &k) < 2) continue;
    const auto* e = p.Buscar(h); if (!e) continue; const std::string t = base(*e); if (t.empty()) continue;
    std::vector<C> x; const char* z = s.c_str() + k; C w; int u; while (std::sscanf(z, "%u=%u%n", &w.id, &w.valor, &u) == 2) { x.push_back(w); z += u; if (*z == ',') ++z; }
    pon(e->vertices(), 2, h, Variante(t, ConstantesDeclaradas(t), x)); } }
  if (pc) { const auto b = cp.Serializar(); std::ofstream(a[3], std::ios::binary).write((const char*)b.data(), b.size()); }
  std::printf("%zu shaders, %zu malos; variantes: %zu genericas, %zu rapidas, %zu de recetas; %.0f MB de texto nuevo\n", p.entradas().size(), malos, c[0], c[1], c[2], bytes / 1e6);
}
