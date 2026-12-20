// =============================================================================
//  Acasia - UiUtil.cpp  (Utilidades y Sistema Visual Moderno Win32)
// =============================================================================
#include "UiUtil.h"

#include <commdlg.h>
#include <objbase.h>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <cwchar>
#include <exception>
#include <sstream>

#include "DatabaseManager.h"
#include "Entidades.h"
#include "Util.h"

namespace Ui {

namespace {

int g_dpi = 96;
HFONT g_fuentes[5] = {nullptr, nullptr, nullptr, nullptr, nullptr};
HBRUSH g_brochaFondo = nullptr;
HBRUSH g_brochaSuperficie = nullptr;
HBRUSH g_brochaCampo = nullptr;

const wchar_t* const kPropEnTarjeta = L"AcasiaEnTarjeta";
const wchar_t* const kPropEstiloBoton = L"AcasiaEstiloBoton";
const wchar_t* const kPropHoverBoton = L"AcasiaHoverBoton";
const wchar_t* const kPropProcOriginal = L"AcasiaProcOriginal";

HFONT crearFuente(int puntos, int peso) {
    LOGFONTW lf = {};
    lf.lfHeight = -MulDiv(puntos, g_dpi, 72);
    lf.lfWeight = peso;
    lf.lfCharSet = DEFAULT_CHARSET;
    lf.lfQuality = CLEARTYPE_QUALITY;
    std::wcsncpy(lf.lfFaceName, L"Segoe UI", LF_FACESIZE - 1);
    return CreateFontIndirectW(&lf);
}

std::string agrupar(const std::string& numero) {
    std::string signo;
    std::string resto = numero;
    if (!resto.empty() && resto[0] == '-') {
        signo = "-";
        resto = resto.substr(1);
    }
    const size_t punto = resto.find('.');
    std::string entero = punto == std::string::npos ? resto : resto.substr(0, punto);
    const std::string decimales = punto == std::string::npos ? "" : resto.substr(punto);
    std::string con;
    int contador = 0;
    for (size_t i = entero.size(); i > 0; --i) {
        con.insert(con.begin(), entero[i - 1]);
        if (++contador % 3 == 0 && i > 1) con.insert(con.begin(), ',');
    }
    return signo + con + decimales;
}

std::string montoConSigno(double monto, const std::string& prefijo) {
    if (std::fabs(monto) < 0.005) monto = 0.0;
    const std::string cuerpo = agrupar(Util::formato(std::fabs(monto), 2));
    return (monto < 0 ? "-" : "") + prefijo + cuerpo;
}

LRESULT CALLBACK procBotonModerno(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
    WNDPROC orig = reinterpret_cast<WNDPROC>(GetPropW(h, kPropProcOriginal));
    switch (msg) {
        case WM_MOUSEMOVE: {
            if (!GetPropW(h, kPropHoverBoton)) {
                SetPropW(h, kPropHoverBoton, reinterpret_cast<HANDLE>(1));
                TRACKMOUSEEVENT tme = {};
                tme.cbSize = sizeof(tme);
                tme.dwFlags = TME_LEAVE;
                tme.hwndTrack = h;
                TrackMouseEvent(&tme);
                InvalidateRect(h, nullptr, FALSE);
            }
            break;
        }
        case WM_MOUSELEAVE: {
            RemovePropW(h, kPropHoverBoton);
            InvalidateRect(h, nullptr, FALSE);
            break;
        }
        case WM_SETCURSOR:
            if (IsWindowEnabled(h)) {
                SetCursor(LoadCursorW(nullptr, IDC_HAND));
                return TRUE;
            }
            break;
        case WM_ENABLE:
        case WM_SETTEXT:
        case WM_LBUTTONDOWN:
        case WM_LBUTTONUP:
        case WM_SETFOCUS:
        case WM_KILLFOCUS: {
            LRESULT res = CallWindowProcW(orig, h, msg, wp, lp);
            InvalidateRect(h, nullptr, FALSE);
            return res;
        }
        case WM_ERASEBKGND:
            return 1;
        case WM_PAINT: {
            PAINTSTRUCT ps;
            HDC dc = BeginPaint(h, &ps);
            RECT rc;
            GetClientRect(h, &rc);

            FillRect(dc, &rc, esEtiquetaEnTarjeta(h) ? brochaSuperficie() : brochaFondoPagina());

            const EstiloBoton estilo = static_cast<EstiloBoton>(
                reinterpret_cast<INT_PTR>(GetPropW(h, kPropEstiloBoton)));
            const bool habilitado = IsWindowEnabled(h) != FALSE;
            const bool hover = GetPropW(h, kPropHoverBoton) != nullptr;
            const LRESULT estado = SendMessageW(h, BM_GETSTATE, 0, 0);
            const bool presionado = (estado & BST_PUSHED) != 0;

            COLORREF bg = Color::Superficie;
            COLORREF borde = Color::BordeTarjeta;
            COLORREF textoColor = Color::TextoPrincipal;

            if (!habilitado) {
                bg = RGB(22, 24, 34);
                borde = RGB(40, 44, 60);
                textoColor = RGB(104, 110, 130);
            } else {
                switch (estilo) {
                    case EstiloBoton::Primario:
                        bg = (hover || presionado) ? RGB(172, 74, 62) : RGB(196, 92, 76);
                        borde = Color::SidebarActivo;
                        textoColor = RGB(255, 250, 248);
                        break;
                    case EstiloBoton::Exito:
                        bg = (hover || presionado) ? RGB(18, 122, 84) : RGB(24, 148, 102);
                        borde = Color::Exito;
                        textoColor = RGB(255, 252, 248);
                        break;
                    case EstiloBoton::Peligro:
                        bg = (hover || presionado) ? RGB(72, 28, 38) : Color::PeligroFondo;
                        borde = Color::Peligro;
                        textoColor = Color::PeligroHover;
                        break;
                    case EstiloBoton::Secundario:
                    default:
                        bg = presionado ? RGB(48, 52, 72) : (hover ? RGB(38, 42, 60) : RGB(30, 33, 46));
                        borde = hover ? Color::SidebarActivo : Color::BordeTarjeta;
                        textoColor = Color::TextoPrincipal;
                        break;
                }
            }

            HBRUSH br = CreateSolidBrush(bg);
            HPEN pen = CreatePen(PS_SOLID, 1, borde);
            HGDIOBJ oldBr = SelectObject(dc, br);
            HGDIOBJ oldPen = SelectObject(dc, pen);
            RoundRect(dc, rc.left, rc.top, rc.right, rc.bottom, px(7), px(7));
            SelectObject(dc, oldBr);
            SelectObject(dc, oldPen);
            DeleteObject(br);
            DeleteObject(pen);

            wchar_t buffer[128] = L"";
            GetWindowTextW(h, buffer, 128);
            SetBkMode(dc, TRANSPARENT);
            SetTextColor(dc, textoColor);
            HFONT fn = fuente((estilo == EstiloBoton::Primario || estilo == EstiloBoton::Exito)
                                  ? Fuente::Negrita
                                  : Fuente::Normal);
            HGDIOBJ oldFn = SelectObject(dc, fn);
            RECT rt = rc;
            if (presionado) OffsetRect(&rt, 0, 1);
            DrawTextW(dc, buffer, -1, &rt, DT_SINGLELINE | DT_CENTER | DT_VCENTER | DT_NOPREFIX);
            SelectObject(dc, oldFn);

            if (habilitado && GetFocus() == h) {
                RECT rf = rc;
                InflateRect(&rf, -px(3), -px(3));
                HPEN penFocus = CreatePen(PS_DOT, 1, Color::SidebarActivo);
                HGDIOBJ opF = SelectObject(dc, penFocus);
                HGDIOBJ obF = SelectObject(dc, GetStockObject(NULL_BRUSH));
                Rectangle(dc, rf.left, rf.top, rf.right, rf.bottom);
                SelectObject(dc, obF);
                SelectObject(dc, opF);
                DeleteObject(penFocus);
            }

            EndPaint(h, &ps);
            return 0;
        }
        case WM_NCDESTROY: {
            RemovePropW(h, kPropEnTarjeta);
            RemovePropW(h, kPropEstiloBoton);
            RemovePropW(h, kPropHoverBoton);
            RemovePropW(h, kPropProcOriginal);
            break;
        }
    }
    return CallWindowProcW(orig, h, msg, wp, lp);
}

LRESULT CALLBACK procCasillaModerna(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
    WNDPROC orig = reinterpret_cast<WNDPROC>(GetPropW(h, kPropProcOriginal));
    switch (msg) {
        case WM_MOUSEMOVE: {
            if (!GetPropW(h, kPropHoverBoton)) {
                SetPropW(h, kPropHoverBoton, reinterpret_cast<HANDLE>(1));
                TRACKMOUSEEVENT tme = {};
                tme.cbSize = sizeof(tme);
                tme.dwFlags = TME_LEAVE;
                tme.hwndTrack = h;
                TrackMouseEvent(&tme);
                InvalidateRect(h, nullptr, FALSE);
            }
            break;
        }
        case WM_MOUSELEAVE: {
            RemovePropW(h, kPropHoverBoton);
            InvalidateRect(h, nullptr, FALSE);
            break;
        }
        case BM_SETCHECK:
        case WM_ENABLE:
        case WM_SETTEXT:
        case WM_LBUTTONUP:
        case WM_KEYUP:
        case WM_SETFOCUS:
        case WM_KILLFOCUS: {
            LRESULT res = CallWindowProcW(orig, h, msg, wp, lp);
            InvalidateRect(h, nullptr, FALSE);
            return res;
        }
        case WM_ERASEBKGND:
            return 1;
        case WM_PAINT: {
            PAINTSTRUCT ps;
            HDC dc = BeginPaint(h, &ps);
            RECT rc;
            GetClientRect(h, &rc);

            FillRect(dc, &rc, esEtiquetaEnTarjeta(h) ? brochaSuperficie() : brochaFondoPagina());

            const bool habilitado = IsWindowEnabled(h) != FALSE;
            const bool hover = GetPropW(h, kPropHoverBoton) != nullptr;
            const bool marcado = (SendMessageW(h, BM_GETCHECK, 0, 0) == BST_CHECKED);

            const int tam = px(16);
            const int yBox = (rc.bottom - rc.top - tam) / 2;
            RECT rBox = {rc.left + px(2), yBox, rc.left + px(2) + tam, yBox + tam};

            COLORREF bgBox = marcado ? Color::Primario : Color::FondoCampo;
            COLORREF bordeBox = marcado ? Color::SidebarActivo : (hover ? Color::SidebarActivo : Color::BordeTarjeta);
            if (!habilitado) {
                bgBox = RGB(22, 24, 34);
                bordeBox = RGB(40, 44, 60);
            }

            HBRUSH br = CreateSolidBrush(bgBox);
            HPEN pen = CreatePen(PS_SOLID, 1, bordeBox);
            HGDIOBJ oldBr = SelectObject(dc, br);
            HGDIOBJ oldPen = SelectObject(dc, pen);
            RoundRect(dc, rBox.left, rBox.top, rBox.right, rBox.bottom, px(4), px(4));
            SelectObject(dc, oldBr);
            SelectObject(dc, oldPen);
            DeleteObject(br);
            DeleteObject(pen);

            if (marcado) {
                HPEN penCheck = CreatePen(PS_SOLID, std::max(2, px(2)),
                                          habilitado ? RGB(255, 255, 255) : RGB(100, 116, 139));
                HGDIOBJ op = SelectObject(dc, penCheck);
                MoveToEx(dc, rBox.left + px(4), rBox.top + px(8), nullptr);
                LineTo(dc, rBox.left + px(7), rBox.top + px(11));
                LineTo(dc, rBox.left + px(12), rBox.top + px(5));
                SelectObject(dc, op);
                DeleteObject(penCheck);
            }

            wchar_t buffer[256] = L"";
            GetWindowTextW(h, buffer, 256);
            SetBkMode(dc, TRANSPARENT);
            SetTextColor(dc, habilitado ? Color::TextoPrincipal : Color::TextoSecundario);
            HGDIOBJ oldFn = SelectObject(dc, fuente(Fuente::Normal));
            RECT rt = {rBox.right + px(7), rc.top, rc.right, rc.bottom};
            DrawTextW(dc, buffer, -1, &rt, DT_SINGLELINE | DT_LEFT | DT_VCENTER | DT_END_ELLIPSIS | DT_NOPREFIX);
            SelectObject(dc, oldFn);

            if (habilitado && GetFocus() == h) {
                RECT rf = rBox;
                InflateRect(&rf, px(1), px(1));
                DrawFocusRect(dc, &rf);
            }

            EndPaint(h, &ps);
            return 0;
        }
        case WM_NCDESTROY: {
            RemovePropW(h, kPropEnTarjeta);
            RemovePropW(h, kPropHoverBoton);
            RemovePropW(h, kPropProcOriginal);
            break;
        }
    }
    return CallWindowProcW(orig, h, msg, wp, lp);
}

LRESULT CALLBACK procHeaderModerno(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
    WNDPROC orig = reinterpret_cast<WNDPROC>(GetPropW(h, kPropProcOriginal));
    switch (msg) {
        case WM_ERASEBKGND:
            return 1;
        case WM_PAINT: {
            PAINTSTRUCT ps;
            HDC dc = BeginPaint(h, &ps);
            RECT rc;
            GetClientRect(h, &rc);

            HBRUSH brHdr = CreateSolidBrush(RGB(27, 30, 42));
            FillRect(dc, &rc, brHdr);
            DeleteObject(brHdr);

            HPEN penDiv = CreatePen(PS_SOLID, 1, Color::BordeTarjeta);
            HGDIOBJ oldPen = SelectObject(dc, penDiv);
            MoveToEx(dc, rc.left, rc.bottom - 1, nullptr);
            LineTo(dc, rc.right, rc.bottom - 1);

            SetBkMode(dc, TRANSPARENT);
            SetTextColor(dc, Color::TextoSecundario);
            HGDIOBJ oldFn = SelectObject(dc, fuente(Fuente::Negrita));

            const int n = Header_GetItemCount(h);
            for (int i = 0; i < n; ++i) {
                RECT ri = {};
                if (!Header_GetItemRect(h, i, &ri)) continue;

                wchar_t txt[128] = L"";
                HDITEMW item = {};
                item.mask = HDI_TEXT | HDI_FORMAT;
                item.pszText = txt;
                item.cchTextMax = 128;
                SendMessageW(h, HDM_GETITEMW, static_cast<WPARAM>(i), reinterpret_cast<LPARAM>(&item));

                MoveToEx(dc, ri.right - 1, ri.top + px(5), nullptr);
                LineTo(dc, ri.right - 1, ri.bottom - px(5));

                RECT rt = {ri.left + px(7), ri.top, ri.right - px(7), ri.bottom - 1};
                UINT align = DT_LEFT;
                if (item.fmt & HDF_RIGHT) align = DT_RIGHT;
                else if (item.fmt & HDF_CENTER) align = DT_CENTER;
                DrawTextW(dc, txt, -1, &rt, DT_SINGLELINE | align | DT_VCENTER | DT_END_ELLIPSIS | DT_NOPREFIX);
            }

            SelectObject(dc, oldFn);
            SelectObject(dc, oldPen);
            DeleteObject(penDiv);
            EndPaint(h, &ps);
            return 0;
        }
        case WM_NCDESTROY: {
            RemovePropW(h, kPropProcOriginal);
            break;
        }
    }
    return CallWindowProcW(orig, h, msg, wp, lp);
}

}  // namespace

// ---- Pantalla ------------------------------------------------------------------
void inicializar() {
    HDC dc = GetDC(nullptr);
    if (dc) {
        g_dpi = GetDeviceCaps(dc, LOGPIXELSX);
        ReleaseDC(nullptr, dc);
    }
    if (g_dpi < 96) g_dpi = 96;
}

std::string etiquetaTasaRef(const std::string& simbolo) {
    return (simbolo == "Bs" || simbolo.empty()) ? std::string("Tasa BCV") : std::string("Tasa ref.");
}

void aplicarTemaOscuroVentana(HWND hwnd) {
    if (!hwnd) return;
    HMODULE dwm = GetModuleHandleW(L"dwmapi.dll");
    if (!dwm) dwm = LoadLibraryW(L"dwmapi.dll");
    if (!dwm) return;
    using FnDwmSetAttr = HRESULT(WINAPI*)(HWND, DWORD, LPCVOID, DWORD);
    auto fn = reinterpret_cast<FnDwmSetAttr>(
        reinterpret_cast<void*>(GetProcAddress(dwm, "DwmSetWindowAttribute")));
    if (!fn) return;
    const BOOL oscuro = TRUE;
    if (FAILED(fn(hwnd, 20, &oscuro, sizeof(oscuro)))) {
        fn(hwnd, 19, &oscuro, sizeof(oscuro));
    }
}

std::wstring carpetaBaseProyecto() {
    wchar_t buffer[MAX_PATH] = L"";
    const DWORD k = GetModuleFileNameW(nullptr, buffer, MAX_PATH);
    std::wstring base(buffer, k);
    const size_t barra = base.find_last_of(L"\\/");
    if (barra != std::wstring::npos) base = base.substr(0, barra);
    const size_t barraPadre = base.find_last_of(L"\\/");
    if (barraPadre != std::wstring::npos && _wcsicmp(base.substr(barraPadre + 1).c_str(), L"build") == 0) {
        base = base.substr(0, barraPadre);
    }
    return base;
}

std::wstring carpetaExportaciones() {
    std::wstring exports = carpetaBaseProyecto() + L"\\exports";
    CreateDirectoryW(exports.c_str(), nullptr);
    return exports;
}

std::wstring carpetaLogos() {
    const std::wstring base = carpetaBaseProyecto();
    const std::wstring assets = base + L"\\assets";
    CreateDirectoryW(assets.c_str(), nullptr);
    const std::wstring logos = assets + L"\\logos";
    CreateDirectoryW(logos.c_str(), nullptr);
    return logos;
}

std::wstring resolverRutaRelativa(const std::string& rutaRelativa) {
    const std::string rec = Util::recortar(rutaRelativa);
    if (rec.empty()) return L"";
    std::wstring wRel = w(rec);
    std::replace(wRel.begin(), wRel.end(), L'/', L'\\');
    if (wRel.find(L':') != std::wstring::npos || (wRel.size() >= 2 && wRel[0] == L'\\' && wRel[1] == L'\\')) {
        return wRel;
    }
    return carpetaBaseProyecto() + L"\\" + wRel;
}

namespace {

constexpr size_t kMaxLogoBytes = 5u * 1024u * 1024u;

bool leerBytesArchivo(const std::wstring& ruta, std::vector<unsigned char>& out) {
    out.clear();
    if (ruta.empty()) return false;
    HANDLE h = CreateFileW(ruta.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING,
                           FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) return false;

    LARGE_INTEGER tam = {};
    if (!GetFileSizeEx(h, &tam) || tam.QuadPart <= 0 ||
        static_cast<unsigned long long>(tam.QuadPart) > kMaxLogoBytes) {
        CloseHandle(h);
        return false;
    }

    const size_t total = static_cast<size_t>(tam.QuadPart);
    out.resize(total);
    size_t leidos = 0;
    while (leidos < total) {
        DWORD chunk = 0;
        const DWORD pedir = static_cast<DWORD>(std::min<size_t>(total - leidos, 65536u));
        if (!ReadFile(h, out.data() + leidos, pedir, &chunk, nullptr) || chunk == 0) {
            CloseHandle(h);
            out.clear();
            return false;
        }
        leidos += chunk;
    }
    CloseHandle(h);
    return true;
}

std::string detectarExtensionLogo(const std::vector<unsigned char>& bytes) {
    if (bytes.size() >= 8 && bytes[0] == 0x89 && bytes[1] == 0x50 && bytes[2] == 0x4E && bytes[3] == 0x47 &&
        bytes[4] == 0x0D && bytes[5] == 0x0A && bytes[6] == 0x1A && bytes[7] == 0x0A) {
        return ".png";
    }
    if (bytes.size() >= 3 && bytes[0] == 0xFF && bytes[1] == 0xD8 && bytes[2] == 0xFF) {
        return ".jpg";
    }
    return "";
}

std::string codificarBase64(const std::vector<unsigned char>& bytes) {
    static const char kTabla[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    std::string out;
    out.reserve(((bytes.size() + 2) / 3) * 4);
    for (size_t i = 0; i < bytes.size(); i += 3) {
        const unsigned int b0 = bytes[i];
        const bool hay1 = (i + 1) < bytes.size();
        const bool hay2 = (i + 2) < bytes.size();
        const unsigned int b1 = hay1 ? bytes[i + 1] : 0u;
        const unsigned int b2 = hay2 ? bytes[i + 2] : 0u;
        const unsigned int triple = (b0 << 16) | (b1 << 8) | b2;

        out.push_back(kTabla[(triple >> 18) & 0x3F]);
        out.push_back(kTabla[(triple >> 12) & 0x3F]);
        out.push_back(hay1 ? kTabla[(triple >> 6) & 0x3F] : '=');
        out.push_back(hay2 ? kTabla[triple & 0x3F] : '=');
    }
    return out;
}

std::string normalizarRutaLogoInterna(const std::string& r) {
    std::string res = Util::recortar(r);
    std::replace(res.begin(), res.end(), '\\', '/');
    return res;
}

struct GdiPlusApi {
    bool listo = false;
    bool intentado = false;
    HMODULE dll = nullptr;
    ULONG_PTR token = 0;

    struct StartupInputRaw {
        UINT32 GdiplusVersion;
        void* DebugEventCallback;
        BOOL SuppressBackgroundThread;
        BOOL SuppressExternalCodecs;
    };

    using FnShutdown = void(WINAPI*)(ULONG_PTR);
    using FnStartup = int(WINAPI*)(ULONG_PTR*, const StartupInputRaw*, void*);
    using FnLoadFromStream = int(WINAPI*)(IStream*, void**);
    using FnGetWidth = int(WINAPI*)(void*, UINT*);
    using FnGetHeight = int(WINAPI*)(void*, UINT*);
    using FnCreateFromHdc = int(WINAPI*)(HDC, void**);
    using FnSetInterp = int(WINAPI*)(void*, int);
    using FnSetSmooth = int(WINAPI*)(void*, int);
    using FnDrawImageRectI = int(WINAPI*)(void*, void*, INT, INT, INT, INT);
    using FnDisposeImage = int(WINAPI*)(void*);
    using FnDeleteGraphics = int(WINAPI*)(void*);

    FnStartup pStartup = nullptr;
    FnShutdown pShutdown = nullptr;
    FnLoadFromStream pLoadFromStream = nullptr;
    FnGetWidth pGetWidth = nullptr;
    FnGetHeight pGetHeight = nullptr;
    FnCreateFromHdc pCreateFromHdc = nullptr;
    FnSetInterp pSetInterp = nullptr;
    FnSetSmooth pSetSmooth = nullptr;
    FnDrawImageRectI pDrawImageRectI = nullptr;
    FnDisposeImage pDisposeImage = nullptr;
    FnDeleteGraphics pDeleteGraphics = nullptr;
};

GdiPlusApi& apiGdiPlus() {
    static GdiPlusApi api;
    if (api.intentado) return api;
    api.intentado = true;

    api.dll = LoadLibraryW(L"gdiplus.dll");
    if (!api.dll) return api;

    api.pStartup = reinterpret_cast<GdiPlusApi::FnStartup>(
        reinterpret_cast<void*>(GetProcAddress(api.dll, "GdiplusStartup")));
    api.pShutdown = reinterpret_cast<GdiPlusApi::FnShutdown>(
        reinterpret_cast<void*>(GetProcAddress(api.dll, "GdiplusShutdown")));
    api.pLoadFromStream = reinterpret_cast<GdiPlusApi::FnLoadFromStream>(
        reinterpret_cast<void*>(GetProcAddress(api.dll, "GdipLoadImageFromStream")));
    api.pGetWidth = reinterpret_cast<GdiPlusApi::FnGetWidth>(
        reinterpret_cast<void*>(GetProcAddress(api.dll, "GdipGetImageWidth")));
    api.pGetHeight = reinterpret_cast<GdiPlusApi::FnGetHeight>(
        reinterpret_cast<void*>(GetProcAddress(api.dll, "GdipGetImageHeight")));
    api.pCreateFromHdc = reinterpret_cast<GdiPlusApi::FnCreateFromHdc>(
        reinterpret_cast<void*>(GetProcAddress(api.dll, "GdipCreateFromHDC")));
    api.pSetInterp = reinterpret_cast<GdiPlusApi::FnSetInterp>(
        reinterpret_cast<void*>(GetProcAddress(api.dll, "GdipSetInterpolationMode")));
    api.pSetSmooth = reinterpret_cast<GdiPlusApi::FnSetSmooth>(
        reinterpret_cast<void*>(GetProcAddress(api.dll, "GdipSetSmoothingMode")));
    api.pDrawImageRectI = reinterpret_cast<GdiPlusApi::FnDrawImageRectI>(
        reinterpret_cast<void*>(GetProcAddress(api.dll, "GdipDrawImageRectI")));
    api.pDisposeImage = reinterpret_cast<GdiPlusApi::FnDisposeImage>(
        reinterpret_cast<void*>(GetProcAddress(api.dll, "GdipDisposeImage")));
    api.pDeleteGraphics = reinterpret_cast<GdiPlusApi::FnDeleteGraphics>(
        reinterpret_cast<void*>(GetProcAddress(api.dll, "GdipDeleteGraphics")));

    if (!api.pStartup || !api.pLoadFromStream || !api.pGetWidth || !api.pGetHeight ||
        !api.pCreateFromHdc || !api.pDrawImageRectI || !api.pDisposeImage || !api.pDeleteGraphics) {
        return api;
    }

    GdiPlusApi::StartupInputRaw input = {1, nullptr, FALSE, FALSE};
    if (api.pStartup(&api.token, &input, nullptr) == 0) {
        api.listo = true;
    }
    return api;
}

void* obtenerImagenCacheada(const std::wstring& rutaCompleta) {
    struct EntradaCache {
        std::wstring ruta;
        FILETIME mtime = {};
        void* img = nullptr;
    };
    static std::vector<EntradaCache> cache;

    if (rutaCompleta.empty()) {
        // Sentinela para limpiar cache desde finalizar()
        GdiPlusApi& api = apiGdiPlus();
        if (api.listo) {
            for (EntradaCache& e : cache) {
                if (e.img) api.pDisposeImage(e.img);
            }
        }
        cache.clear();
        return nullptr;
    }

    WIN32_FILE_ATTRIBUTE_DATA fad = {};
    if (!GetFileAttributesExW(rutaCompleta.c_str(), GetFileExInfoStandard, &fad)) {
        return nullptr;
    }

    for (const EntradaCache& e : cache) {
        if (_wcsicmp(e.ruta.c_str(), rutaCompleta.c_str()) == 0 &&
            CompareFileTime(&e.mtime, &fad.ftLastWriteTime) == 0) {
            return e.img;
        }
    }

    GdiPlusApi& api = apiGdiPlus();
    if (!api.listo) return nullptr;

    std::vector<unsigned char> bytes;
    if (!leerBytesArchivo(rutaCompleta, bytes) || detectarExtensionLogo(bytes).empty()) {
        return nullptr;
    }

    void* img = nullptr;
    HGLOBAL hMem = GlobalAlloc(GMEM_MOVEABLE, bytes.size());
    if (hMem) {
        void* ptr = GlobalLock(hMem);
        if (ptr) {
            std::memcpy(ptr, bytes.data(), bytes.size());
            GlobalUnlock(hMem);
            IStream* stream = nullptr;
            if (SUCCEEDED(CreateStreamOnHGlobal(hMem, TRUE, &stream)) && stream) {
                if (api.pLoadFromStream(stream, &img) != 0) img = nullptr;
                stream->Release();
            } else {
                GlobalFree(hMem);
            }
        } else {
            GlobalFree(hMem);
        }
    }
    if (!img) return nullptr;

    // Reemplazar entrada previa con la misma ruta o limitar cache a 8 imagenes
    for (EntradaCache& e : cache) {
        if (_wcsicmp(e.ruta.c_str(), rutaCompleta.c_str()) == 0) {
            if (e.img) api.pDisposeImage(e.img);
            e.mtime = fad.ftLastWriteTime;
            e.img = img;
            return img;
        }
    }
    if (cache.size() >= 8) {
        if (cache.front().img) api.pDisposeImage(cache.front().img);
        cache.erase(cache.begin());
    }
    cache.push_back({rutaCompleta, fad.ftLastWriteTime, img});
    return img;
}

}  // namespace

void finalizar() {
    obtenerImagenCacheada(L"");
    GdiPlusApi& api = apiGdiPlus();
    if (api.listo && api.pShutdown) {
        api.pShutdown(api.token);
        api.listo = false;
    }
    if (api.dll) {
        FreeLibrary(api.dll);
        api.dll = nullptr;
    }
    for (HFONT& f : g_fuentes) {
        if (f) {
            DeleteObject(f);
            f = nullptr;
        }
    }
    if (g_brochaFondo) { DeleteObject(g_brochaFondo); g_brochaFondo = nullptr; }
    if (g_brochaSuperficie) { DeleteObject(g_brochaSuperficie); g_brochaSuperficie = nullptr; }
    if (g_brochaCampo) { DeleteObject(g_brochaCampo); g_brochaCampo = nullptr; }
}

bool seleccionarArchivoLogo(HWND padre, std::wstring& rutaOut) {
    wchar_t buffer[MAX_PATH] = L"";
    OPENFILENAMEW ofn = {};
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = padre;
    ofn.lpstrFilter =
        L"Imágenes (PNG, JPG)\0*.png;*.jpg;*.jpeg\0PNG (*.png)\0*.png\0JPEG (*.jpg;*.jpeg)\0*.jpg;*.jpeg\0\0";
    ofn.lpstrFile = buffer;
    ofn.nMaxFile = MAX_PATH;
    ofn.lpstrTitle = L"Seleccionar imagen de logo (PNG / JPG)";
    ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR;
    if (GetOpenFileNameW(&ofn)) {
        rutaOut = buffer;
        return true;
    }
    return false;
}

std::string copiarLogoAlProyecto(const std::wstring& rutaOrigen, const std::string& prefijo,
                                 const std::string& rutaAnterior) {
    std::vector<unsigned char> bytes;
    if (!leerBytesArchivo(rutaOrigen, bytes)) {
        throw NegocioException("No se pudo leer la imagen seleccionada o supera el límite de 5 MB.");
    }
    const std::string ext = detectarExtensionLogo(bytes);
    if (ext.empty()) {
        throw NegocioException("El archivo seleccionado no es una imagen PNG o JPG válida.");
    }

    std::string prefLimpio;
    for (char c : prefijo) {
        const unsigned char u = static_cast<unsigned char>(c);
        if (std::isalnum(u) || c == '_' || c == '-') prefLimpio += static_cast<char>(std::tolower(u));
    }
    if (prefLimpio.empty()) prefLimpio = "logo";

    const unsigned long long marcaTiempo = static_cast<unsigned long long>(GetTickCount64());
    const std::string nombreArchivo = prefLimpio + "_" + std::to_string(marcaTiempo) + ext;
    const std::wstring dirLogos = carpetaLogos();
    const std::wstring destino = dirLogos + L"\\" + w(nombreArchivo);

    if (!CopyFileW(rutaOrigen.c_str(), destino.c_str(), FALSE)) {
        throw NegocioException("No se pudo copiar la imagen de logo dentro de assets\\logos.");
    }

    const std::string nuevaRel = "assets/logos/" + nombreArchivo;
    if (!rutaAnterior.empty() && normalizarRutaLogoInterna(rutaAnterior) != nuevaRel) {
        eliminarArchivoLogo(rutaAnterior);
    }
    return nuevaRel;
}

void eliminarArchivoLogo(const std::string& rutaRelativa) {
    const std::string norm = normalizarRutaLogoInterna(rutaRelativa);
    if (norm.rfind("assets/logos/", 0) != 0) return;
    const std::wstring full = resolverRutaRelativa(norm);
    if (!full.empty()) DeleteFileW(full.c_str());
}

std::string archivoImagenADataUri(const std::string& rutaRelativa) {
    if (Util::vacio(rutaRelativa)) return "";
    const std::wstring full = resolverRutaRelativa(rutaRelativa);
    std::vector<unsigned char> bytes;
    if (!leerBytesArchivo(full, bytes)) return "";
    const std::string ext = detectarExtensionLogo(bytes);
    if (ext == ".png") return "data:image/png;base64," + codificarBase64(bytes);
    if (ext == ".jpg") return "data:image/jpeg;base64," + codificarBase64(bytes);
    return "";
}

void dibujarImagenAjustada(HDC dc, const RECT& r, const std::string& rutaRelativa, COLORREF fondo) {
    HBRUSH brFondo = CreateSolidBrush(fondo);
    FillRect(dc, &r, brFondo);
    DeleteObject(brFondo);

    HPEN pen = CreatePen(PS_SOLID, 1, Color::BordeTarjeta);
    HGDIOBJ penViejo = SelectObject(dc, pen);
    HGDIOBJ brVieja = SelectObject(dc, GetStockObject(NULL_BRUSH));
    Rectangle(dc, r.left, r.top, r.right, r.bottom);
    SelectObject(dc, brVieja);
    SelectObject(dc, penViejo);
    DeleteObject(pen);

    const int wRect = r.right - r.left;
    const int hRect = r.bottom - r.top;
    if (wRect <= 8 || hRect <= 8) return;

    bool dibujado = false;
    if (!Util::vacio(rutaRelativa)) {
        GdiPlusApi& api = apiGdiPlus();
        void* img = obtenerImagenCacheada(resolverRutaRelativa(rutaRelativa));
        if (api.listo && img) {
            UINT imgW = 0, imgH = 0;
            if (api.pGetWidth(img, &imgW) == 0 && api.pGetHeight(img, &imgH) == 0 && imgW > 0 && imgH > 0) {
                void* gfx = nullptr;
                if (api.pCreateFromHdc(dc, &gfx) == 0 && gfx) {
                    if (api.pSetInterp) api.pSetInterp(gfx, 7);
                    if (api.pSetSmooth) api.pSetSmooth(gfx, 4);
                    const int pad = px(4);
                    const int availW = std::max(1, wRect - pad * 2);
                    const int availH = std::max(1, hRect - pad * 2);
                    const double esc = std::min(static_cast<double>(availW) / imgW,
                                                static_cast<double>(availH) / imgH);
                    const int dw = std::max(1, static_cast<int>(std::lround(imgW * esc)));
                    const int dh = std::max(1, static_cast<int>(std::lround(imgH * esc)));
                    const int dx = r.left + (wRect - dw) / 2;
                    const int dy = r.top + (hRect - dh) / 2;
                    dibujado = (api.pDrawImageRectI(gfx, img, dx, dy, dw, dh) == 0);
                    api.pDeleteGraphics(gfx);
                }
            }
        }
    }

    if (!dibujado) {
        SetBkMode(dc, TRANSPARENT);
        SetTextColor(dc, Color::TextoSecundario);
        HGDIOBJ fVieja = SelectObject(dc, fuente(Fuente::Normal));
        RECT rcTxt = r;
        const wchar_t* msg = Util::vacio(rutaRelativa) ? L"Sin logo" : L"Logo no encontrado";
        DrawTextW(dc, msg, -1, &rcTxt, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
        SelectObject(dc, fVieja);
    }
}

int px(int valor) { return MulDiv(valor, g_dpi, 96); }

HFONT fuente(Fuente tipo) {
    const int i = static_cast<int>(tipo);
    if (!g_fuentes[i]) {
        switch (tipo) {
            case Fuente::Normal:    g_fuentes[i] = crearFuente(9, FW_NORMAL); break;
            case Fuente::Negrita:   g_fuentes[i] = crearFuente(9, FW_SEMIBOLD); break;
            case Fuente::Subtitulo: g_fuentes[i] = crearFuente(11, FW_BOLD); break;
            case Fuente::Titulo:    g_fuentes[i] = crearFuente(14, FW_BOLD); break;
            case Fuente::Cifra:     g_fuentes[i] = crearFuente(19, FW_BOLD); break;
        }
    }
    return g_fuentes[i];
}

HBRUSH brochaFondoPagina() {
    if (!g_brochaFondo) g_brochaFondo = CreateSolidBrush(Color::FondoPagina);
    return g_brochaFondo;
}

HBRUSH brochaSuperficie() {
    if (!g_brochaSuperficie) g_brochaSuperficie = CreateSolidBrush(Color::Superficie);
    return g_brochaSuperficie;
}

HBRUSH brochaCampo() {
    if (!g_brochaCampo) g_brochaCampo = CreateSolidBrush(Color::FondoCampo);
    return g_brochaCampo;
}

void dibujarTarjeta(HDC dc, const RECT& r, const wchar_t* titulo, COLORREF colorFondo,
                    COLORREF colorBorde, COLORREF acentoSuperior) {
    if (r.right <= r.left || r.bottom <= r.top) return;

    const int radio = px(10);
    HBRUSH brocha = CreateSolidBrush(colorFondo);
    HPEN lapiz = CreatePen(PS_SOLID, 1, colorBorde);
    HGDIOBJ oldBr = SelectObject(dc, brocha);
    HGDIOBJ oldPen = SelectObject(dc, lapiz);
    RoundRect(dc, r.left, r.top, r.right, r.bottom, radio, radio);
    SelectObject(dc, oldBr);
    SelectObject(dc, oldPen);
    DeleteObject(brocha);
    DeleteObject(lapiz);

    if (acentoSuperior != CLR_INVALID) {
        const int saved = SaveDC(dc);
        HRGN rgn = CreateRoundRectRgn(r.left, r.top, r.right + 1, r.bottom + 1, radio, radio);
        if (rgn) {
            SelectClipRgn(dc, rgn);
            HBRUSH brAcento = CreateSolidBrush(acentoSuperior);
            RECT rAcento = {r.left, r.top, r.right, r.top + px(4)};
            FillRect(dc, &rAcento, brAcento);
            DeleteObject(brAcento);
            RestoreDC(dc, saved);
            DeleteObject(rgn);
        } else {
            RestoreDC(dc, saved);
        }
        // Re-dibujar borde limpio sobre las esquinas redondeadas
        HGDIOBJ nullBr = SelectObject(dc, GetStockObject(NULL_BRUSH));
        HPEN penEdge = CreatePen(PS_SOLID, 1, colorBorde);
        HGDIOBJ opE = SelectObject(dc, penEdge);
        RoundRect(dc, r.left, r.top, r.right, r.bottom, radio, radio);
        SelectObject(dc, opE);
        SelectObject(dc, nullBr);
        DeleteObject(penEdge);
    }

    if (titulo && titulo[0] != L'\0') {
        const COLORREF dotColor = (acentoSuperior != CLR_INVALID) ? acentoSuperior : Color::SidebarActivo;
        HBRUSH brDot = CreateSolidBrush(dotColor);
        HPEN penDot = CreatePen(PS_SOLID, 1, dotColor);
        HGDIOBJ obD = SelectObject(dc, brDot);
        HGDIOBJ opD = SelectObject(dc, penDot);
        RoundRect(dc, r.left + px(13), r.top + px(15), r.left + px(17), r.top + px(29), px(3), px(3));
        SelectObject(dc, obD);
        SelectObject(dc, opD);
        DeleteObject(brDot);
        DeleteObject(penDot);

        SetBkMode(dc, TRANSPARENT);
        SetTextColor(dc, Color::TextoPrincipal);
        HGDIOBJ oldFn = SelectObject(dc, fuente(Fuente::Subtitulo));
        RECT rt = {r.left + px(23), r.top + px(10), r.right - px(14), r.top + px(34)};
        DrawTextW(dc, titulo, -1, &rt, DT_SINGLELINE | DT_LEFT | DT_VCENTER | DT_END_ELLIPSIS | DT_NOPREFIX);
        SelectObject(dc, oldFn);

        HPEN linea = CreatePen(PS_SOLID, 1, Color::BordeTarjeta);
        HGDIOBJ oldL = SelectObject(dc, linea);
        MoveToEx(dc, r.left + px(12), r.top + px(36), nullptr);
        LineTo(dc, r.right - px(12), r.top + px(36));
        SelectObject(dc, oldL);
        DeleteObject(linea);
    }
}

// ---- Texto ---------------------------------------------------------------------
std::wstring w(const std::string& utf8) { return Texto::aWide(utf8); }

std::string textoDe(HWND control) {
    const int n = GetWindowTextLengthW(control);
    if (n <= 0) return std::string();
    std::wstring buffer(static_cast<size_t>(n) + 1, L'\0');
    const int leidos = GetWindowTextW(control, &buffer[0], n + 1);
    buffer.resize(static_cast<size_t>(leidos > 0 ? leidos : 0));
    return Texto::aUtf8(buffer);
}

void ponerTexto(HWND control, const std::string& utf8) { SetWindowTextW(control, w(utf8).c_str()); }

std::string multilineaDe(HWND control) {
    const std::string crudo = textoDe(control);
    std::string limpio;
    limpio.reserve(crudo.size());
    for (size_t i = 0; i < crudo.size(); ++i) {
        if (crudo[i] == '\r' && i + 1 < crudo.size() && crudo[i + 1] == '\n') continue;
        limpio += crudo[i];
    }
    return limpio;
}

void ponerMultilinea(HWND control, const std::string& utf8) {
    std::string conCrlf;
    conCrlf.reserve(utf8.size() + 8);
    for (size_t i = 0; i < utf8.size(); ++i) {
        if (utf8[i] == '\n' && (i == 0 || utf8[i - 1] != '\r')) conCrlf += '\r';
        conCrlf += utf8[i];
    }
    ponerTexto(control, conCrlf);
}

// ---- Controles -----------------------------------------------------------------
HWND crearControl(const wchar_t* clase, const wchar_t* texto, DWORD estilo, DWORD estiloEx, HWND padre, int id) {
    HWND h = CreateWindowExW(estiloEx, clase, texto, estilo, 0, 0, 0, 0, padre,
                             reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)), GetModuleHandleW(nullptr), nullptr);
    if (h) SendMessageW(h, WM_SETFONT, reinterpret_cast<WPARAM>(fuente()), TRUE);
    return h;
}

HWND etiqueta(HWND padre, const std::string& texto, Fuente tipo, bool enTarjeta) {
    HWND h = crearControl(L"STATIC", w(texto).c_str(), WS_CHILD | WS_VISIBLE | SS_LEFT | SS_NOPREFIX, 0, padre, -1);
    if (h) {
        if (tipo != Fuente::Normal) SendMessageW(h, WM_SETFONT, reinterpret_cast<WPARAM>(fuente(tipo)), TRUE);
        if (enTarjeta) SetPropW(h, kPropEnTarjeta, reinterpret_cast<HANDLE>(1));
    }
    return h;
}

bool esEtiquetaEnTarjeta(HWND control) {
    return GetPropW(control, kPropEnTarjeta) != nullptr;
}

HWND campoTexto(HWND padre, int id, bool multilinea) {
    DWORD estilo = WS_CHILD | WS_VISIBLE | WS_TABSTOP | WS_BORDER | ES_AUTOHSCROLL;
    if (multilinea) estilo = WS_CHILD | WS_VISIBLE | WS_TABSTOP | WS_BORDER | WS_VSCROLL | ES_MULTILINE | ES_AUTOVSCROLL | ES_WANTRETURN;
    HWND h = crearControl(L"EDIT", L"", estilo, 0, padre, id);
    if (h) {
        SendMessageW(h, EM_SETMARGINS, EC_LEFTMARGIN | EC_RIGHTMARGIN, MAKELPARAM(px(6), px(6)));
    }
    return h;
}

HWND boton(HWND padre, int id, const wchar_t* texto, EstiloBoton estilo, bool enTarjeta) {
    HWND h = crearControl(L"BUTTON", texto, WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_PUSHBUTTON, 0, padre, id);
    if (h) {
        if (enTarjeta) SetPropW(h, kPropEnTarjeta, reinterpret_cast<HANDLE>(1));
        SetPropW(h, kPropEstiloBoton, reinterpret_cast<HANDLE>(static_cast<INT_PTR>(estilo)));
        WNDPROC orig = reinterpret_cast<WNDPROC>(
            SetWindowLongPtrW(h, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(&procBotonModerno)));
        SetPropW(h, kPropProcOriginal, reinterpret_cast<HANDLE>(orig));
    }
    return h;
}

HWND botonPrimario(HWND padre, int id, const wchar_t* texto, bool enTarjeta) {
    return boton(padre, id, texto, EstiloBoton::Primario, enTarjeta);
}

HWND botonExito(HWND padre, int id, const wchar_t* texto, bool enTarjeta) {
    return boton(padre, id, texto, EstiloBoton::Exito, enTarjeta);
}

HWND botonPeligro(HWND padre, int id, const wchar_t* texto, bool enTarjeta) {
    return boton(padre, id, texto, EstiloBoton::Peligro, enTarjeta);
}

HWND casilla(HWND padre, int id, const wchar_t* texto, bool enTarjeta) {
    HWND h = crearControl(L"BUTTON", texto, WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_AUTOCHECKBOX, 0, padre, id);
    if (h) {
        if (enTarjeta) SetPropW(h, kPropEnTarjeta, reinterpret_cast<HANDLE>(1));
        WNDPROC orig = reinterpret_cast<WNDPROC>(
            SetWindowLongPtrW(h, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(&procCasillaModerna)));
        SetPropW(h, kPropProcOriginal, reinterpret_cast<HANDLE>(orig));
    }
    return h;
}

void mover(HWND control, int x, int y, int ancho, int alto) {
    if (!control) return;
    if (ancho < 0) ancho = 0;
    if (alto < 0) alto = 0;
    MoveWindow(control, x, y, ancho, alto, TRUE);
}

// ---- Tablas --------------------------------------------------------------------
HWND crearLista(HWND padre, int id) {
    HWND h = crearControl(WC_LISTVIEWW, L"",
                          WS_CHILD | WS_VISIBLE | WS_TABSTOP | WS_BORDER | LVS_REPORT | LVS_SINGLESEL | LVS_SHOWSELALWAYS,
                          0, padre, id);
    if (h) {
        SendMessageW(h, LVM_SETEXTENDEDLISTVIEWSTYLE, 0,
                     LVS_EX_FULLROWSELECT | LVS_EX_DOUBLEBUFFER | LVS_EX_LABELTIP);
        ListView_SetBkColor(h, Color::FondoCampo);
        ListView_SetTextBkColor(h, Color::FondoCampo);
        ListView_SetTextColor(h, Color::TextoPrincipal);
        HWND hdr = ListView_GetHeader(h);
        if (hdr) {
            WNDPROC orig = reinterpret_cast<WNDPROC>(
                SetWindowLongPtrW(hdr, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(&procHeaderModerno)));
            SetPropW(hdr, kPropProcOriginal, reinterpret_cast<HANDLE>(orig));
        }
    }
    return h;
}

void listaColumna(HWND lista, int indice, const wchar_t* titulo, int anchoPx96, bool derecha) {
    LVCOLUMNW col = {};
    col.mask = LVCF_TEXT | LVCF_WIDTH | LVCF_FMT | LVCF_SUBITEM;
    col.fmt = derecha ? LVCFMT_RIGHT : LVCFMT_LEFT;
    col.cx = px(anchoPx96);
    col.pszText = const_cast<LPWSTR>(titulo);
    col.iSubItem = indice;
    SendMessageW(lista, LVM_INSERTCOLUMNW, static_cast<WPARAM>(indice), reinterpret_cast<LPARAM>(&col));
}

void listaLimpiar(HWND lista) { SendMessageW(lista, LVM_DELETEALLITEMS, 0, 0); }

int listaAgregar(HWND lista, const std::vector<std::string>& celdas, LPARAM dato) {
    std::vector<std::wstring> textos;
    textos.reserve(celdas.size() + 1);
    for (const std::string& c : celdas) textos.push_back(w(c));
    if (textos.empty()) textos.push_back(std::wstring());

    LVITEMW item = {};
    item.mask = LVIF_TEXT | LVIF_PARAM;
    item.iItem = static_cast<int>(SendMessageW(lista, LVM_GETITEMCOUNT, 0, 0));
    item.iSubItem = 0;
    item.pszText = const_cast<LPWSTR>(textos[0].c_str());
    item.lParam = dato;
    const int fila = static_cast<int>(SendMessageW(lista, LVM_INSERTITEMW, 0, reinterpret_cast<LPARAM>(&item)));
    if (fila < 0) return fila;

    for (size_t i = 1; i < textos.size(); ++i) {
        LVITEMW sub = {};
        sub.iSubItem = static_cast<int>(i);
        sub.pszText = const_cast<LPWSTR>(textos[i].c_str());
        SendMessageW(lista, LVM_SETITEMTEXTW, static_cast<WPARAM>(fila), reinterpret_cast<LPARAM>(&sub));
    }
    return fila;
}

int listaSeleccion(HWND lista) {
    return static_cast<int>(SendMessageW(lista, LVM_GETNEXTITEM, static_cast<WPARAM>(-1), LVNI_SELECTED));
}

void listaSeleccionar(HWND lista, int indice) {
    LVITEMW item = {};
    item.stateMask = LVIS_SELECTED | LVIS_FOCUSED;
    item.state = LVIS_SELECTED | LVIS_FOCUSED;
    SendMessageW(lista, LVM_SETITEMSTATE, static_cast<WPARAM>(indice), reinterpret_cast<LPARAM>(&item));
    SendMessageW(lista, LVM_ENSUREVISIBLE, static_cast<WPARAM>(indice), FALSE);
}

void listaDeseleccionar(HWND lista) {
    LVITEMW item = {};
    item.stateMask = LVIS_SELECTED;
    item.state = 0;
    SendMessageW(lista, LVM_SETITEMSTATE, static_cast<WPARAM>(-1), reinterpret_cast<LPARAM>(&item));
}

void listaAjustarColumna(HWND lista, int indice) {
    SendMessageW(lista, LVM_SETCOLUMNWIDTH, static_cast<WPARAM>(indice), static_cast<LPARAM>(LVSCW_AUTOSIZE_USEHEADER));
}

// ---- Listas desplegables ---------------------------------------------------------
HWND combo(HWND padre, int id, bool editable) {
    const DWORD estilo = WS_CHILD | WS_VISIBLE | WS_TABSTOP | WS_VSCROLL |
                         (editable ? (CBS_DROPDOWN | CBS_AUTOHSCROLL) : CBS_DROPDOWNLIST);
    return crearControl(L"COMBOBOX", L"", estilo, 0, padre, id);
}

void moverCombo(HWND c, int x, int y, int ancho) { mover(c, x, y, ancho, px(240)); }

void comboLimpiar(HWND c) { SendMessageW(c, CB_RESETCONTENT, 0, 0); }

int comboAgregar(HWND c, const std::string& texto, LPARAM dato) {
    const std::wstring t = w(texto);
    const int indice = static_cast<int>(SendMessageW(c, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(t.c_str())));
    if (indice >= 0) SendMessageW(c, CB_SETITEMDATA, static_cast<WPARAM>(indice), dato);
    return indice;
}

int comboCantidad(HWND c) { return static_cast<int>(SendMessageW(c, CB_GETCOUNT, 0, 0)); }

int comboSeleccion(HWND c) { return static_cast<int>(SendMessageW(c, CB_GETCURSEL, 0, 0)); }

void comboSeleccionar(HWND c, int indice) {
    SendMessageW(c, CB_SETCURSEL, static_cast<WPARAM>(indice), 0);
}

LPARAM comboDato(HWND c, int indice) {
    return static_cast<LPARAM>(SendMessageW(c, CB_GETITEMDATA, static_cast<WPARAM>(indice), 0));
}

int comboBuscarDato(HWND c, LPARAM dato) {
    const int n = comboCantidad(c);
    for (int i = 0; i < n; ++i) {
        if (comboDato(c, i) == dato) return i;
    }
    return -1;
}

// ---- Numeros y Tiempos -----------------------------------------------------------
bool leerNumero(const std::string& crudo, double& valor) {
    return Util::leerNumero(crudo, valor);
}

bool leerTiempoHoras(const std::string& crudo, double& horas) {
    return Util::leerTiempoHoras(crudo, horas);
}

double horasDe(HWND campo, const std::string& nombre, double siVacio) {
    const std::string texto = textoDe(campo);
    if (Util::vacio(texto)) return siVacio;
    double h = 0.0;
    if (!leerTiempoHoras(texto, h)) {
        throw NegocioException("El campo \"" + nombre + "\" no es un tiempo válido: \"" + Util::recortar(texto) +
                               "\".\nPuedes escribir horas decimales (ej. 3.5), horas y minutos (ej. 3h 45m o 45m) o formato reloj (ej. 3:45).");
    }
    return h;
}

double numeroDe(HWND campo, const std::string& nombre, double siVacio) {
    const std::string texto = textoDe(campo);
    if (Util::vacio(texto)) return siVacio;
    double v = 0.0;
    if (!leerNumero(texto, v)) {
        throw NegocioException("El campo \"" + nombre + "\" no tiene un número válido: \"" + Util::recortar(texto) + "\".");
    }
    return v;
}

double numeroNoNegativo(HWND campo, const std::string& nombre, double siVacio) {
    const double v = numeroDe(campo, nombre, siVacio);
    if (!Util::vacio(textoDe(campo)) && v < 0) {
        throw NegocioException("El campo \"" + nombre + "\" no puede ser negativo.");
    }
    return v;
}

int enteroDe(HWND campo, const std::string& nombre, int siVacio) {
    const double v = numeroDe(campo, nombre, static_cast<double>(siVacio));
    if (std::fabs(v - std::round(v)) > 1e-9) {
        throw NegocioException("El campo \"" + nombre + "\" debe ser un número entero.");
    }
    return static_cast<int>(std::lround(v));
}

std::string numeroCorto(double valor, int maxDecimales) {
    std::string s = Util::formato(valor, maxDecimales);
    if (s.find('.') != std::string::npos) {
        while (!s.empty() && s.back() == '0') s.pop_back();
        if (!s.empty() && s.back() == '.') s.pop_back();
    }
    if (s == "-0" || s.empty()) s = "0";
    return s;
}

void pista(HWND campo, const std::string& texto) {
#ifndef EM_SETCUEBANNER
#define EM_SETCUEBANNER 0x1501
#endif
    const std::wstring t = w(texto);
    SendMessageW(campo, EM_SETCUEBANNER, TRUE, reinterpret_cast<LPARAM>(t.c_str()));
}

// ---- Mensajes ------------------------------------------------------------------
void info(HWND padre, const std::string& mensaje) {
    MessageBoxW(padre, w(mensaje).c_str(), L"Acasia", MB_OK | MB_ICONINFORMATION);
}

void aviso(HWND padre, const std::string& mensaje) {
    MessageBoxW(padre, w(mensaje).c_str(), L"Acasia", MB_OK | MB_ICONWARNING);
}

void error(HWND padre, const std::string& mensaje) {
    MessageBoxW(padre, w(mensaje).c_str(), L"Acasia", MB_OK | MB_ICONERROR);
}

bool confirmar(HWND padre, const std::string& pregunta) {
    return MessageBoxW(padre, w(pregunta).c_str(), L"Acasia", MB_YESNO | MB_ICONQUESTION | MB_DEFBUTTON2) == IDYES;
}

bool ejecutarSeguro(HWND padre, const std::function<void()>& accion) {
    try {
        accion();
        return true;
    } catch (const NegocioException& e) {
        aviso(padre, e.what());
    } catch (const DatabaseException& e) {
        error(padre, std::string("Error de base de datos:\n") + e.what());
    } catch (const std::exception& e) {
        error(padre, std::string("Error inesperado:\n") + e.what());
    }
    return false;
}

// ---- Formato -------------------------------------------------------------------
std::string usd(double monto) { return montoConSigno(monto, "$"); }

std::string local(double monto, const std::string& simbolo) { return montoConSigno(monto, simbolo + " "); }

std::string gramos(double g) { return Util::formato(g, 1) + " g"; }

std::string soloFecha(const std::string& fechaHora) { return fechaHora.substr(0, 10); }

}  // namespace Ui
