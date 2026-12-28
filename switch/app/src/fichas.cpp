// Lectura rapida de las fichas del juego (biblioteca r2UP de global_db). Al cambiar de coche el juego monta las fichas de todas sus piezas en un solo
// cuadro: busca cada dato por su nombre recorriendo la ficha byte a byte y rehace la lista de datos e hijas de una ficha cada vez que la necesita (solo
// recuerda las cuatro ultimas). En la consola eran 2 s parados en cada cambio de coche. Aqui las cinco funciones de recorrer hacen lo mismo leyendo
// directamente. Formato (herramientas/r2up.py): 4 bytes, nombre, mascara de bits, datos e hijas.
#include <atomic>
#include <cstdint>
#include <cstring>

#include <rex/cvar.h>
#include <rex/logging.h>

#include "thecrew_init.h"

REXCVAR_DEFINE_INT32(thecrew_fichas, 1, "The Crew", "Lectura rapida de las fichas al cambiar de coche (0: la del juego; 2: pruebas, las dos y se comparan)");

extern "C" REX_FUNC(__cuerpo__sub_83538790);  // texto(biblioteca, uint8_t** donde) -> texto, y avanza
extern "C" REX_FUNC(__cuerpo__sub_835389F0);  // salta un dato(biblioteca, donde)
extern "C" REX_FUNC(__cuerpo__sub_83538B60);  // salta una ficha(biblioteca, donde)
extern "C" REX_FUNC(__cuerpo__sub_83539520);  // dato(ficha, biblioteca, nombre) -> donde esta o 0
extern "C" REX_FUNC(__cuerpo__sub_8353A1E8);  // listas(salida, biblioteca, ficha, ficha)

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

// Pruebas: lo mismo por los dos caminos
std::atomic<uint32_t> g_miradas[5]{}, g_distintas[5]{};
void Cuenta(int cual, bool bien, uint32_t donde) {
  const uint32_t n = ++g_miradas[cual];
  if (!bien && ++g_distintas[cual] < 20) REXLOG_INFO("[fichas] distinta la {} en {:08X}", cual, donde);
  if (n % 200000 == 0) REXLOG_INFO("[fichas] comparadas {} {} {} {} {}; distintas {} {} {} {} {}", g_miradas[0].load(), g_miradas[1].load(), g_miradas[2].load(), g_miradas[3].load(), g_miradas[4].load(),
                                   g_distintas[0].load(), g_distintas[1].load(), g_distintas[2].load(), g_distintas[3].load(), g_distintas[4].load());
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
  const uint32_t ficha = ctx.r3.u32, d = Busca(base, ctx.r4.u32, ficha, ctx.r5.u32);
  if (modo == 2) {
    __cuerpo__sub_83539520(ctx, base);
    return Cuenta(3, ctx.r3.u32 == d, ficha);
  }
  ctx.r3.u64 = d;
}
extern "C" REX_FUNC(__imp__sub_8353A1E8) {
  const int modo = REXCVAR_GET(thecrew_fichas);
  const uint32_t salida = ctx.r3.u32, ficha = ctx.r5.u32;
  if (!modo || !Listas(base, salida, ctx.r4.u32, ficha, ctx.r6.u32)) return __cuerpo__sub_8353A1E8(ctx, base);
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
// Las llamadas por tabla
extern "C" REX_FUNC(sub_83538790) { __imp__sub_83538790(ctx, base); }
extern "C" REX_FUNC(sub_835389F0) { __imp__sub_835389F0(ctx, base); }
extern "C" REX_FUNC(sub_83538B60) { __imp__sub_83538B60(ctx, base); }
extern "C" REX_FUNC(sub_83539520) { __imp__sub_83539520(ctx, base); }
extern "C" REX_FUNC(sub_8353A1E8) { __imp__sub_8353A1E8(ctx, base); }
