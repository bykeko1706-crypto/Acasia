// =============================================================================
//  Acasia - Pestana.cpp  (Pagina base con Double-Buffering GDI)
// =============================================================================
#include "Pestana.h"

#include "UiUtil.h"

namespace {
const wchar_t* const kClasePestana = L"AcasiaPestana";
}

bool Pestana::registrarClase(HINSTANCE instancia) {
    static bool registrada = false;
    if (registrada) return true;

    WNDCLASSEXW wc = {};
    wc.cbSize = sizeof(wc);
    wc.style = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc = &Pestana::procVentana;
    wc.hInstance = instancia;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hbrBackground = nullptr;  // el fondo se pinta en WM_PAINT con double-buffer
    wc.lpszClassName = kClasePestana;
    if (!RegisterClassExW(&wc)) return false;
    registrada = true;
    return true;
}

bool Pestana::crear(HWND padre, HINSTANCE instancia) {
    if (!registrarClase(instancia)) return false;
    hwnd_ = CreateWindowExW(WS_EX_CONTROLPARENT, kClasePestana, L"", WS_CHILD | WS_CLIPCHILDREN | WS_CLIPSIBLINGS,
                            0, 0, 0, 0, padre, nullptr, instancia, this);
    return hwnd_ != nullptr;
}

LRESULT CALLBACK Pestana::procVentana(HWND h, UINT mensaje, WPARAM wp, LPARAM lp) {
    Pestana* p = nullptr;
    if (mensaje == WM_NCCREATE) {
        CREATESTRUCTW* cs = reinterpret_cast<CREATESTRUCTW*>(lp);
        p = static_cast<Pestana*>(cs->lpCreateParams);
        SetWindowLongPtrW(h, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(p));
        if (p) p->hwnd_ = h;
    } else {
        p = reinterpret_cast<Pestana*>(GetWindowLongPtrW(h, GWLP_USERDATA));
    }
    if (!p) return DefWindowProcW(h, mensaje, wp, lp);

    switch (mensaje) {
        case WM_CREATE:
            p->alCrear();
            return 0;

        case WM_SIZE:
            p->alRedimensionar(LOWORD(lp), HIWORD(lp));
            return 0;

        case WM_ERASEBKGND:
            return 1;

        case WM_PAINT: {
            PAINTSTRUCT ps;
            HDC dcScreen = BeginPaint(h, &ps);
            RECT rc;
            GetClientRect(h, &rc);
            const int ancho = rc.right - rc.left;
            const int alto = rc.bottom - rc.top;
            if (ancho > 0 && alto > 0) {
                HDC dcMem = CreateCompatibleDC(dcScreen);
                HBITMAP bmp = CreateCompatibleBitmap(dcScreen, ancho, alto);
                if (dcMem && bmp) {
                    HGDIOBJ oldBmp = SelectObject(dcMem, bmp);
                    FillRect(dcMem, &rc, Ui::brochaFondoPagina());
                    p->alPintar(dcMem, rc);
                    BitBlt(dcScreen, 0, 0, ancho, alto, dcMem, 0, 0, SRCCOPY);
                    SelectObject(dcMem, oldBmp);
                } else {
                    FillRect(dcScreen, &rc, Ui::brochaFondoPagina());
                    p->alPintar(dcScreen, rc);
                }
                if (bmp) DeleteObject(bmp);
                if (dcMem) DeleteDC(dcMem);
            }
            EndPaint(h, &ps);
            return 0;
        }

        case WM_CTLCOLOREDIT:
        case WM_CTLCOLORLISTBOX: {
            HDC dc = reinterpret_cast<HDC>(wp);
            SetBkMode(dc, OPAQUE);
            SetBkColor(dc, Ui::Color::FondoCampo);
            SetTextColor(dc, Ui::Color::TextoPrincipal);
            return reinterpret_cast<LRESULT>(Ui::brochaCampo());
        }

        case WM_CTLCOLORSTATIC: {
            HDC dc = reinterpret_cast<HDC>(wp);
            HWND ctl = reinterpret_cast<HWND>(lp);
            SetBkMode(dc, OPAQUE);
            SetTextColor(dc, Ui::Color::TextoPrincipal);
            wchar_t clase[32] = L"";
            GetClassNameW(ctl, clase, 32);
            if (_wcsicmp(clase, L"EDIT") == 0) {
                SetBkColor(dc, Ui::Color::FondoCampo);
                return reinterpret_cast<LRESULT>(Ui::brochaCampo());
            }
            if (Ui::esEtiquetaEnTarjeta(ctl)) {
                SetBkColor(dc, Ui::Color::Superficie);
                return reinterpret_cast<LRESULT>(Ui::brochaSuperficie());
            } else {
                SetBkColor(dc, Ui::Color::FondoPagina);
                return reinterpret_cast<LRESULT>(Ui::brochaFondoPagina());
            }
        }

        case WM_COMMAND:
            p->alComando(LOWORD(wp), HIWORD(wp), reinterpret_cast<HWND>(lp));
            return 0;

        case WM_NOTIFY:
            return p->alNotificar(reinterpret_cast<NMHDR*>(lp));
    }
    return DefWindowProcW(h, mensaje, wp, lp);
}
