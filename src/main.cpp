// =============================================================================
//  Acasia - main.cpp  (Punto de entrada)
//
//  Abre la base de datos en data\acasia.db, crea los servicios y la ventana
//  principal. Toda la aplicacion es 100% portable y facil de respaldar.
// =============================================================================
#include <windows.h>
#include <commctrl.h>

#include <exception>
#include <string>

#include "DatabaseManager.h"
#include "Servicios.h"
#include "SplashScreen.h"
#include "UiUtil.h"
#include "VentanaPrincipal.h"

namespace {

std::wstring rutaBaseDatos() {
    std::wstring base = Ui::carpetaBaseProyecto() + L"\\data";
    CreateDirectoryW(base.c_str(), nullptr);
    return base + L"\\acasia.db";
}

}  // namespace

int WINAPI wWinMain(HINSTANCE instancia, HINSTANCE, LPWSTR, int modoVentana) {
    INITCOMMONCONTROLSEX icc = {};
    icc.dwSize = sizeof(icc);
    icc.dwICC = ICC_TAB_CLASSES | ICC_LISTVIEW_CLASSES | ICC_BAR_CLASSES | ICC_STANDARD_CLASSES;
    InitCommonControlsEx(&icc);
    Ui::inicializar();

    const std::wstring ruta = rutaBaseDatos();
    DatabaseManager& db = DatabaseManager::instance();
    try {
        db.open(Texto::aUtf8(ruta));
    } catch (const std::exception& e) {
        MessageBoxW(nullptr, (L"No se pudo abrir la base de datos:\n" + Texto::aWide(e.what())).c_str(), L"Acasia",
                    MB_OK | MB_ICONERROR);
        Ui::finalizar();
        return 1;
    }

    int exitCode = 0;
    {
        Servicios servicios(db);
        VentanaPrincipal ventana(servicios, ruta);
        if (!ventana.crear(instancia, modoVentana, false)) {
            MessageBoxW(nullptr, L"No se pudo crear la ventana principal.", L"Acasia", MB_OK | MB_ICONERROR);
            Ui::finalizar();
            return 1;
        }
        if (!SplashScreen::mostrar(instancia, 3000)) {
            Ui::finalizar();
            return 0;
        }
        ventana.mostrar(modoVentana);

        MSG msg;
        while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
            if (msg.message == WM_KEYDOWN && IsWindowEnabled(ventana.hwnd())) {
                if (msg.wParam == VK_F5) {
                    ventana.refrescarActual();
                    continue;
                }
                const bool ctrl = (GetKeyState(VK_CONTROL) & 0x8000) != 0;
                const bool alt = (GetKeyState(VK_MENU) & 0x8000) != 0;
                const bool shift = (GetKeyState(VK_SHIFT) & 0x8000) != 0;
                // Excluir AltGr (Ctrl+Alt en teclados ES/LatAm) para no secuestrar @, #, |, ~, €
                if (ctrl && !alt && !shift) {
                    if (msg.wParam == 'T') {
                        ventana.cambiarTasaRapida();
                        continue;
                    }
                    if (msg.wParam >= '1' && msg.wParam <= '7') {
                        ventana.irAPestana(static_cast<int>(msg.wParam - '1'));
                        continue;
                    }
                }
            }
            if (!IsDialogMessageW(ventana.hwnd(), &msg)) {
                TranslateMessage(&msg);
                DispatchMessageW(&msg);
            }
        }
        exitCode = static_cast<int>(msg.wParam);
    }
    Ui::finalizar();
    return exitCode;
}
