// =============================================================================
//  Acasia - main.cpp  (Punto de entrada)
//
//  Abre la base de datos, crea los servicios y la ventana principal.
//  La base de datos vive en la carpeta data\pixelstudio.db del proyecto para
//  que toda la aplicacion sea 100% portable y facil de respaldar.
// =============================================================================
#include <windows.h>
#include <commctrl.h>

#include <cwchar>
#include <exception>
#include <string>

#include "DatabaseManager.h"
#include "Servicios.h"
#include "SplashScreen.h"
#include "UiUtil.h"
#include "VentanaPrincipal.h"

namespace {

std::wstring rutaBaseDatos() {
    wchar_t buffer[MAX_PATH] = L"";
    const DWORD k = GetModuleFileNameW(nullptr, buffer, MAX_PATH);
    std::wstring base(buffer, k);
    const size_t barra = base.find_last_of(L"\\/");
    base = (barra == std::wstring::npos) ? std::wstring(L".") : base.substr(0, barra);

    // Si el ejecutable corre desde \build, subir a la raiz del proyecto
    const size_t barraPadre = base.find_last_of(L"\\/");
    if (barraPadre != std::wstring::npos && _wcsicmp(base.substr(barraPadre + 1).c_str(), L"build") == 0) {
        base = base.substr(0, barraPadre);
    }

    base += L"\\data";
    CreateDirectoryW(base.c_str(), nullptr);
    return base + L"\\pixelstudio.db";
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
        try {
            db.execute("UPDATE InventarioFilamentos SET precio_venta_gramo = costo_por_gramo "
                       "WHERE ABS(precio_venta_gramo - costo_por_gramo) > 0.00001;");
            db.execute("UPDATE Configuracion SET valor = 'Acasia' "
                       "WHERE clave = 'nombre_taller' AND valor IN ('Pixel Studio', 'Axis3D Pro', 'Pixel Studio 3D', 'KRONOS', 'Señorita P');");
        } catch (...) {}
    } catch (const std::exception& e) {
        MessageBoxW(nullptr, (L"No se pudo abrir la base de datos:\n" + Texto::aWide(e.what())).c_str(), L"Acasia",
                    MB_OK | MB_ICONERROR);
        return 1;
    }

    Servicios servicios(db);
    VentanaPrincipal ventana(servicios, ruta);
    if (!ventana.crear(instancia, modoVentana, false)) {
        MessageBoxW(nullptr, L"No se pudo crear la ventana principal.", L"Acasia", MB_OK | MB_ICONERROR);
        return 1;
    }
    SplashScreen::mostrar(instancia, 3000);
    ventana.mostrar(modoVentana);

    MSG msg;
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        if (msg.message == WM_KEYDOWN && IsWindowEnabled(ventana.hwnd())) {
            if (msg.wParam == VK_F5) {
                ventana.refrescarActual();
                continue;
            }
            if ((GetKeyState(VK_CONTROL) & 0x8000) != 0) {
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
    return static_cast<int>(msg.wParam);
}
