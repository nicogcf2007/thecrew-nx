// deko3d sobre OpenGL 4.6, para ejecutar en el PC el motor grafico de la Switch (switch/motor) y ver sus imagenes sin
// la consola. Solo lo que usa el motor; todo OpenGL va en un hilo propio (EnGl). No busca velocidad ni imitar los fallos del hardware.
#define WIN32_LEAN_AND_MEAN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <cctype>
#include <windows.h>
#undef near
#undef far
#include <GL/gl.h>
#include "glext.h"

#include <deko3d.h>

#include <algorithm>
#include <array>
#include <condition_variable>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <unordered_map>
#include <vector>

#include "dkgl.h"

// ---- Funciones de OpenGL
#define FUNCIONES(X)                                                                                                   \
  X(PFNGLCREATEBUFFERSPROC, glCreateBuffers) X(PFNGLNAMEDBUFFERSTORAGEPROC, glNamedBufferStorage)                      \
  X(PFNGLMAPNAMEDBUFFERRANGEPROC, glMapNamedBufferRange) X(PFNGLNAMEDBUFFERSUBDATAPROC, glNamedBufferSubData)          \
  X(PFNGLDELETEBUFFERSPROC, glDeleteBuffers) X(PFNGLCREATETEXTURESPROC, glCreateTextures)                              \
  X(PFNGLTEXTURESTORAGE2DPROC, glTextureStorage2D) X(PFNGLTEXTURESTORAGE3DPROC, glTextureStorage3D)                    \
  X(PFNGLTEXTURESTORAGE2DMULTISAMPLEPROC, glTextureStorage2DMultisample) X(PFNGLTEXTUREVIEWPROC, glTextureView)        \
  X(PFNGLTEXTUREPARAMETERIPROC, glTextureParameteri) X(PFNGLTEXTUREPARAMETERIVPROC, glTextureParameteriv)              \
  X(PFNGLTEXTURESUBIMAGE2DPROC, glTextureSubImage2D) X(PFNGLTEXTURESUBIMAGE3DPROC, glTextureSubImage3D)                \
  X(PFNGLCOMPRESSEDTEXTURESUBIMAGE2DPROC, glCompressedTextureSubImage2D)                                               \
  X(PFNGLCOMPRESSEDTEXTURESUBIMAGE3DPROC, glCompressedTextureSubImage3D)                                               \
  X(PFNGLGETTEXTURESUBIMAGEPROC, glGetTextureSubImage) X(PFNGLACTIVETEXTUREPROC, glActiveTexture) X(PFNGLBINDTEXTUREUNITPROC, glBindTextureUnit)                  \
  X(PFNGLCREATESAMPLERSPROC, glCreateSamplers) X(PFNGLSAMPLERPARAMETERIPROC, glSamplerParameteri)                      \
  X(PFNGLSAMPLERPARAMETERFPROC, glSamplerParameterf) X(PFNGLSAMPLERPARAMETERFVPROC, glSamplerParameterfv)              \
  X(PFNGLBINDSAMPLERPROC, glBindSampler) X(PFNGLCREATEFRAMEBUFFERSPROC, glCreateFramebuffers)                          \
  X(PFNGLNAMEDFRAMEBUFFERTEXTUREPROC, glNamedFramebufferTexture)                                                       \
  X(PFNGLNAMEDFRAMEBUFFERTEXTURELAYERPROC, glNamedFramebufferTextureLayer)                                             \
  X(PFNGLNAMEDFRAMEBUFFERDRAWBUFFERSPROC, glNamedFramebufferDrawBuffers)                                               \
  X(PFNGLCHECKNAMEDFRAMEBUFFERSTATUSPROC, glCheckNamedFramebufferStatus)                                               \
  X(PFNGLBLITNAMEDFRAMEBUFFERPROC, glBlitNamedFramebuffer) X(PFNGLBINDFRAMEBUFFERPROC, glBindFramebuffer)              \
  X(PFNGLCREATESHADERPROGRAMVPROC, glCreateShaderProgramv)                                                             \
  X(PFNGLGETPROGRAMIVPROC, glGetProgramiv) X(PFNGLGETPROGRAMINFOLOGPROC, glGetProgramInfoLog)                          \
  X(PFNGLCREATESHADERPROC, glCreateShader) X(PFNGLCREATEPROGRAMPROC, glCreateProgram) X(PFNGLSHADERSOURCEPROC, glShaderSource) \
  X(PFNGLCOMPILESHADERPROC, glCompileShader) X(PFNGLPROGRAMPARAMETERIPROC, glProgramParameteri) X(PFNGLATTACHSHADERPROC, glAttachShader) \
  X(PFNGLTRANSFORMFEEDBACKVARYINGSPROC, glTransformFeedbackVaryings) X(PFNGLLINKPROGRAMPROC, glLinkProgram) \
  X(PFNGLBEGINTRANSFORMFEEDBACKPROC, glBeginTransformFeedback) X(PFNGLENDTRANSFORMFEEDBACKPROC, glEndTransformFeedback) \
  X(PFNGLUNMAPNAMEDBUFFERPROC, glUnmapNamedBuffer) X(PFNGLBINDBUFFERBASEPROC, glBindBufferBase) \
  X(PFNGLCREATEPROGRAMPIPELINESPROC, glCreateProgramPipelines) X(PFNGLUSEPROGRAMSTAGESPROC, glUseProgramStages)        \
  X(PFNGLBINDPROGRAMPIPELINEPROC, glBindProgramPipeline) X(PFNGLBINDBUFFERRANGEPROC, glBindBufferRange)                \
  X(PFNGLBINDBUFFERPROC, glBindBuffer) X(PFNGLCREATEVERTEXARRAYSPROC, glCreateVertexArrays)                            \
  X(PFNGLBINDVERTEXARRAYPROC, glBindVertexArray) X(PFNGLENABLEVERTEXATTRIBARRAYPROC, glEnableVertexAttribArray)        \
  X(PFNGLDISABLEVERTEXATTRIBARRAYPROC, glDisableVertexAttribArray) X(PFNGLVERTEXATTRIB4FPROC, glVertexAttrib4f)        \
  X(PFNGLVERTEXATTRIBFORMATPROC, glVertexAttribFormat) X(PFNGLVERTEXATTRIBIFORMATPROC, glVertexAttribIFormat)          \
  X(PFNGLVERTEXATTRIBBINDINGPROC, glVertexAttribBinding) X(PFNGLBINDVERTEXBUFFERPROC, glBindVertexBuffer)              \
  X(PFNGLVERTEXBINDINGDIVISORPROC, glVertexBindingDivisor) X(PFNGLCOLORMASKIPROC, glColorMaski)                        \
  X(PFNGLENABLEIPROC, glEnablei) X(PFNGLDISABLEIPROC, glDisablei)                                                      \
  X(PFNGLBLENDFUNCSEPARATEIPROC, glBlendFuncSeparatei) X(PFNGLBLENDEQUATIONSEPARATEIPROC, glBlendEquationSeparatei)    \
  X(PFNGLBLENDCOLORPROC, glBlendColor) X(PFNGLSTENCILFUNCSEPARATEPROC, glStencilFuncSeparate)                          \
  X(PFNGLSTENCILOPSEPARATEPROC, glStencilOpSeparate) X(PFNGLSTENCILMASKSEPARATEPROC, glStencilMaskSeparate)            \
  X(PFNGLVIEWPORTINDEXEDFPROC, glViewportIndexedf) X(PFNGLDEPTHRANGEINDEXEDPROC, glDepthRangeIndexed)                  \
  X(PFNGLCLIPCONTROLPROC, glClipControl) X(PFNGLPOLYGONOFFSETCLAMPPROC, glPolygonOffsetClamp)                          \
  X(PFNGLCLEARBUFFERFVPROC, glClearBufferfv) X(PFNGLCLEARBUFFERIVPROC, glClearBufferiv)                                \
  X(PFNGLCLEARBUFFERFIPROC, glClearBufferfi) X(PFNGLPRIMITIVERESTARTINDEXPROC, glPrimitiveRestartIndex)                \
  X(PFNGLDRAWARRAYSINSTANCEDBASEINSTANCEPROC, glDrawArraysInstancedBaseInstance)                                       \
  X(PFNGLDRAWELEMENTSINSTANCEDBASEVERTEXBASEINSTANCEPROC, glDrawElementsInstancedBaseVertexBaseInstance)               \
  X(PFNGLTEXTUREBARRIERPROC, glTextureBarrier)                                                                         \
  X(PFNGLCOPYIMAGESUBDATAPROC, glCopyImageSubData) X(PFNGLGENQUERIESPROC, glGenQueries)                                \
  X(PFNGLBEGINQUERYPROC, glBeginQuery) X(PFNGLENDQUERYPROC, glEndQuery)                                                \
  X(PFNGLGETQUERYOBJECTUI64VPROC, glGetQueryObjectui64v) X(PFNGLDEBUGMESSAGECALLBACKPROC, glDebugMessageCallback)      \
  X(PFNGLCOPYNAMEDBUFFERSUBDATAPROC, glCopyNamedBufferSubData) X(PFNGLDELETEFRAMEBUFFERSPROC, glDeleteFramebuffers)
#define DECLARAR(T, n) static T n;
FUNCIONES(DECLARAR)

#ifndef GL_COMPRESSED_SRGB_S3TC_DXT1_EXT
#define GL_COMPRESSED_SRGB_S3TC_DXT1_EXT 0x8C4C
#define GL_COMPRESSED_SRGB_ALPHA_S3TC_DXT1_EXT 0x8C4D
#define GL_COMPRESSED_SRGB_ALPHA_S3TC_DXT3_EXT 0x8C4E
#define GL_COMPRESSED_SRGB_ALPHA_S3TC_DXT5_EXT 0x8C4F
#endif
namespace dkgl {
int g_errores = 0;
std::string g_carpeta = ".";
std::function<void(uint32_t)> g_tras_dibujo;
uint32_t g_juego = 0;
bool g_medir = false;
}  // namespace dkgl
using dkgl::g_errores;

static FILE* Reg() {
  static FILE* f = std::fopen((dkgl::g_carpeta + "/opengl.txt").c_str(), "w");
  return f ? f : stderr;
}
#define REG(...) (std::fprintf(Reg(), __VA_ARGS__), std::fputc('\n', Reg()), std::fflush(Reg()))

static uint32_t g_dibujo = 0;  // numero de dibujo dentro de la ejecucion, para los mensajes
static std::map<std::string, int> g_vistos;

static void APIENTRY Mensaje(GLenum, GLenum tipo, GLuint, GLenum gravedad, GLsizei, const GLchar* texto, const void*) {
  if (tipo != GL_DEBUG_TYPE_ERROR && tipo != GL_DEBUG_TYPE_UNDEFINED_BEHAVIOR && gravedad != GL_DEBUG_SEVERITY_HIGH) return;
  ++g_errores;
  if (g_vistos[texto]++ < 3) REG("GL %s (dibujo %u): %s", tipo == GL_DEBUG_TYPE_ERROR ? "ERROR" : "aviso", g_dibujo, texto);
}

// ---- Dispositivo y memoria
using Orden = std::function<void()>;
using Lista = std::vector<Orden>;
namespace dk::detail {
struct Device { HWND ventana; HDC dc; HGLRC gl; };
struct MemBlock { uint32_t bytes, flags; uint8_t* cpu; uint64_t gpu; GLuint buf; };
struct CmdBuf { Lista* lista = nullptr; std::vector<Lista*> hechas; };
struct Queue { int x; };
struct Swapchain { int n, i; HWND ventana; HDC dc; std::vector<DkImage> imagenes; };
}  // namespace dk::detail
using namespace dk::detail;

// ---- El hilo de OpenGL: los demas le pasan el trabajo y esperan a que acabe
struct Encargo { const std::function<void()>* f; bool hecho; };
static std::mutex g_mx;
static std::condition_variable g_hay, g_fin;
static std::deque<Encargo*> g_encargos;
static DWORD g_hilo_gl = 0;
static void HiloGl() {
  std::unique_lock<std::mutex> l(g_mx);
  for (;;) {
    g_hay.wait(l, [] { return !g_encargos.empty(); });
    Encargo* e = g_encargos.front();
    g_encargos.pop_front();
    l.unlock();
    (*e->f)();
    l.lock();
    e->hecho = true;
    g_fin.notify_all();
  }
}
static void EnGl(const std::function<void()>& f) {
  if (GetCurrentThreadId() == g_hilo_gl) return f();
  std::unique_lock<std::mutex> l(g_mx);
  if (!g_hilo_gl) {
    std::thread h(HiloGl);
    g_hilo_gl = GetThreadId(h.native_handle());
    h.detach();
  }
  Encargo e{&f, false};
  g_encargos.push_back(&e);
  g_hay.notify_one();
  g_fin.wait(l, [&] { return e.hecho; });
}

static std::map<uint64_t, MemBlock*> g_bloques;  // por direccion de GPU; solo el hilo de OpenGL
static uint64_t g_siguiente = 0x1000000000ull;

static MemBlock* BloqueDe(uint64_t dir, uint32_t& off) {
  auto it = g_bloques.upper_bound(dir);
  if (it == g_bloques.begin()) return nullptr;
  MemBlock* b = std::prev(it)->second;
  if (dir - b->gpu >= b->bytes) return nullptr;
  off = uint32_t(dir - b->gpu);
  return b;
}
static void AsegurarBuffer(MemBlock* b) {
  if (b->buf) return;
  glCreateBuffers(1, &b->buf);
  const GLbitfield f = GL_MAP_READ_BIT | GL_MAP_WRITE_BIT | GL_MAP_PERSISTENT_BIT | GL_MAP_COHERENT_BIT;
  glNamedBufferStorage(b->buf, b->bytes, nullptr, f | GL_DYNAMIC_STORAGE_BIT | GL_CLIENT_STORAGE_BIT);
  b->cpu = static_cast<uint8_t*>(glMapNamedBufferRange(b->buf, 0, b->bytes, f));
  if (!b->cpu) {
    REG("no se pudo asignar un bloque de %u bytes", b->bytes);
    std::abort();
  }
}

static GLuint g_vao, g_tuberia;
static void EnterrarDebajo(MemBlock* b, uint64_t desde, uint64_t hasta);
static Device* g_disp = nullptr;

extern "C" {
static void CrearDispositivo(Device* d) {
  d->ventana = CreateWindowA("STATIC", "dkgl", WS_POPUP, 0, 0, 16, 16, nullptr, nullptr, GetModuleHandleA(nullptr), nullptr);
  d->dc = GetDC(d->ventana);
  PIXELFORMATDESCRIPTOR p{sizeof(p), 1, PFD_DRAW_TO_WINDOW | PFD_SUPPORT_OPENGL | PFD_DOUBLEBUFFER, PFD_TYPE_RGBA, 32};  // sin doble bufer la ventana sale negra
  SetPixelFormat(d->dc, ChoosePixelFormat(d->dc, &p), &p);
  HGLRC viejo = wglCreateContext(d->dc);
  wglMakeCurrent(d->dc, viejo);
  using Crear = HGLRC(WINAPI*)(HDC, HGLRC, const int*);
  auto crear = reinterpret_cast<Crear>(wglGetProcAddress("wglCreateContextAttribsARB"));
  const int a[] = {0x2091, 4, 0x2092, 6, 0x9126, 2 /*compat*/, 0x2094, 1 /*debug*/, 0};
  d->gl = crear ? crear(d->dc, nullptr, a) : nullptr;
  if (!d->gl) {
    REG("sin contexto OpenGL 4.6 de compatibilidad");
    std::abort();
  }
  wglMakeCurrent(d->dc, d->gl);
#define CARGAR(T, n)                                    \
  n = reinterpret_cast<T>(wglGetProcAddress(#n));       \
  if (!n) REG("falta %s", #n);
  FUNCIONES(CARGAR)
  REG("%s | %s", (const char*)glGetString(GL_RENDERER), (const char*)glGetString(GL_VERSION));
  glEnable(GL_DEBUG_OUTPUT);
  glEnable(GL_DEBUG_OUTPUT_SYNCHRONOUS);
  glDebugMessageCallback(Mensaje, nullptr);
  glCreateVertexArrays(1, &g_vao);
  glBindVertexArray(g_vao);
  glCreateProgramPipelines(1, &g_tuberia);
  glBindProgramPipeline(g_tuberia);
  glEnable(GL_SCISSOR_TEST);
  glEnable(GL_PROGRAM_POINT_SIZE);
  glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
  glPixelStorei(GL_PACK_ALIGNMENT, 1);
  g_disp = d;
}
DkDevice dkDeviceCreate(DkDeviceMaker const*) {
  auto* d = new Device;
  EnGl([=] { CrearDispositivo(d); });
  return d;
}
void dkDeviceDestroy(DkDevice d) {
  EnGl([] { wglMakeCurrent(nullptr, nullptr); });
  delete d;
}

DkMemBlock dkMemBlockCreate(DkMemBlockMaker const* m) {
  auto* b = new MemBlock{m->size, m->flags, nullptr, 0, 0};
  EnGl([=] {
    b->gpu = g_siguiente;
    g_siguiente += (uint64_t(b->bytes) + 0x1FFFF) & ~uint64_t(0xFFFF);
    g_bloques[b->gpu] = b;
    if (!(b->flags & DkMemBlockFlags_Image)) AsegurarBuffer(b);
  });
  return b;
}
void dkMemBlockDestroy(DkMemBlock b) {
  if (!b) return;
  EnGl([=] {
    glFinish();
    if (b->buf) glDeleteBuffers(1, &b->buf);
    EnterrarDebajo(b, 0, ~0ull);
    g_bloques.erase(b->gpu);
    delete b;
  });
}
void* dkMemBlockGetCpuAddr(DkMemBlock b) { return b->cpu; }
DkGpuAddr dkMemBlockGetGpuAddr(DkMemBlock b) { return b->gpu; }
uint32_t dkMemBlockGetSize(DkMemBlock b) { return b->bytes; }
DkResult dkMemBlockFlushCpuCache(DkMemBlock, uint32_t, uint32_t) { return DkResult_Success; }
}

// ---- Formatos e imagenes
struct Formato {
  GLenum interno, fmt, tipo;
  uint8_t bytes, bloque;
};
static Formato FormatoGl(uint32_t f) {
  switch (f) {
    case DkImageFormat_R8_Unorm: return {GL_R8, GL_RED, GL_UNSIGNED_BYTE, 1, 1};
    case DkImageFormat_R8_Snorm: return {GL_R8_SNORM, GL_RED, GL_BYTE, 1, 1};
    case DkImageFormat_R8_Uint: return {GL_R8UI, GL_RED_INTEGER, GL_UNSIGNED_BYTE, 1, 1};
    case DkImageFormat_R16_Float: return {GL_R16F, GL_RED, GL_HALF_FLOAT, 2, 1};
    case DkImageFormat_R16_Unorm: return {GL_R16, GL_RED, GL_UNSIGNED_SHORT, 2, 1};
    case DkImageFormat_R16_Snorm: return {GL_R16_SNORM, GL_RED, GL_SHORT, 2, 1};
    case DkImageFormat_R32_Float: return {GL_R32F, GL_RED, GL_FLOAT, 4, 1};
    case DkImageFormat_R32_Uint: return {GL_R32UI, GL_RED_INTEGER, GL_UNSIGNED_INT, 4, 1};
    case DkImageFormat_RG8_Unorm: return {GL_RG8, GL_RG, GL_UNSIGNED_BYTE, 2, 1};
    case DkImageFormat_RG8_Snorm: return {GL_RG8_SNORM, GL_RG, GL_BYTE, 2, 1};
    case DkImageFormat_RG16_Float: return {GL_RG16F, GL_RG, GL_HALF_FLOAT, 4, 1};
    case DkImageFormat_RG16_Unorm: return {GL_RG16, GL_RG, GL_UNSIGNED_SHORT, 4, 1};
    case DkImageFormat_RG16_Snorm: return {GL_RG16_SNORM, GL_RG, GL_SHORT, 4, 1};
    case DkImageFormat_RG32_Float: return {GL_RG32F, GL_RG, GL_FLOAT, 8, 1};
    case DkImageFormat_RGBA8_Unorm:
    case DkImageFormat_RGBX8_Unorm: return {GL_RGBA8, GL_RGBA, GL_UNSIGNED_BYTE, 4, 1};
    case DkImageFormat_RGBA8_Unorm_sRGB: return {GL_SRGB8_ALPHA8, GL_RGBA, GL_UNSIGNED_BYTE, 4, 1};
    case DkImageFormat_RGBA8_Snorm: return {GL_RGBA8_SNORM, GL_RGBA, GL_BYTE, 4, 1};
    case DkImageFormat_RGBA8_Uint: return {GL_RGBA8UI, GL_RGBA_INTEGER, GL_UNSIGNED_BYTE, 4, 1};
    case DkImageFormat_BGRA8_Unorm:
    case DkImageFormat_BGRX8_Unorm: return {GL_RGBA8, GL_BGRA, GL_UNSIGNED_BYTE, 4, 1};
    case DkImageFormat_RGBA16_Float: return {GL_RGBA16F, GL_RGBA, GL_HALF_FLOAT, 8, 1};
    case DkImageFormat_RGBA16_Unorm: return {GL_RGBA16, GL_RGBA, GL_UNSIGNED_SHORT, 8, 1};
    case DkImageFormat_RGBA16_Snorm: return {GL_RGBA16_SNORM, GL_RGBA, GL_SHORT, 8, 1};
    case DkImageFormat_RGBA32_Float: return {GL_RGBA32F, GL_RGBA, GL_FLOAT, 16, 1};
    case DkImageFormat_Z16: return {GL_DEPTH_COMPONENT16, GL_DEPTH_COMPONENT, GL_UNSIGNED_SHORT, 2, 1};
    case DkImageFormat_Z24X8: return {GL_DEPTH_COMPONENT24, GL_DEPTH_COMPONENT, GL_UNSIGNED_INT, 4, 1};
    case DkImageFormat_ZF32: return {GL_DEPTH_COMPONENT32F, GL_DEPTH_COMPONENT, GL_FLOAT, 4, 1};
    case DkImageFormat_Z24S8: return {GL_DEPTH24_STENCIL8, GL_DEPTH_STENCIL, GL_UNSIGNED_INT_24_8, 4, 1};
    case DkImageFormat_ZF32_X24S8:
      return {GL_DEPTH32F_STENCIL8, GL_DEPTH_STENCIL, GL_FLOAT_32_UNSIGNED_INT_24_8_REV, 8, 1};
    case DkImageFormat_RGBA4_Unorm: return {GL_RGBA4, GL_RGBA, GL_UNSIGNED_SHORT_4_4_4_4_REV, 2, 1};
    case DkImageFormat_RGB5A1_Unorm: return {GL_RGB5_A1, GL_RGBA, GL_UNSIGNED_SHORT_1_5_5_5_REV, 2, 1};
    case DkImageFormat_BGR5A1_Unorm: return {GL_RGB5_A1, GL_BGRA, GL_UNSIGNED_SHORT_1_5_5_5_REV, 2, 1};
    case DkImageFormat_RGB565_Unorm: return {GL_RGB565, GL_RGB, GL_UNSIGNED_SHORT_5_6_5_REV, 2, 1};
    case DkImageFormat_BGR565_Unorm: return {GL_RGB565, GL_RGB, GL_UNSIGNED_SHORT_5_6_5, 2, 1};
    case DkImageFormat_RGB10A2_Unorm: return {GL_RGB10_A2, GL_RGBA, GL_UNSIGNED_INT_2_10_10_10_REV, 4, 1};
    case DkImageFormat_RG11B10_Float: return {GL_R11F_G11F_B10F, GL_RGB, GL_UNSIGNED_INT_10F_11F_11F_REV, 4, 1};
    case DkImageFormat_RGB_BC1: return {GL_COMPRESSED_RGB_S3TC_DXT1_EXT, 0, 0, 8, 4};
    case DkImageFormat_RGBA_BC1: return {GL_COMPRESSED_RGBA_S3TC_DXT1_EXT, 0, 0, 8, 4};
    case DkImageFormat_RGBA_BC2: return {GL_COMPRESSED_RGBA_S3TC_DXT3_EXT, 0, 0, 16, 4};
    case DkImageFormat_RGBA_BC3: return {GL_COMPRESSED_RGBA_S3TC_DXT5_EXT, 0, 0, 16, 4};
    case DkImageFormat_RGB_BC1_sRGB: return {GL_COMPRESSED_SRGB_S3TC_DXT1_EXT, 0, 0, 8, 4};
    case DkImageFormat_RGBA_BC1_sRGB: return {GL_COMPRESSED_SRGB_ALPHA_S3TC_DXT1_EXT, 0, 0, 8, 4};
    case DkImageFormat_RGBA_BC2_sRGB: return {GL_COMPRESSED_SRGB_ALPHA_S3TC_DXT3_EXT, 0, 0, 16, 4};
    case DkImageFormat_RGBA_BC3_sRGB: return {GL_COMPRESSED_SRGB_ALPHA_S3TC_DXT5_EXT, 0, 0, 16, 4};
    case DkImageFormat_R_BC4_Snorm: return {GL_COMPRESSED_SIGNED_RED_RGTC1, 0, 0, 8, 4};
    case DkImageFormat_RG_BC5_Snorm: return {GL_COMPRESSED_SIGNED_RG_RGTC2, 0, 0, 16, 4};
    case DkImageFormat_R_BC4_Unorm: return {GL_COMPRESSED_RED_RGTC1, 0, 0, 8, 4};
    case DkImageFormat_RG_BC5_Unorm: return {GL_COMPRESSED_RG_RGTC2, 0, 0, 16, 4};
    default: {
      static std::map<uint32_t, int> avisado;
      if (!avisado[f]++) REG("formato de imagen %u sin traducir", f);
      return {GL_RGBA8, GL_RGBA, GL_UNSIGNED_BYTE, 4, 1};
    }
  }
}
struct Disposicion {
  uint32_t tipo, flags, formato, ms, w, h, d, mips;
  uint64_t bytes;
};
struct Imagen {
  Disposicion d;
  MemBlock* mem;
  uint32_t offset;
  GLuint tex;
  GLenum destino;
};
static_assert(sizeof(Imagen) <= sizeof(DkImage) && sizeof(Disposicion) <= sizeof(DkImageLayout));
static const Imagen& Im(DkImage const* i) { return *reinterpret_cast<const Imagen*>(i); }

static std::map<MemBlock*, std::map<uint64_t, std::pair<GLuint, Disposicion>>> g_vivas;  // las texturas de cada bloque
static GLenum DestinoGl(uint32_t t) {
  switch (t) {
    case DkImageType_3D: return GL_TEXTURE_3D;
    case DkImageType_2DArray: return GL_TEXTURE_2D_ARRAY;
    case DkImageType_2DMS: return GL_TEXTURE_2D_MULTISAMPLE;
    case DkImageType_Cubemap: return GL_TEXTURE_CUBE_MAP;
    case DkImageType_CubemapArray: return GL_TEXTURE_CUBE_MAP_ARRAY;
    default: return GL_TEXTURE_2D;
  }
}

extern "C" {
void dkImageLayoutInitialize(DkImageLayout* o, DkImageLayoutMaker const* m) {
  auto& d = *reinterpret_cast<Disposicion*>(o);
  d = {uint32_t(m->type), m->flags, uint32_t(m->format), uint32_t(m->msMode), m->dimensions[0],
       std::max(1u, m->dimensions[1]), std::max(1u, m->dimensions[2]), std::max(1u, m->mipLevels), 0};
  const Formato f = FormatoGl(d.formato);
  for (uint32_t n = 0; n < d.mips; ++n) {
    const uint64_t w = std::max(1u, d.w >> n), h = std::max(1u, d.h >> n);
    const uint64_t p = d.tipo == DkImageType_3D ? std::max(1u, d.d >> n) : 1;
    d.bytes += ((((w + f.bloque - 1) / f.bloque) * f.bytes + 63) & ~63ull) * ((h + f.bloque - 1) / f.bloque) * p;
  }
  if (d.tipo == DkImageType_Cubemap) d.bytes *= 6;
  else if (d.tipo != DkImageType_3D) d.bytes *= d.d;
  d.bytes = ((d.bytes << d.ms) + 511) & ~511ull;
}
uint64_t dkImageLayoutGetSize(DkImageLayout const* o) { return reinterpret_cast<const Disposicion*>(o)->bytes; }
uint32_t dkImageLayoutGetAlignment(DkImageLayout const*) { return 512; }
void dkImageInitialize(DkImage* o, DkImageLayout const* l, DkMemBlock mem, uint32_t offset) {
  Imagen i{};
  i.d = *reinterpret_cast<const Disposicion*>(l);
  i.mem = mem;
  i.offset = offset;
  i.destino = DestinoGl(i.d.tipo);
  const Formato f = FormatoGl(i.d.formato);
  EnGl([&] {
  auto& v = g_vivas[mem];
  if (auto it = v.find(offset); it != v.end() && !std::memcmp(&it->second.second, &i.d, sizeof(i.d))) {
    i.tex = it->second.first;  // la misma imagen en el mismo sitio
    return;
  }
  EnterrarDebajo(mem, offset, offset + i.d.bytes);
  glCreateTextures(i.destino, 1, &i.tex);
  v[offset] = {i.tex, i.d};
  if (i.destino == GL_TEXTURE_2D_MULTISAMPLE)
    glTextureStorage2DMultisample(i.tex, 1 << i.d.ms, f.interno, i.d.w, i.d.h, GL_TRUE);
  else if (i.destino == GL_TEXTURE_2D || i.destino == GL_TEXTURE_CUBE_MAP)
    glTextureStorage2D(i.tex, i.d.mips, f.interno, i.d.w, i.d.h);
  else
    glTextureStorage3D(i.tex, i.d.mips, f.interno, i.d.w, i.d.h, i.d.d);
  });
  std::memcpy(o, &i, sizeof(i));
}
DkGpuAddr dkImageGetGpuAddr(DkImage const* o) { return Im(o).mem->gpu + Im(o).offset; }
}

// Una vista: textura propia con su formato, orden de canales, capas y niveles
struct Vista {
  GLuint tex;
  GLenum destino;
};
static std::vector<GLuint> g_enteras;  // vistas de plantilla: en OpenGL solo se leen con filtro al mas cercano
using ClaveVista = std::array<uint32_t, 12>;
static std::map<ClaveVista, Vista> g_vistas;
static std::map<std::vector<uint32_t>, GLuint> g_marcos;
static std::recursive_mutex g_mv;  // g_vistas
// Profundidad escrita como color (crew_z_como_color): OpenGL no deja dar otro formato a una imagen Z24S8. Se dibuja en una
// RGBA8 aparte que empieza con sus mismos bytes y se devuelve en la barrera siguiente. Lento, pero solo es para probar
static std::map<GLuint, GLuint> g_sombras;  // de cada Z24S8, su RGBA8
static Imagen g_alias{};                    // la que se esta escribiendo
static void PasarAlias(const Imagen& i, bool a_color) {
  static std::vector<uint32_t> w;
  w.resize(size_t(i.d.w) * i.d.h);
  const GLuint sombra = g_sombras[i.tex];
  const GLsizei n = GLsizei(w.size() * 4);
  glBindBuffer(GL_PIXEL_PACK_BUFFER, 0);
  glBindBuffer(GL_PIXEL_UNPACK_BUFFER, 0);
  glPixelStorei(GL_PACK_ROW_LENGTH, 0);
  glPixelStorei(GL_UNPACK_ROW_LENGTH, 0);
  if (a_color) {
    glGetTextureSubImage(i.tex, 0, 0, 0, 0, i.d.w, i.d.h, 1, GL_DEPTH_STENCIL, GL_UNSIGNED_INT_24_8, n, w.data());
    for (uint32_t& x : w) x = (x >> 8) | (x << 24);
    glTextureSubImage2D(sombra, 0, 0, 0, i.d.w, i.d.h, GL_RGBA, GL_UNSIGNED_BYTE, w.data());
  } else {
    glGetTextureSubImage(sombra, 0, 0, 0, 0, i.d.w, i.d.h, 1, GL_RGBA, GL_UNSIGNED_BYTE, n, w.data());
    for (uint32_t& x : w) x = (x << 8) | (x >> 24);
    glTextureSubImage2D(i.tex, 0, 0, 0, i.d.w, i.d.h, GL_DEPTH_STENCIL, GL_UNSIGNED_INT_24_8, w.data());
  }
}
static bool EsAlias(const Imagen& i, uint32_t formato) {
  return i.d.formato == DkImageFormat_Z24S8 && formato == DkImageFormat_RGBA8_Unorm;
}
static void DevolverAlias() {
  if (g_alias.tex) PasarAlias(g_alias, false);
}

// Una imagen nueva ocupa la memoria de otras: esas ya no existen (deko3d no destruye imagenes)
static void EnterrarDebajo(MemBlock* b, uint64_t desde, uint64_t hasta) {
  const auto suyas = g_vivas.find(b);
  if (suyas == g_vivas.end()) return;
  std::lock_guard<std::recursive_mutex> l(g_mv);
  for (auto it = suyas->second.begin(); it != suyas->second.end();) {
    if (it->first >= hasta || it->first + it->second.second.bytes <= desde) {
      ++it;
      continue;
    }
    std::vector<GLuint> fuera{it->second.first};
    if (const auto z = g_sombras.find(it->second.first); z != g_sombras.end()) {
      fuera.push_back(z->second);
      if (g_alias.tex == z->first) g_alias = {};
      g_sombras.erase(z);
    }
    for (auto v = g_vistas.lower_bound(ClaveVista{it->second.first}); v != g_vistas.end() && v->first[0] == it->second.first;) {
      fuera.push_back(v->second.tex);
      v = g_vistas.erase(v);
    }
    for (auto m = g_marcos.begin(); m != g_marcos.end();) {
      bool suyo = false;
      for (size_t k = 0; k < m->first.size(); k += m->first[k] == ~0u ? 1 : 3)
        suyo |= m->first[k] && m->first[k] != ~0u && std::find(fuera.begin(), fuera.end(), m->first[k]) != fuera.end();
      if (suyo) glDeleteFramebuffers(1, &m->second);
      m = suyo ? g_marcos.erase(m) : std::next(m);
    }
    std::erase_if(g_enteras, [&](GLuint t) { return std::find(fuera.begin(), fuera.end(), t) != fuera.end(); });
    glDeleteTextures(GLsizei(fuera.size()), fuera.data());
    it = suyas->second.erase(it);
  }
  if (hasta == ~0ull) g_vivas.erase(b);
}
static Vista VistaDe(const DkImageView& v) {
  const Imagen& i = Im(v.pImage);
  const uint32_t tipo = v.type ? uint32_t(v.type) : i.d.tipo, formato = v.format ? uint32_t(v.format) : i.d.formato;
  const ClaveVista k{i.tex, tipo, formato, uint32_t(v.swizzle[0]), uint32_t(v.swizzle[1]), uint32_t(v.swizzle[2]),
                uint32_t(v.swizzle[3]), uint32_t(v.dsSource), v.layerOffset, v.layerCount, v.mipLevelOffset, v.mipLevelCount};
  std::unique_lock<std::recursive_mutex> l(g_mv);
  if (auto it = g_vistas.find(k); it != g_vistas.end()) return it->second;
  Vista r{0, DestinoGl(tipo)};
  if (GetCurrentThreadId() != g_hilo_gl) {
    l.unlock();
    EnGl([&] { r = VistaDe(v); });
    return r;
  }
  const uint32_t capas_im = i.d.tipo == DkImageType_Cubemap ? 6 : i.d.tipo == DkImageType_3D ? 1 : i.d.d;
  const uint32_t capas = v.layerCount                     ? v.layerCount
                         : tipo == DkImageType_Cubemap    ? 6
                         : tipo == DkImageType_2D || tipo == DkImageType_3D || tipo == DkImageType_2DMS ? 1
                                                          : capas_im - v.layerOffset;
  const uint32_t niveles = v.mipLevelCount ? v.mipLevelCount : i.d.mips - v.mipLevelOffset;
  glGenTextures(1, &r.tex);
  glTextureView(r.tex, r.destino, i.tex, FormatoGl(formato).interno, v.mipLevelOffset, niveles, v.layerOffset, capas);
  GLint s[4];
  for (int c = 0; c < 4; ++c) {
    static const GLint t[8] = {GL_ZERO, GL_ONE, GL_RED, GL_GREEN, GL_BLUE, GL_ALPHA, GL_ZERO, GL_ZERO};
    s[c] = t[uint32_t(v.swizzle[c]) & 7];
  }
  if (FormatoGl(formato).fmt == GL_DEPTH_STENCIL)
    glTextureParameteri(r.tex, GL_DEPTH_STENCIL_TEXTURE_MODE,
                        v.dsSource == DkDsSource_Stencil ? GL_STENCIL_INDEX : GL_DEPTH_COMPONENT);
  if (v.dsSource == DkDsSource_Stencil) g_enteras.push_back(r.tex);
  if (r.destino != GL_TEXTURE_2D_MULTISAMPLE) {
    glTextureParameteriv(r.tex, GL_TEXTURE_SWIZZLE_RGBA, s);
    glTextureParameteri(r.tex, GL_TEXTURE_MAX_LEVEL, niveles - 1);
  }
  return g_vistas[k] = r;
}

struct Descriptor {
  uint32_t magia, gl, destino, resto[5];
};
static_assert(sizeof(Descriptor) == 32);
constexpr uint32_t kMagiaImagen = 0x474D4944, kMagiaMuestreador = 0x504D5344;

extern "C" {
void dkImageDescriptorInitialize(DkImageDescriptor* o, DkImageView const* v, bool, bool) {
  const Vista r = VistaDe(*v);
  const Descriptor d{kMagiaImagen, r.tex, r.destino, {}};
  std::memcpy(o, &d, 32);
}
void dkSamplerDescriptorInitialize(DkSamplerDescriptor* o, DkSampler const* s) {
  const std::string k(reinterpret_cast<const char*>(s), sizeof(*s));
  static std::map<std::string, GLuint> cache;
  static std::mutex m;
  std::lock_guard<std::mutex> l(m);
  GLuint& id = cache[k];
  if (!id) EnGl([&] {
    glCreateSamplers(1, &id);
    const bool lineal = s->minFilter == DkFilter_Linear;
    glSamplerParameteri(id, GL_TEXTURE_MIN_FILTER,
                        s->mipFilter == DkMipFilter_None      ? (lineal ? GL_LINEAR : GL_NEAREST)
                        : s->mipFilter == DkMipFilter_Nearest ? (lineal ? GL_LINEAR_MIPMAP_NEAREST : GL_NEAREST_MIPMAP_NEAREST)
                                                              : (lineal ? GL_LINEAR_MIPMAP_LINEAR : GL_NEAREST_MIPMAP_LINEAR));
    glSamplerParameteri(id, GL_TEXTURE_MAG_FILTER, s->magFilter == DkFilter_Linear ? GL_LINEAR : GL_NEAREST);
    static const GLint w[] = {GL_REPEAT, GL_MIRRORED_REPEAT, GL_CLAMP_TO_EDGE, GL_CLAMP_TO_BORDER, GL_CLAMP, 0x8743, 0x8912, 0x8742};
    const GLenum ejes[] = {GL_TEXTURE_WRAP_S, GL_TEXTURE_WRAP_T, GL_TEXTURE_WRAP_R};
    for (int e = 0; e < 3; ++e) glSamplerParameteri(id, ejes[e], w[uint32_t(s->wrapMode[e]) & 7]);
    glSamplerParameterf(id, GL_TEXTURE_MIN_LOD, s->lodClampMin);
    glSamplerParameterf(id, GL_TEXTURE_MAX_LOD, s->lodClampMax);
    glSamplerParameterf(id, GL_TEXTURE_LOD_BIAS, s->lodBias);
    glSamplerParameterf(id, GL_TEXTURE_MAX_ANISOTROPY, std::max(1.0f, s->maxAnisotropy));
    if (s->compareEnable) {
      glSamplerParameteri(id, GL_TEXTURE_COMPARE_MODE, GL_COMPARE_REF_TO_TEXTURE);
      glSamplerParameteri(id, GL_TEXTURE_COMPARE_FUNC, GL_NEVER + s->compareOp - 1);
    }
    glSamplerParameterfv(id, GL_TEXTURE_BORDER_COLOR, &s->borderColor[0].value_f);
  });
  const Descriptor d{kMagiaMuestreador, id, 0, {}};
  std::memcpy(o, &d, 32);
}
}

// ---- Shaders: el "DKSH" lleva el GLSL dentro (compilador_pc.cpp)
struct Shader {
  int etapa = 0;  // DkStage
  std::string glsl;
  GLuint programa = 0;
  bool intentado = false;
  std::vector<uint32_t> texturas, uniformes, almacenes;
};
static std::vector<std::unique_ptr<Shader>> g_shaders;
static int Indice(int etapa) { return etapa == DkStage_Vertex ? 0 : etapa == DkStage_Geometry ? 1 : 2; }

static std::string Adaptar(Shader& s) {
  std::string r = s.glsl;
  const int e = Indice(s.etapa);
  for (size_t p = 0; (p = r.find("origin_upper_left", p)) != std::string::npos;) {
    // en un marco de OpenGL la fila 0 ya es la de arriba
    const size_t a = r.rfind("layout", p), b = r.find(')', p);
    r.erase(a, b + 1 - a);
    p = a;
  }
  // Las ranuras de cada etapa van aparte en deko3d y juntas en OpenGL
  for (size_t p = 0; (p = r.find("binding", p)) != std::string::npos;) {
    size_t q = p + 7;
    while (q < r.size() && r[q] == ' ') ++q;
    if (q >= r.size() || r[q] != '=') {
      p = q;
      continue;
    }
    ++q;
    while (r[q] == ' ') ++q;
    size_t f = q;
    while (f < r.size() && isdigit((unsigned char)r[f])) ++f;
    if (f == q) {
      p = q;
      continue;
    }
    const uint32_t n = uint32_t(std::stoul(r.substr(q, f - q)));
    const size_t fin = r.find_first_of(";{", f);
    const std::string decl = r.substr(f, fin - f);
    uint32_t nuevo;
    if (decl.find("sampler") != std::string::npos) {
      uint32_t cuantas = 1;
      if (const size_t c = decl.find('['); c != std::string::npos) cuantas = std::max(1, atoi(decl.c_str() + c + 1));
      for (uint32_t k = 0; k < cuantas; ++k) s.texturas.push_back(n + k);
      nuevo = n + 32 * e;
    } else if (decl.find("buffer") != std::string::npos) {
      s.almacenes.push_back(n);
      nuevo = n;
    } else {
      s.uniformes.push_back(n);
      nuevo = n + 16 * e;
    }
    const std::string t = std::to_string(nuevo);
    r.replace(q, f - q, t);
    p = q + t.size();
  }
  // El compilador de Intel gira mal los bytes: de 6db943c4, ((x << 16u) | (x >> 16u)) con x = el dato girado de dos en dos da
  // c44343c4 en vez de c443b96d. La misma cuenta con bitfieldInsert.
  bool gira = false;
  for (size_t q = 0; (q = r.find("((_", q)) != std::string::npos; q += 3) {
    size_t f = q + 3;
    while (f < r.size() && std::isdigit(uint8_t(r[f]))) ++f;
    const std::string x = r.substr(q + 2, f - q - 2), patron = "((" + x + " << 16u) | (" + x + " >> 16u))";
    if (r.compare(q, patron.size(), patron) == 0) {
      r.replace(q, patron.size(), "dk_gira(" + x + ")");
      gira = true;
    }
  }
  if (gira) {
    const size_t m = r.find("void main()");
    r.insert(m, "uint dk_gira(uint v) { return bitfieldInsert(v >> 16u, v, 16, 16); }\n");
  }
  if (e < 2 && r.find("out gl_PerVertex") == std::string::npos) {
    // Tras la version y las extensiones
    size_t p = 0;
    for (size_t l = 0; l < r.size() && l < 4000;) {
      const size_t fin = std::min(r.find('\n', l), r.size() - 1) + 1;
      if (r.compare(l, 8, "#version") == 0 || r.compare(l, 10, "#extension") == 0) p = fin;
      l = fin;
    }
    std::string d;
    if (e == 1) d = "in gl_PerVertex { vec4 gl_Position; } gl_in[];\n";
    d += std::string("out gl_PerVertex { vec4 gl_Position; ") +
         (r.find("gl_PointSize") != std::string::npos ? "float gl_PointSize; " : "") +
         (r.find("gl_ClipDistance") != std::string::npos ? "float gl_ClipDistance[8]; " : "") + "};\n";
    r.insert(p, d);
  }
  return r;
}
// Pruebas: CREW_VERT=a-b escribe en vertices.txt gl_Position y TEXCOORD0-3 de esos dibujos (los primeros 96 vertices);
// sustituye.txt (parejas de lineas: busca, pone) cambia el texto de los shaders de vertices.
static const bool e_captura = getenv("CREW_VERT") != nullptr;
static GLuint ProgramaConCaptura(std::string t) {
  static std::vector<std::string> pares = [] {
    std::vector<std::string> v; char b[8192];
    if (FILE* f = std::fopen((dkgl::g_carpeta + "/sustituye.txt").c_str(), "r")) {
      while (std::fgets(b, sizeof(b), f)) { std::string l = b; while (!l.empty() && (l.back() == '\n' || l.back() == '\r')) l.pop_back(); v.push_back(l); }
      std::fclose(f);
    }
    return v;
  }();
  for (size_t i = 0; i + 1 < pares.size(); i += 2)
    if (const size_t q = t.find(pares[i]); q != std::string::npos) t.replace(q, pares[i].size(), pares[i + 1]);
  const char* c = t.c_str();
  const GLuint sh = glCreateShader(GL_VERTEX_SHADER), p = glCreateProgram();
  glShaderSource(sh, 1, &c, nullptr); glCompileShader(sh); glProgramParameteri(p, GL_PROGRAM_SEPARABLE, GL_TRUE); glAttachShader(p, sh);
  const char* v[] = {"gl_Position", "out_var_TEXCOORD0", "out_var_TEXCOORD1", "out_var_TEXCOORD2", "out_var_TEXCOORD3"};
  if (t.find("out_var_TEXCOORD3") != std::string::npos) glTransformFeedbackVaryings(p, 5, v, GL_INTERLEAVED_ATTRIBS);
  glLinkProgram(p);
  return p;
}
static GLuint Programa(Shader* s) {
  if (!s) return 0;
  if (!s->intentado) {
    s->intentado = true;
    std::string t = Adaptar(*s);
    // Pruebas: CREW_TINTE=texto pinta de verde lo que dibuje el shader de pixeles que lleve ese texto
    if (static const char* tinte = std::getenv("CREW_TINTE"); tinte && s->etapa == DkStage_Fragment && t.find(tinte) != std::string::npos) {
      const std::string sale = "out_var_SV_Target0 = mix(";
      if (const size_t q = t.find(sale); q != std::string::npos) t.replace(q, sale.size(), "out_var_SV_Target0 = vec4(0.0, 9.0, 0.0, 1.0) + 0.0 * mix("), REG("tinte: puesto%s", "");
    }
    const char* c = t.c_str();
    const GLenum tipo = s->etapa == DkStage_Vertex     ? GL_VERTEX_SHADER
                        : s->etapa == DkStage_Geometry ? GL_GEOMETRY_SHADER
                                                       : GL_FRAGMENT_SHADER;
    s->programa = e_captura && s->etapa == DkStage_Vertex ? ProgramaConCaptura(t) : glCreateShaderProgramv(tipo, 1, &c);
    GLint ok = 0;
    glGetProgramiv(s->programa, GL_LINK_STATUS, &ok);
    if (!ok) {
      char log[2000] = {};
      glGetProgramInfoLog(s->programa, sizeof(log), nullptr, log);
      static int n = 0;
      const std::string ruta = dkgl::g_carpeta + "/shader_malo_" + std::to_string(n++) + ".glsl";
      if (n <= 40)
        if (FILE* f = std::fopen(ruta.c_str(), "wb")) {
          std::fwrite(t.data(), 1, t.size(), f);
          std::fclose(f);
        }
      ++g_errores;
      REG("SHADER etapa %d no compila (%s): %.600s", s->etapa, ruta.c_str(), log);
      s->programa = 0;
    }
  }
  return s->programa;
}
extern "C" {
struct ShaderDk {
  uint64_t magia;
  Shader* s;
};
void dkShaderInitialize(DkShader* o, DkShaderMaker const* m) {
  const auto* c = static_cast<const uint32_t*>(m->control);  // palabra 6: etapa (0 vertices, 1 pixeles, 2 geometria); 22: bytes
  static const int kEtapa[] = {DkStage_Vertex, DkStage_Fragment, DkStage_Geometry};
  auto s = std::make_unique<Shader>();
  s->etapa = kEtapa[c[6]];
  s->glsl.assign(reinterpret_cast<const char*>(c) + 128, c[22]);
  const ShaderDk d{0x53484452, s.get()};
  std::memcpy(o, &d, sizeof(d));
  static std::mutex mx;
  std::lock_guard<std::mutex> l(mx);
  g_shaders.push_back(std::move(s));
}
bool dkShaderIsValid(DkShader const* o) { return reinterpret_cast<const ShaderDk*>(o)->magia == 0x53484452; }
DkStage dkShaderGetStage(DkShader const* o) { return DkStage(reinterpret_cast<const ShaderDk*>(o)->s->etapa); }
}

// ---- Estado de la GPU
struct Estado {
  GLuint fbo = 0;
  DkViewport vp{};
  bool y_negada = false;
  DkScissor tijera{};
  DkRasterizerState r{};
  DkColorState c{};
  uint32_t mascaras = 0xFFFFFFFF;
  DkBlendState b[8]{};
  DkDepthStencilState z{};
  uint8_t st_escribe[2] = {255, 255}, st_ref[2]{}, st_lee[2] = {255, 255};
  float sesgo[3]{}, mezcla[4]{};
  DkVtxAttribState at[32]{};
  uint32_t n_at = 0;
  DkVtxBufferState vbe[16]{};
  DkBufExtents vb[16]{};
  uint32_t idx_formato = 0;
  uint64_t idx = 0;
  bool reinicio = false;
  uint32_t reinicio_indice = 0;
  Shader* sh[3]{};
  DkBufExtents ubo[3][16]{}, ssbo[3][16]{};
  uint32_t tex[3][32]{};
  uint64_t conjunto_im = 0, conjunto_mu = 0;
};
static Estado E;
static std::unordered_map<uint64_t, Descriptor> g_descriptores;  // los que se escriben desde la lista de ordenes

static Descriptor LeerDescriptor(uint64_t dir) {
  if (auto it = g_descriptores.find(dir); it != g_descriptores.end()) return it->second;
  uint32_t off = 0;
  Descriptor d{};
  if (MemBlock* b = BloqueDe(dir, off); b && b->cpu) std::memcpy(&d, b->cpu + off, 32);
  return d;
}
static GLenum Factor(uint32_t f) {
  switch (f) {
    case 1: return GL_ZERO;
    case 2: return GL_ONE;
    case 3: return GL_SRC_COLOR;
    case 4: return GL_ONE_MINUS_SRC_COLOR;
    case 5: return GL_SRC_ALPHA;
    case 6: return GL_ONE_MINUS_SRC_ALPHA;
    case 7: return GL_DST_ALPHA;
    case 8: return GL_ONE_MINUS_DST_ALPHA;
    case 9: return GL_DST_COLOR;
    case 10: return GL_ONE_MINUS_DST_COLOR;
    case 11: return GL_SRC_ALPHA_SATURATE;
    case 16: return GL_SRC1_COLOR;
    case 17: return GL_ONE_MINUS_SRC1_COLOR;
    case 18: return GL_SRC1_ALPHA;
    case 19: return GL_ONE_MINUS_SRC1_ALPHA;
    case 0x21: return GL_CONSTANT_COLOR;
    case 0x22: return GL_ONE_MINUS_CONSTANT_COLOR;
    case 0x23: return GL_CONSTANT_ALPHA;
    case 0x24: return GL_ONE_MINUS_CONSTANT_ALPHA;
  }
  return GL_ONE;
}
static GLenum Ecuacion(uint32_t o) {
  static const GLenum t[] = {GL_FUNC_ADD, GL_FUNC_ADD, GL_FUNC_SUBTRACT, GL_FUNC_REVERSE_SUBTRACT, GL_MIN, GL_MAX, GL_FUNC_ADD, GL_FUNC_ADD};
  return t[o & 7];
}
static GLenum OpEstencil(uint32_t o) {
  static const GLenum t[] = {GL_KEEP, GL_KEEP, GL_ZERO, GL_REPLACE, GL_INCR, GL_DECR, GL_INVERT, GL_INCR_WRAP, GL_DECR_WRAP};
  return t[std::min(o & 15u, 8u)];
}
static GLenum Compara(uint32_t o) { return GL_NEVER + ((o & 15) ? (o & 15) - 1 : 7); }
static void Activar(GLenum que, bool si) { si ? glEnable(que) : glDisable(que); }

static void PonerAtributos() {
  for (uint32_t i = 0; i < 16; ++i) {
    const DkVtxAttribState a = i < E.n_at ? E.at[i] : DkVtxAttribState{};
    const uint32_t tipo = uint32_t(a.type) & 7, tam = uint32_t(a.size) & 63;
    if (i >= E.n_at || a.isFixed || !tipo) {
      glDisableVertexAttribArray(i);
      glVertexAttrib4f(i, 0, 0, 0, tipo ? 1.0f : 0.0f);
      continue;
    }
    glEnableVertexAttribArray(i);
    glVertexAttribBinding(i, a.bufferId);
    int n = 4, bits = 32;
    switch (tam) {
      case 0x12: n = 1; break;
      case 0x04: n = 2; break;
      case 0x02: n = 3; break;
      case 0x01: n = 4; break;
      case 0x1b: n = 1; bits = 16; break;
      case 0x0f: n = 2; bits = 16; break;
      case 0x05: n = 3; bits = 16; break;
      case 0x03: n = 4; bits = 16; break;
      case 0x1d: n = 1; bits = 8; break;
      case 0x18: n = 2; bits = 8; break;
      case 0x13: n = 3; bits = 8; break;
      case 0x0a: n = 4; bits = 8; break;
      case 0x30: bits = 10; break;
      case 0x31: n = 3; bits = 11; break;
    }
    const bool con_signo = tipo == 1 || tipo == 3 || tipo == 6, normal = tipo <= 2, entero = tipo == 3 || tipo == 4;
    const GLenum t = tipo == 7    ? (bits == 16 ? GL_HALF_FLOAT : bits == 11 ? GL_UNSIGNED_INT_10F_11F_11F_REV : GL_FLOAT)
                     : bits == 32 ? (con_signo ? GL_INT : GL_UNSIGNED_INT)
                     : bits == 16 ? (con_signo ? GL_SHORT : GL_UNSIGNED_SHORT)
                     : bits == 8  ? (con_signo ? GL_BYTE : GL_UNSIGNED_BYTE)
                                  : (con_signo ? GL_INT_2_10_10_10_REV : GL_UNSIGNED_INT_2_10_10_10_REV);
    if (entero) glVertexAttribIFormat(i, n, t, a.offset);
    else glVertexAttribFormat(i, a.isBgra ? GL_BGRA : n, t, normal, a.offset);
  }
  for (uint32_t i = 0; i < 16; ++i) {
    uint32_t off = 0;
    MemBlock* b = E.vb[i].addr ? BloqueDe(E.vb[i].addr, off) : nullptr;
    if (!b || !b->buf) {
      glBindVertexBuffer(i, 0, 0, 16);
      continue;
    }
    glBindVertexBuffer(i, b->buf, off, E.vbe[i].stride);
    glVertexBindingDivisor(i, E.vbe[i].divisor);
  }
}
static void PonerBuffer(GLenum que, uint32_t ranura, const DkBufExtents& e) {
  uint32_t off = 0;
  MemBlock* b = e.addr && e.addr != DK_GPU_ADDR_INVALID ? BloqueDe(e.addr, off) : nullptr;
  if (!b || !b->buf) return;
  const uint32_t bytes = que == GL_UNIFORM_BUFFER ? std::max<uint32_t>(e.size, 65536) : e.size;
  glBindBufferRange(que, ranura, b->buf, off, std::min<uint32_t>(bytes, b->bytes - off) & ~3u);
}
static uint32_t g_actual = 0;  // dibujo del juego que se ejecuta
// Pruebas: CREW_SIN_Z=a-b y CREW_SIN_CARAS=a-b quitan la prueba de profundidad o el descarte de caras en esos dibujos.
static bool EnRango(const char* nombre) {
  const char* v = std::getenv(nombre);
  uint32_t a = 0, b = 0;
  return v && std::sscanf(v, "%u-%u", &a, &b) == 2 && g_actual >= a && g_actual <= b;
}
// CREW_TRAZA=a-b: cada operacion de OpenGL de esos dibujos, a la salida de error (tras el dibujo a no se sabe la vuelta).
#define TRAZA(...) (EnRango("CREW_TRAZA") ? void(std::fprintf(stderr, "T%u " , g_actual) + std::fprintf(stderr, __VA_ARGS__)) : void())
static void Aplicar() {
  glBindFramebuffer(GL_FRAMEBUFFER, E.fbo);
  glClipControl(E.y_negada ? GL_LOWER_LEFT : GL_UPPER_LEFT, GL_ZERO_TO_ONE);
  glViewportIndexedf(0, E.vp.x, E.vp.y, E.vp.width, E.vp.height);
  glDepthRangeIndexed(0, E.vp.near, E.vp.far);
  glScissor(E.tijera.x, E.tijera.y, E.tijera.width, E.tijera.height);
  Activar(GL_RASTERIZER_DISCARD, !E.r.rasterizerEnable);
  Activar(GL_DEPTH_CLAMP, E.r.depthClampEnable);
  const uint32_t cara = uint32_t(E.r.cullMode) & 3;
  Activar(GL_CULL_FACE, cara != 0 && !EnRango("CREW_SIN_CARAS"));
  if (cara) glCullFace(cara == 1 ? GL_FRONT : cara == 2 ? GL_BACK : GL_FRONT_AND_BACK);
  glFrontFace(((uint32_t(E.r.frontFace) & 1) != 0) != E.y_negada ? GL_CCW : GL_CW);
  static const GLenum kModo[] = {GL_POINT, GL_LINE, GL_FILL, GL_FILL};
  glPolygonMode(GL_FRONT_AND_BACK, kModo[uint32_t(E.r.polygonModeFront) & 3]);
  Activar(GL_POLYGON_OFFSET_FILL, (E.r.depthBiasEnableMask & 4) != 0);
  glPolygonOffsetClamp(E.sesgo[2], E.sesgo[0], E.sesgo[1]);
  const uint32_t alfa = uint32_t(E.c.alphaCompareOp) & 15;
  Activar(GL_ALPHA_TEST, alfa && alfa != 8);
  if (alfa && alfa != 8) glAlphaFunc(Compara(alfa), 0.0f);
  for (int i = 0; i < 4; ++i) {
    const uint32_t m = E.mascaras >> (4 * i);
    glColorMaski(i, m & 1, m >> 1 & 1, m >> 2 & 1, m >> 3 & 1);
    if (E.c.blendEnableMask >> i & 1) {
      const DkBlendState& b = E.b[i];
      glEnablei(GL_BLEND, i);
      glBlendFuncSeparatei(i, Factor(uint32_t(b.srcColorBlendFactor) & 63), Factor(uint32_t(b.dstColorBlendFactor) & 63),
                           Factor(uint32_t(b.srcAlphaBlendFactor) & 63), Factor(uint32_t(b.dstAlphaBlendFactor) & 63));
      glBlendEquationSeparatei(i, Ecuacion(uint32_t(b.colorBlendOp)), Ecuacion(uint32_t(b.alphaBlendOp)));
    } else {
      glDisablei(GL_BLEND, i);
    }
  }
  glBlendColor(E.mezcla[0], E.mezcla[1], E.mezcla[2], E.mezcla[3]);
  Activar(GL_DEPTH_TEST, E.z.depthTestEnable);
  glDepthMask(E.z.depthWriteEnable);
  glDepthFunc(EnRango("CREW_SIN_Z") ? GL_ALWAYS : Compara(uint32_t(E.z.depthCompareOp)));
  Activar(GL_STENCIL_TEST, E.z.stencilTestEnable);
  glStencilOpSeparate(GL_FRONT, OpEstencil(E.z.stencilFrontFailOp), OpEstencil(E.z.stencilFrontDepthFailOp),
                      OpEstencil(E.z.stencilFrontPassOp));
  glStencilOpSeparate(GL_BACK, OpEstencil(E.z.stencilBackFailOp), OpEstencil(E.z.stencilBackDepthFailOp),
                      OpEstencil(E.z.stencilBackPassOp));
  glStencilFuncSeparate(GL_FRONT, Compara(uint32_t(E.z.stencilFrontCompareOp)), E.st_ref[0], E.st_lee[0]);
  glStencilFuncSeparate(GL_BACK, Compara(uint32_t(E.z.stencilBackCompareOp)), E.st_ref[1], E.st_lee[1]);
  glStencilMaskSeparate(GL_FRONT, E.st_escribe[0]);
  glStencilMaskSeparate(GL_BACK, E.st_escribe[1]);
  Activar(GL_PRIMITIVE_RESTART, E.reinicio);
  glPrimitiveRestartIndex(E.reinicio_indice);
  PonerAtributos();
  static const GLbitfield kEtapas[] = {GL_VERTEX_SHADER_BIT, GL_GEOMETRY_SHADER_BIT, GL_FRAGMENT_SHADER_BIT};
  for (int e = 0; e < 3; ++e) {
    const GLuint p = Programa(E.sh[e]);
    glUseProgramStages(g_tuberia, kEtapas[e], p);
    if (!p) continue;
    for (uint32_t n : E.sh[e]->uniformes) PonerBuffer(GL_UNIFORM_BUFFER, n + 16 * e, E.ubo[e][n & 15]);
    for (uint32_t n : E.sh[e]->almacenes) PonerBuffer(GL_SHADER_STORAGE_BUFFER, n, E.ssbo[e][n & 15]);
    for (uint32_t n : E.sh[e]->texturas) {
      const uint32_t h = E.tex[e][n & 31];
      const Descriptor im = LeerDescriptor(E.conjunto_im + uint64_t(h & 0xFFFFF) * 32);
      const Descriptor mu = LeerDescriptor(E.conjunto_mu + uint64_t(h >> 20) * 32);
      glBindTextureUnit(n + 32 * e, im.magia == kMagiaImagen ? im.gl : 0);
      if (e == 2) TRAZA("  textura %u: %u (ranura %u)\n", n, im.magia == kMagiaImagen ? im.gl : 0, h & 0xFFFFF);
      static const GLuint cercano = [] {
        GLuint id;
        glCreateSamplers(1, &id);
        glSamplerParameteri(id, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        glSamplerParameteri(id, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
        return id;
      }();
      const bool entera = im.magia == kMagiaImagen && std::find(g_enteras.begin(), g_enteras.end(), im.gl) != g_enteras.end();
      glBindSampler(n + 32 * e, entera ? cercano : mu.magia == kMagiaMuestreador ? mu.gl : 0);
    }
  }
}
static bool Dibujable() { return E.sh[0] && Programa(E.sh[0]); }

// ---- Consultas
static GLuint g_consulta = 0;
static bool g_consulta_abierta = false;
static uint64_t g_muestras = 0;
static uint64_t Tiempo() {
  LARGE_INTEGER t, f;
  QueryPerformanceCounter(&t);
  QueryPerformanceFrequency(&f);
  return uint64_t(double(t.QuadPart) / double(f.QuadPart) * 1e9 / 1.627);
}

// ---- Listas de ordenes
static void Grabar(DkCmdBuf o, Orden f) {
  if (!o->lista) o->lista = new Lista;
  o->lista->push_back(std::move(f));
}

struct Adjunto {
  GLuint tex;
  GLenum destino;
  uint32_t nivel, capa;
};
static Adjunto AdjuntoDe(const DkImageView& v) {
  const Imagen& i = Im(v.pImage);
  if (!v.format || uint32_t(v.format) == i.d.formato) return {i.tex, i.destino, v.mipLevelOffset, v.layerOffset};
  if (EsAlias(i, v.format)) {
    GLuint& sombra = g_sombras[i.tex];
    if (!sombra) {
      glCreateTextures(GL_TEXTURE_2D, 1, &sombra);
      glTextureStorage2D(sombra, 1, GL_RGBA8, i.d.w, i.d.h);
    }
    return {sombra, GL_TEXTURE_2D, 0, 0};
  }
  const Vista r = VistaDe(v);
  return {r.tex, r.destino, 0, 0};
}
static void Adjuntar(GLuint fbo, GLenum punto, const Adjunto& a) {
  if (a.destino == GL_TEXTURE_2D || a.destino == GL_TEXTURE_2D_MULTISAMPLE) glNamedFramebufferTexture(fbo, punto, a.tex, a.nivel);
  else glNamedFramebufferTextureLayer(fbo, punto, a.tex, a.nivel, a.capa);
}
static GLuint Marco(const DkImageView* const* colores, uint32_t n, const DkImageView* z) {
  std::vector<uint32_t> k;
  std::vector<Adjunto> as;
  for (uint32_t i = 0; i < n; ++i) as.push_back(colores[i] ? AdjuntoDe(*colores[i]) : Adjunto{});
  const Adjunto az = z ? AdjuntoDe(*z) : Adjunto{};
  for (const Adjunto& a : as) k.insert(k.end(), {a.tex, a.nivel, a.capa});
  k.insert(k.end(), {~0u, az.tex, az.nivel, az.capa});
  GLuint& f = g_marcos[k];
  if (f) return f;
  glCreateFramebuffers(1, &f);
  if (std::getenv("CREW_TRAZA")) std::fprintf(stderr, "marco %u: color %u z %u\n", f, n ? as[0].tex : 0, az.tex);
  std::vector<GLenum> buffers;
  for (uint32_t i = 0; i < n; ++i) {
    if (as[i].tex) Adjuntar(f, GL_COLOR_ATTACHMENT0 + i, as[i]);
    buffers.push_back(as[i].tex ? GL_COLOR_ATTACHMENT0 + i : GL_NONE);
  }
  if (z) {
    const GLenum fmt = FormatoGl(z->format ? uint32_t(z->format) : Im(z->pImage).d.formato).fmt;
    Adjuntar(f, fmt == GL_DEPTH_STENCIL ? GL_DEPTH_STENCIL_ATTACHMENT : GL_DEPTH_ATTACHMENT, az);
  }
  if (buffers.empty()) buffers.push_back(GL_NONE);
  glNamedFramebufferDrawBuffers(f, GLsizei(buffers.size()), buffers.data());
  if (const GLenum e = glCheckNamedFramebufferStatus(f, GL_FRAMEBUFFER); e != GL_FRAMEBUFFER_COMPLETE)
    REG("marco incompleto %X (%u colores, z %u)", e, n, az.tex);
  return f;
}
static const GLenum kPrimitiva[] = {GL_POINTS, GL_LINES, GL_LINE_LOOP, GL_LINE_STRIP, GL_TRIANGLES, GL_TRIANGLE_STRIP,
                                    GL_TRIANGLE_FAN, GL_QUADS, GL_QUAD_STRIP, GL_POLYGON};

// Una vista copiada para usarla cuando se ejecute la lista
struct VistaGrabada {
  Imagen i;
  DkImageView v;
  bool hay = false;
  VistaGrabada(const DkImageView* o) : hay(o != nullptr) {
    if (o) i = Im(o->pImage), v = *o;
  }
};
static GLuint MarcoDe(const std::vector<VistaGrabada>& c, const VistaGrabada& z) {
  std::vector<DkImageView> v(c.size() + 1);
  std::vector<const DkImageView*> p(c.size() + 1);
  for (size_t k = 0; k <= c.size(); ++k) {
    const VistaGrabada& g = k < c.size() ? c[k] : z;
    if (!g.hay) continue;
    v[k] = g.v;
    v[k].pImage = reinterpret_cast<const DkImage*>(&g.i);
    p[k] = &v[k];
  }
  return Marco(p.data(), uint32_t(c.size()), p[c.size()]);
}

static void Escribir(uint64_t dir, const std::vector<uint8_t>& d) {
  uint32_t off = 0;
  MemBlock* b = BloqueDe(dir, off);
  if (!b) {
    REG("escritura fuera de memoria %llX", (unsigned long long)dir);
    return;
  }
  if (!(dir & 31) && !(d.size() & 31))
    for (size_t i = 0; i < d.size(); i += 32) {
      Descriptor x;
      std::memcpy(&x, d.data() + i, 32);
      if (x.magia == kMagiaImagen || x.magia == kMagiaMuestreador) g_descriptores[dir + i] = x;
    }
  glNamedBufferSubData(b->buf, off, d.size(), d.data());
}

extern "C" {
DkCmdBuf dkCmdBufCreate(DkCmdBufMaker const*) { return new CmdBuf; }
void dkCmdBufDestroy(DkCmdBuf o) { delete o; }
void dkCmdBufAddMemory(DkCmdBuf, DkMemBlock, uint32_t, uint32_t) {}
DkCmdList dkCmdBufFinishList(DkCmdBuf o) {
  Lista* l = o->lista ? o->lista : new Lista;
  o->lista = nullptr;
  o->hechas.push_back(l);
  return reinterpret_cast<DkCmdList>(l);
}
void dkCmdBufClear(DkCmdBuf o) {
  // Las listas entregadas ya se ejecutaron: se ejecutan al enviarlas
  for (Lista* l : o->hechas) delete l;
  o->hechas.clear();
  delete o->lista;
  o->lista = nullptr;
}
void dkCmdBufSignalFence(DkCmdBuf o, DkFence* f, bool) {
  Grabar(o, [=] { *reinterpret_cast<uint64_t*>(f) = 0xFE; });
}
void dkCmdBufWaitFence(DkCmdBuf, DkFence*) {}
void dkCmdBufBarrier(DkCmdBuf o, DkBarrier, uint32_t) {
  Grabar(o, [] {
    DevolverAlias();
    glTextureBarrier();
  });
}
void dkCmdBufBindShaders(DkCmdBuf o, uint32_t mascara, DkShader const* const s[], uint32_t n) {
  std::vector<Shader*> v;
  for (uint32_t i = 0; i < n; ++i)
    if (s[i]) v.push_back(reinterpret_cast<const ShaderDk*>(s[i])->s);
  Grabar(o, [=] {
    if (mascara & DkStageFlag_Vertex) E.sh[0] = nullptr;
    if (mascara & DkStageFlag_Geometry) E.sh[1] = nullptr;
    if (mascara & DkStageFlag_Fragment) E.sh[2] = nullptr;
    for (Shader* x : v) E.sh[Indice(x->etapa)] = x;
  });
}
void dkCmdBufBindUniformBuffers(DkCmdBuf o, DkStage e, uint32_t p, DkBufExtents const b[], uint32_t n) {
  for (uint32_t i = 0; i < n; ++i) {
    const DkBufExtents x = b[i];
    Grabar(o, [=] { E.ubo[Indice(e)][(p + i) & 15] = x; });
  }
}
void dkCmdBufBindStorageBuffers(DkCmdBuf o, DkStage e, uint32_t p, DkBufExtents const b[], uint32_t n) {
  for (uint32_t i = 0; i < n; ++i) {
    const DkBufExtents x = b[i];
    Grabar(o, [=] { E.ssbo[Indice(e)][(p + i) & 15] = x; });
  }
}
void dkCmdBufBindTextures(DkCmdBuf o, DkStage e, uint32_t p, DkResHandle const h[], uint32_t n) {
  const std::vector<uint32_t> v(h, h + n);
  Grabar(o, [=] {
    for (uint32_t i = 0; i < v.size(); ++i) E.tex[Indice(e)][(p + i) & 31] = v[i];
  });
}
void dkCmdBufBindImages(DkCmdBuf, DkStage, uint32_t, DkResHandle const[], uint32_t) {}
void dkCmdBufBindImageDescriptorSet(DkCmdBuf o, DkGpuAddr a, uint32_t) {
  Grabar(o, [=] { E.conjunto_im = a; });
}
void dkCmdBufBindSamplerDescriptorSet(DkCmdBuf o, DkGpuAddr a, uint32_t) {
  Grabar(o, [=] { E.conjunto_mu = a; });
}
void dkCmdBufBindRenderTargets(DkCmdBuf o, DkImageView const* const c[], uint32_t n, DkImageView const* z) {
  const std::vector<VistaGrabada> cs(c, c + n);
  const VistaGrabada gz(z);
  Grabar(o, [=] {
    DevolverAlias();
    g_alias = {};
    E.fbo = MarcoDe(cs, gz);
    if (cs.size() == 1 && cs[0].hay && EsAlias(cs[0].i, cs[0].v.format)) {
      g_alias = cs[0].i;
      PasarAlias(g_alias, true);
    }
  });
}
void dkCmdBufBindRasterizerState(DkCmdBuf o, DkRasterizerState const* s) {
  const auto x = *s;
  Grabar(o, [=] { E.r = x; });
}
void dkCmdBufBindMultisampleState(DkCmdBuf, DkMultisampleState const*) {}
void dkCmdBufBindColorState(DkCmdBuf o, DkColorState const* s) {
  const auto x = *s;
  Grabar(o, [=] { E.c = x; });
}
void dkCmdBufBindColorWriteState(DkCmdBuf o, DkColorWriteState const* s) {
  const auto x = s->masks;
  Grabar(o, [=] { E.mascaras = x; });
}
void dkCmdBufBindBlendStates(DkCmdBuf o, uint32_t p, DkBlendState const s[], uint32_t n) {
  for (uint32_t i = 0; i < n; ++i) {
    const auto x = s[i];
    Grabar(o, [=] { E.b[(p + i) & 7] = x; });
  }
}
void dkCmdBufBindDepthStencilState(DkCmdBuf o, DkDepthStencilState const* s) {
  const auto x = *s;
  Grabar(o, [=] { E.z = x; });
}
void dkCmdBufBindVtxAttribState(DkCmdBuf o, DkVtxAttribState const a[], uint32_t n) {
  const std::vector<DkVtxAttribState> v(a, a + n);
  Grabar(o, [=] {
    E.n_at = std::min<uint32_t>(uint32_t(v.size()), 32);
    std::copy_n(v.begin(), E.n_at, E.at);
  });
}
void dkCmdBufBindVtxBufferState(DkCmdBuf o, DkVtxBufferState const a[], uint32_t n) {
  const std::vector<DkVtxBufferState> v(a, a + n);
  Grabar(o, [=] { std::copy_n(v.begin(), std::min<size_t>(v.size(), 16), E.vbe); });
}
void dkCmdBufBindVtxBuffers(DkCmdBuf o, uint32_t p, DkBufExtents const b[], uint32_t n) {
  for (uint32_t i = 0; i < n; ++i) {
    const DkBufExtents x = b[i];
    Grabar(o, [=] { E.vb[(p + i) & 15] = x; });
  }
}
void dkCmdBufBindIdxBuffer(DkCmdBuf o, DkIdxFormat f, DkGpuAddr a) {
  Grabar(o, [=] {
    E.idx_formato = f;
    E.idx = a;
  });
}
void dkCmdBufSetViewports(DkCmdBuf o, uint32_t p, DkViewport const v[], uint32_t n) {
  if (p || !n) return;
  const auto x = v[0];
  Grabar(o, [=] { E.vp = x; });
}
void dkCmdBufSetViewportSwizzles(DkCmdBuf o, uint32_t p, DkViewportSwizzle const v[], uint32_t n) {
  if (p || !n) return;
  const bool y = v[0].y == DkSwizzle_NegativeY;
  Grabar(o, [=] { E.y_negada = y; });
}
void dkCmdBufSetScissors(DkCmdBuf o, uint32_t p, DkScissor const v[], uint32_t n) {
  if (p || !n) return;
  const auto x = v[0];
  Grabar(o, [=] { E.tijera = x; });
}
void dkCmdBufSetDepthBias(DkCmdBuf o, float c, float l, float p) {
  Grabar(o, [=] {
    E.sesgo[0] = c;
    E.sesgo[1] = l;
    E.sesgo[2] = p;
  });
}
void dkCmdBufSetBlendConst(DkCmdBuf o, float r, float g, float b, float a) {
  Grabar(o, [=] {
    E.mezcla[0] = r;
    E.mezcla[1] = g;
    E.mezcla[2] = b;
    E.mezcla[3] = a;
  });
}
void dkCmdBufSetStencil(DkCmdBuf o, DkFace c, uint8_t m, uint8_t ref, uint8_t fm) {
  Grabar(o, [=] {
    for (int i = 0; i < 2; ++i)
      if (uint32_t(c) >> i & 1) {
        E.st_escribe[i] = m;
        E.st_ref[i] = ref;
        E.st_lee[i] = fm;
      }
  });
}
void dkCmdBufSetPrimitiveRestart(DkCmdBuf o, bool si, uint32_t i) {
  Grabar(o, [=] {
    E.reinicio = si;
    E.reinicio_indice = i;
  });
}
void dkCmdBufSetTileSize(DkCmdBuf, uint32_t, uint32_t) {}
void dkCmdBufTiledCacheOp(DkCmdBuf, DkTiledCacheOp) {}
void dkCmdBufClearColor(DkCmdBuf o, uint32_t t, uint32_t m, const void* d) {
  std::array<float, 4> v;
  std::memcpy(v.data(), d, 16);
  Grabar(o, [=] {
    glBindFramebuffer(GL_FRAMEBUFFER, E.fbo);
    glDisable(GL_RASTERIZER_DISCARD);
    glClipControl(GL_LOWER_LEFT, GL_ZERO_TO_ONE);  // Intel voltea la tijera de los borrados con el origen arriba
    glScissor(E.tijera.x, E.tijera.y, E.tijera.width, E.tijera.height);
    TRAZA("borrado color fbo %u tijera %u %u %u %u\n", E.fbo, E.tijera.x, E.tijera.y, E.tijera.width, E.tijera.height);
    glColorMaski(t, m & 1, m >> 1 & 1, m >> 2 & 1, m >> 3 & 1);
    glClearBufferfv(GL_COLOR, t, v.data());
  });
}
void dkCmdBufClearDepthStencil(DkCmdBuf o, bool z, float valor, uint8_t m, uint8_t s) {
  Grabar(o, [=] {
    glBindFramebuffer(GL_FRAMEBUFFER, E.fbo);
    glDisable(GL_RASTERIZER_DISCARD);
    glClipControl(GL_LOWER_LEFT, GL_ZERO_TO_ONE);  // Intel voltea la tijera de los borrados con el origen arriba
    glScissor(E.tijera.x, E.tijera.y, E.tijera.width, E.tijera.height);
    glDepthMask(z);
    glStencilMask(m);
    const GLint si = s;
    if (z && m) glClearBufferfi(GL_DEPTH_STENCIL, 0, valor, si);
    else if (z) glClearBufferfv(GL_DEPTH, 0, &valor);
    else if (m) glClearBufferiv(GL_STENCIL, 0, &si);
  });
}
// Por dibujo: primitivas que quedan tras el recorte, pixeles sombreados y muestras que pasan (dibujos.txt).
static GLuint g_medidas[3];
static void EmpezarMedida() {
  if (!dkgl::g_medir) return;
  if (!g_medidas[0]) glGenQueries(3, g_medidas);
  glBeginQuery(GL_CLIPPING_INPUT_PRIMITIVES, g_medidas[0]);
  glBeginQuery(GL_CLIPPING_OUTPUT_PRIMITIVES, g_medidas[1]);
  glBeginQuery(GL_FRAGMENT_SHADER_INVOCATIONS, g_medidas[2]);
}
static void AcabarMedida(uint32_t juego, uint32_t n, uint32_t inst) {
  if (!dkgl::g_medir) return;
  static FILE* f = std::fopen((dkgl::g_carpeta + "/dibujos.txt").c_str(), "w");
  glEndQuery(GL_CLIPPING_INPUT_PRIMITIVES);
  glEndQuery(GL_CLIPPING_OUTPUT_PRIMITIVES);
  glEndQuery(GL_FRAGMENT_SHADER_INVOCATIONS);
  GLuint64 v[3];
  for (int i = 0; i < 3; ++i) glGetQueryObjectui64v(g_medidas[i], GL_QUERY_RESULT, &v[i]);
  std::fprintf(f, "%u juego %u n %u x%u entran %u salen %u pixeles %u\n", g_dibujo, juego, n, inst, uint32_t(v[0]), uint32_t(v[1]), uint32_t(v[2]));
}
static void CapturarVertices(uint32_t juego, uint32_t n, const std::function<void()>& dibujar) {
  if (!e_captura || !EnRango("CREW_VERT")) return;
  static GLuint buf = 0;
  if (!buf) { glCreateBuffers(1, &buf); glNamedBufferStorage(buf, 16 << 20, nullptr, GL_MAP_READ_BIT | GL_DYNAMIC_STORAGE_BIT); }
  std::vector<float> d(size_t(96) * 20, 0.0f);
  glNamedBufferSubData(buf, 0, d.size() * 4, d.data());
  glBindBufferBase(GL_TRANSFORM_FEEDBACK_BUFFER, 0, buf);
  glEnable(GL_RASTERIZER_DISCARD);
  glBeginTransformFeedback(GL_TRIANGLES); dibujar(); glEndTransformFeedback();
  glDisable(GL_RASTERIZER_DISCARD);
  if (void* m = glMapNamedBufferRange(buf, 0, d.size() * 4, GL_MAP_READ_BIT)) { std::memcpy(d.data(), m, d.size() * 4); glUnmapNamedBuffer(buf); }
  static FILE* f = std::fopen((dkgl::g_carpeta + "/vertices.txt").c_str(), "w");
  for (uint32_t i = 0; i < 96 && i < n * 3; ++i) {
    std::fprintf(f, "%u v%u", juego, i);
    for (int k = 0; k < 20; ++k) std::fprintf(f, "%s%g", k % 4 ? " " : " | ", d[i * 20 + k]);
    std::fputc('\n', f);
  }
  std::fflush(f);
}
// Pruebas: CREW_FOTO=a-b guarda el color 0 tras esos dibujos en fotos/NNNN.bin (medios flotantes, formato 32 de ve.py).
static void Fotografiar(uint32_t juego) {
  if (!EnRango("CREW_FOTO")) return;
  GLint v[4];
  glGetIntegerv(GL_VIEWPORT, v);
  const uint32_t w = std::max(16, v[0] + v[2]), h = std::max(16, v[1] + v[3]);
  std::vector<uint16_t> d(size_t(w) * h * 4);
  glBindFramebuffer(GL_READ_FRAMEBUFFER, E.fbo);
  glReadBuffer(GL_COLOR_ATTACHMENT0);
  glPixelStorei(GL_PACK_ALIGNMENT, 1);
  glReadPixels(0, 0, w, h, GL_RGBA, GL_HALF_FLOAT, d.data());
  char ruta[64];
  static uint32_t previo = 0, k = 0;  // CREW_FOTO_TODO: tambien las copias internas de cada dibujo, numeradas
  k = juego == previo ? k + 1 : 0, previo = juego;
  if (std::getenv("CREW_FOTO_TODO")) std::snprintf(ruta, sizeof(ruta), "/fotos/%04u_%02u.bin", juego, k);
  else std::snprintf(ruta, sizeof(ruta), "/fotos/%04u.bin", juego);
  if (FILE* f = std::fopen((dkgl::g_carpeta + ruta).c_str(), "wb")) {
    const uint32_t c[3] = {w, h, 32};
    std::fwrite(c, 4, 3, f);
    std::fwrite(d.data(), 2, d.size(), f);
    std::fclose(f);
  }
}
// Pruebas: CREW_LIMA=x,y (tantos por mil de la pantalla): busca los dibujos que dejan ahi un verde lima y guarda sus texturas.
static std::vector<std::string> g_notas(65536);
static int g_volcar = 0;  // cuadros que faltan para volcar las notas
static void BuscarLima(uint32_t juego) {
  static const char* donde = std::getenv("CREW_LIMA");
  static uint32_t x = 0, y = 0;
  static const bool si = donde && std::sscanf(donde, "%u,%u", &x, &y) == 2;
  if (!si) return;
  static int hallados = 0;
  GLint v[4];
  glGetIntegerv(GL_VIEWPORT, v);
  if (v[2] < 1000 || v[3] < 600 || v[2] > 1300 || hallados >= 40) return;
  static bool antes = false;
  bool ahora = false;
  float c[4];
  glBindFramebuffer(GL_READ_FRAMEBUFFER, E.fbo);
  glReadBuffer(GL_COLOR_ATTACHMENT0);
  glReadPixels(v[0] + v[2] * x / 1000, v[1] + v[3] * y / 1000, 1, 1, GL_RGBA, GL_FLOAT, c);
  ahora = c[1] > 0.55f && c[1] > c[2] + 0.3f && c[1] > c[0] + 0.05f && c[0] > 0.3f;
  if (ahora && !antes && !g_volcar) g_volcar = 3;
  if (ahora && !antes) {
    std::fprintf(stderr, "LIMA %d dibujo %u vp %d %d %d %d color %g %g %g %g\n  %s\n", hallados, juego, v[0], v[1], v[2], v[3], c[0], c[1], c[2], c[3],
                 g_notas[juego & 65535].c_str());
    std::fflush(stderr);
    for (GLuint u = 0; u < 32; ++u) {
      GLint t = 0, w = 0, h = 0;
      glActiveTexture(GL_TEXTURE0 + u);
      glGetIntegerv(GL_TEXTURE_BINDING_2D, &t);
      if (!t) continue;
      glGetTexLevelParameteriv(GL_TEXTURE_2D, 0, GL_TEXTURE_WIDTH, &w);
      glGetTexLevelParameteriv(GL_TEXTURE_2D, 0, GL_TEXTURE_HEIGHT, &h);
      if (w < 1 || h < 1 || w > 2048 || h > 2048) continue;
      std::vector<uint16_t> d(size_t(w) * h * 4);
      glPixelStorei(GL_PACK_ALIGNMENT, 1);
      glGetTexImage(GL_TEXTURE_2D, 0, GL_RGBA, GL_HALF_FLOAT, d.data());
      char ruta[80];
      std::snprintf(ruta, sizeof(ruta), "/fotos/lima%02d_t%02u.bin", hallados, u);
      if (FILE* f = std::fopen((dkgl::g_carpeta + ruta).c_str(), "wb")) {
        const uint32_t q[3] = {uint32_t(w), uint32_t(h), 32};
        std::fwrite(q, 4, 3, f);
        std::fwrite(d.data(), 2, d.size(), f);
        std::fclose(f);
      }
    }
    ++hallados;
  }
  antes = ahora;
}
void dkCmdBufDraw(DkCmdBuf o, DkPrimitive p, uint32_t n, uint32_t inst, uint32_t v0, uint32_t i0) {
  Grabar(o, [=, juego = dkgl::g_juego] {
    if (!Dibujable()) return;
    g_actual = juego;
    Aplicar();
    EmpezarMedida();
    TRAZA("dibujo n %u fbo %u vp %g %g %g %g tijera %u %u %u %u y %d\n", n, E.fbo, E.vp.x, E.vp.y, E.vp.width, E.vp.height,
          E.tijera.x, E.tijera.y, E.tijera.width, E.tijera.height, E.y_negada);
    glDrawArraysInstancedBaseInstance(kPrimitiva[p], v0, n, inst, i0);
    ++g_dibujo;
    AcabarMedida(juego, n, inst);
    Fotografiar(juego);
    BuscarLima(juego);
    CapturarVertices(juego, n, [&] { glDrawArraysInstancedBaseInstance(kPrimitiva[p], v0, n, inst, i0); });
    if (dkgl::g_tras_dibujo) dkgl::g_tras_dibujo(g_dibujo);
  });
}
void dkCmdBufDrawIndexed(DkCmdBuf o, DkPrimitive p, uint32_t n, uint32_t inst, uint32_t p0, int32_t v0, uint32_t i0) {
  Grabar(o, [=, juego = dkgl::g_juego] {
    uint32_t off = 0;
    MemBlock* b = BloqueDe(E.idx, off);
    if (!b || !Dibujable()) return;
    g_actual = juego;
    Aplicar();
    EmpezarMedida();
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, b->buf);
    static const GLenum t[] = {GL_UNSIGNED_BYTE, GL_UNSIGNED_SHORT, GL_UNSIGNED_INT};
    glDrawElementsInstancedBaseVertexBaseInstance(kPrimitiva[p], n, t[E.idx_formato],
                                                  reinterpret_cast<void*>(uintptr_t(off) + (uintptr_t(p0) << E.idx_formato)),
                                                  inst, v0, i0);
    ++g_dibujo;
    AcabarMedida(juego, n, inst);
    Fotografiar(juego);
    BuscarLima(juego);
    CapturarVertices(juego, n, [&] {
    glDrawElementsInstancedBaseVertexBaseInstance(kPrimitiva[p], n, t[E.idx_formato],
                                                  reinterpret_cast<void*>(uintptr_t(off) + (uintptr_t(p0) << E.idx_formato)),
                                                  inst, v0, i0);
    });
    if (dkgl::g_tras_dibujo) dkgl::g_tras_dibujo(g_dibujo);
  });
}
void dkCmdBufDispatchCompute(DkCmdBuf, uint32_t, uint32_t, uint32_t) {}
void dkCmdBufPushConstants(DkCmdBuf o, DkGpuAddr ubo, uint32_t, uint32_t off, uint32_t n, const void* d) {
  std::vector<uint8_t> v(static_cast<const uint8_t*>(d), static_cast<const uint8_t*>(d) + n);
  Grabar(o, [=, v = std::move(v)] { Escribir(ubo + off, v); });
}
void dkCmdBufPushData(DkCmdBuf o, DkGpuAddr a, const void* d, uint32_t n) {
  std::vector<uint8_t> v(static_cast<const uint8_t*>(d), static_cast<const uint8_t*>(d) + n);
  Grabar(o, [=, v = std::move(v)] { Escribir(a, v); });
}
void dkCmdBufCopyBuffer(DkCmdBuf o, DkGpuAddr a, DkGpuAddr b, uint32_t n) {
  Grabar(o, [=] {
    uint32_t x = 0, y = 0;
    MemBlock *p = BloqueDe(a, x), *q = BloqueDe(b, y);
    if (p && q) glCopyNamedBufferSubData(p->buf, q->buf, x, y, n);
  });
}
void dkCmdBufCopyImage(DkCmdBuf o, DkImageView const* a, DkImageRect const* ra, DkImageView const* b, DkImageRect const* rb,
                       uint32_t) {
  const Imagen x = Im(a->pImage), y = Im(b->pImage);
  const DkImageRect p = *ra, q = *rb;
  const uint32_t na = a->mipLevelOffset, nb = b->mipLevelOffset, ca = a->layerOffset, cb = b->layerOffset;
  Grabar(o, [=] {
    TRAZA("copia %u (%ux%u) %u,%u -> %u (%ux%u) %u,%u; %ux%u\n", x.tex, x.d.w, x.d.h, p.x, p.y, y.tex, y.d.w, y.d.h, q.x, q.y,
          p.width, p.height);
    glCopyImageSubData(x.tex, x.destino, na, p.x, p.y, p.z + ca, y.tex, y.destino, nb, q.x, q.y, q.z + cb, p.width, p.height,
                       std::max(1u, p.depth));
  });
}
void dkCmdBufBlitImage(DkCmdBuf o, DkImageView const* a, DkImageRect const* ra, DkImageView const* b, DkImageRect const* rb,
                       uint32_t fl, uint32_t) {
  const bool z = FormatoGl(Im(a->pImage).d.formato).fmt == GL_DEPTH_STENCIL;
  const VistaGrabada ga(a), gb(b), nada(nullptr);
  const DkImageRect p = *ra, q = *rb;
  const uint32_t ta = Im(a->pImage).tex, tb = Im(b->pImage).tex;
  Grabar(o, [=] {
    const GLuint fa = z ? MarcoDe({}, ga) : MarcoDe({ga}, nada), fb = z ? MarcoDe({}, gb) : MarcoDe({gb}, nada);
    TRAZA("blit %u %u,%u %ux%u -> %u %u,%u %ux%u\n", ta, p.x, p.y, p.width, p.height, tb, q.x, q.y, q.width, q.height);
    glDisable(GL_SCISSOR_TEST);
    glColorMaski(0, 1, 1, 1, 1);
    glDepthMask(1);
    glStencilMask(255);
    glBlitNamedFramebuffer(fa, fb, p.x, p.y, p.x + p.width, p.y + p.height, q.x, q.y, q.x + q.width, q.y + q.height,
                           z ? GL_DEPTH_BUFFER_BIT | GL_STENCIL_BUFFER_BIT : GL_COLOR_BUFFER_BIT,
                           (fl & DkBlitFlag_FilterLinear) && !z ? GL_LINEAR : GL_NEAREST);
    glEnable(GL_SCISSOR_TEST);
  });
}
void dkCmdBufCopyBufferToImage(DkCmdBuf o, DkCopyBuf const* s, DkImageView const* v, DkImageRect const* r, uint32_t) {
  const Imagen i = Im(v->pImage);
  const DkCopyBuf c = *s;
  const DkImageRect q = *r;
  const uint32_t nivel = v->mipLevelOffset, capa = v->layerOffset;
  const Formato f = FormatoGl(v->format ? uint32_t(v->format) : i.d.formato);
  Grabar(o, [=] {
    TRAZA("carga en %u (%ux%u) %u,%u %ux%u\n", i.tex, i.d.w, i.d.h, q.x, q.y, q.width, q.height);
    uint32_t off = 0;
    MemBlock* b = BloqueDe(c.addr, off);
    if (!b) {
      REG("copia a imagen desde fuera de memoria");
      return;
    }
    glBindBuffer(GL_PIXEL_UNPACK_BUFFER, b->buf);
    const bool plana = i.destino == GL_TEXTURE_2D;
    const uint32_t ajustada = (q.width + f.bloque - 1) / f.bloque * f.bytes, filas = (q.height + f.bloque - 1) / f.bloque;
    const uint32_t fila = c.rowLength ? c.rowLength : ajustada;
    const uint32_t rodaja = c.imageHeight ? c.imageHeight : fila * filas;
    for (uint32_t d = 0; d < std::max(1u, q.depth); ++d) {
      const uintptr_t base = off + uintptr_t(rodaja) * d;
      if (!f.tipo) {
        const bool junta = fila == ajustada;
        for (uint32_t y = 0; y < (junta ? 1u : filas); ++y) {
          const uint32_t alto = junta ? q.height : std::min(4u, q.height - y * 4);
          const uint32_t bytes = junta ? ajustada * filas : ajustada;
          const void* p = reinterpret_cast<const void*>(base + uintptr_t(fila) * y);
          if (plana) glCompressedTextureSubImage2D(i.tex, nivel, q.x, q.y + y * 4, q.width, alto, f.interno, bytes, p);
          else glCompressedTextureSubImage3D(i.tex, nivel, q.x, q.y + y * 4, q.z + capa + d, q.width, alto, 1, f.interno, bytes, p);
        }
      } else {
        glPixelStorei(GL_UNPACK_ROW_LENGTH, fila / f.bytes);
        const void* p = reinterpret_cast<const void*>(base);
        if (plana) glTextureSubImage2D(i.tex, nivel, q.x, q.y, q.width, q.height, f.fmt, f.tipo, p);
        else glTextureSubImage3D(i.tex, nivel, q.x, q.y, q.z + capa + d, q.width, q.height, 1, f.fmt, f.tipo, p);
        glPixelStorei(GL_UNPACK_ROW_LENGTH, 0);
      }
    }
    glBindBuffer(GL_PIXEL_UNPACK_BUFFER, 0);
  });
}
void dkCmdBufCopyImageToBuffer(DkCmdBuf o, DkImageView const* v, DkImageRect const* r, DkCopyBuf const* s, uint32_t) {
  { const uint32_t t = Im(v->pImage).tex, w = r->width, h = r->height; Grabar(o, [=] { TRAZA("lectura de %u %ux%u\n", t, w, h); }); }
  const Imagen i = Im(v->pImage);
  const DkCopyBuf c = *s;
  const DkImageRect q = *r;
  const uint32_t nivel = v->mipLevelOffset, capa = v->layerOffset;
  const Formato f = FormatoGl(i.d.formato);
  Grabar(o, [=] {
    uint32_t off = 0;
    MemBlock* b = BloqueDe(c.addr, off);
    if (!b) {
      REG("copia de imagen a fuera de memoria");
      return;
    }
    glBindBuffer(GL_PIXEL_PACK_BUFFER, b->buf);
    const uint32_t fila = c.rowLength ? c.rowLength : q.width * f.bytes;
    glPixelStorei(GL_PACK_ROW_LENGTH, fila / f.bytes);
    glGetTextureSubImage(i.tex, nivel, q.x, q.y, q.z + capa, q.width, q.height, std::max(1u, q.depth), f.fmt, f.tipo,
                         b->bytes - off, reinterpret_cast<void*>(uintptr_t(off)));
    glPixelStorei(GL_PACK_ROW_LENGTH, 0);
    glBindBuffer(GL_PIXEL_PACK_BUFFER, 0);
    if (f.tipo == GL_UNSIGNED_INT_24_8) {  // deko3d: la profundidad en los 24 bits bajos y la plantilla arriba
      uint32_t* w = reinterpret_cast<uint32_t*>(static_cast<uint8_t*>(b->cpu) + off);
      glFinish();
      for (size_t k = 0, n = size_t(fila / 4) * q.height; k < n; ++k) w[k] = (w[k] >> 8) | (w[k] << 24);
    }
  });
}
void dkCmdBufReportCounter(DkCmdBuf o, DkCounter t, DkGpuAddr a) {
  Grabar(o, [=] {
    uint64_t v[2] = {0, 0};
    if (t == DkCounter_SamplesPassed) {
      if (!g_consulta) glGenQueries(1, &g_consulta);
      if (g_consulta_abierta) {
        GLuint64 n = 0;
        glEndQuery(GL_SAMPLES_PASSED);
        glGetQueryObjectui64v(g_consulta, GL_QUERY_RESULT, &n);
        g_muestras += n;
      }
      glBeginQuery(GL_SAMPLES_PASSED, g_consulta);
      g_consulta_abierta = true;
      v[0] = g_muestras;
    }
    v[1] = Tiempo();
    uint32_t off = 0;
    if (MemBlock* b = BloqueDe(a, off)) std::memcpy(b->cpu + off, v, 16);
  });
}
void dkCmdBufResetCounter(DkCmdBuf o, DkCounter) {
  Grabar(o, [] { g_muestras = 0; });
}

// ---- Cola
DkQueue dkQueueCreate(DkQueueMaker const*) { return new Queue{}; }
void dkQueueDestroy(DkQueue q) { delete q; }
bool dkQueueIsInErrorState(DkQueue) { return false; }
void dkQueueWaitFence(DkQueue, DkFence*) {}
void dkQueueSignalFence(DkQueue, DkFence* f, bool) { *reinterpret_cast<uint64_t*>(f) = 0xFE; }
void dkQueueSubmitCommands(DkQueue, DkCmdList l) {
  EnGl([=] {
    for (auto& f : *reinterpret_cast<Lista*>(l)) f();
  });
}
void dkQueueFlush(DkQueue) { EnGl([] { glFlush(); }); }
void dkQueueWaitIdle(DkQueue) { EnGl([] { glFinish(); }); }
DkResult dkFenceWait(DkFence* f, int64_t) {
  auto* e = reinterpret_cast<uint64_t*>(f);
  if (*e == 0xFE) {
    EnGl([] { glFinish(); });
    *e = 0xFF;
  }
  return DkResult_Success;
}
void dkMultisampleStateSetLocations(DkMultisampleState*, DkSampleLocation const*, uint32_t) {}
DkSwapchain dkSwapchainCreate(DkSwapchainMaker const* m) { 
  auto* s = new Swapchain{int(m->numImages), 0, reinterpret_cast<HWND>(m->nativeWindow), nullptr, {}};
  for (uint32_t i = 0; i < m->numImages; ++i) s->imagenes.push_back(*m->pImages[i]);
  if (s->ventana) EnGl([=] {
    s->dc = GetDC(s->ventana);
    PIXELFORMATDESCRIPTOR p{sizeof(p), 1, PFD_DRAW_TO_WINDOW | PFD_SUPPORT_OPENGL | PFD_DOUBLEBUFFER, PFD_TYPE_RGBA, 32};  // sin doble bufer la ventana sale negra
    if (!GetPixelFormat(s->dc) && !SetPixelFormat(s->dc, GetPixelFormat(g_disp->dc), &p)) REG("SetPixelFormat de la ventana: %lu", GetLastError());
    if (!wglMakeCurrent(s->dc, g_disp->gl)) {
      REG("la ventana no admite el contexto: %lu", GetLastError());
      wglMakeCurrent(g_disp->dc, g_disp->gl);
      s->dc = nullptr;
      return;
    }
    using Intervalo = BOOL(WINAPI*)(int);
    if (auto f = reinterpret_cast<Intervalo>(wglGetProcAddress("wglSwapIntervalEXT"))) f(0);
  });
  return s;
}
void dkSwapchainDestroy(DkSwapchain s) {
  EnGl([=] {
    if (s->dc) wglMakeCurrent(g_disp->dc, g_disp->gl);
  });
  delete s;
}
void dkSwapchainAcquireImage(DkSwapchain s, int* i, DkFence*) {
  *i = s->i;
  s->i = (s->i + 1) % s->n;
}
void dkSwapchainSetSwapInterval(DkSwapchain, uint32_t) {}
int dkQueueAcquireImage(DkQueue, DkSwapchain s) {
  int i;
  dkSwapchainAcquireImage(s, &i, nullptr);
  return i;
}
void dkQueuePresentImage(DkQueue, DkSwapchain s, int n) {
  if (s->dc) EnGl([=] {
    DkImageView v{};
    v.pImage = &s->imagenes[n];
    const DkImageView* p = &v;
    const GLuint f = Marco(&p, 1, nullptr);
    const Disposicion& d = Im(v.pImage).d;
    glDisable(GL_SCISSOR_TEST);
    RECT r{};
    GetClientRect(s->ventana, &r);  // llena la ventana, mida lo que mida
    const int an = std::max<int>(r.right, 1), al = std::max<int>(r.bottom, 1);
    glBlitNamedFramebuffer(f, 0, 0, 0, d.w, d.h, 0, al, an, 0, GL_COLOR_BUFFER_BIT, an == int(d.w) && al == int(d.h) ? GL_NEAREST : GL_LINEAR);
    glEnable(GL_SCISSOR_TEST);
    // Pruebas: CREW_PRESENTA=n guarda uno de cada n cuadros presentados en logs/pantalla.ppm (la mitad de lineas y columnas)
    static const int cada = getenv("CREW_PRESENTA") ? atoi(getenv("CREW_PRESENTA")) : 0;
    static int presentados = 0;
    // y todos, numerados, en logs/rafaga mientras exista el archivo logs/rafaga/si
    ++presentados;
    const bool rafaga = cada && GetFileAttributesA((dkgl::g_carpeta + "/rafaga/si").c_str()) != INVALID_FILE_ATTRIBUTES;
    if (cada && (rafaga || presentados % cada == 0)) {
      std::vector<uint8_t> t(size_t(d.w) * d.h * 4), p;
      glGetTextureSubImage(Im(v.pImage).tex, 0, 0, 0, 0, d.w, d.h, 1, GL_RGBA, GL_UNSIGNED_BYTE, GLsizei(t.size()), t.data());
      for (uint32_t y = 0; y + 1 < d.h; y += 2)
        for (uint32_t x = 0; x + 1 < d.w; x += 2) p.insert(p.end(), &t[(size_t(y) * d.w + x) * 4], &t[(size_t(y) * d.w + x) * 4 + 3]);
      char numero[32];
      std::snprintf(numero, sizeof(numero), "/rafaga/%06d.ppm", presentados);
      if (FILE* f = std::fopen((dkgl::g_carpeta + (rafaga ? numero : "/pantalla.ppm")).c_str(), "wb")) {
        std::fprintf(f, "P6\n%u %u\n255\n", d.w / 2, d.h / 2);
        std::fwrite(p.data(), 1, p.size(), f);
        std::fclose(f);
      }
    }
    SwapBuffers(s->dc);
    if (static const bool nota = std::getenv("CREW_LIMA") != nullptr; nota && !g_volcar) {  // tambien a mano: crear logs/fotos/volcar
      if (std::remove((dkgl::g_carpeta + "/fotos/volcar").c_str()) == 0) g_volcar = 1;
    }
    if (g_volcar && --g_volcar == 0) {
      static int cual = 0;
      char ruta[80];
      std::snprintf(ruta, sizeof(ruta), "/fotos/notas%02d.txt", cual++);
      if (FILE* f = std::fopen((dkgl::g_carpeta + ruta).c_str(), "w")) {
        const uint32_t fin = dkgl::g_juego;
        for (uint32_t i = fin > 60000 ? fin - 60000 : 1; i <= fin; ++i) std::fprintf(f, "%u %s\n", i, g_notas[i & 65535].c_str());
        std::fclose(f);
      }
    }
  });
}
}

namespace dkgl {
void EmpezarFotograma() { g_dibujo = 0; }
uint32_t Dibujos() { return g_dibujo; }
void Nota(std::string texto) {
  SYSTEMTIME t;
  GetLocalTime(&t);
  char hora[24];
  std::snprintf(hora, sizeof(hora), "%02d:%02d:%02d.%03d ", t.wHour, t.wMinute, t.wSecond, t.wMilliseconds);
  g_notas[++g_juego & 65535] = hora + std::move(texto);
}
}  // namespace dkgl
