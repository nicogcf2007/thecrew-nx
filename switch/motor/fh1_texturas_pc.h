// the-crew-nx: the world's textures from the user's own PC copy, over the ones the game loads.
//
// The Xbox 360 version ships nearly every world and vehicle texture at a quarter of the PC one's width and height
// (its level 0 is the PC's level 2, block for block). texturas_pc.bin (herramientas/pc_graficos.py) holds the levels
// the 360 lacks, by the content of the 360's level 0; when the game loads one of those textures, a low-priority
// thread reads them and the renderer swaps in an image with the extra levels on top of the game's own. The game's
// memory, its loading and its files do not change; without the file, nothing happens.
//
// The PC remade some textures (roads, pavements, trunks): for those the package brings every level (kEntera), and the
// image takes none from the game. They come in a second, small package (texturas_calles.bin, herramientas/pc_calles.py).
//
// File: "CTPC", version 1, count, 0; then `count` sorted Entrada; then the data (one zstd frame each).

#pragma once

#include <algorithm>
#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <deque>
#include <iterator>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include <xxhash.h>
#include <zstd.h>

#ifdef __SWITCH__
#include <switch.h>
#endif

namespace fh1::nativo {

class TexturasPc {
 public:
  struct Entrada {
    uint64_t clave = 0;        // Clave() of the 360's level 0
    uint32_t posicion = 0;     // of the data, in units of 16 bytes from the start of the file
    uint32_t comprimido = 0;   // bytes of the zstd frame
    uint32_t bytes = 0;        // decompressed: the extra levels, largest first, tightly packed blocks
    uint8_t extra = 0;         // levels added: 1 = twice the width and height, 2 = four times
    uint8_t formato = 0;       // guest format (18 DXT1, 20 DXT4_5)
    uint8_t clase = 0;         // kEntera, or 0
    uint8_t paquete = 0;       // which file it is in: set when opening
  };
  static constexpr uint8_t kEntera = 1;  // the levels go down to 1x1: they also replace the game's
  static_assert(sizeof(Entrada) == 24);

  // One texture asked for: the game's own levels (already untiled, in host byte order) wait here for the extra ones.
  struct Pedido {
    uint64_t clave_textura = 0;  // RenderDk::texturas_'s key
    uint64_t huella = 0;         // the guest bytes it had: if they change meanwhile, the answer is dropped
    const Entrada* entrada = nullptr;
    std::vector<uint8_t> niveles_juego;
    std::vector<uint8_t> niveles_pc;  // filled in by the thread; empty if it could not be read
  };

  static uint64_t Clave(const uint8_t* nivel0, size_t bytes, uint32_t ancho, uint32_t alto, uint32_t formato) {
    return XXH3_64bits_withSeed(nivel0, bytes, (uint64_t(ancho) << 40) | (uint64_t(alto) << 16) | formato);
  }

  ~TexturasPc() { Parar(); }

  // Before Empezar(); false (and a reason) without a valid file. A later one wins over the ones before.
  bool Abrir(const std::string& ruta, std::string& motivo) {
    std::FILE* f = archivos_.size() < 255 ? std::fopen(ruta.c_str(), "rb") : nullptr;
    if (!f) {
      motivo = "no file";
      return false;
    }
    uint32_t c[4] = {};
    std::vector<Entrada> suyas;
    if (std::fread(c, sizeof(c), 1, f) != 1 || std::memcmp(c, "CTPC", 4) != 0 || c[1] != 1 || c[2] > 200000) {
      motivo = "not a texture package this program reads";
      std::fclose(f);
      return false;
    }
    suyas.resize(c[2]);
    bool bien = !c[2] || std::fread(suyas.data(), sizeof(Entrada), suyas.size(), f) == suyas.size();
    for (size_t i = 0; bien && i < suyas.size(); ++i) {
      bien = i == 0 || suyas[i - 1].clave < suyas[i].clave;
      suyas[i].paquete = uint8_t(archivos_.size());
    }
    if (!bien) {
      motivo = "its index is cut short or out of order";
      std::fclose(f);
      return false;
    }
    archivos_.push_back(f);
    std::vector<Entrada> todas;
    todas.reserve(indice_.size() + suyas.size());
    std::merge(suyas.begin(), suyas.end(), indice_.begin(), indice_.end(), std::back_inserter(todas),
               [](const Entrada& a, const Entrada& b) { return a.clave < b.clave; });
    todas.erase(std::unique(todas.begin(), todas.end(),
                            [](const Entrada& a, const Entrada& b) { return a.clave == b.clave; }),
                todas.end());
    indice_ = std::move(todas);
    return true;
  }

  bool Empezar(std::string& motivo) {
#ifdef __SWITCH__
    // Below every other thread of the game (the idle one is 0x3F); 256 KB of stack are plenty for zstd.
    if (R_FAILED(threadCreate(&hilo_, [](void* yo) { static_cast<TexturasPc*>(yo)->Trabajar(); }, this, nullptr,
                              256u << 10, 0x3B, -2)) ||
        R_FAILED(threadStart(&hilo_))) {
      indice_.clear();
      motivo = "no thread for it";
      return false;
    }
    if (R_FAILED(svcSetThreadCoreMask(hilo_.handle, -1, 0xF))) {
      svcSetThreadCoreMask(hilo_.handle, -1, 0x7);
    }
#else
    hilo_ = std::thread([this] { Trabajar(); });
#endif
    vivo_ = true;
    return true;
  }

  size_t texturas() const { return indice_.size(); }

  const Entrada* Buscar(uint64_t clave) const {
    const auto it = std::lower_bound(indice_.begin(), indice_.end(), clave,
                                     [](const Entrada& e, uint64_t k) { return e.clave < k; });
    return it != indice_.end() && it->clave == clave ? &*it : nullptr;
  }

  // false when too many wait already (loading a zone: those keep the game's texture until they load again).
  bool Pedir(Pedido&& p) {
    {
      std::lock_guard<std::mutex> cerrojo(candado_);
      const bool entera = p.entrada->clase & kEntera;  // these first: another picture, not the same with more detail
      if (!entera && cola_.size() + hechos_.size() >= kEnEspera) {
        return false;
      }
      if (entera) {
        cola_.push_front(std::move(p));
      } else {
        cola_.push_back(std::move(p));
      }
    }
    hay_.notify_one();
    return true;
  }

  bool HayHechos() const { return n_hechos_.load(std::memory_order_acquire) != 0; }

  bool Recoger(Pedido& p) {
    std::lock_guard<std::mutex> cerrojo(candado_);
    if (hechos_.empty()) {
      return false;
    }
    p = std::move(hechos_.front());
    hechos_.pop_front();
    n_hechos_.store(uint32_t(hechos_.size()), std::memory_order_release);
    return true;
  }

  void Parar() {
    if (vivo_) {
      {
        std::lock_guard<std::mutex> cerrojo(candado_);
        parar_ = true;
      }
      hay_.notify_all();
#ifdef __SWITCH__
      threadWaitForExit(&hilo_);
      threadClose(&hilo_);
#else
      hilo_.join();
#endif
      vivo_ = false;
    }
    for (std::FILE* f : archivos_) {
      std::fclose(f);
    }
    archivos_.clear();
  }

 private:
  static constexpr size_t kEnEspera = 512;

  // The packer stores each level's blocks split by what they hold (colors, then indices): it compresses better.
  static void JuntarBloques(const uint8_t* origen, uint8_t* destino, size_t bytes, uint32_t bloque) {
    static constexpr uint8_t k8[] = {0, 4, 8}, k16[] = {0, 2, 8, 12, 16};
    const uint8_t* partes = bloque == 8 ? k8 : k16;
    const uint32_t cuantas = bloque == 8 ? 2 : 4;
    const size_t n = bytes / bloque;
    for (uint32_t p = 0; p < cuantas; ++p) {
      const uint32_t ancho = partes[p + 1] - partes[p];
      for (size_t i = 0; i < n; ++i, origen += ancho) {
        std::memcpy(destino + i * bloque + partes[p], origen, ancho);
      }
    }
  }

  void Trabajar() {
    ZSTD_DCtx* contexto = ZSTD_createDCtx();
    std::vector<uint8_t> leido, suelto;
    for (;;) {
      Pedido p;
      {
        std::unique_lock<std::mutex> cerrojo(candado_);
        hay_.wait(cerrojo, [this] { return parar_ || !cola_.empty(); });
        if (parar_) {
          break;
        }
        p = std::move(cola_.front());
        cola_.pop_front();
      }
      const Entrada& e = *p.entrada;
      leido.resize(e.comprimido);
      p.niveles_pc.resize(e.bytes);
      suelto.resize(e.bytes);
      std::FILE* const archivo = archivos_[e.paquete];
#ifdef _WIN32
      const bool en_su_sitio = _fseeki64(archivo, int64_t(e.posicion) * 16, SEEK_SET) == 0;
#else
      const bool en_su_sitio = fseeko(archivo, off_t(e.posicion) * 16, SEEK_SET) == 0;
#endif
      const bool bien = contexto && en_su_sitio && std::fread(leido.data(), 1, leido.size(), archivo) == leido.size() &&
                        ZSTD_decompressDCtx(contexto, suelto.data(), suelto.size(), leido.data(), leido.size()) ==
                            e.bytes;
      if (!bien) {
        p.niveles_pc.clear();
      } else {
        const size_t mayor = e.clase & kEntera ? e.bytes : e.extra == 2 ? size_t(e.bytes) / 5 * 4 : e.bytes;  // four times the area of the next one
        const uint32_t bloque = e.formato == 18 ? 8 : 16;
        JuntarBloques(suelto.data(), p.niveles_pc.data(), mayor, bloque);
        JuntarBloques(suelto.data() + mayor, p.niveles_pc.data() + mayor, e.bytes - mayor, bloque);
      }
      {
        std::lock_guard<std::mutex> cerrojo(candado_);
        hechos_.push_back(std::move(p));
        n_hechos_.store(uint32_t(hechos_.size()), std::memory_order_release);
      }
#ifdef __SWITCH__
      svcSleepThread(2'000'000);  // the card belongs to the game first
#endif
    }
    ZSTD_freeDCtx(contexto);
  }

  std::vector<std::FILE*> archivos_;
  std::vector<Entrada> indice_;
  std::mutex candado_;
  std::condition_variable hay_;
  std::deque<Pedido> cola_, hechos_;
  std::atomic<uint32_t> n_hechos_{0};
  bool parar_ = false, vivo_ = false;
#ifdef __SWITCH__
  Thread hilo_{};
#else
  std::thread hilo_;
#endif
};

}  // namespace fh1::nativo
