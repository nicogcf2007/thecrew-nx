// La pagina de la wiki que sale sola (AppWikiSinglePage, menu 9 del telefono, dentro del 8). Notas para seguir como se abre y cierra.
#include <cstdint>
#include <cstring>

#include <rex/cvar.h>
#include <rex/logging.h>

#include "thecrew_init.h"

extern "C" REX_FUNC(__imp__sub_82367570);
extern "C" REX_FUNC(__imp__sub_82AC8798);

REXCVAR_DEFINE_BOOL(thecrew_wiki_notas, false, "The Crew", "Pruebas: anotar como se abre y se cierra la pagina de la wiki");

REXCVAR_DEFINE_BOOL(thecrew_wiki, true, "The Crew", "Repetir a la pagina de la wiki que acepta botones si se abrio antes de que su pelicula estuviera lista");
REXCVAR_DEFINE_INT32(thecrew_wiki_prueba, 0, "The Crew", "Pruebas: la pelicula no esta lista en las primeras n vueltas y el arreglo llega 300 cuadros despues");

namespace {
uint32_t g_wiki = 0;
int g_sin_pelicula = 0, g_retraso = 0;  // solo con thecrew_wiki_prueba
uint32_t g_vista = 0;
bool Nota() { return REXCVAR_GET(thecrew_wiki_notas); }
uint32_t App(uint8_t* base) { return REX_LOAD_U32(0x83AFE088); }
// Menu n del telefono: estado (+4: 1 activo)
int Menu(uint8_t* base, uint32_t menus, uint32_t n) {
  const uint32_t lista = REX_LOAD_U32(menus + 0x1C);
  const uint32_t m = lista ? REX_LOAD_U32(lista + 4 * n) : 0;
  return m ? int(REX_LOAD_U32(m + 4)) : -1;
}
}  // namespace

#define WIKI_ANOTA(DIR, TEXTO)                                                                        \
  extern "C" REX_FUNC(__imp__##DIR);                                                                  \
  extern "C" REX_FUNC(DIR) {                                                                          \
    const uint32_t r3 = ctx.r3.u32, r4 = ctx.r4.u32, r5 = ctx.r5.u32, lr = uint32_t(ctx.lr);          \
    if (Nota()) REXLOG_INFO("[wiki] {} r3 {:08X} r4 {:X} r5 {:X} desde {:08X}", TEXTO, r3, r4, r5, lr); \
    __imp__##DIR(ctx, base);                                                                          \
  }
WIKI_ANOTA(sub_82ADB700, "suceso (r5)")
WIKI_ANOTA(sub_82ACF760, "cerrar")
extern "C" REX_FUNC(__imp__sub_82AD52D0);
extern "C" REX_FUNC(sub_82AD52D0) {
  g_wiki = ctx.r3.u32;
  const uint32_t f = REX_LOAD_U32(g_wiki + 0x64);
  if (Nota()) REXLOG_INFO("[wiki] Open {:08X} modo {} desde {:08X}, vista {:X} lista {}", g_wiki, REX_LOAD_U32(g_wiki + 0xEC), uint32_t(ctx.lr), f ? REX_LOAD_U32(f + 0x50) : 0, f ? REX_LOAD_U8(f + 1) : 0);
  if (REXCVAR_GET(thecrew_wiki_prueba) > 0 && uint32_t(ctx.lr) != 0x82ACF8A4 && f && !g_sin_pelicula) {
    g_sin_pelicula = REXCVAR_GET(thecrew_wiki_prueba), g_retraso = 300, g_vista = REX_LOAD_U32(f + 0x50);
    REX_STORE_U32(f + 0x50, 0);
    REX_STORE_U8(f + 1, 0);
  }
  __imp__sub_82AD52D0(ctx, base);
}
WIKI_ANOTA(sub_82AC3B18, "Close")
WIKI_ANOTA(sub_82AC3BC8, "menu 9 entra")
WIKI_ANOTA(sub_82AC3C20, "menu 9 sale")

// Cada cuadro de la pagina: las variables del guion y los estados, solo cuando cambian
namespace {
uint32_t Variable(PPCContext& ctx, uint8_t* base, uint32_t pelicula, const char* nombre) {
  PPCContext c = ctx;
  const uint32_t p = ctx.r1.u32 - 0x800;
  c.r1.u32 = p - 0x200;
  std::strcpy(reinterpret_cast<char*>(base + p), nombre);
  std::memset(base + p + 0x80, 0, 0x30);
  c.r3.u64 = pelicula, c.r4.u64 = p + 0x80, c.r5.u64 = p;
  __imp__sub_82367570(c, base);
  return (c.r3.u32 & 0xF) << 12 | uint32_t(REX_LOAD_U8(p + 0x80 + 12)) << 4 | REX_LOAD_U8(p + 0x80 + 16);
}
}  // namespace
extern "C" REX_FUNC(__imp__sub_82ACF860);
extern "C" REX_FUNC(sub_82ACF860) {
  const uint32_t w = ctx.r3.u32, f = REX_LOAD_U32(w + 0x64);
  if (g_sin_pelicula && f && !--g_sin_pelicula) REX_STORE_U32(f + 0x50, g_vista), REX_STORE_U8(f + 1, 1);
  const bool lista = f && REX_LOAD_U32(f + 4) & 2;
  __imp__sub_82ACF860(ctx, base);
  if (!f) return;
  // La pagina se activa ahora y no al abrirla: el aviso de que tiene el foco (CodeInput) ya paso, con la pelicula sin cargar, y
  // sin el no hay boton que la cierre. Se repite.
  static bool falta = false;
  if (!lista && REX_LOAD_U32(f + 4) & 2) falta = true;
  if (g_retraso && !g_sin_pelicula) --g_retraso;
  if (falta && !g_retraso) {
    falta = false;
    if (REXCVAR_GET(thecrew_wiki)) {
      REXLOG_INFO("[wiki] la pelicula llego tarde: se repite el foco");
      PPCContext c = ctx;
      c.r1.u32 -= 0x200;
      c.r3.u64 = w;
      __imp__sub_82AC8798(c, base);
    }
  }
  if (!Nota()) return;
  static uint32_t antes[12];
  const uint32_t menus = REX_LOAD_U32(REX_LOAD_U32(0x83AFE088) + 0x14F0);
  const uint32_t ahora[12] = {REX_LOAD_U32(f + 4), REX_LOAD_U32(w + 0xEC), REX_LOAD_U32(w + 0xF4), REX_LOAD_U32(w + 0xF8), REX_LOAD_U32(w + 0xA4),
                              Variable(ctx, base, f, "_root.Input"), Variable(ctx, base, f, "_root.CodeInput"), Variable(ctx, base, f, "_root.LoadWikiPage"),
                              Variable(ctx, base, f, "_root.IsWikiList"), Variable(ctx, base, f, "_root.DirectAccess"), uint32_t(Menu(base, menus, 8)), uint32_t(Menu(base, menus, 9))};
  if (!std::memcmp(antes, ahora, sizeof antes)) return;
  std::memcpy(antes, ahora, sizeof antes);
  REXLOG_INFO("[wiki] cuadro {:08X}: marcas {:X} modo {} F4 {:08X} F8 {:08X} A4 {:08X} | Input {:X} CodeInput {:X} Load {:X} Lista {:X} Directo {:X} | menu 8 {} 9 {}", w, ahora[0],
              ahora[1], ahora[2], ahora[3], ahora[4], ahora[5], ahora[6], ahora[7], ahora[8], ahora[9], int(ahora[10]), int(ahora[11]));
}
