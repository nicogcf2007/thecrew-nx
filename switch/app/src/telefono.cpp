// El telefono se trababa al abrirse: al cerrarlo el juego destruia su pelicula y al volver a abrirlo la montaba entera otra vez, con todo
// su ActionScript, en un solo cuadro (0,8-1 s en la consola). El juego ya sabe tener peliculas que se esconden en vez de destruirse
// (+0x17C; asi va el menu de pausa) y crearlas al terminar de cargarlas. Aqui el telefono es una de ellas: se carga con el marcador,
// detras de la pantalla de carga, y luego solo se ensena y se esconde. Su propia pelicula se coloca sola en ClosePhone y OpenPhone.
#include <cstdint>

#include <rex/cvar.h>
#include <rex/logging.h>

#include "thecrew_init.h"

REXCVAR_DEFINE_BOOL(thecrew_telefono_listo, true, "The Crew", "El telefono se deja preparado al cargar y se esconde en vez de destruirse: se abre sin tirones");

extern "C" REX_FUNC(__imp__sub_823A4060);  // crea(gestor de peliculas, ficha) -> pelicula
extern "C" REX_FUNC(__imp__sub_8239EB88);  // destruye(gestor, pelicula)
extern "C" REX_FUNC(__imp__sub_8236F668);  // ensena o esconde(pelicula, si, quieta)
extern "C" REX_FUNC(__imp__sub_82AB3300);  // el telefono: +0x74 su pelicula mientras esta abierto, +0x13F0 la ficha para crearla
extern "C" REX_FUNC(__imp__sub_82ABE180);

namespace {
uint32_t g_telefono = 0, g_guardada = 0, g_nombre = 0;  // la pelicula guardada, de que telefono es y su +0x58 (se lo dan al cargarla)

uint32_t Llama(PPCFunc* f, const PPCContext& ctx, uint8_t* base, uint32_t r3, uint32_t r4, uint32_t r5 = 0) {
  PPCContext x = ctx;
  x.r3.u64 = r3, x.r4.u64 = r4, x.r5.u64 = r5;
  f(x, base);
  return x.r3.u32;
}
uint32_t Gestor(uint8_t* base) { return REX_LOAD_U32(REX_LOAD_U32(0x83AFE088) + 0x14E8); }
// La pelicula sigue siendo del gestor: +0x238 las cargadas, +0x2C0 las que estan cargando (de 0x28, la pelicula en +0x20)
bool Vive(uint8_t* base, uint32_t p) {
  const uint32_t g = Gestor(base);
  if (!g || !p) return false;
  const uint32_t a = REX_LOAD_U32(g + 0x238), n = REX_LOAD_U32(g + 0x23C) >> 14;
  for (uint32_t i = 0; i < n; ++i)
    if (REX_LOAD_U32(a + 4 * i) == p) return !g_nombre || REX_LOAD_U32(p + 0x58) == g_nombre;
  const uint32_t b = REX_LOAD_U32(g + 0x2C0), m = REX_LOAD_U32(g + 0x2C4) >> 14;
  for (uint32_t i = 0; i < m; ++i)
    if (REX_LOAD_U32(b + 0x28 * i + 0x20) == p) return !g_nombre || REX_LOAD_U32(p + 0x58) == g_nombre;
  return false;
}
void Guarda(uint8_t* base, uint32_t telefono, uint32_t p) {
  g_telefono = telefono, g_guardada = p, g_nombre = 0;
}
}  // namespace

// Se crea con el marcador, al cargar el mundo
extern "C" REX_FUNC(sub_82AB3300) {
  __imp__sub_82AB3300(ctx, base);
  if (!REXCVAR_GET(thecrew_telefono_listo) || !ctx.r3.u32 || !Gestor(base)) return;
  const uint32_t t = ctx.r3.u32, p = Llama(__imp__sub_823A4060, ctx, base, Gestor(base), t + 0x13F0);
  if (p) REX_STORE_U8(p + 0x17C, 1);
  Guarda(base, t, p);
  REXLOG_INFO("[telefono] {:08X}: se prepara la pelicula {:08X}", t, p);
}

// Abrir (82AB6F88): la guardada, si sigue ahi
extern "C" REX_FUNC(sub_823A4060) {
  const uint32_t t = ctx.r4.u32 - 0x13F0;
  if (REXCVAR_GET(thecrew_telefono_listo) && t == g_telefono && Vive(base, g_guardada)) {
    ctx.r3.u64 = g_guardada;
    return;
  }
  __imp__sub_823A4060(ctx, base);
  if (!REXCVAR_GET(thecrew_telefono_listo) || !ctx.r3.u32) return;
  REX_STORE_U8(ctx.r3.u32 + 0x17C, 1);
  Guarda(base, t, ctx.r3.u32);
  REXLOG_INFO("[telefono] {:08X}: pelicula nueva {:08X}", t, ctx.r3.u32);
}

// Cerrar (82AAE2F8): esconderla en vez de destruirla
extern "C" REX_FUNC(sub_8239EB88) {
  const uint32_t p = ctx.r4.u32;
  if (!REXCVAR_GET(thecrew_telefono_listo) || p != g_guardada || !Vive(base, p)) return __imp__sub_8239EB88(ctx, base);
  g_nombre = REX_LOAD_U32(p + 0x58);
  REX_STORE_U8(p + 0x68, 0);
  REX_STORE_U8(p + 0x17C, 1);
  Llama(__imp__sub_8236F668, ctx, base, p, 0);
  REX_STORE_U8(p + 0x4C, 0);
}

// El telefono se va con el marcador: su pelicula tambien
extern "C" REX_FUNC(sub_82ABE180) {
  const uint32_t t = ctx.r3.u32, abierta = REX_LOAD_U32(t + 0x74);
  if (t == g_telefono && g_guardada) {
    if (abierta != g_guardada && Vive(base, g_guardada)) Llama(__imp__sub_8239EB88, ctx, base, Gestor(base), g_guardada);
    Guarda(base, 0, 0);
  }
  __imp__sub_82ABE180(ctx, base);
}
