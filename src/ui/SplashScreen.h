// =============================================================================
//  Acasia - SplashScreen.h  (Pantalla de Bienvenida Animada)
// =============================================================================
#pragma once

#include <windows.h>

namespace SplashScreen {

// Muestra la pantalla animada de bienvenida de Acasia durante `duracionMs` (por defecto 3000 ms).
// Permite saltar con clic o tecla Esc / Enter / Espacio.
// Devuelve false si se recibio WM_QUIT durante el splash.
bool mostrar(HINSTANCE instancia, int duracionMs = 3000);

}  // namespace SplashScreen
