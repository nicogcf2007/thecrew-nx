// El rotulo de la especialidad de las preparaciones de Wild Run (Monster, Drift y Dragster). En la partida y en las tablas son coches «de serie»
// con piezas propias (herramientas/pc_duenos.py), porque la 360 solo tiene sitio para sus seis especialidades; aqui se les cambia el icono alli
// donde se ensena. Las peliculas de los menus de PC ya traen esos tres. Lo demas (piezas, precios, pruebas) sigue siendo «de serie».
#include <array>
#include <cstdint>
#include <cstring>
#include <string>

#include <rex/cvar.h>
#include <rex/logging.h>
#include <rex/system/kernel_state.h>
#include <rex/system/xmemory.h>

#include "thecrew_init.h"

REXCVAR_DEFINE_BOOL(thecrew_especialidades, true, "The Crew", "Las preparaciones Monster, Drift y Drag salen con su icono en los menus");
REXCVAR_DEFINE_BOOL(thecrew_especialidades_notas, false, "The Crew", "Pruebas: anotar cada coche que describen los menus");

extern "C" REX_FUNC(__cuerpo__sub_829384B0);  // describe(ficha, modelo*, especialidad*, ...): +0x48 su nombre, +0x68 el fotograma del icono, +0x84 cual es
extern "C" REX_FUNC(__cuerpo__sub_8292D468);  // especialidad -> fotograma del icono (const char*)
extern "C" REX_FUNC(__cuerpo__sub_82A08368);  // tarjeta de la coleccion: +0x40 el modelo, +0x80 la especialidad
extern "C" REX_FUNC(__imp__sub_8268AF50);     // el tuneador pone la especialidad del coche que tiene delante
extern "C" REX_FUNC(sub_822C8118);            // texto = const char*

namespace {
constexpr uint32_t kDeSerie = 0x37568E, kEnumDeSerie = 0x83A62B08, kPrimera = 0x7E20000;
constexpr char kFamilias[] = "MDGMDGMDGMDMMDGDGDDMDGDMMMDDDGDDDDGMDDDDGDGDM";  // la de 7E20000 + 16 n, en orden (Monster, Drift, draGster)
constexpr uint32_t kCuantas = sizeof(kFamilias) - 1;
static_assert(kCuantas == 45);
char Familia(uint64_t modelo) {
  const uint64_t n = (modelo - kPrimera) / 16;
  return modelo >= kPrimera && n < kCuantas && !(modelo & 15) ? kFamilias[n] : 0;
}
thread_local char t_ultima = 0, t_fija = 0;  // la familia del ultimo coche descrito (hay menus que piden el icono aparte) y la del tuneador o la tarjeta ('-': un coche normal, que no herede la del ultimo)
char Fija(uint64_t modelo) {
  const char f = REXCVAR_GET(thecrew_especialidades) ? Familia(modelo) : 0;
  return f ? f : '-';
}
// Los tres nombres, en memoria del juego
uint32_t Icono(uint8_t* base, char f) {
  static const uint32_t s = [&] {
    const uint32_t a = rex::system::kernel_memory()->SystemHeapAlloc(48);
    constexpr const char* k[] = {"monster", "drift", "dragster"};
    for (uint32_t i = 0; a && i < 3; ++i)
      for (uint32_t j = 0; j <= std::strlen(k[i]); ++j) REX_STORE_U8(a + 16 * i + j, uint8_t(k[i][j]));
    return a;
  }();
  return s ? s + (f == 'M' ? 0 : f == 'D' ? 16 : 32) : 0;
}
std::string Texto(uint8_t* base, uint32_t t) {
  const uint32_t n = REX_LOAD_U32(t + 0x10), a = REX_LOAD_U32(t + 0x14) < 16 ? t : REX_LOAD_U32(t);
  std::string s;
  for (uint32_t i = 0; i < n && i < 60; ++i) s += char(REX_LOAD_U8(a + i));
  return s;
}
}  // namespace

extern "C" REX_FUNC(__imp__sub_829384B0) {
  const uint32_t ficha = ctx.r3.u32;
  const uint64_t m = REX_LOAD_U64(ctx.r4.u32), v = REX_LOAD_U64(ctx.r5.u32);
  t_ultima = REXCVAR_GET(thecrew_especialidades) && (v == kDeSerie || v == ~0ull) ? Familia(m) : 0;
  __cuerpo__sub_829384B0(ctx, base);  // pide el icono a la de abajo
  if (REXCVAR_GET(thecrew_especialidades_notas) && (ctx.r3.u32 & 0xFF))
    REXLOG_INFO("[garaje] modelo {:X} especialidad {:X}: nombre '{}' icono '{}'", m, v, Texto(base, ficha + 0x48), Texto(base, ficha + 0x68));
}
extern "C" REX_FUNC(__imp__sub_8292D468) {
  const uint32_t cual = ctx.r3.u32;
  __cuerpo__sub_8292D468(ctx, base);
  if (const char f = t_fija ? t_fija : t_ultima; f && f != '-' && cual == REX_LOAD_U32(kEnumDeSerie))
    if (const uint32_t a = Icono(base, f)) ctx.r3.u64 = a;
}
extern "C" REX_FUNC(__imp__sub_82A08368) {
  t_fija = Fija(REX_LOAD_U64(ctx.r3.u32 + 0x40));
  __cuerpo__sub_82A08368(ctx, base);
  t_fija = 0;
}
extern "C" REX_FUNC(sub_82A08368) { __imp__sub_82A08368(ctx, base); }
extern "C" REX_FUNC(sub_829384B0) { __imp__sub_829384B0(ctx, base); }
extern "C" REX_FUNC(sub_8292D468) { __imp__sub_8292D468(ctx, base); }
extern "C" REX_FUNC(sub_8268AF50) {
  t_fija = Fija(REX_LOAD_U64(ctx.r3.u32 + 3448));
  __imp__sub_8268AF50(ctx, base);
  t_fija = 0;
}
