// the-crew-nx: the automatic exposure of the PC version (Wild Run).
//
// The PC measures how bright each frame is and opens or closes the exposure: whatever the place, the picture ends up with
// about the same brightness. The console keeps one exposure for each time of the day, so beaches, snow and white cities come
// out burnt and without colour, and the woods dark. Measured with pairs of photos of 12 places: the PC's log average goes
// from 0.08 to 0.15 where the console's goes from 0.08 to 0.32.
//
// Every few frames the picture the tone mapping has just drawn is averaged into 32x16 pixels and copied to memory; the CPU
// reads it four frames later (nothing waits for it), undoes the tone curve and moves the exposure of c71 (fh1_color_pc.h)
// towards the right one. It costs one 32x16 draw and a 2 KB copy.

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>

#include <rex/cvar.h>
#include <rex/logging.h>

#include "fh1_color_pc.h"
#include "fh1_dk_base.h"
#include "fh1_dk_compilador.h"
#include "fh1_dk_render.h"
#include "fh1_nativo_xenos.h"

REXCVAR_DEFINE_INT32(thecrew_exposicion, 100, "The Crew",
                     "Exposicion automatica de la version de PC, en %: 0 = una fija para cada hora, como en la 360");

extern std::atomic<float> crew_hora_juego, crew_lluvia_nube;

namespace fh1::nativo {

namespace {

constexpr uint32_t kAncho = 32, kAlto = 16, kBytes = kAncho * kAlto * 4, kEspera = 4;

constexpr const char* kFsMedia = R"(#version 460
layout(binding = 0) uniform sampler2D t_imagen;
layout(location = 0) out vec4 salida;
void main() {
  vec2 lado = vec2(1.0, min(624.0 / float(textureSize(t_imagen, 0).y), 1.0)) / vec2(32.0, 16.0);
  vec3 suma = vec3(0.0);
  for (int i = 0; i < 16; ++i) {
    suma += textureLod(t_imagen, (floor(gl_FragCoord.xy) + (vec2(i & 3, i >> 2) + 0.5) * 0.25) * lado, 0.0).rgb;
  }
  salida = vec4(suma * 0.0625, 1.0);
}
)";

}  // namespace

// The exposure of the frame that is about to be tone mapped, over the fixed one.
float RenderDk::Exposicion() {
  const uint64_t ahora = deko::AhoraNs();
  const float paso = float(double(ahora - exposicion_ns_) / 1e9);
  exposicion_ns_ = ahora;
  // After a while without it (a menu, a loading screen) it starts where it should be.
  const float parte = paso > 1.0f ? 1.0f : 1.0f - std::exp(-paso * 1.8f);
  exposicion_ *= std::pow(exposicion_meta_ / exposicion_, parte);
  return exposicion_;
}

// After the tone mapping, before the rain's drops and the HUD.
void RenderDk::MedirExposicion(const RegistrosCopia& reg) {
  const float fuerza = float(std::clamp(REXCVAR_GET(thecrew_exposicion), 0, 100)) / 100.0f;
  if (fuerza <= 0.0f || exposicion_estado_ == 2 || (reg.rb_copy_control & 0x7)) {
    exposicion_meta_ = 1.0f;
    return;
  }
  const float hora = crew_hora_juego.load(std::memory_order_relaxed);
  if (exposicion_cuadro_) {
    if (fotograma_ < exposicion_cuadro_ + kEspera) {
      return;
    }
    exposicion_cuadro_ = 0;
    dkMemBlockFlushCpuCache(exposicion_bloque_, 0, kBytes);
    const std::array<float, 12> pc = fh1::deko::ColorPcA(hora, crew_lluvia_nube.load(std::memory_order_relaxed));
    exposicion_meta_ = fh1::deko::ExposicionPc(exposicion_cpu_, kAncho * kAlto, pc, exposicion_con_, hora, fuerza);
#if defined(_WIN32)
    if (static uint32_t n = 0; n++ % 64 == 0) {
      REXLOG_INFO("[deko3d] exposure: {:.2f} now, {:.2f} wanted", exposicion_, exposicion_meta_);
    }
#endif
  }
  const uint32_t info = reg.rb_color_info[0];
  const ImagenDk* escena = DestinoColor(info & 0xFFF, (info >> 16) & 0xF, reg.rb_surface_info & 0x3FFF);
  if (!escena || escena->ancho != kAnchoEscena || escena->profundidad || hora < 0.0f) {
    return;
  }
  if (!exposicion_estado_) {
    exposicion_estado_ = 2;
    const deko::Compilador::Resultado fs = compilador_.Compilar(false, kFsMedia);
    if (!fs.ok || !nucleo_.CargarShader(fs_exposicion_, fs.dksh, "exposure") ||
        !CrearImagen(exposicion_imagen_, DkImageType_2D, DkImageFormat_RGBA8_Unorm, kAncho, kAlto, 1, 1,
                     DkImageFlags_UsageRender | DkImageFlags_Usage2DEngine, "exposure")) {
      REXLOG_ERROR("[deko3d] no automatic exposure: {}", fs.log);
      return;
    }
    exposicion_bloque_ = proveedor_.dispositivo().CrearBloque(
        DK_MEMBLOCK_ALIGNMENT, DkMemBlockFlags_CpuCached | DkMemBlockFlags_GpuUncached, "exposure read-back");
    if (!exposicion_bloque_) {
      return;
    }
    exposicion_cpu_ = static_cast<const uint8_t*>(dkMemBlockGetCpuAddr(exposicion_bloque_));
    exposicion_estado_ = 1;
  }
  AsegurarTrabajo();
  const deko::Subida ubo = Reservar(256, DK_UNIFORM_BUF_ALIGNMENT);
  if (!ubo) {
    return;
  }
  HacerBorradoPendiente(*const_cast<ImagenDk*>(escena));
  DkBlendState mezcla;
  dkBlendStateDefaults(&mezcla);
  dkBlendStateSetFactors(&mezcla, DkBlendFactor_One, DkBlendFactor_Zero, DkBlendFactor_One, DkBlendFactor_Zero);
  PasadaLluvia({&exposicion_imagen_, nullptr, nullptr}, 1, &mezcla, 0xFu, &vs_salida_, &fs_exposicion_,
               {escena, escena, escena}, ubo.gpu, 3);
  DkCmdBuf cmd = nucleo_.comandos();
  dkCmdBufBarrier(cmd, DkBarrier_Full, DkInvalidateFlags_Image);
  DkImageView vista;
  dkImageViewDefaults(&vista, &exposicion_imagen_.imagen);
  const DkImageRect rect = {0, 0, 0, kAncho, kAlto, 1};
  const DkCopyBuf destino = {dkMemBlockGetGpuAddr(exposicion_bloque_), kAncho * 4, kBytes};
  dkCmdBufCopyImageToBuffer(cmd, &vista, &rect, &destino, 0);
  exposicion_cuadro_ = fotograma_;
  exposicion_con_ = exposicion_;
}

}  // namespace fh1::nativo
