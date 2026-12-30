// Lo que el juego ensena por su cuenta y solo sirve con los servidores. Los menus de misiones: herramientas/menus_sin_red.py.
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <span>
#include <string>
#include <string_view>
#include <system_error>

#include <rex/cvar.h>
#include <rex/logging.h>

#include "thecrew_init.h"

REXCVAR_DEFINE_BOOL(thecrew_sin_panel_online, true, "The Crew",
                    "Al cargar la partida no se abre solo el panel de Uplay, noticias y clasificaciones sobre el mapa");

// Estado de la sesion en linea. El mapa lo mira en el ultimo paso de su entrada (828F19B8) para abrir ese panel: si no es 1 sigue
extern "C" REX_FUNC(sub_824CEA00) {
  const bool panel = uint32_t(ctx.lr) == 0x828F19BC;
  __imp__sub_824CEA00(ctx, base);
  if (panel && ctx.r3.u32 == 1 && REXCVAR_GET(thecrew_sin_panel_online)) {
    REXLOG_INFO("[online] el panel de Uplay no se abre");
    ctx.r3.u64 = 0;
  }
}

// La portada, paso a paso: r4 es que pasa (3 se entra en el paso, 1 un cuadro, 4 se sale) y r5 el paso. En el 3 se espera «pulsa un boton», que
// en el PC no sale: se va derecho al menu. El juego trae su propia marca para no esperar (+0x133A), pero cambia mas cosas: solo se pone ahi.
REXCVAR_DEFINE_BOOL(thecrew_portada_directa, true, "The Crew", "La portada va derecha al menu, como en el PC, sin «pulsa un boton»");
extern "C" REX_FUNC(__imp__sub_828EAD98);
extern "C" REX_FUNC(sub_828EAD98) {
  const uint32_t juego = REX_LOAD_U32(0x83AFE088);
  if (ctx.r4.u32 != 1 || ctx.r5.u32 != 3 || !juego || !REXCVAR_GET(thecrew_portada_directa)) return __imp__sub_828EAD98(ctx, base);
  const uint8_t antes = REX_LOAD_U8(juego + 0x133A);
  REX_STORE_U8(juego + 0x133A, 1);
  __imp__sub_828EAD98(ctx, base);
  REX_STORE_U8(juego + 0x133A, antes);
}

// La tarjeta de la pieza ganada al acabar una habilidad o una mision. +0x678: hay pieza, +0x688: cual, +0x679: repetida (se vende),
// +0x760: era una habilidad. Si no hay pieza no se ensena, que saldria con el texto de relleno («NIVEL 99»).
REXCVAR_DEFINE_BOOL(thecrew_sin_pieza_vacia, true, "The Crew", "No ensenar la tarjeta de una pieza que no se ha ganado (el NIVEL 99)");
extern "C" REX_FUNC(__imp__sub_82C06F70);
extern "C" REX_FUNC(sub_82C06F70) {
  const uint32_t panel = ctx.r3.u32;
  const uint8_t hay = REX_LOAD_U8(panel + 0x678), camino = REX_LOAD_U8(panel + 0x679);
  const uint64_t cual = REX_LOAD_U64(panel + 0x688);
  const uint32_t habilidad = REX_LOAD_U32(panel + 0x760);
  const bool vacia = !hay || cual == ~0ull;
  if (!vacia || !(camino || habilidad) || !REXCVAR_GET(thecrew_sin_pieza_vacia)) return __imp__sub_82C06F70(ctx, base);
  REXLOG_INFO("[online] tarjeta de pieza vacia: no se ensena (hay {} cual {:016X} repetida {} habilidad {:08X})", hay, cual, camino, habilidad);
  REX_STORE_U8(panel + 0x679, 0);
  REX_STORE_U32(panel + 0x760, 0);
  __imp__sub_82C06F70(ctx, base);
  REX_STORE_U8(panel + 0x679, camino);
  REX_STORE_U32(panel + 0x760, habilidad);
}

// Entrar sin conexion lee cache:\The Crew\1.gameSave (parches.py, cargar). Si no esta, el juego lo toma por un disco estropeado y se queda
// en el menu para siempre. Aqui se contesta que no se pudo abrir: sigue como jugador nuevo y la escribe el mismo al primer guardado.
extern std::filesystem::path crew_partida;  // main.cpp
extern "C" REX_FUNC(__imp__sub_822DCC50);
extern "C" REX_FUNC(sub_822DCC50) {
  std::error_code e;
  if (ctx.r4.u32 == 0x82CC2FB0 && !std::filesystem::exists(crew_partida, e)) {
    REXLOG_INFO("[online] no hay partida: empieza una nueva");
    ctx.r3.u64 = 0;
    return;
  }
  __imp__sub_822DCC50(ctx, base);
}

// Peliculas de los menus a las que se les quita lo que solo sirve con los servidores, al leerlas.
// - La pantalla final de misiones, eventos y habilidades (gui/9FF76F58F8ADF3D6) lleva la clasificacion en linea: RANGO, TOTAL DE PUNTOS y los
//   filtros de amigos y mundo, siempre vacios. La propia pelicula sabe colocarse sin ella (_root.DisplayLeaderboards), como al acabar una
//   habilidad: se le pone «no» donde dice «si», se quita el hueco que las misiones le guardan y se anula updateFilter, que la vuelve a abrir
//   con la derecha.
// - El panel del jugador (gui/31571FCC0E42F960; pulsar el stick derecho) arma su lista de pestanas al empezar: con un salto por encima de cada
//   una se van Bienvenido (Uplay y noticias), Centro operativo y Marcadores. Quedan Premios, Estadisticas y Faccion.
REXCVAR_DEFINE_BOOL(thecrew_sin_clasificacion, true, "The Crew", "La pantalla final de una mision, sin la clasificacion en linea");
REXCVAR_DEFINE_BOOL(thecrew_sin_pestanas_online, true, "The Crew", "El panel del jugador, sin las pestanas que solo sirven en linea (Uplay, centro operativo y marcadores)");
namespace {
using namespace std::string_view_literals;
struct Cambio {
  uint32_t sitio;  // contando desde «GFX»
  std::string_view antes, despues;
};
constexpr Cambio kSinClasificacion[] = {
    {0x30E50, "\1"sv, "\0"sv},        // misiones: DisplayLeaderboards = true
    {0x31187, "\1"sv, "\0"sv},        // pvp
    {0x31314, "\1"sv, "\0"sv},        // eventos
    {0x221F9, "\x49"sv, "\x0B"sv},    // updateFilter: CurrentStep == "end_screen" -> una resta, que nunca es verdad
    {0x31863, "\x96\2\0\x08\x96\x1C\x96\2\0\x08\x98\x1C\x47"sv,  // leader_heigth = (lo que ocupan sus lineas) -> -10, lo que se deja entre dos
     "\x96\5\0\x07\xF6\xFF\xFF\xFF\x99\2\0\x1B\0"sv},
};
constexpr Cambio kSinPestanas[] = {
    {0x38781, "\x96\2\0\x08\x05\x96"sv, "\x99\2\0\xDF\0\x96"sv},  // Bienvenido, desafios y Centro operativo: salta a 38865
    {0x388BD, "\x96\2\0\x08\x05\x96"sv, "\x99\2\0\x41\0\x96"sv},  // Marcadores: salta a 38903
};

// La pelicula empieza en p: hace los cambios si es la que se conoce
void Cambia(uint8_t* base, uint32_t p, std::span<const Cambio> cambios, std::string_view que) {
  bool igual = true;
  for (const Cambio& c : cambios)
    for (uint32_t i = 0; i < c.antes.size(); ++i) igual &= REX_LOAD_U8(p + c.sitio + i) == uint8_t(c.antes[i]);
  if (igual)
    for (const Cambio& c : cambios)
      for (uint32_t i = 0; i < c.despues.size(); ++i) REX_STORE_U8(p + c.sitio + i, uint8_t(c.despues[i]));
  REXLOG_INFO("[online] {}: {}", que, igual ? "sin lo que solo sirve en linea" : "distinta o ya cambiada, no se toca");
}
}  // namespace

// Las opciones (idioma, volumen, conduccion...) iban a una ficha del servidor, «playersettings»: sin el, guardarlas daba siempre error y al volver a
// abrir el juego estaban las de fabrica. Aqui van a un archivo junto a la partida, con el mismo texto JSON que se mandaba.
// 826529A0 las pasa a texto (+0xD8) y las pide guardar; 82652D00, en cada cuadro, avisa de como fue (+0xD6C bien, +0xD7C mal de la sesion);
// 825D4CE0 pone las de fabrica al llegar a la portada, antes de pedir las del servidor: detras van las del archivo.
REXCVAR_DEFINE_BOOL(thecrew_opciones_en_archivo, true, "The Crew", "Las opciones del juego se guardan junto a la partida, en opciones.json, en vez de en el servidor");
namespace {
std::filesystem::path ArchivoOpciones() { return crew_partida.parent_path() / "opciones.json"; }
bool g_opciones_bien = false;
}  // namespace
extern "C" {
REX_FUNC(__imp__sub_826529A0);
REX_FUNC(__imp__sub_822CF690);
REX_FUNC(__imp__sub_825D4CE0);
REX_FUNC(__imp__sub_822DAC90);  // reservar
REX_FUNC(__imp__sub_822DA858);  // soltar
REX_FUNC(__imp__sub_832C6278);  // cadena desde un texto
REX_FUNC(__imp__sub_8237B918);  // soltar una cadena
REX_FUNC(__imp__sub_832B9A30);  // JSON desde una cadena
REX_FUNC(__imp__sub_825602D0);  // soltar un JSON
REX_FUNC(__imp__sub_82963410);  // de JSON a opciones: r3 -> JSON, r4 -> las opciones; dice si pudo
REX_FUNC(__imp__sub_825D52A8);  // aplicar unas opciones: r3 gestor, r4 -> las opciones, que suelta
}
extern "C" REX_FUNC(sub_826529A0) {
  const uint32_t guarda = ctx.r3.u32;
  __imp__sub_826529A0(ctx, base);
  if (!REXCVAR_GET(thecrew_opciones_en_archivo) || !ctx.r3.u32 || REX_LOAD_U32(guarda + 0x5C) != 2) return;
  uint32_t s = REX_LOAD_U32(guarda + 0xD8) + 8;  // la cadena de Quazal: dentro, una std::string (+0x10 cuanto ocupa, +0x14 cuanto cabe)
  s += REX_LOAD_U32(REX_LOAD_U32(s) + 4);
  const uint32_t largo = REX_LOAD_U32(s + 0x10), texto = REX_LOAD_U32(s + 0x14) < 16 ? s : REX_LOAD_U32(s);
  std::ofstream f(ArchivoOpciones(), std::ios::binary | std::ios::trunc);
  f.write(reinterpret_cast<const char*>(base + texto), largo);
  f.close();
  g_opciones_bien = largo && f.good();
  REXLOG_INFO("[online] opciones guardadas en el archivo: {} bytes, {}", largo, g_opciones_bien ? "bien" : "no se pudo");
}
extern "C" REX_FUNC(sub_822CF690) {
  const uint32_t lr = uint32_t(ctx.lr);
  if (g_opciones_bien && (lr == 0x82652EBC || lr == 0x82652F78 || lr == 0x82653034) && REXCVAR_GET(thecrew_opciones_en_archivo)) {
    g_opciones_bien = false;
    ctx.r3.u64 = REX_LOAD_U32(REX_LOAD_U32(0x83AFE088) + 0x14C0) + 0xD6C;
  }
  __imp__sub_822CF690(ctx, base);
}
extern "C" REX_FUNC(sub_825D4CE0) {
  const uint32_t gestor = ctx.r3.u32;
  __imp__sub_825D4CE0(ctx, base);
  if (!REXCVAR_GET(thecrew_opciones_en_archivo)) return;
  std::ifstream f(ArchivoOpciones(), std::ios::binary);
  const std::string texto{std::istreambuf_iterator<char>(f), {}};
  if (texto.empty()) return;
  if (texto.front() != '{' || texto.back() != '}' || texto.size() > 65536) {
    REXLOG_WARN("[online] opciones.json esta a medias: se dejan las de fabrica");
    return;
  }
  PPCContext x = ctx;
  x.r1.u64 = ctx.r1.u32 - 0x200;
  const uint32_t json = x.r1.u32 + 0x80, opciones = json + 4, cadena = x.r1.u32 + 0x100;
  auto llama = [&](auto* f, uint32_t a, uint32_t b) { x.r3.u64 = a, x.r4.u64 = b, f(x, base); return x.r3.u32; };
  const uint32_t copia = llama(__imp__sub_822DAC90, uint32_t(texto.size() + 1), 16);
  if (!copia) return;
  std::memcpy(base + copia, texto.c_str(), texto.size() + 1);
  llama(__imp__sub_832C6278, cadena, copia);
  llama(__imp__sub_832B9A30, json, cadena);
  REX_STORE_U32(opciones, 0);
  const bool bien = (llama(__imp__sub_82963410, json, opciones) & 0xFF) && REX_LOAD_U32(opciones);
  if (bien) llama(__imp__sub_825D52A8, gestor, opciones);
  llama(__imp__sub_825602D0, json, 0);
  llama(__imp__sub_8237B918, cadena, 0);
  llama(__imp__sub_822DA858, copia, 0);
  REXLOG_INFO("[online] opciones de opciones.json ({} bytes): {}", texto.size(), bien ? "puestas" : "no se entienden, se dejan las de fabrica");
}

// La lectura de la cabecera de una pelicula: r4 es el archivo en memoria (+0xC donde empieza, +0x10 lo que ocupa)
extern "C" REX_FUNC(__imp__sub_82FD80F0);
extern "C" REX_FUNC(sub_82FD80F0) {
  const uint32_t archivo = ctx.r4.u32;
  if (REX_LOAD_U32(archivo) == 0x8200F630) {
    const uint32_t p = REX_LOAD_U32(archivo + 0xC), ocupa = REX_LOAD_U32(archivo + 0x10);
    if (ocupa == 0x573DB && REXCVAR_GET(thecrew_sin_clasificacion)) Cambia(base, p, kSinClasificacion, "pantalla final");
    if (ocupa == 0x38EC8 && REXCVAR_GET(thecrew_sin_pestanas_online)) Cambia(base, p, kSinPestanas, "panel del jugador");
  }
  __imp__sub_82FD80F0(ctx, base);
}

// Uplay es otro programa del disco de la 360 (uplaybrowser.xex): el juego lo abria dando por hecho que el ya no seguia, y sin el se cerraba
extern "C" REX_FUNC(sub_825ECF78) { REXLOG_INFO("[online] Uplay no existe aqui: se sigue jugando"); }

// La foto de un jugador (82374A50). El juego la pide a su servidor (8239A790, las que se ha bajado) y sin el se queda girando el circulo de
// carga. Si ahi se dice que no, la busca entre las imagenes del juego por su identificador (826116D0 lo da): se le da la que pone en gui.dat
// herramientas/foto_jugador.py. Sin ese gui.dat sale la imagen que habia.
REXCVAR_DEFINE_BOOL(thecrew_foto_jugador, true, "The Crew", "Poner la foto de herramientas/foto_jugador.py en el panel del jugador, en vez de esperar la del servidor");
extern "C" REX_FUNC(__imp__sub_8239A790);
extern "C" REX_FUNC(sub_8239A790) {
  if (!REXCVAR_GET(thecrew_foto_jugador)) return __imp__sub_8239A790(ctx, base);
  ctx.r3.u64 = 0;
}
extern "C" REX_FUNC(__imp__sub_826116D0);
extern "C" REX_FUNC(sub_826116D0) {
  if (!REXCVAR_GET(thecrew_foto_jugador)) return __imp__sub_826116D0(ctx, base);
  REX_STORE_U64(ctx.r3.u32, 0x9CFAF95023D6E077ull);
}
