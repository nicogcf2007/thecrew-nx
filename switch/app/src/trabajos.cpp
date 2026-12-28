// Reparto de los trabajos del juego entre sus hilos ayudantes (CJobScheduler). El juego parte en trocitos casi todo lo que hace cada cuadro (unos
// 1.000 trozos en la ciudad) y su reparto esta hecho para la 360: cada lote despierta a TODOS los ayudantes de su cola, que se pelean por el mismo
// cerrojo; cada trozo son dos eventos del sistema, un cerrojo y dos atomicos; y el que encarga (el hilo principal y el de dibujo) sube y baja su
// prioridad y espera ese cerrojo. En la consola los ayudantes gastaban 23 ms de procesador por cuadro y el hilo de dibujo perdia entre un 2 y un 6 %
// de su tiempo solo en encargar. Aqui el reparto es el mismo (mismas colas, mismo orden, mismos hilos y trozos) con un cerrojo del sistema por
// cola que dura unas instrucciones, y solo se despierta a un ayudante si queda algo para el; ese despierta al siguiente si aun queda mas.
//
// Cola (P): +0 evento "hay lotes", +0x28 lote en curso, +0x78 cuantos hilos, +0x84 cerrar, +0x88 cuantos han cerrado, +0xB0 encargo para cada hilo.
// Lote (B): +0 ordenes (de 16 bytes: tipo, cuantos, donde), +8 evento "acabado", +0x2C orden en curso, +0x34 lo que queda de ella, +0x38 trabajos por
// trozo, +0x40 su cola, +0x44 trozos corriendo, +0x48 quedan ordenes, +0x4C hilos que pueden. Ordenes: 1 trabajos seguidos de 132 bytes, 2 punteros a
// trabajos, 3 esperar a que acabe lo anterior, 4 fin. El +0x28 de la cola se queda a cero: solo lo mira quien suelta un lote, para saber que nadie lo
// tiene. En el +0x49 del lote, que es relleno, va su cola de aqui.
// Lo hacen: 83541270 encargar, 83540860 el bucle del ayudante y 83540698 ayudar con un lote (el que espera tambien trabaja).
#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <mutex>
#include <thread>

#include <rex/cvar.h>
#include <rex/logging.h>
#include <rex/system/xthread.h>
#include <rex/thread.h>

#include "thecrew_init.h"

REXCVAR_DEFINE_BOOL(thecrew_trabajos, true, "The Crew", "Reparto propio de los trabajos entre los hilos ayudantes (false: el del juego)")
    .lifecycle(rex::cvar::Lifecycle::kInitOnly);

extern "C" REX_FUNC(__cuerpo__sub_83541270);  // encarga(cola, lote, trabajos por trozo)
extern "C" REX_FUNC(__cuerpo__sub_83540860);  // bucle(ayudante): +0xD4 cola, +0xD8 su numero, +0xDC su mascara
extern "C" REX_FUNC(__cuerpo__sub_83540698);  // ayuda(lote, numero o -1, mascara)
extern "C" REX_FUNC(__imp__sub_83540ED8);     // prepara(lote, trabajos por trozo): pone la orden de fin y quita el evento
extern "C" REX_FUNC(__imp__sub_83540340);     // encargo para cada hilo(cola, numero)
extern "C" REX_FUNC(__imp__sub_83151300);     // SetEvent(mango)

namespace {
struct Trozo {
  uint32_t lote = 0, tipo = 0, desde = 0, n = 0;
};
struct Ayudante {
  std::condition_variable hay;
  uint32_t mascara = 0;
  bool dormido = false, avisado = false;
};
struct Cola {
  std::atomic<uint32_t> pozo{0};
  std::mutex m;
  std::array<uint32_t, 64> lotes;  // en orden; el primero es el que se reparte
  int n = 0, hilos = 0;
  std::array<Ayudante, 16> ayudantes;
};
using Llave = std::unique_lock<std::mutex>;
Cola g_colas[8];
std::atomic<uint32_t> s_lotes{0}, s_trozos{0}, s_avisos{0}, s_vacios{0}, s_ayudas{0}, s_tarde{0};
std::atomic<int64_t> s_ns_ayudantes{0}, s_ns_espera{0};  // trabajando de verdad
int64_t Ahora() { return std::chrono::steady_clock::now().time_since_epoch() / std::chrono::nanoseconds(1); }

bool Propio() {
  static const bool si = REXCVAR_GET(thecrew_trabajos);
  return si;
}
Cola* ColaDe(uint32_t pozo) {
  for (Cola& c : g_colas) {
    uint32_t p = c.pozo.load(std::memory_order_acquire);
    if (p == pozo || (p == 0 && (c.pozo.compare_exchange_strong(p, pozo) || p == pozo))) return &c;
  }
  return nullptr;
}
// Dentro del cerrojo hay unas pocas instrucciones: antes de dormirse por el, insistir un poco
void Cierra(Llave& l) {
  for (int i = 0; i < 60; ++i) {
    if (l.try_lock()) return;
    rex::thread::SpinPause();
  }
  l.lock();
}

// Todo lo que sigue, con el cerrojo de la cola del lote
int32_t Corriendo(uint8_t* base, uint32_t b) { return int32_t(REX_LOAD_U32(b + 0x44)); }
bool Abierto(uint8_t* base, uint32_t b) { return REX_LOAD_U8(b + 0x48) != 0; }

// Deja la orden en curso en una con trabajos, o cierra el lote si no quedan. Devuelve si hay algo que tomar ahora mismo
bool Avanza(uint8_t* base, uint32_t b) {
  while (Abierto(base, b)) {
    const uint32_t o = REX_LOAD_U32(b + 0x2C), tipo = o ? REX_LOAD_U32(o) : 4;
    if (tipo == 1 || tipo == 2) {
      if (REX_LOAD_U32(b + 0x34) || REX_LOAD_U32(o + 4)) return true;
    } else if (tipo == 3) {
      if (Corriendo(base, b) > 0) return false;
    } else {
      REX_STORE_U8(b + 0x48, 0);
      return false;
    }
    REX_STORE_U32(b + 0x2C, o + 16);
  }
  return false;
}
bool Toma(uint8_t* base, uint32_t b, Trozo& t) {
  if (!Avanza(base, b)) return false;
  const uint32_t o = REX_LOAD_U32(b + 0x2C), total = REX_LOAD_U32(o + 4);
  uint32_t queda = REX_LOAD_U32(b + 0x34);
  if (!queda) queda = total;
  const uint32_t grupo = REX_LOAD_U32(b + 0x38);
  t.lote = b, t.tipo = REX_LOAD_U32(o), t.n = grupo && grupo < queda ? grupo : queda;
  t.desde = REX_LOAD_U32(o + 8) + (total - queda) * (t.tipo == 1 ? 132 : 4);
  REX_STORE_U32(b + 0x34, queda - t.n);
  REX_STORE_U32(b + 0x44, Corriendo(base, b) + 1);
  if (queda == t.n) {
    REX_STORE_U32(b + 0x2C, o + 16);
    Avanza(base, b);
  }
  s_trozos.fetch_add(1, std::memory_order_relaxed);
  return true;
}
// Quita de la cola los lotes ya repartidos: desde que se avisa de que un lote ha acabado, su dueno puede soltarlo o volver a usarlo
void Limpia(uint8_t* base, Cola& c) {
  int k = 0;
  for (int i = 0; i < c.n; ++i) {
    if (Abierto(base, c.lotes[i])) c.lotes[k++] = c.lotes[i];
  }
  c.n = k;
}
// Un trozo menos corriendo. Devuelve el evento que hay que poner si era el ultimo
uint32_t Suelta(uint8_t* base, uint32_t b) {
  const int32_t n = Corriendo(base, b) - 1;
  REX_STORE_U32(b + 0x44, n);
  if (n > 0) return 0;
  Avanza(base, b);  // puede quedar una espera sin nada detras
  return Abierto(base, b) ? 0 : REX_LOAD_U32(b + 8);
}
bool Puede(uint8_t* base, uint32_t b, uint32_t mascara) { return (REX_LOAD_U32(b + 0x4C) & mascara) == mascara; }

// Trozos que se pueden tomar ya del lote
uint32_t Quedan(uint8_t* base, uint32_t b) {
  const uint32_t grupo = std::max(1u, REX_LOAD_U32(b + 0x38));
  uint32_t n = 0, queda = REX_LOAD_U32(b + 0x34);
  for (uint32_t o = REX_LOAD_U32(b + 0x2C); REX_LOAD_U32(o) == 1 || REX_LOAD_U32(o) == 2; o += 16, queda = 0) {
    n += ((queda ? queda : REX_LOAD_U32(o + 4)) + grupo - 1) / grupo;
    if (n >= 16) break;
  }
  return n;
}
// A quien hay que despertar, si a alguien (con el cerrojo; el aviso, despues de soltarlo)
Ayudante* Avisar(uint8_t* base, Cola& c) {
  if (c.n == 0 || !Avanza(base, c.lotes[0])) return nullptr;
  Ayudante* libre = nullptr;
  uint32_t en_camino = 0;
  for (int i = 0; i < c.hilos; ++i) {
    Ayudante& a = c.ayudantes[i];
    if (!a.dormido || !Puede(base, c.lotes[0], a.mascara)) continue;
    if (a.avisado) ++en_camino;
    else if (!libre) libre = &a;
  }
  if (!libre || (en_camino && c.n == 1 && en_camino >= Quedan(base, c.lotes[0]))) return nullptr;
  libre->avisado = true;
  return libre;
}
void Avisa(Ayudante* a) {
  if (!a) return;
  s_avisos.fetch_add(1, std::memory_order_relaxed);
  a->hay.notify_one();
}
void Pon(PPCContext& ctx, uint8_t* base, uint32_t evento) {
  ctx.r3.u64 = evento;
  __imp__sub_83151300(ctx, base);
}
void Corre(PPCContext& ctx, uint8_t* base, const Trozo& t) {
  const uint32_t pila = ctx.r1.u32;
  ctx.r1.u32 = pila - 176;
  REX_STORE_U32(ctx.r1.u32, pila);
  for (uint32_t i = 0; i < t.n; ++i) {
    const uint32_t j = t.tipo == 1 ? t.desde + i * 132 : REX_LOAD_U32(t.desde + i * 4);
    if (!j) continue;
    ctx.r3.u64 = j;
    ctx.r4.u64 = ctx.r1.u32 + 96;
    REX_CALL_INDIRECT_FUNC(REX_LOAD_U32(REX_LOAD_U32(j)));  // deja en +96 la funcion del trabajo
    REX_STORE_U32(ctx.r1.u32 + 92, j + 4);
    ctx.r3.u64 = ctx.r1.u32 + 92;
    REX_CALL_INDIRECT_FUNC(REX_LOAD_U32(ctx.r1.u32 + 96));
  }
  ctx.r1.u32 = pila;
}
// Trabaja en un lote hasta que no le quede nada que repartir. Entra y sale con el cerrojo; devuelve cuantos trozos ha hecho
uint32_t Trabaja(PPCContext& ctx, uint8_t* base, Cola& c, Llave& l, Trozo t, std::atomic<int64_t>& s_ns) {
  const uint32_t b = t.lote;
  for (uint32_t hechos = 1;; ++hechos) {
    Limpia(base, c);
    Ayudante* otro = Avisar(base, c);
    l.unlock();
    Avisa(otro);
    const int64_t t0 = Ahora();
    Corre(ctx, base, t);
    s_ns.fetch_add(Ahora() - t0, std::memory_order_relaxed);
    Cierra(l);
    if (const uint32_t evento = Suelta(base, b)) {
      Limpia(base, c);
      otro = Avisar(base, c);  // si acababa en una espera, el siguiente lote empieza ahora
      l.unlock();
      Avisa(otro);
      Pon(ctx, base, evento);  // desde aqui el lote ya no es nuestro
      Cierra(l);
      return hechos;
    }
    if (!Toma(base, b, t)) return hechos;
  }
}
void Cuenta() {
  static std::atomic<int64_t> desde{0};
  const int64_t a = std::chrono::steady_clock::now().time_since_epoch() / std::chrono::milliseconds(1);
  int64_t d = desde.load(std::memory_order_relaxed);
  if (a - d < 30000 || !desde.compare_exchange_strong(d, a)) return;
  const uint32_t n = s_lotes.exchange(0), t = s_trozos.exchange(0), v = s_avisos.exchange(0), z = s_vacios.exchange(0), y = s_ayudas.exchange(0), r = s_tarde.exchange(0);
  const int64_t w = s_ns_ayudantes.exchange(0), x = s_ns_espera.exchange(0);
  if (d) {
    const double s = (a - d) / 1000.0;
    REXLOG_INFO("[trabajos] por segundo: {:.0f} lotes, {:.0f} trozos ({:.0f} los hace quien espera), {:.0f} avisos a ayudantes, {:.0f} para nada, {:.1f} a destiempo; trabajando, {:.1f} ms los ayudantes y {:.1f} quien espera",
                n / s, t / s, y / s, v / s, z / s, r / s, w / s / 1e6, x / s / 1e6);
  }
}
}  // namespace

extern "C" REX_FUNC(__imp__sub_83541270) {
  Cola* c = Propio() ? ColaDe(ctx.r3.u32) : nullptr;
  if (!c) return __cuerpo__sub_83541270(ctx, base);
  const uint32_t b = ctx.r4.u32;
  ctx.r3.u64 = b;
  ctx.r4.u64 = ctx.r5.u64;
  __imp__sub_83540ED8(ctx, base);
  s_lotes.fetch_add(1, std::memory_order_relaxed);
  Cuenta();
  Llave l(c->m, std::defer_lock);
  Cierra(l);
  REX_STORE_U8(b + 0x49, uint8_t(c - g_colas + 1));
  Avanza(base, b);
  if (!Abierto(base, b)) {  // sin trabajos
    l.unlock();
    return Pon(ctx, base, REX_LOAD_U32(b + 8));
  }
  if (c->n == int(c->lotes.size())) {  // no cabe: lo hace el que lo encarga
    Trozo t;
    if (Toma(base, b, t)) Trabaja(ctx, base, *c, l, t, s_ns_espera);
    return;
  }
  c->lotes[c->n++] = b;
  Ayudante* a = Avisar(base, *c);
  l.unlock();
  Avisa(a);
}

extern "C" REX_FUNC(__imp__sub_83540698) {
  if (!Propio()) return __cuerpo__sub_83540698(ctx, base);
  const uint32_t b = ctx.r3.u32, cual = Abierto(base, b) ? REX_LOAD_U8(b + 0x49) : 0;
  if (cual == 0 || cual > std::size(g_colas)) return;  // ya repartido: solo queda esperar a que acabe
  Cola& c = g_colas[cual - 1];
  Llave l(c.m, std::defer_lock);
  Cierra(l);
  Trozo t;
  if (Toma(base, b, t)) s_ayudas.fetch_add(Trabaja(ctx, base, c, l, t, s_ns_espera), std::memory_order_relaxed);
}

extern "C" REX_FUNC(__imp__sub_83540860) {
  const uint32_t yo = ctx.r3.u32, p = REX_LOAD_U32(yo + 0xD4), numero = REX_LOAD_U32(yo + 0xD8), mascara = REX_LOAD_U32(yo + 0xDC);
  Cola* c = Propio() ? ColaDe(p) : nullptr;
  if (!c) return __cuerpo__sub_83540860(ctx, base);
  Llave l(c->m);
  if (c->hilos == int(c->ayudantes.size())) return;  // no pasa: como mucho son cuatro
  Ayudante& a = c->ayudantes[c->hilos++];
  a.mascara = mascara;
  bool despierto = false, solo = false;  // por un aviso; porque se cumplio el limite
  while (REX_LOAD_U32(p + 0x84) == 0) {
    if (REX_LOAD_U32(p + 0xB0)) {  // un encargo que hace cada hilo una vez; quien lo pide espera a que esten todos
      l.unlock();
      ctx.r3.u64 = p;
      ctx.r4.u64 = numero;
      __imp__sub_83540340(ctx, base);
      std::this_thread::sleep_for(std::chrono::milliseconds(1));
      l.lock();
      continue;
    }
    Trozo t;
    if (c->n > 0 && Puede(base, c->lotes[0], mascara) && Toma(base, c->lotes[0], t)) {
      if (solo) s_tarde.fetch_add(1, std::memory_order_relaxed);
      despierto = solo = false;
      Trabaja(ctx, base, *c, l, t, s_ns_ayudantes);
      continue;
    }
    if (despierto) s_vacios.fetch_add(1, std::memory_order_relaxed);
    a.dormido = true;
    // Con limite por si alguien pone el cierre o el encargo de arriba, que avisan por el evento del juego
    a.hay.wait_for(l, std::chrono::milliseconds(50));
    a.dormido = false;
    despierto = a.avisado;
    solo = !despierto;
    a.avisado = false;
    if (solo) {
      l.unlock();
      rex::system::XThread::CheckTitleTermination();
      l.lock();
    }
  }
  l.unlock();
  auto* cerrados = reinterpret_cast<std::atomic<uint32_t>*>(REX_RAW_ADDR(p + 0x88));
  uint32_t v = cerrados->load();
  while (!cerrados->compare_exchange_weak(v, __builtin_bswap32(__builtin_bswap32(v) + 1))) {
  }
}
// Las llamadas por tabla
extern "C" REX_FUNC(sub_83541270) { __imp__sub_83541270(ctx, base); }
extern "C" REX_FUNC(sub_83540698) { __imp__sub_83540698(ctx, base); }
extern "C" REX_FUNC(sub_83540860) { __imp__sub_83540860(ctx, base); }
