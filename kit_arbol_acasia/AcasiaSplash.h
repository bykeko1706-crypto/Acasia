// =============================================================================
//  AcasiaSplash.h - Modulo independiente del arbol animado de Acasia (Win32)
//
//  Cero dependencias internas: solo requiere C++17 y Win32 estandar (gdi32, user32).
// =============================================================================
#pragma once

#include <windows.h>

#include <string>

namespace AcasiaSplash {

struct Config {
    int duracionMs = 3000;
    int anchoBase = 820;
    int altoBase = 458;
    int cantidadHojas = 68;

    // Carga por recurso .rc (0 para omitir recurso y cargar solo desde archivo)
    UINT recursoBitmapId = 102;
    // Ruta alternativa o de respaldo al .bmp si no se incrusto como recurso
    std::wstring rutaBmpArchivo = L"";

    // Texto editorial en el lateral derecho (dejar vacio para ocultar)
    std::wstring titulo = L"A C A S I A";
    std::wstring subtitulo = L"Gestión Operativa 3D";

    // Paleta configurable (por defecto Obsidian Velvet & Rose-Gold)
    COLORREF colorFondo = RGB(11, 12, 17);
    COLORREF colorArbol = RGB(246, 244, 248);
    COLORREF colorAcento = RGB(224, 122, 104);
    COLORREF colorSubtitulo = RGB(156, 162, 184);
    COLORREF colorBorde = RGB(78, 48, 52);

    bool mostrarBarraProgreso = true;
    bool permitirSaltar = true;
};

// Muestra la animacion con configuracion personalizada.
void mostrar(HINSTANCE instancia, const Config& cfg);

// Atajo rapido usando configuracion por defecto y duracion en milisegundos.
void mostrar(HINSTANCE instancia, int duracionMs = 3000);

}  // namespace AcasiaSplash
