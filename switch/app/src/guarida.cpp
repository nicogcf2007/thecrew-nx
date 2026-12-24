// Al entrar o salir de la guarida la IA de los coches sigue recorriendo, en otros hilos, los obstaculos de la malla de navegacion
// mientras el principal ya los esta borrando: a veces lee un objeto liberado y el juego se cierra (fallo del propio juego: segun
// como caigan los hilos). Aqui el obstaculo que ya no existe se salta.
#include <atomic>
#include <cstdint>

#include <rex/cvar.h>
#include <rex/logging.h>

#include "thecrew_init.h"

REXCVAR_DEFINE_BOOL(thecrew_prueba_memoria_mala, false, "The Crew", "Pruebas: lee y escribe una vez en memoria que no existe");

namespace {
constexpr uint32_t kObjetos = 0x83A95E68 + 28;  // tablas manejador -> objeto
constexpr uint32_t kEstados = 0x83BD7808 + 28;
bool Vale(uint32_t p) { return p >= 0x40000000 && (p & 3) == 0; }
uint32_t Busca(uint8_t* base, uint32_t tabla, uint32_t manejador) {
  const uint32_t lista = REX_LOAD_U32(tabla + 8);
  if (!Vale(lista)) return 0;
  const uint32_t primero = REX_LOAD_U32(lista);
  const uint32_t sitio = primero + manejador * 4;
  if (!Vale(primero) || sitio < primero || manejador >= 0x1000000) return 0;
  return REX_LOAD_U32(sitio);
}
uint32_t Salta() {
  static std::atomic<uint32_t> veces{0};
  const uint32_t n = ++veces;
  if (n <= 5 || n % 1000 == 0) REXLOG_INFO("[guarida] obstaculo ya borrado, saltado ({})", n);
  return 0;
}
}  // namespace

// EstaPuesto(manejador, trozo): si ese trozo del objeto cuenta como obstaculo
extern "C" REX_FUNC(sub_83593AF8) {
  if (REXCVAR_GET(thecrew_prueba_memoria_mala)) {
    REXCVAR_SET(thecrew_prueba_memoria_mala, false);
    const uint32_t leido = REX_LOAD_U32(0x018DD620);
    REX_STORE_U32(0x018DD624, 1);
    REXLOG_INFO("[guarida] lectura de memoria que no existe: {:08X}, y el juego sigue", leido);
  }
  const uint32_t trozo = ctx.r4.u32;
  const uint32_t objeto = Busca(base, kObjetos, REX_LOAD_U32(ctx.r3.u32));
  if (!Vale(objeto)) { ctx.r3.u64 = Salta(); return; }
  const uint32_t manejador = REX_LOAD_U32(objeto + 12);
  if (manejador == 0xFFFFFFFF) { ctx.r3.u64 = 1; return; }
  const uint32_t estado = Busca(base, kEstados, manejador);
  if (!Vale(estado)) { ctx.r3.u64 = Salta(); return; }
  if (trozo >= REX_LOAD_U32(estado + 8)) { ctx.r3.u64 = 1; return; }
  const uint32_t mapa = REX_LOAD_U32(estado + 12);
  if (!Vale(mapa)) { ctx.r3.u64 = Salta(); return; }
  ctx.r3.u64 = (REX_LOAD_U32(mapa + (trozo >> 5) * 4) >> (trozo & 31)) & 1;
}
