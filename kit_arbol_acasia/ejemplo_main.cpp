// =============================================================================
//  ejemplo_main.cpp - Ejemplo minimo de uso del kit AcasiaSplash
// =============================================================================
#include <windows.h>

#include "AcasiaSplash.h"

int WINAPI wWinMain(HINSTANCE instancia, HINSTANCE, LPWSTR, int) {
    // 1. Crea tu ventana principal OCULTA aqui si quieres que aparezca al instante
    //    apenas terminen los 3 segundos de animacion.

    // 2. Configura y muestra el arbol animado
    AcasiaSplash::Config cfg;
    cfg.duracionMs = 3000;
    cfg.titulo = L"M I   P R O G R A M A";
    cfg.subtitulo = L"Sistema de Gestión";

    // Paleta opcional (si se omite usa Obsidian Velvet & Rose-Gold por defecto):
    cfg.colorFondo = RGB(11, 12, 17);
    cfg.colorArbol = RGB(246, 244, 248);
    cfg.colorAcento = RGB(224, 122, 104);
    cfg.colorSubtitulo = RGB(156, 162, 184);
    cfg.colorBorde = RGB(78, 48, 52);

    // Tambien puedes dejar titulo = L"" y subtitulo = L"" para mostrar solo el arbol,
    // o usar cfg.rutaBmpArchivo = L"acasia_splash.bmp" y cfg.recursoBitmapId = 0 si no usas .rc.

    AcasiaSplash::mostrar(instancia, cfg);

    // 3. Muestra aqui tu ventana principal:
    //    ShowWindow(hwndPrincipal, modoVentana);
    //    UpdateWindow(hwndPrincipal);
    return 0;
}
