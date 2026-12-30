// El rotulo de la especialidad de las preparaciones de Wild Run (Monster, Drift y Dragster). En la partida y en las tablas son coches «de serie»
// con piezas propias (herramientas/pc_duenos.py), porque la 360 solo tiene sitio para sus seis especialidades; aqui se les cambia el icono alli
// donde se ensena. Las peliculas de los menus de PC ya traen esos tres. Lo demas (piezas, precios, pruebas) sigue siendo «de serie».
#include <algorithm>
#include <array>
#include <cstdint>
#include <cstring>
#include <string>
#include <utility>

#include <rex/cvar.h>
#include <rex/logging.h>
#include <rex/system/kernel_state.h>
#include <rex/system/xmemory.h>

#include "moto.h"
#include "prueba.h"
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

// El garaje movil: los coches van repartidos en 7 listas (todos y las seis especialidades). De que familia es cada uno, una letra por coche en el orden de la
// primera, va en _root.setCarFam, y la pelicula (pc_hud.py) hace con eso las de motos, drift, monster y drag. Se pone al describir el primero: la lista ya esta
extern "C" REX_FUNC(__imp__sub_82ADD388);  // llena _root.setCarList. r3: +0x64 el telefono (+0x74 su pelicula), +0xB4 y +0xB8 los coches y sus vestidos
extern "C" REX_FUNC(sub_823675E0);         // pelicula, valor y ruta -> la cambia
static thread_local uint32_t t_garaje = 0;
static void DiceFamilias(PPCContext& ctx, uint8_t* base, uint32_t garaje) {
  static const uint32_t s = rex::system::kernel_memory()->SystemHeapAlloc(0x840);
  const uint32_t lista = REX_LOAD_U32(garaje + 0xB4), n = std::min(REX_LOAD_U32(garaje + 0xB8) >> 14, 0x7FFu), telefono = REX_LOAD_U32(garaje + 0x64);
  if (!s || !telefono || !REX_LOAD_U32(telefono + 0x74)) return;
  constexpr char kRuta[] = "_root.setCarFam";
  for (uint32_t i = 0; i < sizeof kRuta; ++i) REX_STORE_U8(s + i, uint8_t(kRuta[i]));
  for (uint32_t i = 0; i < 0x18; i += 4) REX_STORE_U32(s + 0x20 + i, 0);
  REX_STORE_U8(s + 0x2C, 6);  // un texto (GFxValue)
  REX_STORE_U32(s + 0x30, s + 0x40);
  for (uint32_t i = 0; i < n; ++i) {
    const uint64_t m = REX_LOAD_U64(REX_LOAD_U32(lista + 8 * i) + 8);
    const char f = moto::Cual(m) >= 0 ? 'B' : Familia(m);
    REX_STORE_U8(s + 0x40 + i, uint8_t(f ? f : '-'));
  }
  REX_STORE_U8(s + 0x40 + n, 0);
  PPCContext x = ctx;
  x.r1.u32 = ctx.r1.u32 - 0x200;
  x.r3.u64 = REX_LOAD_U32(telefono + 0x74), x.r4.u64 = s + 0x20, x.r5.u64 = s;
  sub_823675E0(x, base);
}
extern "C" REX_FUNC(sub_82ADD388) {
  t_garaje = REXCVAR_GET(thecrew_especialidades) ? ctx.r3.u32 : 0;
  __imp__sub_82ADD388(ctx, base);
  t_garaje = 0;
}

extern "C" REX_FUNC(__imp__sub_829384B0) {
  const uint32_t ficha = ctx.r3.u32;
  const uint64_t m = REX_LOAD_U64(ctx.r4.u32), v = REX_LOAD_U64(ctx.r5.u32);
  if (t_garaje) DiceFamilias(ctx, base, std::exchange(t_garaje, 0));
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

// En el concesionario y en el taller el juego simula las suspensiones de todos los coches aparcados (10, con las ruedas buscando el suelo) a pasos fijos
// de 1/60 s, hasta 4 por cuadro si va lento: cuanto mas lento, mas trabajo. Son dos tercios del hilo principal alli y estan quietos: un paso por cuadro.
// r3 fisica (+0x39CFC pasos como mucho), f1 segundos
REXCVAR_DEFINE_INT32(thecrew_garaje_pasos, 1, "The Crew", "Pasos de fisica por cuadro, como mucho, en el concesionario y en el taller (0: los del juego, 4)");
extern "C" REX_FUNC(__imp__sub_83492678);
extern "C" REX_FUNC(sub_83492678) {
  const uint32_t maximo = ctx.r3.u32 + 0x39CFC, antes = REX_LOAD_U32(maximo);
  const int pasos = REXCVAR_GET(thecrew_garaje_pasos);
  if (pasos <= 0 || antes <= uint32_t(pasos) || !(thecrew::EnEstado("CarDealer") || thecrew::EnEstado("HeadQuarter"))) return __imp__sub_83492678(ctx, base);
  REX_STORE_U32(maximo, uint32_t(pasos));
  __imp__sub_83492678(ctx, base);
  REX_STORE_U32(maximo, antes);
}
