// =============================================================================
//  Acasia - SplashScreen.h  (Pantalla de Bienvenida Animada)
// =============================================================================
#pragma once

#include <windows.h>

namespace SplashScreen {

// Muestra la pantalla animada de bienvenida de Acasia durante `duracionMs` (por defecto 3000 ms).
// Permite saltar con clic o tecla Esc / Enter / Espacio.
void mostrar(HINSTANCE instancia, int duracionMs = 3000);

// Auxiliar para pruebas visuales: renderiza un fotograma exacto (en segundos) a un BMP 32-bit en disco.
bool capturarFotogramaPrueba(HINSTANCE instancia, const wchar_t* rutaBmp, int ancho, int alto, double tiempoSeg);

}  // namespace SplashScreen
