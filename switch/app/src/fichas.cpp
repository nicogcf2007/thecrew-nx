// Lectura rapida de las fichas del juego (biblioteca r2UP de global_db). Al cambiar de coche el juego monta las fichas de todas sus piezas en un solo
// cuadro: busca cada dato por su nombre recorriendo la ficha byte a byte y rehace la lista de datos e hijas de una ficha cada vez que la necesita (solo
// recuerda las cuatro ultimas). En la consola eran 2 s parados en cada cambio de coche. Aqui las cinco funciones de recorrer hacen lo mismo leyendo
// directamente. Formato (herramientas/r2up.py): 4 bytes, nombre, mascara de bits, datos e hijas.
//
// Lo que quedaba (1,4 a 2,5 s en la prueba 18, tres cuartas partes aqui) era repetir: al montar un coche se funden los arboles de fichas de cada pieza
// con los de sus modelos (83527FF0) comparando cada hija con todas las de la otra capa, y por cada comparacion se volvia a leer el nombre y a calcular
// su CRC; y cada ficha se releia entera por cada dato que se le pedia. Ahora el hilo principal, que es el unico que monta coches, recuerda cada ficha
// ya leida (nombres, CRC y sitios) y la fusion calcula cada nombre una vez. Se olvida todo cuando el juego suelta una biblioteca (83533F88).
#include <atomic>
#include <cstdint>
#include <cstring>
#include <chrono>
#include <memory>
#include <string>
#include <vector>
#if defined(__ARM_FEATURE_CRC32)
#include <arm_acle.h>
#endif

#include <rex/cvar.h>
#include <rex/logging.h>

#include "thecrew_init.h"

REXCVAR_DEFINE_INT32(thecrew_fichas, 1, "The Crew", "Lectura rapida de las fichas al cambiar de coche (0: la del juego; 2: pruebas, las dos y se comparan)");
REXCVAR_DEFINE_BOOL(thecrew_fichas_recuerda, true, "The Crew", "Recordar las fichas ya leidas y fundirlas aqui al montar un coche (false: leerlas cada vez, como el juego)");

extern "C" REX_FUNC(__cuerpo__sub_83538790);  // texto(biblioteca, uint8_t** donde) -> texto, y avanza
extern "C" REX_FUNC(__cuerpo__sub_835389F0);  // salta un dato(biblioteca, donde)
extern "C" REX_FUNC(__cuerpo__sub_83538B60);  // salta una ficha(biblioteca, donde)
extern "C" REX_FUNC(__cuerpo__sub_83539520);  // dato(ficha, biblioteca, nombre) -> donde esta o 0
extern "C" REX_FUNC(__cuerpo__sub_8353A1E8);  // listas(salida, biblioteca, ficha, ficha)
extern "C" REX_FUNC(__cuerpo__sub_83539720);  // hija(ficha, biblioteca, nombre) -> ficha o 0
// Las de la tabla de una ficha (82180820); solo las llama el hilo principal, que el juego lo comprueba
extern "C" REX_FUNC(__cuerpo__sub_83536BC8);  // cuantas hijas
extern "C" REX_FUNC(__cuerpo__sub_83536CF8);  // hija numero r4
extern "C" REX_FUNC(__cuerpo__sub_83536DC0);  // nombre(salida, ficha): +0 texto, +4 su CRC
extern "C" REX_FUNC(__cuerpo__sub_83527FF0);  // funde un nodo: +4 y +8 las dos capas, +0xC sus hijas (de 12 en 12: fundida, una, otra), +0x10 cuantas, +0x14 almacen
extern "C" REX_FUNC(__cuerpo__sub_83533F88);  // suelta una biblioteca
extern "C" REX_FUNC(__imp__sub_835364E8);     // biblioteca en la que esta una direccion, o 0
extern "C" REX_FUNC(__imp__sub_83527EC0);     // pide(almacen, cuanto)
extern "C" REX_FUNC(__imp__sub_822DAC90);     // pedir y soltar memoria, y preparar un almacen (solo para las pruebas)
extern "C" REX_FUNC(__imp__sub_822DA858);
extern "C" REX_FUNC(__imp__sub_83528698);

namespace {
// Todo son direcciones del juego (32 bits); m[d] es el byte
struct Lector {
  const uint8_t* m;
  uint32_t textos;  // biblioteca +8
  uint32_t p;

  bool Bit(uint32_t mascara, uint32_t k) const { return m[mascara + (k >> 3)] >> (k & 7) & 1; }
  uint32_t Numero() {  // hasta 4 bytes, de 7 en 7 bits
    uint32_t v = m[p] & 0x7F;
    if (!(m[p++] & 0x80)) return v;
    v |= uint32_t(m[p] & 0x7F) << 7;
    if (!(m[p++] & 0x80)) return v;
    v |= uint32_t(m[p] & 0x7F) << 14;
    if (!(m[p++] & 0x80)) return v;
    return v | uint32_t(m[p++]) << 21;
  }
  void Cadena() {  // hasta pasar el cero
    p += uint32_t(std::strlen(reinterpret_cast<const char*>(m + p))) + 1;
  }
  uint32_t Texto() {  // en el sitio, o su distancia a la tabla de textos: 0x80 (siempre), 0x40 sigue y 6 bits; despues, de 7 en 7
    const uint8_t b = m[p];
    if (!(b & 0x80)) {
      const uint32_t aqui = p;
      Cadena();
      return aqui;
    }
    uint32_t v = b & 0x3F;
    ++p;
    if (b & 0x40) {
      v |= uint32_t(m[p] & 0x7F) << 6;
      if (m[p++] & 0x80) {
        v |= uint32_t(m[p] & 0x7F) << 13;
        if (m[p++] & 0x80) v |= uint32_t(m[p++]) << 20;
      }
    }
    return textos + v;
  }
  void Dato() {
    Texto();
    const uint8_t t = m[p++];
    const uint32_t n = t >> 4;
    switch (t & 15) {
      case 1: case 3: Numero(); break;
      case 2: Cadena(); break;
      case 4: Numero(), Cadena(); break;
      case 8: p += 0x18; break;
      case 9: p += 0x40; break;
      case 10: p += n; break;
      case 11: p += n * 2; break;
      case 12: case 13: case 15: p += n * 4; break;
      case 14: p += n * 8; break;
      default: break;
    }
  }
  uint32_t Mascara() {  // la salta y dice donde estaba
    const uint32_t s = p;
    uint32_t k = 1;
    if (Bit(s, 0)) do ++k; while (Bit(s, k++));
    if (Bit(s, k++)) do {
      if (!Bit(s, k++) && Bit(s, k++)) ++k;
    } while (Bit(s, k++));
    p += (k + 7) >> 3;
    return s;
  }
  // Tamano de una hija que lo lleva apuntado (2 o 3 bytes); 0 si no
  uint32_t Tamano(uint32_t s, uint32_t& k) {
    if (!Bit(s, k++)) return 0;
    const bool tres = Bit(s, k++);
    uint32_t n = m[p] | uint32_t(m[p + 1]) << 8;
    if (tres) n |= uint32_t(m[p + 2]) << 16;
    p += tres ? 3 : 2;
    return n;
  }
  void Ficha() {
    p += 4;
    Texto();
    const uint32_t s = Mascara();
    uint32_t k = 1;
    if (Bit(s, 0)) do {
      if (Bit(s, k++)) Numero(); else Dato();
    } while (Bit(s, k++));
    if (Bit(s, k++)) do {
      if (Bit(s, k++)) { Numero(); continue; }
      if (const uint32_t n = Tamano(s, k)) p += n; else Ficha();
    } while (Bit(s, k++));
  }
};
Lector Abre(uint8_t* base, uint32_t biblioteca, uint32_t p) { return {base + REX_PHYS_HOST_OFFSET(p), REX_LOAD_U32(biblioteca + 8), p}; }
bool Igual(const Lector& l, uint32_t a, const char* b) { return !std::strcmp(reinterpret_cast<const char*>(l.m + a), b); }

uint32_t Busca(uint8_t* base, uint32_t biblioteca, uint32_t ficha, uint32_t nombre) {
  Lector l = Abre(base, biblioteca, ficha + 4);
  const char* que = reinterpret_cast<const char*>(base + REX_PHYS_HOST_OFFSET(nombre) + nombre);
  const uint32_t comunes = REX_LOAD_U32(biblioteca + 0x10);
  l.Texto();
  const uint32_t s = l.Mascara();
  if (!l.Bit(s, 0)) return 0;
  uint32_t k = 1;
  do {
    if (l.Bit(s, k++)) {
      Lector o = l;
      const uint32_t d = o.p = comunes + l.Numero();
      if (Igual(o, o.Texto(), que)) return d;
    } else {
      Lector o = l;
      if (Igual(o, o.Texto(), que)) return l.p;
      l.Dato();
    }
  } while (l.Bit(s, k++));
  return 0;
}
// salida: +0 biblioteca, +4 ficha, +8 nombre, +0xC las 32 primeras hijas, +0x8C cuantas, +0x90 los 32 primeros datos, +0x110 cuantos; lo que no cabe va
// a dos listas del juego, +0x114 y +0x11C (con algo en ellas, o si hacen falta, falso: que lo haga el juego)
bool Listas(uint8_t* base, uint32_t salida, uint32_t biblioteca, uint32_t ficha, uint32_t desde) {
  if (REX_LOAD_U32(salida + 0x118) >> 14 || REX_LOAD_U32(salida + 0x120) >> 14) return false;
  uint32_t datos[32], hijas[32], nd = 0, nh = 0;
  Lector l = Abre(base, biblioteca, desde + 4);
  const uint32_t nombre = l.Texto(), s = l.Mascara();
  uint32_t k = 1;
  if (l.Bit(s, 0)) do {
    if (nd == 32) return false;
    if (l.Bit(s, k++)) datos[nd++] = REX_LOAD_U32(biblioteca + 0x10) + l.Numero();
    else datos[nd++] = l.p, l.Dato();
  } while (l.Bit(s, k++));
  if (l.Bit(s, k++)) do {
    if (nh == 32) return false;
    if (l.Bit(s, k++)) { hijas[nh++] = REX_LOAD_U32(biblioteca + 0x14) + l.Numero(); continue; }
    const uint32_t n = l.Tamano(s, k);
    hijas[nh++] = l.p;
    if (n) l.p += n; else l.Ficha();
  } while (l.Bit(s, k++));
  REX_STORE_U32(salida, biblioteca), REX_STORE_U32(salida + 4, ficha), REX_STORE_U32(salida + 8, nombre);
  for (uint32_t i = 0; i < nh; ++i) REX_STORE_U32(salida + 0xC + 4 * i, hijas[i]);
  for (uint32_t i = 0; i < nd; ++i) REX_STORE_U32(salida + 0x90 + 4 * i, datos[i]);
  REX_STORE_U32(salida + 0x8C, nh), REX_STORE_U32(salida + 0x110, nd);
  return true;
}

// ---- Fichas recordadas, solo del hilo principal ----
uint32_t Crc(const uint8_t* s) {  // el del juego (822EAC58)
  uint32_t c = ~0u;
#if defined(__ARM_FEATURE_CRC32)
  for (; *s; ++s) c = __crc32b(c, *s);
#else
  static const auto tabla = [] {
    std::unique_ptr<uint32_t[]> t(new uint32_t[256]);
    for (uint32_t i = 0; i < 256; ++i) {
      uint32_t v = i;
      for (int k = 0; k < 8; ++k) v = v >> 1 ^ (v & 1 ? 0xEDB88320u : 0);
      t[i] = v;
    }
    return t;
  }();
  for (; *s; ++s) c = tabla[(c ^ *s) & 255] ^ c >> 8;
#endif
  return ~c;
}
struct Leida {
  uint32_t ficha, biblioteca, texto, crc;
  uint32_t desde;  // en g_reserva: por cada dato y despues por cada hija, CRC del nombre y direccion
  uint32_t datos, hijas;
  uint64_t hay[2];  // de sus datos y de sus hijas: un bit por nombre, los 6 altos de su CRC. Casi siempre se busca lo que no esta
};
constexpr uint32_t kBits = 15, kHuecos = 1 << kBits, kReserva = 1 << 21;  // 1,5 y 8 MB: un cambio de coche lee miles y un arranque, decenas de miles
std::unique_ptr<Leida[]> g_leidas;
std::unique_ptr<uint32_t[]> g_reserva;
uint32_t g_usada = 0, g_principal = 0;  // g_principal: el r13 del hilo principal
std::atomic<bool> g_olvida{false};
uint32_t g_nuevas = 0, g_vaciadas = 0, g_buscadas = 0, g_descartadas = 0;

void Olvida() {
  std::memset(g_leidas.get(), 0, kHuecos * sizeof(Leida));
  g_usada = 0;
  ++g_vaciadas;
}
const Leida* Lee(const PPCContext& ctx, uint8_t* base, uint32_t ficha) {
  if (!g_leidas) g_leidas.reset(new Leida[kHuecos]()), g_reserva.reset(new uint32_t[kReserva]);
  if (g_olvida.load(std::memory_order_relaxed) && g_olvida.exchange(false, std::memory_order_acquire)) Olvida();
  Leida& e = g_leidas[ficha * 2654435761u >> (32 - kBits)];
  if (e.ficha == ficha) return &e;
  PPCContext x = ctx;
  x.r3.u64 = ficha;
  __imp__sub_835364E8(x, base);
  if (!x.r3.u32) return nullptr;
  const uint32_t biblioteca = x.r3.u32 + 8, comunes = REX_LOAD_U32(biblioteca + 0x10), comunes_hijas = REX_LOAD_U32(biblioteca + 0x14);
  for (int vuelta = 0; vuelta < 2; ++vuelta) {
    Lector l = Abre(base, biblioteca, ficha + 4);
    const uint32_t texto = l.Texto(), s = l.Mascara();
    uint32_t* const inicio = g_reserva.get() + g_usada;
    uint32_t *p = inicio, *const fin = g_reserva.get() + kReserva - 2, k = 1, datos = 0, hijas = 0;
    uint64_t hay[2] = {0, 0};
    const auto apunta = [&](uint32_t nombre, uint32_t sitio) {
      Lector o = l;
      o.p = nombre;
      const uint32_t crc = Crc(l.m + o.Texto());
      hay[hijas != 0] |= uint64_t(1) << (crc >> 26);
      *p++ = crc, *p++ = sitio;
    };
    if (l.Bit(s, 0)) do {
      if (p > fin) break;
      ++datos;
      if (l.Bit(s, k++)) { const uint32_t d = comunes + l.Numero(); apunta(d, d); }
      else apunta(l.p, l.p), l.Dato();
    } while (l.Bit(s, k++));
    if (p <= fin && l.Bit(s, k++)) do {
      if (p > fin) break;
      ++hijas;
      if (l.Bit(s, k++)) { const uint32_t h = comunes_hijas + l.Numero(); apunta(h + 4, h); continue; }
      const uint32_t n = l.Tamano(s, k);
      apunta(l.p + 4, l.p);
      if (n) l.p += n; else l.Ficha();
    } while (l.Bit(s, k++));
    if (p > fin) {  // no cabe
      Olvida();
      continue;
    }
    ++g_nuevas;
    e = {ficha, biblioteca, texto, l.m[texto] ? Crc(l.m + texto) : ~0u, g_usada, datos, hijas, {hay[0], hay[1]}};  // sin nombre, el juego pone -1
    g_usada = uint32_t(p - g_reserva.get());
    return &e;
  }
  return nullptr;
}
bool Recuerda(const PPCContext& ctx) { return ctx.r13.u32 == g_principal && REXCVAR_GET(thecrew_fichas_recuerda); }
const uint32_t* Datos(const Leida& e) { return g_reserva.get() + e.desde; }
const uint32_t* Hijas(const Leida& e) { return g_reserva.get() + e.desde + 2 * e.datos; }
// El dato, o la hija, que se llame asi (el nombre de una hija va 4 bytes despues de su sitio)
uint32_t Halla(uint8_t* base, const Leida& e, bool hija, uint32_t nombre) {
  Lector l = Abre(base, e.biblioteca, 0);
  const uint8_t* que = l.m + nombre;
  const uint32_t crc = Crc(que), cuantos = hija ? e.hijas : e.datos, antes = hija ? 4 : 0;
  ++g_buscadas;
  if (!(e.hay[hija] >> (crc >> 26) & 1)) return ++g_descartadas, 0;
  const uint32_t* const p = hija ? Hijas(e) : Datos(e);
  for (uint32_t i = 0; i < cuantos; ++i)
    if (p[2 * i] == crc) {
      l.p = p[2 * i + 1] + antes;
      if (Igual(l, l.Texto(), reinterpret_cast<const char*>(que))) return p[2 * i + 1];
    }
  return 0;
}

bool ListasRecordadas(const PPCContext& ctx, uint8_t* base, uint32_t salida, uint32_t biblioteca, uint32_t ficha) {
  if (REX_LOAD_U32(salida + 0x118) >> 14 || REX_LOAD_U32(salida + 0x120) >> 14) return false;
  const Leida* e = Lee(ctx, base, ficha);
  if (!e || e->biblioteca != biblioteca || e->datos > 32 || e->hijas > 32) return false;
  REX_STORE_U32(salida, biblioteca), REX_STORE_U32(salida + 4, ficha), REX_STORE_U32(salida + 8, e->texto);
  for (uint32_t i = 0; i < e->hijas; ++i) REX_STORE_U32(salida + 0xC + 4 * i, Hijas(*e)[2 * i + 1]);
  for (uint32_t i = 0; i < e->datos; ++i) REX_STORE_U32(salida + 0x90 + 4 * i, Datos(*e)[2 * i + 1]);
  REX_STORE_U32(salida + 0x8C, e->hijas), REX_STORE_U32(salida + 0x110, e->datos);
  return true;
}

// Un nodo de los arboles: una ficha, una fusion o cualquier otra clase del juego, por su tabla
constexpr uint32_t kFicha = 0x82180820, kFusion = 0x8217FCE0;
struct Montaje {
  PPCContext& x;  // copia del de quien llama, con sitio propio en la pila del juego
  uint8_t* base;
  uint32_t nodos = 0, comparadas = 0;

  uint32_t Virtual(uint32_t n, uint32_t sitio, uint32_t r3, uint32_t r4) {
    x.r3.u64 = r3, x.r4.u64 = r4;
    REX_LOOKUP_FUNC(base, REX_LOAD_U32(REX_LOAD_U32(n) + sitio))(x, base);
    return x.r3.u32;
  }
  const Leida* Suya(uint32_t n) { return REX_LOAD_U32(n) == kFicha ? Lee(x, base, n) : nullptr; }
  uint32_t Cuantas(uint32_t n) {
    if (REX_LOAD_U32(n) == kFusion) return REX_LOAD_U32(n + 0x10);
    if (const Leida* e = Suya(n)) return e->hijas;
    return Virtual(n, 0x1C, n, 0);
  }
  uint32_t Hija(uint32_t n, uint32_t i) {
    if (REX_LOAD_U32(n) == kFusion) {
      const uint32_t p = REX_LOAD_U32(n + 0xC) + 12 * i, a = REX_LOAD_U32(p), b = a ? a : REX_LOAD_U32(p + 4);
      return b ? b : REX_LOAD_U32(p + 8);
    }
    if (const Leida* e = Suya(n); e && i < e->hijas) return Hijas(*e)[2 * i + 1];
    return Virtual(n, 0x20, n, i);
  }
  uint32_t Nombre(uint32_t n) {
    while (REX_LOAD_U32(n) == kFusion) n = REX_LOAD_U32(n + 8);
    if (const Leida* e = Suya(n)) return e->crc;
    return REX_LOAD_U32(Virtual(n, 0x3C, x.r1.u32 + 0x50, n) + 4);
  }
  uint32_t Pide(uint32_t almacen, uint32_t cuanto) {
    x.r3.u64 = almacen, x.r4.u64 = cuanto;
    __imp__sub_83527EC0(x, base);
    return x.r3.u32;
  }
  void Funde(uint32_t nodo) {  // como 83527FF0 con almacen
    const uint32_t a = REX_LOAD_U32(nodo + 4), b = REX_LOAD_U32(nodo + 8), almacen = REX_LOAD_U32(nodo + 0x14);
    const uint32_t n = Cuantas(a), m = Cuantas(b);
    ++nodos;
    REX_STORE_U32(nodo + 0x10, n);
    const uint32_t lista = Pide(almacen, 12 * n);
    REX_STORE_U32(nodo + 0xC, lista);
    std::vector<uint32_t> nombres(m ? n : 0), sueltas;
    for (uint32_t i = 0; i < n; ++i) {
      const uint32_t h = Hija(a, i);
      REX_STORE_U32(lista + 12 * i, 0), REX_STORE_U32(lista + 12 * i + 4, h), REX_STORE_U32(lista + 12 * i + 8, 0);
      if (m) nombres[i] = Nombre(h);
    }
    for (uint32_t j = 0; j < m; ++j) {
      const uint32_t h = Hija(b, j), nombre = Nombre(h);
      uint32_t i = 0;
      while (i < n && (nombres[i] != nombre || REX_LOAD_U32(lista + 12 * i + 8))) ++i;
      comparadas += i;
      if (i == n) { sueltas.push_back(h); continue; }
      const uint32_t sitio = lista + 12 * i, nuevo = (REX_STORE_U32(sitio + 8, h), Pide(almacen, 28));
      REX_STORE_U32(sitio, nuevo);
      if (!nuevo) continue;
      REX_STORE_U32(nuevo, kFusion), REX_STORE_U32(nuevo + 4, REX_LOAD_U32(sitio + 4)), REX_STORE_U32(nuevo + 8, h);
      REX_STORE_U32(nuevo + 0x14, almacen), REX_STORE_U32(nuevo + 0x18, 0);
      Funde(nuevo);
    }
    if (sueltas.empty()) return;
    const uint32_t total = n + uint32_t(sueltas.size()), otra = Pide(almacen, 12 * total);
    for (uint32_t i = 0; i < total; ++i)
      for (uint32_t k = 0; k < 12; k += 4) REX_STORE_U32(otra + 12 * i + k, i < n ? REX_LOAD_U32(lista + 12 * i + k) : k == 8 ? sueltas[i - n] : 0);
    REX_STORE_U32(nodo + 0xC, otra), REX_STORE_U32(nodo + 0x10, total);
  }
};
bool g_prueba = false;  // las dos y se comparan: dentro de una fusion ya no se compara nada mas
uint32_t DistintasFusion(uint8_t* base, uint32_t a, uint32_t b) {
  if (REX_LOAD_U32(a + 4) != REX_LOAD_U32(b + 4) || REX_LOAD_U32(a + 8) != REX_LOAD_U32(b + 8) || REX_LOAD_U32(a + 0x10) != REX_LOAD_U32(b + 0x10)) return 1;
  uint32_t mal = 0;
  for (uint32_t i = 0, n = REX_LOAD_U32(a + 0x10), p = REX_LOAD_U32(a + 0xC), q = REX_LOAD_U32(b + 0xC); i < n; ++i, p += 12, q += 12) {
    const uint32_t f = REX_LOAD_U32(p), g = REX_LOAD_U32(q);
    if (REX_LOAD_U32(p + 4) != REX_LOAD_U32(q + 4) || REX_LOAD_U32(p + 8) != REX_LOAD_U32(q + 8) || !f != !g) ++mal;
    else if (f) mal += DistintasFusion(base, f, g);
  }
  return mal;
}

// Pruebas: lo mismo por los dos caminos
std::atomic<uint32_t> g_miradas[10]{}, g_distintas[10]{};
void Cuenta(int cual, bool bien, uint32_t donde) {
  const uint32_t n = ++g_miradas[cual];
  if (!bien && ++g_distintas[cual] < 20) REXLOG_INFO("[fichas] distinta la {} en {:08X}", cual, donde);
  if (n % (cual == 9 ? 200 : 200000) == 0) {
    std::string s;
    for (int i = 0; i < 10; ++i) s += " " + std::to_string(g_miradas[i].load()) + "/" + std::to_string(g_distintas[i].load());
    REXLOG_INFO("[fichas] comparadas/distintas{}", s);
  }
}
}  // namespace

extern "C" REX_FUNC(__imp__sub_83538790) {
  const int modo = REXCVAR_GET(thecrew_fichas);
  if (!modo) return __cuerpo__sub_83538790(ctx, base);
  const uint32_t donde = ctx.r4.u32, desde = REX_LOAD_U32(donde);
  Lector l = Abre(base, ctx.r3.u32, desde);
  const uint32_t t = l.Texto();
  if (modo == 2) {
    __cuerpo__sub_83538790(ctx, base);
    return Cuenta(0, ctx.r3.u32 == t && REX_LOAD_U32(donde) == l.p, desde);
  }
  REX_STORE_U32(donde, l.p);
  ctx.r3.u64 = t;
}
extern "C" REX_FUNC(__imp__sub_835389F0) {
  const int modo = REXCVAR_GET(thecrew_fichas);
  if (!modo) return __cuerpo__sub_835389F0(ctx, base);
  const uint32_t donde = ctx.r4.u32, desde = REX_LOAD_U32(donde);
  Lector l = Abre(base, ctx.r3.u32, desde);
  l.Dato();
  if (modo == 2) {
    __cuerpo__sub_835389F0(ctx, base);
    return Cuenta(1, REX_LOAD_U32(donde) == l.p, desde);
  }
  REX_STORE_U32(donde, l.p);
}
extern "C" REX_FUNC(__imp__sub_83538B60) {
  const int modo = REXCVAR_GET(thecrew_fichas);
  if (!modo) return __cuerpo__sub_83538B60(ctx, base);
  const uint32_t donde = ctx.r4.u32, desde = REX_LOAD_U32(donde);
  Lector l = Abre(base, ctx.r3.u32, desde);
  l.Ficha();
  if (modo == 2) {
    __cuerpo__sub_83538B60(ctx, base);
    return Cuenta(2, REX_LOAD_U32(donde) == l.p, desde);
  }
  REX_STORE_U32(donde, l.p);
}
extern "C" REX_FUNC(__imp__sub_83539520) {
  const int modo = REXCVAR_GET(thecrew_fichas);
  if (!modo) return __cuerpo__sub_83539520(ctx, base);
  const uint32_t ficha = ctx.r3.u32;
  const Leida* e = Recuerda(ctx) ? Lee(ctx, base, ficha) : nullptr;
  const uint32_t d = e && e->biblioteca == ctx.r4.u32 ? Halla(base, *e, false, ctx.r5.u32) : Busca(base, ctx.r4.u32, ficha, ctx.r5.u32);
  if (modo == 2) {
    __cuerpo__sub_83539520(ctx, base);
    return Cuenta(3, ctx.r3.u32 == d, ficha);
  }
  ctx.r3.u64 = d;
}
extern "C" REX_FUNC(__imp__sub_8353A1E8) {
  const int modo = REXCVAR_GET(thecrew_fichas);
  const uint32_t salida = ctx.r3.u32, ficha = ctx.r5.u32;
  if (!modo || !(Recuerda(ctx) && ficha == ctx.r6.u32 && ListasRecordadas(ctx, base, salida, ctx.r4.u32, ficha)) && !Listas(base, salida, ctx.r4.u32, ficha, ctx.r6.u32))
    return __cuerpo__sub_8353A1E8(ctx, base);
  if (modo == 2) {
    uint32_t mio[69], suyo[69];
    const uint32_t nh = REX_LOAD_U32(salida + 0x8C), nd = REX_LOAD_U32(salida + 0x110);
    const auto copia = [&](uint32_t* a) {
      for (uint32_t i = 0; i < 69; ++i) a[i] = (i >= 3 + nh && i < 35) || (i >= 36 + nd && i < 68) ? 0 : REX_LOAD_U32(salida + 4 * i);
    };
    copia(mio);
    __cuerpo__sub_8353A1E8(ctx, base);
    copia(suyo);
    return Cuenta(4, !std::memcmp(mio, suyo, sizeof mio), ficha);
  }
  ctx.r3.u64 = 1;
}
extern "C" REX_FUNC(__imp__sub_83539720) {
  const uint32_t ficha = ctx.r3.u32;
  const Leida* e = REXCVAR_GET(thecrew_fichas) && Recuerda(ctx) ? Lee(ctx, base, ficha) : nullptr;
  if (!e || e->biblioteca != ctx.r4.u32) return __cuerpo__sub_83539720(ctx, base);
  const uint32_t h = Halla(base, *e, true, ctx.r5.u32);
  if (REXCVAR_GET(thecrew_fichas) == 2) {
    __cuerpo__sub_83539720(ctx, base);
    return Cuenta(5, ctx.r3.u32 == h, ficha);
  }
  ctx.r3.u64 = h;
}
// Solo las llama el hilo principal: de aqui sale cual es
extern "C" REX_FUNC(__imp__sub_83536BC8) {
  if (!g_principal) g_principal = ctx.r13.u32;
  const uint32_t ficha = ctx.r3.u32;
  const Leida* e = REXCVAR_GET(thecrew_fichas) && Recuerda(ctx) ? Lee(ctx, base, ficha) : nullptr;
  if (!e) return __cuerpo__sub_83536BC8(ctx, base);
  const uint32_t n = e->hijas;
  if (REXCVAR_GET(thecrew_fichas) == 2) {
    __cuerpo__sub_83536BC8(ctx, base);
    return Cuenta(6, ctx.r3.u32 == n, ficha);
  }
  ctx.r3.u64 = n;
}
extern "C" REX_FUNC(__imp__sub_83536CF8) {
  const uint32_t ficha = ctx.r3.u32, i = ctx.r4.u32;
  const Leida* e = REXCVAR_GET(thecrew_fichas) && Recuerda(ctx) ? Lee(ctx, base, ficha) : nullptr;
  if (!e || i >= e->hijas) return __cuerpo__sub_83536CF8(ctx, base);
  const uint32_t h = Hijas(*e)[2 * i + 1];
  if (REXCVAR_GET(thecrew_fichas) == 2) {
    __cuerpo__sub_83536CF8(ctx, base);
    return Cuenta(7, ctx.r3.u32 == h, ficha);
  }
  ctx.r3.u64 = h;
}
extern "C" REX_FUNC(__imp__sub_83536DC0) {
  const uint32_t salida = ctx.r3.u32, ficha = ctx.r4.u32;
  const Leida* e = REXCVAR_GET(thecrew_fichas) && Recuerda(ctx) ? Lee(ctx, base, ficha) : nullptr;
  if (!e) return __cuerpo__sub_83536DC0(ctx, base);
  const uint32_t texto = e->texto, crc = e->crc;
  if (REXCVAR_GET(thecrew_fichas) == 2) {
    __cuerpo__sub_83536DC0(ctx, base);
    return Cuenta(8, REX_LOAD_U32(salida) == texto && REX_LOAD_U32(salida + 4) == crc, ficha);
  }
  REX_STORE_U32(salida, texto), REX_STORE_U32(salida + 4, crc);
}
extern "C" REX_FUNC(__imp__sub_83527FF0) {
  const uint32_t nodo = ctx.r3.u32, almacen = REX_LOAD_U32(nodo + 0x14);
  if (g_prueba || !almacen || !REXCVAR_GET(thecrew_fichas) || !Recuerda(ctx)) return __cuerpo__sub_83527FF0(ctx, base);
  using Reloj = std::chrono::steady_clock;
  static Reloj::time_point s_ultima;
  static uint32_t s_veces = 0, s_nodos = 0, s_comparadas = 0;
  static double s_ms = 0;
  const auto t = Reloj::now();
  if (t - s_ultima > std::chrono::seconds(1)) {  // la tanda anterior (un cambio de coche, casi siempre)
    if (s_ms > 20) REXLOG_INFO("[fichas] {} arboles fundidos: {} nodos, {} nombres comparados, {:.0f} ms; {} fichas leidas, {} olvidos, {} busquedas ({} descartadas)", s_veces, s_nodos, s_comparadas, s_ms, g_nuevas, g_vaciadas, g_buscadas, g_descartadas);
    s_veces = s_nodos = s_comparadas = 0, s_ms = 0, g_nuevas = g_buscadas = g_descartadas = 0;
  }
  PPCContext x = ctx;
  x.r1.u32 -= 0x100;
  REX_STORE_U32(x.r1.u32, ctx.r1.u32);
  Montaje m{x, base};
  if (REXCVAR_GET(thecrew_fichas) == 2) {  // en otro nodo y otro almacen, que luego se sueltan
    x.r3.u64 = 28, x.r4.u64 = 0;
    __imp__sub_822DAC90(x, base);
    const uint32_t otro = x.r3.u32;
    x.r3.u64 = 528, x.r4.u64 = 0;
    __imp__sub_822DAC90(x, base);
    __imp__sub_83528698(x, base);
    const uint32_t suyo = x.r3.u32;
    for (uint32_t i = 0; i < 28; i += 4) REX_STORE_U32(otro + i, REX_LOAD_U32(nodo + i));
    REX_STORE_U32(otro + 0x14, suyo);
    m.Funde(otro);
    g_prueba = true;
    __cuerpo__sub_83527FF0(ctx, base);
    g_prueba = false;
    Cuenta(9, !DistintasFusion(base, nodo, otro), nodo);
    for (uint32_t i = 0, n = REX_LOAD_U32(suyo + 12) >> 14, p = REX_LOAD_U32(suyo + 8); i <= n; ++i) {
      x.r3.u64 = i < n ? REX_LOAD_U32(p + 4 * i) : otro;
      __imp__sub_822DA858(x, base);
    }
  } else {
    m.Funde(nodo);
  }
  s_ultima = Reloj::now();
  ++s_veces, s_nodos += m.nodos, s_comparadas += m.comparadas, s_ms += std::chrono::duration<double, std::milli>(s_ultima - t).count();
}
extern "C" REX_FUNC(__imp__sub_83533F88) {
  g_olvida = true;
  __cuerpo__sub_83533F88(ctx, base);
  g_olvida = true;
}
// Las llamadas por tabla
extern "C" REX_FUNC(sub_83538790) { __imp__sub_83538790(ctx, base); }
extern "C" REX_FUNC(sub_835389F0) { __imp__sub_835389F0(ctx, base); }
extern "C" REX_FUNC(sub_83538B60) { __imp__sub_83538B60(ctx, base); }
extern "C" REX_FUNC(sub_83539520) { __imp__sub_83539520(ctx, base); }
extern "C" REX_FUNC(sub_8353A1E8) { __imp__sub_8353A1E8(ctx, base); }
extern "C" REX_FUNC(sub_83539720) { __imp__sub_83539720(ctx, base); }
extern "C" REX_FUNC(sub_83536BC8) { __imp__sub_83536BC8(ctx, base); }
extern "C" REX_FUNC(sub_83536CF8) { __imp__sub_83536CF8(ctx, base); }
extern "C" REX_FUNC(sub_83536DC0) { __imp__sub_83536DC0(ctx, base); }
extern "C" REX_FUNC(sub_83527FF0) { __imp__sub_83527FF0(ctx, base); }
extern "C" REX_FUNC(sub_83533F88) { __imp__sub_83533F88(ctx, base); }
