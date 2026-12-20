// =============================================================================
//  Acasia - VentanaPrincipal.cpp  (Ventana Principal con Barra Lateral Moderna)
// =============================================================================
#include "VentanaPrincipal.h"

#include <windowsx.h>

#include "ClientesTab.h"
#include "ConfiguracionTab.h"
#include "InventarioTab.h"
#include "MaquinasTab.h"
#include "MermasTab.h"
#include "OrdenesTab.h"
#include "PanelTab.h"
#include "UiUtil.h"
#include "Util.h"
#include "Version.h"

namespace {

const wchar_t* const kClaseVentana = L"AcasiaVentanaPrincipal";

enum : int {
    ID_MENU_ACTUALIZAR = 201,
    ID_MENU_SALIR = 202,
    ID_MENU_ACERCA = 203,
    ID_MENU_CAMBIAR_TASA = 205
};

void dibujarIconoNav(HDC dc, int indice, int cx, int cy, COLORREF color) {
    HPEN pen = CreatePen(PS_SOLID, std::max(1, Ui::px(1)), color);
    HGDIOBJ oldPen = SelectObject(dc, pen);
    HGDIOBJ oldBr = SelectObject(dc, GetStockObject(NULL_BRUSH));
    const int r = Ui::px(6);

    switch (indice) {
        case 0: {  // Panel y Caja (barras)
            MoveToEx(dc, cx - Ui::px(4), cy + Ui::px(5), nullptr);
            LineTo(dc, cx - Ui::px(4), cy);
            MoveToEx(dc, cx, cy + Ui::px(5), nullptr);
            LineTo(dc, cx, cy - Ui::px(5));
            MoveToEx(dc, cx + Ui::px(4), cy + Ui::px(5), nullptr);
            LineTo(dc, cx + Ui::px(4), cy - Ui::px(2));
            break;
        }
        case 1: {  // Ordenes (documento)
            Rectangle(dc, cx - Ui::px(5), cy - Ui::px(6), cx + Ui::px(5), cy + Ui::px(6));
            MoveToEx(dc, cx - Ui::px(3), cy - Ui::px(2), nullptr);
            LineTo(dc, cx + Ui::px(3), cy - Ui::px(2));
            MoveToEx(dc, cx - Ui::px(3), cy + Ui::px(2), nullptr);
            LineTo(dc, cx + Ui::px(2), cy + Ui::px(2));
            break;
        }
        case 2: {  // Maquinas (portico 3D + cabezal)
            Rectangle(dc, cx - r, cy - r, cx + r, cy + r);
            MoveToEx(dc, cx - r, cy - Ui::px(2), nullptr);
            LineTo(dc, cx + r, cy - Ui::px(2));
            MoveToEx(dc, cx - Ui::px(2), cy - Ui::px(2), nullptr);
            LineTo(dc, cx, cy + Ui::px(2));
            LineTo(dc, cx + Ui::px(2), cy - Ui::px(2));
            break;
        }
        case 3: {  // Inventario (bobina)
            Ellipse(dc, cx - r, cy - r, cx + r, cy + r);
            Ellipse(dc, cx - Ui::px(2), cy - Ui::px(2), cx + Ui::px(2), cy + Ui::px(2));
            break;
        }
        case 4: {  // Mermas / Fallos (triangulo de alerta)
            MoveToEx(dc, cx, cy - Ui::px(6), nullptr);
            LineTo(dc, cx - r, cy + Ui::px(5));
            LineTo(dc, cx + r, cy + Ui::px(5));
            LineTo(dc, cx, cy - Ui::px(6));
            MoveToEx(dc, cx, cy - Ui::px(2), nullptr);
            LineTo(dc, cx, cy + Ui::px(1));
            MoveToEx(dc, cx, cy + Ui::px(3), nullptr);
            LineTo(dc, cx, cy + Ui::px(4));
            break;
        }
        case 5: {  // Clientes (perfil)
            Ellipse(dc, cx - Ui::px(3), cy - Ui::px(6), cx + Ui::px(3), cy);
            Arc(dc, cx - Ui::px(6), cy + Ui::px(1), cx + Ui::px(6), cy + Ui::px(9),
                cx + Ui::px(6), cy + Ui::px(5), cx - Ui::px(6), cy + Ui::px(5));
            break;
        }
        case 6:
        default: {  // Configuracion (deslizadores)
            for (int row = -1; row <= 1; ++row) {
                const int yy = cy + row * Ui::px(4);
                MoveToEx(dc, cx - r, yy, nullptr);
                LineTo(dc, cx + r, yy);
                const int kx = cx + (row == 0 ? Ui::px(2) : -Ui::px(2));
                Rectangle(dc, kx - Ui::px(1), yy - Ui::px(1), kx + Ui::px(2), yy + Ui::px(2));
            }
            break;
        }
    }

    SelectObject(dc, oldBr);
    SelectObject(dc, oldPen);
    DeleteObject(pen);
}

// ---- Dialogo modal rapido de tasa BCV ----------------------------------------
struct EstadoDialogoTasa {
    HWND padre = nullptr;
    Servicios* srv = nullptr;
    HWND edTasa = nullptr;
    double tasaInicial = 1.0;
    std::string monedaLocal = "Bs";
    bool guardada = false;
    bool cerrado = false;
};

enum : int {
    ID_DLG_TASA_VAL = 1001
};

LRESULT CALLBACK procDialogoTasa(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
    EstadoDialogoTasa* st = reinterpret_cast<EstadoDialogoTasa*>(GetWindowLongPtrW(h, GWLP_USERDATA));
    switch (msg) {
        case WM_NCCREATE: {
            CREATESTRUCTW* cs = reinterpret_cast<CREATESTRUCTW*>(lp);
            st = static_cast<EstadoDialogoTasa*>(cs->lpCreateParams);
            SetWindowLongPtrW(h, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(st));
            return TRUE;
        }
        case WM_CREATE: {
            const int m = Ui::px(18);
            const int wTotal = Ui::px(354);

            const std::string etq = "Nueva tasa (1 USD = ? " + (st ? st->monedaLocal : std::string("Bs")) + "):";
            HWND lbl = Ui::etiqueta(h, etq, Ui::Fuente::Negrita, true);
            st->edTasa = Ui::campoTexto(h, ID_DLG_TASA_VAL);
            if (st) {
                Ui::ponerTexto(st->edTasa, Ui::numeroCorto(st->tasaInicial, 2));
            }
            Ui::pista(st->edTasa, "Ej. 365.50");

            HWND lblInfo = Ui::etiqueta(
                h, "Se aplica a nuevas cotizaciones y a la vista de caja.\nLas órdenes ya entregadas conservan su tasa.",
                Ui::Fuente::Normal, true);

            const int yCampo = m + Ui::px(42);
            Ui::mover(lbl, m, yCampo + Ui::px(4), Ui::px(206), Ui::px(20));
            Ui::mover(st->edTasa, m + Ui::px(210), yCampo, wTotal - Ui::px(210), Ui::px(28));
            Ui::mover(lblInfo, m, yCampo + Ui::px(38), wTotal, Ui::px(36));

            const int yBtn = yCampo + Ui::px(86);
            HWND btnOk = Ui::botonPrimario(h, IDOK, L"Guardar Tasa");
            HWND btnCancel = Ui::boton(h, IDCANCEL, L"Cancelar");
            Ui::mover(btnOk, m + wTotal - Ui::px(228), yBtn, Ui::px(130), Ui::px(32));
            Ui::mover(btnCancel, m + wTotal - Ui::px(90), yBtn, Ui::px(90), Ui::px(32));
            return 0;
        }
        case WM_ERASEBKGND: {
            RECT rc;
            GetClientRect(h, &rc);
            FillRect(reinterpret_cast<HDC>(wp), &rc, Ui::brochaSuperficie());
            return 1;
        }
        case WM_PAINT: {
            PAINTSTRUCT ps;
            HDC dc = BeginPaint(h, &ps);
            RECT rc;
            GetClientRect(h, &rc);
            const std::wstring wTit = Ui::w("Actualizar " + Ui::etiquetaTasaRef(st ? st->monedaLocal : "Bs"));
            Ui::dibujarTarjeta(dc, rc, wTit.c_str(), Ui::Color::Superficie,
                               Ui::Color::BordeTarjeta, Ui::Color::Alerta);
            EndPaint(h, &ps);
            return 0;
        }
        case WM_CTLCOLOREDIT: {
            HDC dc = reinterpret_cast<HDC>(wp);
            SetBkMode(dc, OPAQUE);
            SetBkColor(dc, Ui::Color::FondoCampo);
            SetTextColor(dc, Ui::Color::TextoPrincipal);
            return reinterpret_cast<LRESULT>(Ui::brochaCampo());
        }
        case WM_CTLCOLORSTATIC: {
            HDC dc = reinterpret_cast<HDC>(wp);
            SetBkMode(dc, OPAQUE);
            SetBkColor(dc, Ui::Color::Superficie);
            SetTextColor(dc, Ui::Color::TextoPrincipal);
            return reinterpret_cast<LRESULT>(Ui::brochaSuperficie());
        }
        case WM_COMMAND: {
            const int id = LOWORD(wp);
            if (id == IDOK && st && st->srv) {
                if (Ui::ejecutarSeguro(h, [&] {
                        const double nuevaTasa = Ui::numeroNoNegativo(st->edTasa, "Tasa de cambio", 0.0);
                        if (nuevaTasa <= 0.0) {
                            throw NegocioException("La tasa de cambio debe ser mayor que cero.");
                        }
                        st->srv->config.setTasaCambio(nuevaTasa);
                        st->guardada = true;
                    })) {
                    st->cerrado = true;
                    if (st->padre) EnableWindow(st->padre, TRUE);
                    DestroyWindow(h);
                }
                return 0;
            }
            if (id == IDCANCEL) {
                if (st) {
                    st->cerrado = true;
                    if (st->padre) EnableWindow(st->padre, TRUE);
                }
                DestroyWindow(h);
                return 0;
            }
            break;
        }
        case WM_CLOSE:
            if (st) {
                st->cerrado = true;
                if (st->padre) EnableWindow(st->padre, TRUE);
            }
            DestroyWindow(h);
            return 0;
        case WM_DESTROY:
            if (st) st->cerrado = true;
            return 0;
    }
    return DefWindowProcW(h, msg, wp, lp);
}

bool mostrarDialogoTasaRapida(HWND padre, Servicios& srv) {
    static const wchar_t* const kClaseDlg = L"AcasiaDlgTasaRapida";
    static bool registrada = false;
    HINSTANCE inst = GetModuleHandleW(nullptr);
    if (!registrada) {
        WNDCLASSEXW wc = {};
        wc.cbSize = sizeof(wc);
        wc.style = CS_HREDRAW | CS_VREDRAW;
        wc.lpfnWndProc = &procDialogoTasa;
        wc.hInstance = inst;
        wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
        wc.lpszClassName = kClaseDlg;
        if (!RegisterClassExW(&wc)) return false;
        registrada = true;
    }

    const Configuracion cfg = srv.config.cargar();
    RECT rcPadre = {};
    GetWindowRect(padre, &rcPadre);
    const int ancho = Ui::px(406);
    const int alto = Ui::px(222);
    const int x = rcPadre.left + ((rcPadre.right - rcPadre.left) - ancho) / 2;
    const int y = rcPadre.top + ((rcPadre.bottom - rcPadre.top) - alto) / 2;

    EstadoDialogoTasa estado;
    estado.padre = padre;
    estado.srv = &srv;
    estado.tasaInicial = cfg.tasaCambio;
    estado.monedaLocal = cfg.monedaLocal.empty() ? std::string("Bs") : cfg.monedaLocal;

    const std::wstring wCaption = Ui::w("Actualizar " + Ui::etiquetaTasaRef(estado.monedaLocal) + " — Acasia");
    EnableWindow(padre, FALSE);
    HWND dlg = CreateWindowExW(WS_EX_DLGMODALFRAME | WS_EX_CONTROLPARENT, kClaseDlg,
                               wCaption.c_str(),
                               WS_POPUP | WS_CAPTION | WS_SYSMENU | WS_VISIBLE, x, y, ancho, alto,
                               padre, nullptr, inst, &estado);
    if (dlg) {
        Ui::aplicarTemaOscuroVentana(dlg);
        if (estado.edTasa) {
            SetFocus(estado.edTasa);
            SendMessageW(estado.edTasa, EM_SETSEL, 0, -1);
        }
        MSG msg;
        while (!estado.cerrado) {
            const BOOL gm = GetMessageW(&msg, nullptr, 0, 0);
            if (gm == 0) {
                PostQuitMessage(static_cast<int>(msg.wParam));
                break;
            }
            if (gm < 0) break;
            if (!IsDialogMessageW(dlg, &msg)) {
                TranslateMessage(&msg);
                DispatchMessageW(&msg);
            }
        }
    }
    EnableWindow(padre, TRUE);
    SetForegroundWindow(padre);
    return estado.guardada;
}

}  // namespace

VentanaPrincipal::~VentanaPrincipal() {
    if (iconoLogo_ && iconoLogoPropio_) {
        DestroyIcon(iconoLogo_);
    }
    iconoLogo_ = nullptr;
    iconoLogoPropio_ = false;
}

bool VentanaPrincipal::crear(HINSTANCE instancia, int modoVentana, bool mostrarAlCrear) {
    instancia_ = instancia;

    WNDCLASSEXW wc = {};
    wc.cbSize = sizeof(wc);
    wc.style = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc = &VentanaPrincipal::procVentana;
    wc.hInstance = instancia;
    HICON iconoApp = LoadIconW(instancia, MAKEINTRESOURCEW(101));
    if (!iconoApp) iconoApp = LoadIconW(nullptr, IDI_APPLICATION);
    wc.hIcon = iconoApp;
    wc.hIconSm = static_cast<HICON>(LoadImageW(instancia, MAKEINTRESOURCEW(101), IMAGE_ICON,
                                               GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON), 0));
    if (!wc.hIconSm) wc.hIconSm = iconoApp;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hbrBackground = nullptr;
    wc.lpszClassName = kClaseVentana;
    if (!RegisterClassExW(&wc)) return false;

    RECT work = {0, 0, 1280, 760};
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &work, 0);
    const int workW = std::max(800, static_cast<int>(work.right - work.left));
    const int workH = std::max(600, static_cast<int>(work.bottom - work.top));
    const int initW = std::min(Ui::px(1240), workW);
    const int initH = std::min(Ui::px(760), workH);
    const int initX = work.left + (workW - initW) / 2;
    const int initY = work.top + (workH - initH) / 2;

    hwnd_ = CreateWindowExW(WS_EX_CONTROLPARENT, kClaseVentana,
                            L"Acasia v" ACASIA_VERSION_STR_W L" — Gestión Operativa y Contable 3D",
                            WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN, initX, initY,
                            initW, initH, nullptr, nullptr, instancia, this);
    if (!hwnd_) return false;

    Ui::aplicarTemaOscuroVentana(hwnd_);
    if (mostrarAlCrear) {
        mostrar(modoVentana);
    }
    return true;
}

void VentanaPrincipal::mostrar(int modoVentana) {
    if (!hwnd_) return;
    ShowWindow(hwnd_, modoVentana);
    UpdateWindow(hwnd_);
    SetForegroundWindow(hwnd_);
}

LRESULT CALLBACK VentanaPrincipal::procVentana(HWND h, UINT mensaje, WPARAM wp, LPARAM lp) {
    VentanaPrincipal* v = nullptr;
    if (mensaje == WM_NCCREATE) {
        CREATESTRUCTW* cs = reinterpret_cast<CREATESTRUCTW*>(lp);
        v = static_cast<VentanaPrincipal*>(cs->lpCreateParams);
        SetWindowLongPtrW(h, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(v));
        if (v) v->hwnd_ = h;
    } else {
        v = reinterpret_cast<VentanaPrincipal*>(GetWindowLongPtrW(h, GWLP_USERDATA));
    }
    if (!v) return DefWindowProcW(h, mensaje, wp, lp);
    return v->manejar(mensaje, wp, lp);
}

LRESULT VentanaPrincipal::manejar(UINT mensaje, WPARAM wp, LPARAM lp) {
    switch (mensaje) {
        case WM_CREATE:
            alCrear();
            return 0;

        case WM_SIZE:
            if (wp != SIZE_MINIMIZED) distribuir();
            return 0;

        case WM_ERASEBKGND:
            return 1;

        case WM_PAINT: {
            PAINTSTRUCT ps;
            HDC dcScreen = BeginPaint(hwnd_, &ps);
            RECT rc;
            GetClientRect(hwnd_, &rc);
            const int ancho = rc.right - rc.left;
            const int alto = rc.bottom - rc.top;
            if (ancho > 0 && alto > 0) {
                HDC dcMem = CreateCompatibleDC(dcScreen);
                HBITMAP bmp = CreateCompatibleBitmap(dcScreen, ancho, alto);
                if (dcMem && bmp) {
                    HGDIOBJ oldBmp = SelectObject(dcMem, bmp);
                    FillRect(dcMem, &rc, Ui::brochaFondoPagina());
                    pintarSidebar(dcMem, rc);
                    pintarBarraEstado(dcMem, rc);
                    BitBlt(dcScreen, 0, 0, ancho, alto, dcMem, 0, 0, SRCCOPY);
                    SelectObject(dcMem, oldBmp);
                } else {
                    pintarSidebar(dcScreen, rc);
                    pintarBarraEstado(dcScreen, rc);
                }
                if (bmp) DeleteObject(bmp);
                if (dcMem) DeleteDC(dcMem);
            }
            EndPaint(hwnd_, &ps);
            return 0;
        }

        case WM_SETCURSOR: {
            if (LOWORD(lp) == HTCLIENT) {
                POINT pt = {};
                GetCursorPos(&pt);
                ScreenToClient(hwnd_, &pt);
                if (indiceSidebarEnPunto(pt.x, pt.y) >= 0 || PtInRect(&rectTasaSidebar_, pt)) {
                    SetCursor(LoadCursorW(nullptr, IDC_HAND));
                    return TRUE;
                }
            }
            break;
        }

        case WM_MOUSEMOVE: {
            if (!rastreandoMouse_) {
                TRACKMOUSEEVENT tme = {};
                tme.cbSize = sizeof(tme);
                tme.dwFlags = TME_LEAVE;
                tme.hwndTrack = hwnd_;
                TrackMouseEvent(&tme);
                rastreandoMouse_ = true;
            }
            const int x = GET_X_LPARAM(lp);
            const int y = GET_Y_LPARAM(lp);
            const int nuevoHover = indiceSidebarEnPunto(x, y);
            const POINT pt = {x, y};
            const bool nuevoHoverTasa = PtInRect(&rectTasaSidebar_, pt) != FALSE;
            if (nuevoHover != hoverSidebar_ || nuevoHoverTasa != hoverTasa_) {
                hoverSidebar_ = nuevoHover;
                hoverTasa_ = nuevoHoverTasa;
                RECT rcCliente = {};
                GetClientRect(hwnd_, &rcCliente);
                RECT rcSide = {0, 0, Ui::px(220), rcCliente.bottom};
                InvalidateRect(hwnd_, &rcSide, FALSE);
            }
            return 0;
        }

        case WM_MOUSELEAVE: {
            rastreandoMouse_ = false;
            if (hoverSidebar_ != -1 || hoverTasa_) {
                hoverSidebar_ = -1;
                hoverTasa_ = false;
                RECT rcCliente = {};
                GetClientRect(hwnd_, &rcCliente);
                RECT rcSide = {0, 0, Ui::px(220), rcCliente.bottom};
                InvalidateRect(hwnd_, &rcSide, FALSE);
            }
            return 0;
        }

        case WM_LBUTTONDOWN: {
            const int x = GET_X_LPARAM(lp);
            const int y = GET_Y_LPARAM(lp);
            const POINT pt = {x, y};
            if (PtInRect(&rectTasaSidebar_, pt)) {
                cambiarTasaRapida();
                return 0;
            }
            const int idx = indiceSidebarEnPunto(x, y);
            if (idx >= 0) {
                mostrarPestana(idx);
            }
            return 0;
        }

        case WM_GETMINMAXINFO: {
            RECT work = {0, 0, 1280, 720};
            SystemParametersInfoW(SPI_GETWORKAREA, 0, &work, 0);
            const int workW = std::max(800, static_cast<int>(work.right - work.left));
            const int workH = std::max(600, static_cast<int>(work.bottom - work.top));
            MINMAXINFO* mm = reinterpret_cast<MINMAXINFO*>(lp);
            mm->ptMinTrackSize.x = std::min(Ui::px(1024), workW);
            mm->ptMinTrackSize.y = std::min(Ui::px(640), workH);
            return 0;
        }

        case WM_COMMAND:
            switch (LOWORD(wp)) {
                case ID_MENU_ACTUALIZAR:
                    refrescarActual();
                    return 0;
                case ID_MENU_CAMBIAR_TASA:
                    cambiarTasaRapida();
                    return 0;
                case ID_MENU_SALIR:
                    DestroyWindow(hwnd_);
                    return 0;
                case ID_MENU_ACERCA:
                    acercaDe();
                    return 0;
            }
            break;

        case WM_DESTROY:
            PostQuitMessage(0);
            return 0;
    }
    return DefWindowProcW(hwnd_, mensaje, wp, lp);
}

void VentanaPrincipal::alCrear() {
    HMENU barra = CreateMenu();
    HMENU archivo = CreatePopupMenu();
    AppendMenuW(archivo, MF_STRING, ID_MENU_ACTUALIZAR, L"&Actualizar datos\tF5");
    AppendMenuW(archivo, MF_STRING, ID_MENU_CAMBIAR_TASA, L"&Cambiar tasa de cambio...\tCtrl+T");
    AppendMenuW(archivo, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(archivo, MF_STRING, ID_MENU_SALIR, L"&Salir");
    HMENU ayuda = CreatePopupMenu();
    AppendMenuW(ayuda, MF_STRING, ID_MENU_ACERCA, L"&Acerca de Acasia");
    AppendMenuW(barra, MF_POPUP, reinterpret_cast<UINT_PTR>(archivo), L"&Archivo");
    AppendMenuW(barra, MF_POPUP, reinterpret_cast<UINT_PTR>(ayuda), L"A&yuda");
    SetMenu(hwnd_, barra);

    const int tamLogo = Ui::px(42);
    iconoLogo_ = static_cast<HICON>(
        LoadImageW(instancia_, MAKEINTRESOURCEW(101), IMAGE_ICON, tamLogo, tamLogo, LR_DEFAULTCOLOR));
    iconoLogoPropio_ = (iconoLogo_ != nullptr);
    if (!iconoLogo_) {
        iconoLogo_ = LoadIconW(instancia_, MAKEINTRESOURCEW(101));
        iconoLogoPropio_ = false;
    }

    paginas_.push_back(std::make_unique<PanelTab>(srv_, [this] { actualizarEstado(); }));
    paginas_.push_back(std::make_unique<OrdenesTab>(srv_));
    paginas_.push_back(std::make_unique<MaquinasTab>(srv_, [this](Id ordenId) { irAOrden(ordenId); }));
    paginas_.push_back(std::make_unique<InventarioTab>(srv_));
    paginas_.push_back(std::make_unique<MermasTab>(srv_));
    paginas_.push_back(std::make_unique<ClientesTab>(srv_, [this](Id ordenId) { irAOrden(ordenId); }));
    paginas_.push_back(std::make_unique<ConfiguracionTab>(
        srv_, rutaBd_,
        [this] { actualizarEstado(); },
        [this] { reiniciarEstadoPestanas(); }));

    itemsSidebar_.resize(paginas_.size());
    for (size_t i = 0; i < paginas_.size(); ++i) {
        if (!paginas_[i]->crear(hwnd_, instancia_)) {
            Ui::error(hwnd_, "No se pudo crear la pestaña \"" + Texto::aUtf8(paginas_[i]->titulo()) + "\".");
        }
    }

    actualizarEstado();
    distribuir();
    mostrarPestana(0);
}

void VentanaPrincipal::distribuir() {
    RECT cliente;
    GetClientRect(hwnd_, &cliente);

    const int altoBarra = Ui::px(28);
    const int ancho = cliente.right - cliente.left;
    const int alto = cliente.bottom - cliente.top - altoBarra;
    if (ancho <= 0 || alto <= 0) return;

    const int anchoSidebar = Ui::px(220);
    const int padX = Ui::px(12);
    const int yInicioNav = Ui::px(98);
    const int altoItem = Ui::px(42);
    const int pasoItem = Ui::px(48);

    for (size_t i = 0; i < itemsSidebar_.size(); ++i) {
        const int y = yInicioNav + static_cast<int>(i) * pasoItem;
        itemsSidebar_[i] = {padX, y, anchoSidebar - padX, y + altoItem};
    }

    for (const std::unique_ptr<Pestana>& p : paginas_) {
        if (!p->hwnd()) continue;
        MoveWindow(p->hwnd(), anchoSidebar, 0, std::max(0, ancho - anchoSidebar), alto, TRUE);
    }

    InvalidateRect(hwnd_, nullptr, FALSE);
}

int VentanaPrincipal::indiceSidebarEnPunto(int x, int y) const {
    POINT pt = {x, y};
    for (size_t i = 0; i < itemsSidebar_.size(); ++i) {
        if (PtInRect(&itemsSidebar_[i], pt)) return static_cast<int>(i);
    }
    return -1;
}

void VentanaPrincipal::pintarSidebar(HDC dc, const RECT& rcCliente) {
    const int anchoSidebar = Ui::px(220);
    const int altoBarra = Ui::px(28);
    RECT rcSide = {0, 0, anchoSidebar, std::max(0L, rcCliente.bottom - altoBarra)};

    HBRUSH brSidebar = CreateSolidBrush(Ui::Color::SidebarFondo);
    FillRect(dc, &rcSide, brSidebar);
    DeleteObject(brSidebar);

    // Borde derecho sutil del sidebar
    HPEN penBordeDer = CreatePen(PS_SOLID, 1, Ui::Color::BordeTarjeta);
    HGDIOBJ oldPenBorde = SelectObject(dc, penBordeDer);
    MoveToEx(dc, anchoSidebar - 1, 0, nullptr);
    LineTo(dc, anchoSidebar - 1, rcSide.bottom);
    SelectObject(dc, oldPenBorde);
    DeleteObject(penBordeDer);

    SetBkMode(dc, TRANSPARENT);
    HGDIOBJ oldFn = GetCurrentObject(dc, OBJ_FONT);

    // Emblema "Acasia": miniatura de la imagen subida cargada desde el recurso 101
    {
        const int x1 = Ui::px(12);
        const int y1 = Ui::px(18);
        const int tamLogo = Ui::px(42);
        if (iconoLogo_) {
            DrawIconEx(dc, x1, y1, iconoLogo_, tamLogo, tamLogo, 0, nullptr, DI_NORMAL);
        }
    }

    SelectObject(dc, Ui::fuente(Ui::Fuente::Titulo));
    SetTextColor(dc, Ui::Color::TextoPrincipal);
    RECT rMarca = {Ui::px(60), Ui::px(16), anchoSidebar - Ui::px(10), Ui::px(42)};
    DrawTextW(dc, L"ACASIA", -1, &rMarca, DT_SINGLELINE | DT_LEFT | DT_VCENTER | DT_NOPREFIX);

    SelectObject(dc, Ui::fuente(Ui::Fuente::Normal));
    SetTextColor(dc, Ui::Color::SidebarActivo);
    RECT rSub = {Ui::px(60), Ui::px(41), anchoSidebar - Ui::px(10), Ui::px(60)};
    const std::wstring wTaller = Ui::w(
        (nombreTaller_.empty() || nombreTaller_ == "Acasia")
            ? (std::string("Gestión 3D · v") + ACASIA_VERSION_STR)
            : nombreTaller_);
    DrawTextW(dc, wTaller.c_str(), -1, &rSub, DT_SINGLELINE | DT_LEFT | DT_VCENTER | DT_END_ELLIPSIS | DT_NOPREFIX);

    // Linea divisoria sutil
    HPEN penDiv = CreatePen(PS_SOLID, 1, Ui::Color::BordeTarjeta);
    HGDIOBJ oldPen = SelectObject(dc, penDiv);
    MoveToEx(dc, Ui::px(14), Ui::px(76), nullptr);
    LineTo(dc, anchoSidebar - Ui::px(14), Ui::px(76));
    SelectObject(dc, oldPen);
    DeleteObject(penDiv);

    // Botones de navegacion con iconos vectoriales y atajos
    for (size_t i = 0; i < paginas_.size(); ++i) {
        const RECT& r = itemsSidebar_[i];
        const bool activo = (static_cast<int>(i) == actual_);
        const bool hover = (static_cast<int>(i) == hoverSidebar_);

        if (activo || hover) {
            const COLORREF colorItem = activo ? RGB(34, 28, 38) : Ui::Color::SidebarHover;
            const COLORREF colorBorde = activo ? Ui::Color::Primario : Ui::Color::BordeTarjeta;
            HBRUSH brItem = CreateSolidBrush(colorItem);
            HPEN penItem = CreatePen(PS_SOLID, 1, colorBorde);
            HGDIOBJ ob = SelectObject(dc, brItem);
            HGDIOBJ op = SelectObject(dc, penItem);
            RoundRect(dc, r.left, r.top, r.right, r.bottom, Ui::px(8), Ui::px(8));
            SelectObject(dc, ob);
            SelectObject(dc, op);
            DeleteObject(brItem);
            DeleteObject(penItem);

            if (activo) {
                HBRUSH brPill = CreateSolidBrush(Ui::Color::SidebarActivo);
                HPEN penPill = CreatePen(PS_SOLID, 1, Ui::Color::SidebarActivo);
                HGDIOBJ obP = SelectObject(dc, brPill);
                HGDIOBJ opP = SelectObject(dc, penPill);
                RoundRect(dc, r.left + Ui::px(4), r.top + Ui::px(9), r.left + Ui::px(8), r.bottom - Ui::px(9),
                          Ui::px(3), Ui::px(3));
                SelectObject(dc, obP);
                SelectObject(dc, opP);
                DeleteObject(brPill);
                DeleteObject(penPill);
            }
        }

        const COLORREF colorIcono = activo ? Ui::Color::SidebarActivo
                                           : (hover ? Ui::Color::TextoPrincipal : Ui::Color::TextoSecundario);
        dibujarIconoNav(dc, static_cast<int>(i), r.left + Ui::px(21), (r.top + r.bottom) / 2, colorIcono);

        SelectObject(dc, Ui::fuente(activo ? Ui::Fuente::Negrita : Ui::Fuente::Normal));
        SetTextColor(dc, activo ? Ui::Color::TextoPrincipal
                                : (hover ? RGB(236, 234, 244) : Ui::Color::TextoSecundario));
        RECT rTexto = {r.left + Ui::px(35), r.top, r.right - Ui::px(44), r.bottom};
        DrawTextW(dc, paginas_[i]->titulo(), -1, &rTexto, DT_SINGLELINE | DT_LEFT | DT_VCENTER | DT_END_ELLIPSIS | DT_NOPREFIX);

        SelectObject(dc, Ui::fuente(Ui::Fuente::Normal));
        SetTextColor(dc, activo ? Ui::Color::SidebarActivo : RGB(96, 102, 124));
        const std::wstring wCtrl = L"Ctrl+" + std::to_wstring(i + 1);
        RECT rAtajo = {r.right - Ui::px(42), r.top, r.right - Ui::px(7), r.bottom};
        DrawTextW(dc, wCtrl.c_str(), -1, &rAtajo, DT_SINGLELINE | DT_RIGHT | DT_VCENTER | DT_NOPREFIX);
    }

    // Panel informativo inferior en el sidebar (Tasa actual - clicable para cambiar)
    const int yPie = rcCliente.bottom - altoBarra - Ui::px(76);
    if (yPie > Ui::px(444)) {
        RECT rCajaTasa = {Ui::px(12), yPie, anchoSidebar - Ui::px(12), yPie + Ui::px(60)};
        rectTasaSidebar_ = rCajaTasa;
        HBRUSH brTasa = CreateSolidBrush(hoverTasa_ ? Ui::Color::SidebarHover : Ui::Color::Superficie);
        HPEN penTasa = CreatePen(PS_SOLID, 1, hoverTasa_ ? Ui::Color::SidebarActivo : Ui::Color::BordeTarjeta);
        HGDIOBJ ob = SelectObject(dc, brTasa);
        HGDIOBJ op = SelectObject(dc, penTasa);
        RoundRect(dc, rCajaTasa.left, rCajaTasa.top, rCajaTasa.right, rCajaTasa.bottom, Ui::px(9), Ui::px(9));
        SelectObject(dc, ob);
        SelectObject(dc, op);
        DeleteObject(brTasa);
        DeleteObject(penTasa);

        // Punto dorado indicador
        HBRUSH brDot = CreateSolidBrush(Ui::Color::Alerta);
        HPEN penDot = CreatePen(PS_SOLID, 1, Ui::Color::Alerta);
        HGDIOBJ odB = SelectObject(dc, brDot);
        HGDIOBJ odP = SelectObject(dc, penDot);
        Ellipse(dc, rCajaTasa.left + Ui::px(11), rCajaTasa.top + Ui::px(14),
                rCajaTasa.left + Ui::px(17), rCajaTasa.top + Ui::px(20));
        SelectObject(dc, odB);
        SelectObject(dc, odP);
        DeleteObject(brDot);
        DeleteObject(penDot);

        SelectObject(dc, Ui::fuente(Ui::Fuente::Normal));
        SetTextColor(dc, hoverTasa_ ? Ui::Color::TextoPrincipal : Ui::Color::TextoSecundario);
        RECT rt1 = {rCajaTasa.left + Ui::px(22), rCajaTasa.top + Ui::px(8), rCajaTasa.right - Ui::px(8), rCajaTasa.top + Ui::px(26)};
        const std::wstring wEtqTasa = Ui::w(Ui::etiquetaTasaRef(simboloLocal_) + " (clic para editar)");
        DrawTextW(dc, wEtqTasa.c_str(), -1, &rt1, DT_SINGLELINE | DT_LEFT | DT_VCENTER | DT_NOPREFIX);

        SelectObject(dc, Ui::fuente(Ui::Fuente::Negrita));
        SetTextColor(dc, Ui::Color::Alerta);
        RECT rt2 = {rCajaTasa.left + Ui::px(12), rCajaTasa.top + Ui::px(28), rCajaTasa.right - Ui::px(10), rCajaTasa.bottom - Ui::px(8)};
        const std::wstring wTasa = Ui::w(subtituloTasa_);
        DrawTextW(dc, wTasa.c_str(), -1, &rt2, DT_SINGLELINE | DT_LEFT | DT_VCENTER | DT_NOPREFIX);
    } else {
        rectTasaSidebar_ = {};
    }

    SelectObject(dc, oldFn);
}

void VentanaPrincipal::pintarBarraEstado(HDC dc, const RECT& rcCliente) {
    const int altoBarra = Ui::px(28);
    const int yTop = rcCliente.bottom - altoBarra;
    if (yTop < 0) return;

    RECT rBarra = {0, yTop, rcCliente.right, rcCliente.bottom};
    HBRUSH brBarra = CreateSolidBrush(Ui::Color::SidebarFondo);
    FillRect(dc, &rBarra, brBarra);
    DeleteObject(brBarra);

    HPEN penTop = CreatePen(PS_SOLID, 1, Ui::Color::BordeTarjeta);
    HGDIOBJ oldPen = SelectObject(dc, penTop);
    MoveToEx(dc, 0, yTop, nullptr);
    LineTo(dc, rcCliente.right, yTop);
    SelectObject(dc, oldPen);
    DeleteObject(penTop);

    // Punto verde de estado operativo
    const int dy = yTop + altoBarra / 2;
    HBRUSH brOk = CreateSolidBrush(Ui::Color::Exito);
    HPEN penOk = CreatePen(PS_SOLID, 1, Ui::Color::Exito);
    HGDIOBJ obO = SelectObject(dc, brOk);
    HGDIOBJ opO = SelectObject(dc, penOk);
    Ellipse(dc, Ui::px(14), dy - Ui::px(3), Ui::px(21), dy + Ui::px(4));
    SelectObject(dc, obO);
    SelectObject(dc, opO);
    DeleteObject(brOk);
    DeleteObject(penOk);

    SetBkMode(dc, TRANSPARENT);
    HGDIOBJ oldFn = SelectObject(dc, Ui::fuente(Ui::Fuente::Negrita));
    SetTextColor(dc, Ui::Color::TextoPrincipal);
    const std::wstring wTasa = Ui::w(estadoTasaTxt_);
    RECT rTasa = {Ui::px(28), yTop, Ui::px(250), rcCliente.bottom};
    DrawTextW(dc, wTasa.c_str(), -1, &rTasa, DT_SINGLELINE | DT_LEFT | DT_VCENTER | DT_NOPREFIX);

    SelectObject(dc, Ui::fuente(Ui::Fuente::Normal));
    const int xAtajos = std::max(Ui::px(600), static_cast<int>(rcCliente.right) - Ui::px(340));
    SetTextColor(dc, Ui::Color::TextoSecundario);
    const std::wstring wBd = L"BD: " + rutaBd_;
    RECT rBd = {Ui::px(260), yTop, xAtajos - Ui::px(12), rcCliente.bottom};
    DrawTextW(dc, wBd.c_str(), -1, &rBd, DT_SINGLELINE | DT_LEFT | DT_VCENTER | DT_PATH_ELLIPSIS | DT_NOPREFIX);

    SetTextColor(dc, Ui::Color::SidebarActivo);
    RECT rAtajos = {xAtajos, yTop, rcCliente.right - Ui::px(14), rcCliente.bottom};
    DrawTextW(dc, L"F5 Actualizar  ·  Ctrl+T Tasa  ·  Ctrl+1..7 Módulos", -1, &rAtajos,
              DT_SINGLELINE | DT_RIGHT | DT_VCENTER | DT_NOPREFIX);

    SelectObject(dc, oldFn);
}

void VentanaPrincipal::mostrarPestana(int indice) {
    if (indice < 0 || static_cast<size_t>(indice) >= paginas_.size()) return;

    if (actual_ >= 0 && actual_ != indice) ShowWindow(paginas_[static_cast<size_t>(actual_)]->hwnd(), SW_HIDE);
    actual_ = indice;

    HWND pagina = paginas_[static_cast<size_t>(indice)]->hwnd();
    SetWindowPos(pagina, HWND_TOP, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
    ShowWindow(pagina, SW_SHOW);
    RedrawWindow(pagina, nullptr, nullptr, RDW_INVALIDATE | RDW_ERASE | RDW_ALLCHILDREN | RDW_UPDATENOW);

    Ui::ejecutarSeguro(hwnd_, [this, indice] { paginas_[static_cast<size_t>(indice)]->actualizar(); });
    actualizarEstado();

    RECT rcCliente = {};
    GetClientRect(hwnd_, &rcCliente);
    RECT rcSide = {0, 0, Ui::px(220), rcCliente.bottom};
    InvalidateRect(hwnd_, &rcSide, FALSE);
}

void VentanaPrincipal::irAOrden(Id ordenId) {
    if (ordenId <= 0 || paginas_.size() < 2) return;
    mostrarPestana(1);
    OrdenesTab* tabOrd = dynamic_cast<OrdenesTab*>(paginas_[1].get());
    if (tabOrd) {
        tabOrd->abrirOrdenPorId(ordenId);
    }
}

void VentanaPrincipal::reiniciarEstadoPestanas() {
    for (std::unique_ptr<Pestana>& p : paginas_) {
        if (!p) continue;
        Ui::ejecutarSeguro(hwnd_, [&] { p->reiniciarEstado(); });
    }
    actualizarEstado();
}

void VentanaPrincipal::actualizarEstado() {
    estadoTasaTxt_ = "Tasa de cambio: no disponible";
    try {
        const Configuracion cfg = srv_.config.cargar();
        nombreTaller_ = cfg.nombreTaller.empty() ? "Acasia" : cfg.nombreTaller;
        simboloLocal_ = cfg.monedaLocal.empty() ? "Bs" : cfg.monedaLocal;
        subtituloTasa_ = "1 USD = " + Util::formato(cfg.tasaCambio, 2) + " " + simboloLocal_;
        estadoTasaTxt_ = "Tasa activa: " + subtituloTasa_;
        const std::wstring tituloVentana =
            (nombreTaller_ == "Acasia")
                ? (std::wstring(L"Acasia v") + ACASIA_VERSION_STR_W + L" — Gestión Operativa y Contable 3D")
                : Ui::w(std::string("Acasia v") + ACASIA_VERSION_STR + " — " + nombreTaller_ +
                        " (Gestión Operativa y Contable 3D)");
        SetWindowTextW(hwnd_, tituloVentana.c_str());
    } catch (...) {}

    RECT rcCliente = {};
    GetClientRect(hwnd_, &rcCliente);
    RECT rcSide = {0, 0, Ui::px(220), rcCliente.bottom};
    InvalidateRect(hwnd_, &rcSide, FALSE);
    RECT rcBarra = {0, std::max(0L, rcCliente.bottom - Ui::px(28)), rcCliente.right, rcCliente.bottom};
    InvalidateRect(hwnd_, &rcBarra, FALSE);
}

void VentanaPrincipal::refrescarActual() {
    if (actual_ >= 0 && static_cast<size_t>(actual_) < paginas_.size()) {
        Ui::ejecutarSeguro(hwnd_, [this] { paginas_[static_cast<size_t>(actual_)]->actualizar(); });
    }
    actualizarEstado();
}

void VentanaPrincipal::cambiarTasaRapida() {
    if (mostrarDialogoTasaRapida(hwnd_, srv_)) {
        refrescarActual();
    }
}

void VentanaPrincipal::acercaDe() {
    MessageBoxW(hwnd_,
                L"Acasia v" ACASIA_VERSION_STR_W L" — Gestión Operativa y Contable 3D\n\n"
                L"• Tablero ejecutivo, caja multimoneda (Local / USDT Binance / USD físico) y reposición\n"
                L"• Cotizador inteligente con conversor natural de tiempos de laminador (3h 45m, 4:20, 1 día)\n"
                L"• Parque de Máquinas con tarifa por hora, productividad ($/h) y carga de trabajo\n"
                L"• Facturas HTML/PDF con tasa histórica, resumen para WhatsApp e Informes Ejecutivos\n"
                L"• Inventario multi-bobina con control de mermas, pérdidas en costos, CSV y respaldos .db seguros\n"
                L"• Atajos rápidos: F5 actualizar, Ctrl+T tasa, Ctrl+1..7 cambiar módulo",
                L"Acerca de Acasia", MB_OK | MB_ICONINFORMATION);
}
