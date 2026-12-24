// deko3d sobre OpenGL en el PC (dkgl.cpp): lo que la prueba necesita aparte de deko3d.h
#pragma once
#include <cstdint>
#include <functional>
#include <string>

namespace dkgl {
extern int g_errores;          // errores de OpenGL y shaders que no compilan
extern std::string g_carpeta;  // donde van opengl.txt y los shaders que no compilan
extern std::function<void(uint32_t)> g_tras_dibujo;
extern uint32_t g_juego;     // numero del dibujo del juego que se esta grabando
void Nota(std::string texto);  // la app en vivo: numera el dibujo que viene y guarda su descripcion (CREW_LIMA)
extern bool g_medir;         // medidas por dibujo en dibujos.txt
void EmpezarFotograma();
uint32_t Dibujos();
}  // namespace dkgl
