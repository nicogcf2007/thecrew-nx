// Prueba automatica: entra sola en la partida, conduce y mide. La usan la consola y el PC.
#pragma once
#include <cstdint>
#include <filesystem>
#include <functional>
#include <string>

namespace rex {
class Runtime;
}
namespace thecrew {
// Mide cada 5 s y escribe carpeta/medida.txt. A los `minutos` de llegar al mundo llama a fin o, con cede, da el mando al
// jugador y sigue midiendo hasta que el cierre (+ y - pulsados 3 s llaman a fin).
void IniciaPrueba(rex::Runtime* runtime, std::filesystem::path carpeta, int minutos, bool cede,
                  std::function<void()> fin);
void TerminaPrueba();
void OlvidaTirones();  // solo en la Switch: al cerrar
bool EnEstado(const char* texto);  // si el estado del juego contiene ese texto («Freeride»)
void Avisa(const std::string& t);  // a medida.txt, con la siguiente linea
// Medida de relojes (relojes.cpp)
void RelojesMando(uint8_t* estado);
void RelojesCuadro();
void RelojesSuelta();
// Reparto de prioridades entre los hilos del juego (hilos.cpp): B (true) o el normal
void RepartoB(bool pon);
void ApuntaPrincipal();
void IniciaMuestra();  // solo en el PC (muestra.cpp): apunta donde pasa el tiempo cada hilo
}  // namespace thecrew
