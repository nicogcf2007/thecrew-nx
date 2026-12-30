// El marcador, el mapa y los menus son peliculas de Flash (Scaleform) y rasterizan las letras al tamano exacto de su visor:
// 1120x624, la resolucion del juego. Con el visor de 1292x720 las letras salen con mas puntos, para el motor, que dibuja las
// peliculas a esa resolucion (crew_hud_nitido); la colocacion no cambia porque el juego la normaliza con el tamano del visor.
#include <bit>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <string>
#include <string_view>

#include <fmt/format.h>

#include <rex/cvar.h>
#include <rex/logging.h>

#include "thecrew_init.h"

REXCVAR_DEFINE_BOOL(thecrew_hud_nitido, true, "The Crew", "Letras del marcador y de los menus hechas para 720 lineas en vez de 624");
REXCVAR_DEFINE_BOOL(thecrew_pizarra_cerca, true, "The Crew", "La pizarra de coches (Coleccion) se abre ya acercada, para poder leerla; ZL la aleja");
REXCVAR_DEFINE_BOOL(thecrew_sin_panel_grupo, true, "The Crew", "Conduciendo sin grupo, esconder el recuadro del propio jugador");
REXCVAR_DEFINE_BOOL(thecrew_minimapa_pc, true, "The Crew", "Con el marcador de PC, la camara del minimapa y sus iconos como en PC (con el de 360 no cambia nada)");
REXCVAR_DEFINE_STRING(thecrew_nombre, "develop by nicogcf2007", "The Crew", "Nombre del jugador en las clasificaciones (sin conexion el juego lo deja en blanco)");

namespace {
// Viewport de Scaleform: BufferWidth, BufferHeight, Left, Top, Width, Height, ScissorLeft, Top, Width, Height, Flags, Scale, Aspect
constexpr uint32_t kAncho = 1120, kAlto = 624, kAnchoNitido = 1292, kAltoNitido = 720, kPalabras = 13;

uint32_t Escala(uint32_t v, uint32_t de, uint32_t a) {
  const int64_t n = int64_t(int32_t(v)) * a;
  return uint32_t(int32_t((n + (n < 0 ? -int64_t(de / 2) : int64_t(de / 2))) / de));
}

// Cambia las posiciones y tamanos del visor de una altura a la otra
void Pasa(uint8_t* base, uint32_t visor, bool nitido) {
  const uint32_t de = nitido ? kAlto : kAltoNitido, a = nitido ? kAltoNitido : kAlto;
  for (uint32_t i = 2; i < 10; ++i) REX_STORE_U32(visor + 4 * i, Escala(REX_LOAD_U32(visor + 4 * i), de, a));
  REX_STORE_U32(visor, nitido ? kAnchoNitido : kAncho);
  REX_STORE_U32(visor + 4, nitido ? kAltoNitido : kAlto);
}
}  // namespace

// MovieImpl::SetViewport(this, const Viewport*)
extern "C" REX_FUNC(sub_82FA99A8) {
  const uint32_t visor = ctx.r4.u32;
  if (!REXCVAR_GET(thecrew_hud_nitido) || REX_LOAD_U32(visor) != kAncho || REX_LOAD_U32(visor + 4) != kAlto) return __imp__sub_82FA99A8(ctx, base);
  static bool dicho = false;
  if (!dicho) {
    dicho = true;
    REXLOG_INFO("[hud] peliculas a {}x{} en vez de {}x{}", kAnchoNitido, kAltoNitido, kAncho, kAlto);
  }
  const uint32_t pila = ctx.r1.u32;
  const uint32_t copia = pila - 256;  // por debajo de los 128 bytes que puede usar quien llama
  for (uint32_t i = 0; i < kPalabras; ++i) REX_STORE_U32(copia + 4 * i, REX_LOAD_U32(visor + 4 * i));
  Pasa(base, copia, true);
  ctx.r1.u32 = pila - 512;
  ctx.r4.u64 = copia;
  __imp__sub_82FA99A8(ctx, base);
  ctx.r1.u32 = pila;
}

// MovieImpl::GetViewport(this, Viewport*): el juego sigue viendo el que puso
extern "C" REX_FUNC(sub_82F9EEC0) {
  const uint32_t visor = ctx.r4.u32;
  __imp__sub_82F9EEC0(ctx, base);
  if (REX_LOAD_U32(visor) == kAnchoNitido && REX_LOAD_U32(visor + 4) == kAltoNitido) Pasa(base, visor, false);
}

// Panel de la izquierda (+0x20 pelicula, +0x660 modo): conduciendo sin grupo (modos 0 ninguno, 1 grupo y 5 solo) lista al propio jugador, sin nombre
// y con la foto cargando para siempre. Se esconde ahi y vuelve en misiones y carreras, donde es la clasificacion.
extern "C" REX_FUNC(__imp__sub_82ADDDF8);  // poner el modo
extern "C" REX_FUNC(__imp__sub_82ADEF68);  // su trabajo de cada cuadro
extern "C" REX_FUNC(__imp__sub_82BC65F8);
extern "C" REX_FUNC(sub_8237B660);  // cadena, texto y letras -> la copia
extern "C" REX_FUNC(sub_823675E0);  // pelicula, valor y ruta -> la cambia

namespace {
#define PANEL "_root.matrixClip.HUDGroup.GroupItemContainer"
uint32_t g_panel = 0;

// Una variable de la pelicula del panel, si o no
void Variable(PPCContext& ctx, uint8_t* base, std::string_view ruta, bool si) {
  const uint32_t pelicula = g_panel ? REX_LOAD_U32(g_panel + 0x20) : 0;
  if (!pelicula || !(REX_LOAD_U32(pelicula + 4) & 2)) return;  // sin cargar
  const PPCContext antes = ctx;
  const uint32_t pila = ctx.r1.u32, valor = pila - 0x40, camino = pila - 0x100;
  for (uint32_t i = 0; i < 6; ++i) REX_STORE_U32(valor + 4 * i, 0);
  REX_STORE_U8(valor + 0xC, 2);
  REX_STORE_U8(valor + 0x10, si);
  for (uint32_t i = 0; i < ruta.size(); ++i) REX_STORE_U8(camino + i, uint8_t(ruta[i]));
  REX_STORE_U8(camino + uint32_t(ruta.size()), 0);
  ctx.r1.u32 = pila - 0x200;
  ctx.r3.u64 = pelicula, ctx.r4.u64 = valor, ctx.r5.u64 = camino;
  sub_823675E0(ctx, base);
  ctx = antes;
}
bool Escondido(const uint8_t* base) {
  const uint32_t modo = REX_LOAD_U32(g_panel + 0x660);
  return REXCVAR_GET(thecrew_sin_panel_grupo) && (modo < 2 || modo == 5);
}
}  // namespace

extern "C" REX_FUNC(sub_82ADDDF8) {
  g_panel = ctx.r3.u32;
  __imp__sub_82ADDDF8(ctx, base);
  Variable(ctx, base, PANEL "._visible", !Escondido(base));
}
extern "C" REX_FUNC(sub_82ADEF68) {
  g_panel = ctx.r3.u32;
  __imp__sub_82ADEF68(ctx, base);
  if (Escondido(base)) Variable(ctx, base, PANEL "._visible", false);  // al volver de otra pantalla la pelicula lo ensena de nuevo
}

// Sin conexion el jugador no tiene nombre y sale en blanco en la clasificacion de una carrera: ficha de un participante -> nombre
// (cadena ancha del juego: texto o puntero, +0x10 letras). Si no cabe, el juego lo desliza. La foto, que no llega nunca, se quita.
static bool g_nombre_puesto = false;
extern "C" REX_FUNC(sub_82BC65F8) {
  const uint32_t cadena = ctx.r3.u32;
  __imp__sub_82BC65F8(ctx, base);
  if (REX_LOAD_U32(cadena + 0x10)) return;
  const std::string nombre = REXCVAR_GET(thecrew_nombre).substr(0, 31);
  if (nombre.empty()) return;
  const uint32_t pila = ctx.r1.u32, texto = pila - 0x80;
  for (uint32_t i = 0; i <= nombre.size(); ++i) REX_STORE_U16(texto + 2 * i, i < nombre.size() ? uint8_t(nombre[i]) : 0);
  ctx.r1.u32 = pila - 0x180;
  ctx.r3.u64 = cadena, ctx.r4.u64 = texto, ctx.r5.u64 = nombre.size();
  sub_8237B660(ctx, base);
  ctx.r1.u32 = pila;
  ctx.r3.u64 = cadena;
  g_nombre_puesto = true;
}
// SetPlayerName(hueco del panel, nombre): +0xC4 cual de los cuatro
extern "C" REX_FUNC(__imp__sub_82AC4848);
extern "C" REX_FUNC(sub_82AC4848) {
  const uint32_t i = REX_LOAD_U32(ctx.r3.u32 + 0xC4);
  if (i < 8) Variable(ctx, base, fmt::format(PANEL ".groupItem{}.groupItem.ic._visible", i), !g_nombre_puesto);
  g_nombre_puesto = false;
  __imp__sub_82AC4848(ctx, base);
}

// La pizarra de la coleccion de coches (talleres y concesionarios) es un objeto de la escena y sus letras salen con la
// resolucion de la escena: de lejos miden 7-8 puntos. Su camara (r3; +128 la pizarra) tiene dos niveles en +132, cerca (0) y
// lejos (1), que cambian con ZR y ZL. Esta funcion la activa al abrir la pizarra, siempre lejos; 82A06140 es la de los botones.
// Para pasar de pagina el juego la aleja (82A089D8, estado 5) y ahi se quedaba: al volver a elegir (estado 2) se acerca otra vez.
static bool g_pizarra_cerca = false;  // como la dejo el jugador
extern "C" REX_FUNC(__imp__sub_8272CD50);
extern "C" REX_FUNC(__imp__sub_82A06140);
extern "C" REX_FUNC(sub_82A06140) {  // pizarra, acercar o alejar
  g_pizarra_cerca = ctx.r4.u32 & 0xFF;
  __imp__sub_82A06140(ctx, base);
}
extern "C" REX_FUNC(__imp__sub_82A12650);
extern "C" REX_FUNC(sub_82A12650) {  // pizarra: empieza a elegir
  const uint32_t pizarra = ctx.r3.u32;
  __imp__sub_82A12650(ctx, base);
  if (!REXCVAR_GET(thecrew_pizarra_cerca) || !g_pizarra_cerca) return;
  const PPCContext antes = ctx;
  ctx.r3.u64 = pizarra, ctx.r4.u64 = 1;  // si ya esta cerca no hace nada
  __imp__sub_82A06140(ctx, base);
  ctx = antes;
}
extern "C" REX_FUNC(sub_8272CD50) {
  const uint32_t camara = ctx.r3.u32;
  __imp__sub_8272CD50(ctx, base);
  if (!REXCVAR_GET(thecrew_pizarra_cerca)) return;
  const PPCContext antes = ctx;
  ctx.r3.u64 = REX_LOAD_U32(camara + 128), ctx.r4.u64 = 1;
  sub_82A06140(ctx, base);
  ctx = antes;
}

// El minimapa de 360 se inclina en la pelicula (HUDMinimap a -50 y 39 grados) y el motor tumba los iconos 45-50 para compensar. En la de PC
// la pelicula va recta y lo inclina la camara: con los ajustes de 360 los iconos salen aplastados y el mapa plano. Son los del objeto
// CITEntityHudSettings (0x1D4C9 de global_db; en memoria, +0x1600 de la aplicacion) y aqui se ponen los de PC, si la pelicula es la suya.
extern "C" REX_FUNC(__imp__sub_82ADC638);  // el trabajo de cada cuadro del minimapa (+0x20 pelicula)
extern "C" REX_FUNC(sub_82367570);         // pelicula, valor y ruta -> la lee
namespace {
struct Ajuste { uint32_t donde; float de360, dePc; };
constexpr float kGrado = 3.14159265f / 180;
// Las distancias de PC (1 y .9) aqui quedan al doble de cerca: a 160 km/h la calle de detras tapaba el mapa. Medidas contra videos de PC
constexpr Ajuste kMinimapa[] = {
    {0x3C0, 20, 80}, {0x3C4, 200, 160},                                                    // km/h de la vista lenta y de la rapida
    {0x3D0, 100 * kGrado, 136 * kGrado}, {0x3E4, .1f, 0}, {0x3E8, 1.25f, 2}, {0x3F0, 1, .91f}, {0x40C, 45, 0},  // lenta: angulo, centro, distancia, campo y giro de los iconos
    {0x41C, 100 * kGrado, 145.8f * kGrado}, {0x434, 2.2f, 2.5f}, {0x444, .8f, 1}, {0x448, .6f, .8f}, {0x458, 50, 0},  // rapida; ademas, tamano de las flechas
    {0x468, 90 * kGrado, 110 * kGrado}, {0x480, 7, 9},                                     // mapa grande
    {0x384, .8f, 1}, {0x3A0, .694118f, 1},                                                 // atajos y agua, opacos
};
}  // namespace
extern "C" REX_FUNC(sub_82ADC638) {
  static bool visto = false;
  const uint32_t pelicula = visto ? 0 : REX_LOAD_U32(ctx.r3.u32 + 0x20);
  __imp__sub_82ADC638(ctx, base);
  if (!pelicula || !REXCVAR_GET(thecrew_minimapa_pc) || !(REX_LOAD_U32(pelicula + 4) & 2)) return;
  const PPCContext antes = ctx;
  const uint32_t pila = ctx.r1.u32, valor = pila - 0x40, camino = pila - 0x100;
  static constexpr char kRuta[] = "_root.matrixClip.HUDMinimap._xrotation";
  for (uint32_t i = 0; i < 6; ++i) REX_STORE_U32(valor + 4 * i, 0);
  for (uint32_t i = 0; i < sizeof kRuta; ++i) REX_STORE_U8(camino + i, uint8_t(kRuta[i]));
  ctx.r1.u32 = pila - 0x200;
  ctx.r3.u64 = pelicula, ctx.r4.u64 = valor, ctx.r5.u64 = camino;
  sub_82367570(ctx, base);
  ctx = antes;
  if ((REX_LOAD_U8(valor + 0xC) & 0x8F) != 5) return;  // aun no hay numero: otra vez en el cuadro siguiente
  visto = true;
  const double giro = std::bit_cast<double>(uint64_t(REX_LOAD_U64(valor + 0x10)));
  const uint32_t ajustes = REX_LOAD_U32(REX_LOAD_U32(0x83AFE088) + 0x1600);
  if (std::abs(giro) > 1 || !ajustes) {
    REXLOG_INFO("[hud] minimapa de 360 (pelicula a {:.0f} grados)", giro);
    return;
  }
  uint32_t n = 0;
  for (const Ajuste& a : kMinimapa) {
    if (std::abs(std::bit_cast<float>(uint32_t(REX_LOAD_U32(ajustes + a.donde))) - a.de360) > .002f) continue;
    REX_STORE_U32(ajustes + a.donde, std::bit_cast<uint32_t>(a.dePc));
    ++n;
  }
  REXLOG_INFO("[hud] minimapa de PC: {} ajustes de {}", n, std::size(kMinimapa));
}
