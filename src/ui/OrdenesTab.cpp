// =============================================================================
//  Acasia - OrdenesTab.cpp  (Cotizador 3D, Trabajos y Proyectos del Taller)
// =============================================================================
#include "OrdenesTab.h"

#include <shellapi.h>

#include <algorithm>
#include <cstring>
#include <map>
#include <string>
#include <vector>

#include "ReporteExport.h"
#include "UiUtil.h"
#include "Util.h"

namespace {

enum : int {
    ID_FILTRO_ESTADO = 5001,
    ID_BUSCAR,
    ID_LISTA_ORD,
    ID_CLIENTE,
    ID_NUEVO_CLIENTE,
    ID_TRABAJO,
    ID_MAQUINA,
    ID_HORAS,
    ID_TARIFA,
    ID_MARGEN,
    ID_NOTAS,
    ID_NOTAS_INTERNAS,
    ID_LISTA_LINEAS,
    ID_TIPO,
    ID_ITEM,
    ID_DESC_LINEA,
    ID_GRAMOS,
    ID_PURGA,
    ID_CANTIDAD,
    ID_COSTO,
    ID_AGREGAR,
    ID_CANCELAR_LINEA,
    ID_QUITAR,
    ID_PRECIO_FINAL,
    ID_CHK_PESO_FACTURA,
    ID_NUEVA,
    ID_DUPLICAR,
    ID_GUARDAR,
    ID_ENTREGAR,
    ID_EXPORTAR,
    ID_WHATSAPP,
    ID_ELIMINAR
};

bool vacio(HWND campo) { return Util::vacio(Ui::textoDe(campo)); }

// ---- Dialogo modal de creacion rapida de cliente ------------------------------
struct EstadoDialogoCliente {
    HWND padre = nullptr;
    Servicios* srv = nullptr;
    Id idCreado = 0;
    bool cerrado = false;
    HWND edNombre = nullptr;
    HWND edDoc = nullptr;
    HWND edTel = nullptr;
    HWND edCorreo = nullptr;
};

enum : int {
    ID_DLG_NOMBRE = 7101,
    ID_DLG_DOC,
    ID_DLG_TEL,
    ID_DLG_CORREO,
    ID_DLG_GUARDAR = IDOK,
    ID_DLG_CANCELAR = IDCANCEL
};

LRESULT CALLBACK procDialogoCliente(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
    EstadoDialogoCliente* st = reinterpret_cast<EstadoDialogoCliente*>(GetWindowLongPtrW(h, GWLP_USERDATA));
    switch (msg) {
        case WM_NCCREATE: {
            CREATESTRUCTW* cs = reinterpret_cast<CREATESTRUCTW*>(lp);
            st = static_cast<EstadoDialogoCliente*>(cs->lpCreateParams);
            SetWindowLongPtrW(h, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(st));
            return TRUE;
        }
        case WM_CREATE: {
            const int m = Ui::px(18);
            const int wTotal = Ui::px(380);
            const int etqW = Ui::px(120);
            const int paso = Ui::px(36);

            auto campo = [&](int fila, const char* texto, int id, const char* pistaTxt) {
                const int y = m + Ui::px(36) + fila * paso;
                HWND lbl = Ui::etiqueta(h, texto);
                HWND ed = Ui::campoTexto(h, id);
                Ui::pista(ed, pistaTxt);
                Ui::mover(lbl, m, y + Ui::px(4), etqW, Ui::px(20));
                Ui::mover(ed, m + etqW + Ui::px(6), y, wTotal - etqW - Ui::px(6), Ui::px(26));
                return ed;
            };

            st->edNombre = campo(0, "Nombre / Empresa:", ID_DLG_NOMBRE, "Obligatorio");
            st->edDoc = campo(1, "Cédula / RIF:", ID_DLG_DOC, "Opcional");
            st->edTel = campo(2, "Teléfono / WhatsApp:", ID_DLG_TEL, "Opcional");
            st->edCorreo = campo(3, "Correo electrónico:", ID_DLG_CORREO, "Opcional");

            const int yBtn = m + Ui::px(36) + 4 * paso + Ui::px(10);
            HWND btnOk = Ui::botonPrimario(h, ID_DLG_GUARDAR, L"Guardar y Seleccionar");
            HWND btnCancel = Ui::boton(h, ID_DLG_CANCELAR, L"Cancelar");
            Ui::mover(btnOk, m + wTotal - Ui::px(265), yBtn, Ui::px(165), Ui::px(32));
            Ui::mover(btnCancel, m + wTotal - Ui::px(92), yBtn, Ui::px(92), Ui::px(32));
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
            Ui::dibujarTarjeta(dc, rc, L"Registro Rápido de Nuevo Cliente", Ui::Color::Superficie,
                               Ui::Color::BordeTarjeta, Ui::Color::Primario);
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
            if (id == ID_DLG_GUARDAR && st && st->srv) {
                if (Ui::ejecutarSeguro(h, [&] {
                        Cliente c;
                        c.nombre = Ui::textoDe(st->edNombre);
                        c.documento = Ui::textoDe(st->edDoc);
                        c.telefono = Ui::textoDe(st->edTel);
                        c.correo = Ui::textoDe(st->edCorreo);
                        st->idCreado = st->srv->clientes.crear(c);
                    })) {
                    st->cerrado = true;
                    if (st->padre) EnableWindow(st->padre, TRUE);
                    DestroyWindow(h);
                }
                return 0;
            }
            if (id == ID_DLG_CANCELAR) {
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

Id mostrarDialogoClienteRapido(HWND padre, Servicios& srv) {
    static const wchar_t* const kClaseDlg = L"AcasiaDlgClienteRapido";
    static bool registrada = false;
    HINSTANCE inst = GetModuleHandleW(nullptr);
    if (!registrada) {
        WNDCLASSEXW wc = {};
        wc.cbSize = sizeof(wc);
        wc.style = CS_HREDRAW | CS_VREDRAW;
        wc.lpfnWndProc = &procDialogoCliente;
        wc.hInstance = inst;
        wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
        wc.lpszClassName = kClaseDlg;
        if (!RegisterClassExW(&wc)) return 0;
        registrada = true;
    }

    HWND ventanaRaiz = GetAncestor(padre, GA_ROOT);
    if (!ventanaRaiz) ventanaRaiz = padre;

    RECT rcPadre = {};
    GetWindowRect(ventanaRaiz, &rcPadre);
    const int ancho = Ui::px(430);
    const int alto = Ui::px(295);
    const int x = rcPadre.left + ((rcPadre.right - rcPadre.left) - ancho) / 2;
    const int y = rcPadre.top + ((rcPadre.bottom - rcPadre.top) - alto) / 2;

    EstadoDialogoCliente estado;
    estado.padre = ventanaRaiz;
    estado.srv = &srv;

    EnableWindow(ventanaRaiz, FALSE);
    HWND dlg = CreateWindowExW(WS_EX_DLGMODALFRAME | WS_EX_CONTROLPARENT, kClaseDlg, L"Nuevo Cliente — Acasia",
                               WS_POPUP | WS_CAPTION | WS_SYSMENU | WS_VISIBLE, x, y, ancho, alto,
                               ventanaRaiz, nullptr, inst, &estado);
    if (dlg) {
        Ui::aplicarTemaOscuroVentana(dlg);
        if (estado.edNombre) SetFocus(estado.edNombre);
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
    EnableWindow(ventanaRaiz, TRUE);
    SetForegroundWindow(ventanaRaiz);
    return estado.idCreado;
}

}  // namespace

void OrdenesTab::alCrear() {
    lblFiltroEstado_ = Ui::etiqueta(hwnd_, "Estado:");
    cbFiltroEstado_ = Ui::combo(hwnd_, ID_FILTRO_ESTADO, false);
    Ui::comboAgregar(cbFiltroEstado_, "Todos");
    Ui::comboAgregar(cbFiltroEstado_, EstadoOrden::Cotizado);
    Ui::comboAgregar(cbFiltroEstado_, EstadoOrden::Entregado);
    Ui::comboSeleccionar(cbFiltroEstado_, 0);

    lblBuscar_ = Ui::etiqueta(hwnd_, "Buscar:");
    edBuscar_ = Ui::campoTexto(hwnd_, ID_BUSCAR);
    Ui::pista(edBuscar_, "Proyecto o cliente...");

    listaOrd_ = Ui::crearLista(hwnd_, ID_LISTA_ORD);
    Ui::listaColumna(listaOrd_, 0, L"N°", 38);
    Ui::listaColumna(listaOrd_, 1, L"Cliente", 105);
    Ui::listaColumna(listaOrd_, 2, L"Proyecto / Trabajo", 120);
    Ui::listaColumna(listaOrd_, 3, L"Estado", 75);
    Ui::listaColumna(listaOrd_, 4, L"Total", 72, true);

    lblCliente_ = Ui::etiqueta(hwnd_, "Cliente:");
    cbCliente_ = Ui::combo(hwnd_, ID_CLIENTE, false);
    btnNuevoCliente_ = Ui::botonPrimario(hwnd_, ID_NUEVO_CLIENTE, L"+ Cliente");

    lblTrabajo_ = Ui::etiqueta(hwnd_, "Proyecto:");
    edTrabajo_ = Ui::campoTexto(hwnd_, ID_TRABAJO);
    Ui::pista(edTrabajo_, "Ej. Bases Skadis, engranaje helicoidal, carcasa electrónica...");

    lblMaquina_ = Ui::etiqueta(hwnd_, "Máquina:");
    cbMaquina_ = Ui::combo(hwnd_, ID_MAQUINA, false);

    lblHoras_ = Ui::etiqueta(hwnd_, "Tiempo:");
    edHoras_ = Ui::campoTexto(hwnd_, ID_HORAS);
    Ui::pista(edHoras_, "3h 45m o 3.75");
    lblTarifa_ = Ui::etiqueta(hwnd_, "Tarifa/h:");
    edTarifa_ = Ui::campoTexto(hwnd_, ID_TARIFA);
    lblMargen_ = Ui::etiqueta(hwnd_, "Margen %:");
    edMargen_ = Ui::campoTexto(hwnd_, ID_MARGEN);

    lblNotas_ = Ui::etiqueta(hwnd_, "Nota cliente:");
    edNotas_ = Ui::campoTexto(hwnd_, ID_NOTAS);
    Ui::pista(edNotas_, "Visible en factura y WhatsApp...");

    lblNotasInternas_ = Ui::etiqueta(hwnd_, "Nota interna:");
    edNotasInternas_ = Ui::campoTexto(hwnd_, ID_NOTAS_INTERNAS);
    Ui::pista(edNotasInternas_, "Solo taller (no sale en factura)...");

    lblLineas_ = Ui::etiqueta(hwnd_, "Piezas y servicios (clic en fila para editar)", Ui::Fuente::Negrita);
    lblPesoProyecto_ = Ui::etiqueta(hwnd_, "Peso total del proyecto: 0.0 g", Ui::Fuente::Negrita);

    listaLineas_ = Ui::crearLista(hwnd_, ID_LISTA_LINEAS);
    Ui::listaColumna(listaLineas_, 0, L"Material / Tipo", 135);
    Ui::listaColumna(listaLineas_, 1, L"Pieza / Descripción", 145);
    Ui::listaColumna(listaLineas_, 2, L"Peso Pieza", 80, true);
    Ui::listaColumna(listaLineas_, 3, L"Cant.", 52, true);
    Ui::listaColumna(listaLineas_, 4, L"Peso Total", 85, true);
    Ui::listaColumna(listaLineas_, 5, L"Precio Unit.", 85, true);
    Ui::listaColumna(listaLineas_, 6, L"Subtotal", 85, true);

    lblTipo_ = Ui::etiqueta(hwnd_, "Tipo:");
    cbTipo_ = Ui::combo(hwnd_, ID_TIPO, false);
    Ui::comboAgregar(cbTipo_, "Filamento");
    Ui::comboAgregar(cbTipo_, "Servicio");
    Ui::comboSeleccionar(cbTipo_, 0);

    lblItem_ = Ui::etiqueta(hwnd_, "Material:");
    cbItem_ = Ui::combo(hwnd_, ID_ITEM, false);
    lblDescLinea_ = Ui::etiqueta(hwnd_, "Pieza:");
    edDescLinea_ = Ui::campoTexto(hwnd_, ID_DESC_LINEA);
    lblGramos_ = Ui::etiqueta(hwnd_, "Gramos:");
    edGramos_ = Ui::campoTexto(hwnd_, ID_GRAMOS);
    lblPurga_ = Ui::etiqueta(hwnd_, "Purga:");
    edPurga_ = Ui::campoTexto(hwnd_, ID_PURGA);
    lblCantidad_ = Ui::etiqueta(hwnd_, "Cant.:");
    edCantidad_ = Ui::campoTexto(hwnd_, ID_CANTIDAD);
    Ui::pista(edCantidad_, "1");
    lblCosto_ = Ui::etiqueta(hwnd_, "Precio/u:");
    edCosto_ = Ui::campoTexto(hwnd_, ID_COSTO);
    Ui::pista(edCosto_, "Auto");
    btnAgregar_ = Ui::botonPrimario(hwnd_, ID_AGREGAR, L"+ Agregar");
    btnCancelarLinea_ = Ui::boton(hwnd_, ID_CANCELAR_LINEA, L"Cancelar");
    btnQuitar_ = Ui::boton(hwnd_, ID_QUITAR, L"Quitar");
    ShowWindow(btnCancelarLinea_, SW_HIDE);

    lblPrecioFinal_ = Ui::etiqueta(hwnd_, "Precio final acordado (USD):", Ui::Fuente::Negrita);
    edPrecioFinal_ = Ui::campoTexto(hwnd_, ID_PRECIO_FINAL);
    Ui::pista(edPrecioFinal_, "= Precio sugerido");

    chkPesoFactura_ = Ui::casilla(hwnd_, ID_CHK_PESO_FACTURA, L"Mostrar peso en factura");

    btnNueva_ = Ui::boton(hwnd_, ID_NUEVA, L"Nueva");
    btnDuplicar_ = Ui::boton(hwnd_, ID_DUPLICAR, L"Duplicar");
    btnGuardar_ = Ui::botonPrimario(hwnd_, ID_GUARDAR, L"Guardar cotiz.");
    btnEntregar_ = Ui::botonExito(hwnd_, ID_ENTREGAR, L"Entregar y Cobrar");
    btnExportar_ = Ui::boton(hwnd_, ID_EXPORTAR, L"Factura");
    btnWhatsapp_ = Ui::boton(hwnd_, ID_WHATSAPP, L"WhatsApp");
    btnEliminar_ = Ui::botonPeligro(hwnd_, ID_ELIMINAR, L"Eliminar");

    cfg_ = srv_.config.cargar();
    cargarOrden(Orden(), {});
    llenarItems();
    ajustarControlesLinea();
}

void OrdenesTab::alRedimensionar(int ancho, int alto) {
    const int m = Ui::px(16);
    const int gap = Ui::px(14);
    const int pad = Ui::px(14);

    const int anchoIzq = std::max(Ui::px(360), (ancho - 2 * m - gap) * 33 / 100);
    cardLista_ = {m, m, m + anchoIzq, alto - m};
    cardEditor_ = {cardLista_.right + gap, m, ancho - m, alto - m};

    // Controles dentro de cardLista_
    const int xL = cardLista_.left + pad;
    const int wL = anchoIzq - 2 * pad;
    const int yFiltro = cardLista_.top + Ui::px(44);
    Ui::mover(lblFiltroEstado_, xL, yFiltro + Ui::px(4), Ui::px(46), Ui::px(20));
    Ui::moverCombo(cbFiltroEstado_, xL + Ui::px(48), yFiltro, Ui::px(108));
    Ui::mover(lblBuscar_, xL + Ui::px(164), yFiltro + Ui::px(4), Ui::px(48), Ui::px(20));
    Ui::mover(edBuscar_, xL + Ui::px(214), yFiltro, std::max(Ui::px(70), wL - Ui::px(214)), Ui::px(26));

    const int yTablaOrd = yFiltro + Ui::px(34);
    Ui::mover(listaOrd_, xL, yTablaOrd, wL,
              std::max(Ui::px(80), static_cast<int>(cardLista_.bottom - pad - yTablaOrd)));
    Ui::listaAjustarColumna(listaOrd_, 2);

    // Controles dentro de cardEditor_
    const int xDer = cardEditor_.left + pad;
    const int anchoDer = (cardEditor_.right - cardEditor_.left) - 2 * pad;
    int y = cardEditor_.top + Ui::px(46);

    const int mitad = anchoDer * 52 / 100;
    const int wBtnCli = Ui::px(76);
    Ui::mover(lblCliente_, xDer, y + Ui::px(4), Ui::px(54), Ui::px(20));
    Ui::moverCombo(cbCliente_, xDer + Ui::px(56), y, mitad - Ui::px(56) - wBtnCli - Ui::px(6));
    Ui::mover(btnNuevoCliente_, xDer + mitad - wBtnCli, y - Ui::px(1), wBtnCli, Ui::px(26));

    const int xProy = xDer + mitad + Ui::px(12);
    Ui::mover(lblTrabajo_, xProy, y + Ui::px(4), Ui::px(58), Ui::px(20));
    Ui::mover(edTrabajo_, xProy + Ui::px(60), y, xDer + anchoDer - xProy - Ui::px(60), Ui::px(26));
    y += Ui::px(32);

    // Fila 2: Maquina + Tiempo + Tarifa/h + Margen % (totalmente proporcional dentro de anchoDer)
    int x = xDer;
    const int wLblMq = Ui::px(52), wLblHrs = Ui::px(48), wLblTar = Ui::px(52), wLblMar = Ui::px(58);
    const int flexRow2 = std::max(Ui::px(160), anchoDer - (wLblMq + wLblHrs + wLblTar + wLblMar + Ui::px(24)));
    const int wCbMq = flexRow2 * 40 / 100;
    const int wEdHrs = flexRow2 * 22 / 100;
    const int wEdTar = flexRow2 * 20 / 100;

    Ui::mover(lblMaquina_, x, y + Ui::px(4), wLblMq, Ui::px(20));
    x += wLblMq;
    Ui::moverCombo(cbMaquina_, x, y, wCbMq);
    x += wCbMq + Ui::px(8);
    Ui::mover(lblHoras_, x, y + Ui::px(4), wLblHrs, Ui::px(20));
    x += wLblHrs;
    Ui::mover(edHoras_, x, y, wEdHrs, Ui::px(26));
    x += wEdHrs + Ui::px(8);
    Ui::mover(lblTarifa_, x, y + Ui::px(4), wLblTar, Ui::px(20));
    x += wLblTar;
    Ui::mover(edTarifa_, x, y, wEdTar, Ui::px(26));
    x += wEdTar + Ui::px(8);
    Ui::mover(lblMargen_, x, y + Ui::px(4), wLblMar, Ui::px(20));
    x += wLblMar;
    Ui::mover(edMargen_, x, y, std::max(Ui::px(40), xDer + anchoDer - x), Ui::px(26));
    y += Ui::px(32);

    const int mitadNotas = (anchoDer - Ui::px(12)) / 2;
    Ui::mover(lblNotas_, xDer, y + Ui::px(4), Ui::px(76), Ui::px(20));
    Ui::mover(edNotas_, xDer + Ui::px(78), y, std::max(Ui::px(80), mitadNotas - Ui::px(78)), Ui::px(26));
    const int xNotaInt = xDer + mitadNotas + Ui::px(12);
    Ui::mover(lblNotasInternas_, xNotaInt, y + Ui::px(4), Ui::px(78), Ui::px(20));
    Ui::mover(edNotasInternas_, xNotaInt + Ui::px(80), y,
              std::max(Ui::px(80), xDer + anchoDer - xNotaInt - Ui::px(80)), Ui::px(26));
    y += Ui::px(34);

    const int wPesoProy = std::min(Ui::px(340), anchoDer * 48 / 100);
    Ui::mover(lblLineas_, xDer, y, std::max(Ui::px(160), anchoDer - wPesoProy - Ui::px(8)), Ui::px(20));
    Ui::mover(lblPesoProyecto_, xDer + anchoDer - wPesoProy, y, wPesoProy, Ui::px(20));
    y += Ui::px(22);
    const int yListaLineas = y;

    const int yBotones = cardEditor_.bottom - pad - Ui::px(32);
    const int altoCotizacion = Ui::px(116);
    const int yCotizacion = yBotones - Ui::px(10) - altoCotizacion;
    const int yFilaB = yCotizacion - Ui::px(8) - Ui::px(30);
    const int yFilaA = yFilaB - Ui::px(32);
    Ui::mover(listaLineas_, xDer, yListaLineas, anchoDer, std::max(Ui::px(60), yFilaA - Ui::px(8) - yListaLineas));
    Ui::listaAjustarColumna(listaLineas_, 1);

    // Fila A de editor de lineas (Tipo + Bobina + Pieza)
    x = xDer;
    const int wLblTipo = Ui::px(36), wCbTipo = Ui::px(88), wLblItem = Ui::px(48), wLblDescL = Ui::px(44);
    const int flexA = std::max(Ui::px(120), anchoDer - (wLblTipo + wCbTipo + wLblItem + wLblDescL + Ui::px(16)));
    const int wCbItem = flexA * 54 / 100;
    Ui::mover(lblTipo_, x, yFilaA + Ui::px(4), wLblTipo, Ui::px(20));
    x += wLblTipo;
    Ui::moverCombo(cbTipo_, x, yFilaA, wCbTipo);
    x += wCbTipo + Ui::px(8);
    Ui::mover(lblItem_, x, yFilaA + Ui::px(4), wLblItem, Ui::px(20));
    x += wLblItem;
    Ui::moverCombo(cbItem_, x, yFilaA, wCbItem);
    x += wCbItem + Ui::px(8);
    Ui::mover(lblDescLinea_, x, yFilaA + Ui::px(4), wLblDescL, Ui::px(20));
    x += wLblDescL;
    Ui::mover(edDescLinea_, x, yFilaA, std::max(Ui::px(60), xDer + anchoDer - x), Ui::px(26));

    // Fila B de editor de lineas (Gramos + Purga + Cant + Precio/u + Agregar + [Cancelar] + Quitar)
    x = xDer;
    const bool editandoLinea = (lineaEditando_ >= 0);
    const int wLblGr = Ui::px(44), wLblPu = Ui::px(38), wLblCa = Ui::px(32), wLblPr = Ui::px(50);
    const int wBtnAg = Ui::px(76), wBtnCan = editandoLinea ? Ui::px(60) : 0, wBtnQu = Ui::px(52);
    const int fixedB = wLblGr + wLblPu + wLblCa + wLblPr + wBtnAg + (editandoLinea ? (wBtnCan + Ui::px(4)) : 0) + wBtnQu + Ui::px(26);
    const int flexB = std::max(Ui::px(120), anchoDer - fixedB);
    const int wGr = flexB * 26 / 100;
    const int wPu = flexB * 22 / 100;
    const int wCa = flexB * 22 / 100;
    const int wPr = std::max(Ui::px(38), flexB - wGr - wPu - wCa);

    Ui::mover(lblGramos_, x, yFilaB + Ui::px(4), wLblGr, Ui::px(20));
    x += wLblGr;
    Ui::mover(edGramos_, x, yFilaB, wGr, Ui::px(26));
    x += wGr + Ui::px(5);
    Ui::mover(lblPurga_, x, yFilaB + Ui::px(4), wLblPu, Ui::px(20));
    x += wLblPu;
    Ui::mover(edPurga_, x, yFilaB, wPu, Ui::px(26));
    x += wPu + Ui::px(5);
    Ui::mover(lblCantidad_, x, yFilaB + Ui::px(4), wLblCa, Ui::px(20));
    x += wLblCa;
    Ui::mover(edCantidad_, x, yFilaB, wCa, Ui::px(26));
    x += wCa + Ui::px(5);
    Ui::mover(lblCosto_, x, yFilaB + Ui::px(4), wLblPr, Ui::px(20));
    x += wLblPr;
    Ui::mover(edCosto_, x, yFilaB, wPr, Ui::px(26));
    x += wPr + Ui::px(5);
    Ui::mover(btnAgregar_, x, yFilaB - Ui::px(1), wBtnAg, Ui::px(28));
    x += wBtnAg + Ui::px(4);
    if (editandoLinea) {
        Ui::mover(btnCancelarLinea_, x, yFilaB - Ui::px(1), wBtnCan, Ui::px(28));
        x += wBtnCan + Ui::px(4);
    }
    Ui::mover(btnQuitar_, xDer + anchoDer - wBtnQu, yFilaB - Ui::px(1), wBtnQu, Ui::px(28));
    ShowWindow(btnCancelarLinea_, editandoLinea ? SW_SHOW : SW_HIDE);

    // Zona inferior: Tarjeta Cotizacion + Bloque Precio Final & Checkbox & Total + Botonera responsiva
    const int anchoBloque = Ui::px(228);
    cotizacion_ = {xDer, yCotizacion, xDer + anchoDer - anchoBloque - Ui::px(12), yCotizacion + altoCotizacion};
    const int xBloque = cotizacion_.right + Ui::px(12);
    Ui::mover(lblPrecioFinal_, xBloque, yCotizacion, anchoBloque, Ui::px(18));
    Ui::mover(edPrecioFinal_, xBloque, yCotizacion + Ui::px(20), anchoBloque, Ui::px(25));
    Ui::mover(chkPesoFactura_, xBloque, yCotizacion + Ui::px(48), anchoBloque, Ui::px(18));
    cobrar_ = {xBloque, yCotizacion + Ui::px(69), xBloque + anchoBloque, yCotizacion + altoCotizacion};

    const int gapBtn = Ui::px(5);
    const int flexBtn = std::max(Ui::px(360), anchoDer - 6 * gapBtn);
    const int pesosBtn[7] = {10, 12, 22, 24, 13, 13, 12};
    const int sumaPesos = 106;
    HWND btns[7] = {btnNueva_, btnDuplicar_, btnGuardar_, btnEntregar_, btnExportar_, btnWhatsapp_, btnEliminar_};
    x = xDer;
    for (int i = 0; i < 7; ++i) {
        const int wb = (i == 6) ? std::max(Ui::px(48), xDer + anchoDer - x) : (flexBtn * pesosBtn[i] / sumaPesos);
        Ui::mover(btns[i], x, yBotones, wb, Ui::px(32));
        x += wb + gapBtn;
    }

    InvalidateRect(hwnd_, nullptr, FALSE);
}

void OrdenesTab::abrirOrdenPorId(Id ordenId) {
    if (ordenId <= 0) return;
    if (!confirmarDescartar()) return;
    Ui::ejecutarSeguro(hwnd_, [this, ordenId] {
        cargando_ = true;
        Ui::comboSeleccionar(cbFiltroEstado_, 0);
        Ui::ponerTexto(edBuscar_, std::string());
        cargando_ = false;
        actualizar();
        const std::optional<Orden> o = srv_.ordenes.obtener(ordenId);
        if (!o) throw NegocioException("La orden seleccionada ya no existe.");
        cargarOrden(*o, srv_.ordenes.obtenerDetalles(o->id));
        recargarLista();
    });
}

void OrdenesTab::actualizar() {
    cfg_ = srv_.config.cargar();
    recargarCatalogos();
    llenarClientes();
    llenarMaquinas();
    llenarItems();
    recargarLista();

    if (actual_.id != 0) {
        const std::optional<Orden> o = srv_.ordenes.obtener(actual_.id);
        if (!o) {
            cargarOrden(Orden(), {});
            return;
        }
        if (!sucio_) cargarOrden(*o, srv_.ordenes.obtenerDetalles(o->id));
        else {
            InvalidateRect(hwnd_, &cotizacion_, FALSE);
            InvalidateRect(hwnd_, &cobrar_, FALSE);
        }
    } else {
        Ui::pista(edTarifa_, Ui::numeroCorto(cfg_.tarifaHoraMaquinaUsd, 4) + " (config.)");
        Ui::pista(edMargen_, Ui::numeroCorto(cfg_.margenDefectoPct, 2) + " (config.)");
        recalcular();
    }
}

void OrdenesTab::recargarCatalogos() {
    clientes_ = srv_.clientes.listar("", false);
    maquinas_ = srv_.maquinas.listar(false);
    filamentos_ = srv_.inventario.listarFilamentos("", false, false);
}

void OrdenesTab::llenarClientes() {
    const int seleccionado = Ui::comboSeleccion(cbCliente_);
    const Id idActual = seleccionado >= 0 ? static_cast<Id>(Ui::comboDato(cbCliente_, seleccionado)) : actual_.clienteId;

    const bool previo = cargando_;
    cargando_ = true;
    Ui::comboLimpiar(cbCliente_);
    for (const Cliente& c : clientes_) {
        if (!c.activo && c.id != idActual && c.id != actual_.clienteId) continue;
        std::string texto = c.nombre;
        if (!c.documento.empty()) texto += "  (" + c.documento + ")";
        if (!c.activo) texto += "  [inactivo]";
        Ui::comboAgregar(cbCliente_, texto, static_cast<LPARAM>(c.id));
    }
    Ui::comboSeleccionar(cbCliente_, Ui::comboBuscarDato(cbCliente_, static_cast<LPARAM>(idActual)));
    cargando_ = previo;
}

void OrdenesTab::llenarMaquinas() {
    const int seleccionado = Ui::comboSeleccion(cbMaquina_);
    const Id idActual = seleccionado >= 0 ? static_cast<Id>(Ui::comboDato(cbMaquina_, seleccionado)) : actual_.maquinaId;

    const bool previo = cargando_;
    cargando_ = true;
    Ui::comboLimpiar(cbMaquina_);
    Ui::comboAgregar(cbMaquina_, "(Ninguna / General)", 0);
    for (const Maquina& m : maquinas_) {
        if (!m.activo && m.id != idActual && m.id != actual_.maquinaId) continue;
        std::string texto = m.nombre + " (" + Ui::usd(m.tarifaHoraUsd) + "/h)";
        if (!m.activo) texto += " [inactiva]";
        Ui::comboAgregar(cbMaquina_, texto, static_cast<LPARAM>(m.id));
    }
    const int idx = Ui::comboBuscarDato(cbMaquina_, static_cast<LPARAM>(idActual));
    Ui::comboSeleccionar(cbMaquina_, idx >= 0 ? idx : 0);
    cargando_ = previo;
}

void OrdenesTab::llenarItems(Id filamentoInactivoPermitido) {
    const int tipo = Ui::comboSeleccion(cbTipo_);
    const int selPrevia = Ui::comboSeleccion(cbItem_);
    const Id idPrevio = selPrevia >= 0 ? static_cast<Id>(Ui::comboDato(cbItem_, selPrevia)) : 0;
    std::string clavePrevia;
    if (tipo == 0 && idPrevio > 0) {
        for (const Filamento& f : filamentos_) {
            if (f.id == idPrevio) {
                clavePrevia = Util::claveMaterialNormalizada(f.material) + "\n" +
                              Util::claveMaterialNormalizada(f.marca) + "\n" +
                              Util::claveMaterialNormalizada(f.color);
                break;
            }
        }
    }

    Ui::comboLimpiar(cbItem_);
    int idxRestaurar = -1;
    if (tipo == 0) {
        auto claveF = [](const Filamento& x) {
            return Util::claveMaterialNormalizada(x.material) + "\n" +
                   Util::claveMaterialNormalizada(x.marca) + "\n" +
                   Util::claveMaterialNormalizada(x.color);
        };
        struct GrupoCombo {
            Id repId = 0;
            double repPeso = -1.0;
            std::string nombre;
            double totalG = 0.0;
            int bobinasActivas = 0;
            int bobinasConStock = 0;
        };
        std::map<std::string, GrupoCombo> grupos;
        std::vector<std::string> ordenClaves;

        for (const Filamento& f : filamentos_) {
            if (!f.activo) continue;
            const std::string k = claveF(f);
            auto it = grupos.find(k);
            if (it == grupos.end()) {
                GrupoCombo g;
                g.repId = f.id;
                g.repPeso = f.pesoActualG;
                g.nombre = f.nombreCompleto();
                g.totalG = f.pesoActualG;
                g.bobinasActivas = 1;
                g.bobinasConStock = (f.pesoActualG > 1e-9) ? 1 : 0;
                grupos.emplace(k, g);
                ordenClaves.push_back(k);
            } else {
                it->second.totalG += f.pesoActualG;
                it->second.bobinasActivas += 1;
                if (f.pesoActualG > 1e-9) it->second.bobinasConStock += 1;
                if (f.pesoActualG > it->second.repPeso) {
                    it->second.repPeso = f.pesoActualG;
                    it->second.repId = f.id;
                }
            }
        }

        for (const std::string& k : ordenClaves) {
            const GrupoCombo& g = grupos[k];
            std::string etiqueta = g.nombre + "  —  " + Ui::gramos(g.totalG);
            if (g.bobinasActivas > 1) {
                if (g.bobinasConStock > 0) {
                    etiqueta += " (" + std::to_string(g.bobinasConStock) +
                                (g.bobinasConStock == 1 ? " bobina)" : " bobinas)");
                } else {
                    etiqueta += " (agotado)";
                }
            }
            const int idx = Ui::comboAgregar(cbItem_, etiqueta, static_cast<LPARAM>(g.repId));
            if (!clavePrevia.empty() && k == clavePrevia) idxRestaurar = idx;
        }

        if (filamentoInactivoPermitido > 0) {
            for (const Filamento& f : filamentos_) {
                if (f.id == filamentoInactivoPermitido && !f.activo &&
                    grupos.find(claveF(f)) == grupos.end()) {
                    const std::string etiqueta = f.nombreCompleto() + "  —  " + Ui::gramos(f.pesoActualG) + " [inactiva]";
                    const int idx = Ui::comboAgregar(cbItem_, etiqueta, static_cast<LPARAM>(f.id));
                    if (idPrevio == f.id) idxRestaurar = idx;
                    break;
                }
            }
        }
    }
    if (Ui::comboCantidad(cbItem_) > 0) {
        Ui::comboSeleccionar(cbItem_, idxRestaurar >= 0 ? idxRestaurar : 0);
    }
}

void OrdenesTab::recargarLista() {
    std::string estado;
    const int posicion = Ui::comboSeleccion(cbFiltroEstado_);
    if (posicion == 1) estado = EstadoOrden::Cotizado;
    else if (posicion == 2) estado = EstadoOrden::Entregado;

    const std::string filtro = Ui::textoDe(edBuscar_);

    cargando_ = true;
    int filaSeleccionada = -1;
    try {
        ordenes_ = srv_.ordenes.listar(estado, 0, filtro);
        Ui::listaLimpiar(listaOrd_);
        for (size_t i = 0; i < ordenes_.size(); ++i) {
            const Orden& o = ordenes_[i];
            Ui::listaAgregar(listaOrd_,
                             {std::to_string(o.id), o.clienteNombre, o.descripcion, o.estado, Ui::usd(o.precioEfectivoUsd())},
                             static_cast<LPARAM>(i));
            if (actual_.id != 0 && o.id == actual_.id) filaSeleccionada = static_cast<int>(i);
        }
        if (filaSeleccionada >= 0) Ui::listaSeleccionar(listaOrd_, filaSeleccionada);
    } catch (...) {
        cargando_ = false;
        throw;
    }
    cargando_ = false;
    filaActual_ = filaSeleccionada;
}

bool OrdenesTab::confirmarDescartar() {
    return !sucio_ || Ui::confirmar(hwnd_, "Hay cambios sin guardar en la orden.\n¿Quieres descartarlos?");
}

void OrdenesTab::seleccionarFila(int indice) {
    if (indice < 0 || static_cast<size_t>(indice) >= ordenes_.size() || indice == filaActual_) return;

    if (!confirmarDescartar()) {
        cargando_ = true;
        if (filaActual_ >= 0) Ui::listaSeleccionar(listaOrd_, filaActual_);
        else Ui::listaDeseleccionar(listaOrd_);
        cargando_ = false;
        return;
    }
    const Orden orden = ordenes_[static_cast<size_t>(indice)];
    if (Ui::ejecutarSeguro(hwnd_, [&] { cargarOrden(orden, srv_.ordenes.obtenerDetalles(orden.id)); })) {
        filaActual_ = indice;
    }
}

bool OrdenesTab::editable() const {
    return true;
}

void OrdenesTab::nueva() {
    if (!confirmarDescartar()) return;
    cargando_ = true;
    Ui::listaDeseleccionar(listaOrd_);
    cargando_ = false;
    filaActual_ = -1;
    cargarOrden(Orden(), {});
    SetFocus(cbCliente_);
}

void OrdenesTab::duplicar() {
    if (actual_.id == 0 && lineas_.empty() && vacio(edTrabajo_)) {
        Ui::aviso(hwnd_, "Selecciona primero una orden existente (o llena los datos actuales) para duplicarla.");
        return;
    }
    const bool habiaCambios = sucio_;
    if (!confirmarDescartar()) return;

    Orden copia = actual_;
    std::vector<DetalleOrden> detallesCopia = lineas_;
    if (habiaCambios && actual_.id != 0) {
        const auto guardada = srv_.ordenes.obtener(actual_.id);
        if (guardada) {
            copia = *guardada;
            detallesCopia = srv_.ordenes.obtenerDetalles(actual_.id);
        }
    } else if (!habiaCambios) {
        const int cliIdx = Ui::comboSeleccion(cbCliente_);
        if (cliIdx >= 0) copia.clienteId = static_cast<Id>(Ui::comboDato(cbCliente_, cliIdx));
        const int mqIdx = Ui::comboSeleccion(cbMaquina_);
        if (mqIdx >= 0) copia.maquinaId = static_cast<Id>(Ui::comboDato(cbMaquina_, mqIdx));
        copia.descripcion = Ui::textoDe(edTrabajo_);
        copia.notas = Ui::textoDe(edNotas_);
        copia.notasInternas = Ui::textoDe(edNotasInternas_);
        double h = 0.0;
        copia.horasImpresion = (Ui::leerTiempoHoras(Ui::textoDe(edHoras_), h) && h >= 0.0) ? h : 0.0;
        if (!Ui::leerNumero(Ui::textoDe(edTarifa_), copia.tarifaHoraUsd)) copia.tarifaHoraUsd = cfg_.tarifaHoraMaquinaUsd;
        if (!Ui::leerNumero(Ui::textoDe(edMargen_), copia.margenPorcentaje)) copia.margenPorcentaje = cfg_.margenDefectoPct;
        if (!Ui::leerNumero(Ui::textoDe(edPrecioFinal_), copia.precioFinalUsd)) copia.precioFinalUsd = 0.0;
    }

    copia.id = 0;
    copia.estado = EstadoOrden::Cotizado;
    copia.inventarioDescontado = false;
    copia.fechaCreacion.clear();
    copia.fechaCompletada.clear();

    for (DetalleOrden& d : detallesCopia) {
        d.id = 0;
        d.ordenId = 0;
    }

    cargando_ = true;
    Ui::listaDeseleccionar(listaOrd_);
    cargando_ = false;
    filaActual_ = -1;

    cargarOrden(copia, detallesCopia, true);
    sucio_ = true;
    SetFocus(cbCliente_);
    Ui::info(hwnd_, "Orden duplicada como una nueva cotización.\nPuedes cambiar el cliente o las cantidades y presionar 'Guardar cotiz.'.");
}

void OrdenesTab::crearClienteRapido() {
    const Id nuevoId = mostrarDialogoClienteRapido(hwnd_, srv_);
    if (nuevoId > 0) {
        Ui::ejecutarSeguro(hwnd_, [this, nuevoId] {
            recargarCatalogos();
            actual_.clienteId = nuevoId;
            llenarClientes();
            Ui::comboSeleccionar(cbCliente_, Ui::comboBuscarDato(cbCliente_, static_cast<LPARAM>(nuevoId)));
            sucio_ = true;
        });
    }
}

void OrdenesTab::cargarOrden(const Orden& orden, const std::vector<DetalleOrden>& detalles, bool esDuplicado) {
    cargando_ = true;
    actual_ = orden;
    lineas_ = detalles;
    lineaEditando_ = -1;
    const bool mostrarValores = (actual_.id != 0) || esDuplicado;

    llenarClientes();
    llenarMaquinas();
    Ui::comboSeleccionar(cbCliente_, Ui::comboBuscarDato(cbCliente_, static_cast<LPARAM>(actual_.clienteId)));
    Ui::comboSeleccionar(cbMaquina_, Ui::comboBuscarDato(cbMaquina_, static_cast<LPARAM>(actual_.maquinaId)));
    Ui::ponerTexto(edTrabajo_, actual_.descripcion);
    Ui::ponerTexto(edHoras_, mostrarValores ? Ui::numeroCorto(actual_.horasImpresion, 2) : std::string());
    Ui::ponerTexto(edTarifa_, (mostrarValores && actual_.tarifaHoraUsd >= 0.0)
                                  ? Ui::numeroCorto(actual_.tarifaHoraUsd, 4)
                                  : std::string());
    Ui::ponerTexto(edMargen_, (mostrarValores && actual_.margenPorcentaje >= 0.0)
                                  ? Ui::numeroCorto(actual_.margenPorcentaje, 2)
                                  : std::string());
    Ui::ponerTexto(edNotas_, actual_.notas);
    Ui::ponerTexto(edNotasInternas_, actual_.notasInternas);
    Ui::ponerTexto(edPrecioFinal_, actual_.precioFinalUsd > 0 ? Ui::numeroCorto(actual_.precioFinalUsd, 2) : std::string());

    cargando_ = false;
    sucio_ = false;
    limpiarControlesLinea();
    aplicarModo();
    recalcular();
    InvalidateRect(hwnd_, &cardEditor_, FALSE);
}

void OrdenesTab::aplicarModo() {
    const bool existe = actual_.id != 0;
    const bool ed = editable();
    const bool entregada = actual_.estado == EstadoOrden::Entregado;

    EnableWindow(cbCliente_, ed ? TRUE : FALSE);
    EnableWindow(btnNuevoCliente_, ed ? TRUE : FALSE);
    EnableWindow(edTrabajo_, ed ? TRUE : FALSE);
    EnableWindow(cbMaquina_, ed ? TRUE : FALSE);
    EnableWindow(edHoras_, ed ? TRUE : FALSE);
    EnableWindow(edTarifa_, ed ? TRUE : FALSE);
    EnableWindow(edMargen_, ed ? TRUE : FALSE);
    EnableWindow(edNotas_, ed ? TRUE : FALSE);
    EnableWindow(edNotasInternas_, ed ? TRUE : FALSE);
    EnableWindow(edPrecioFinal_, ed ? TRUE : FALSE);
    EnableWindow(btnDuplicar_, existe ? TRUE : FALSE);
    EnableWindow(btnGuardar_, ed ? TRUE : FALSE);
    EnableWindow(btnEntregar_, TRUE);
    EnableWindow(btnExportar_, TRUE);
    EnableWindow(btnWhatsapp_, TRUE);
    EnableWindow(btnEliminar_, existe ? TRUE : FALSE);
    SetWindowTextW(btnGuardar_, existe ? L"Guardar cambios" : L"Guardar cotiz.");
    SetWindowTextW(btnEntregar_, entregada ? L"Revertir a Cotizado" : L"Entregar y Cobrar");
    InvalidateRect(btnGuardar_, nullptr, FALSE);
    InvalidateRect(btnEntregar_, nullptr, FALSE);
    ajustarControlesLinea();
}

void OrdenesTab::ajustarControlesLinea() {
    const int tipo = Ui::comboSeleccion(cbTipo_);
    const bool ed = editable();
    const bool fil = ed && tipo == 0;
    const bool ser = ed && tipo == 1;

    EnableWindow(cbTipo_, ed ? TRUE : FALSE);
    EnableWindow(cbItem_, fil ? TRUE : FALSE);
    EnableWindow(edDescLinea_, (fil || ser) ? TRUE : FALSE);
    EnableWindow(edGramos_, fil ? TRUE : FALSE);
    EnableWindow(edPurga_, fil ? TRUE : FALSE);
    EnableWindow(edCantidad_, ed ? TRUE : FALSE);
    EnableWindow(edCosto_, (fil || ser) ? TRUE : FALSE);
    EnableWindow(btnAgregar_, ed ? TRUE : FALSE);
    EnableWindow(btnQuitar_, ed ? TRUE : FALSE);

    Ui::ponerTexto(lblItem_, tipo == 0 ? "Material:" : "—");
    Ui::ponerTexto(lblDescLinea_, tipo == 1 ? "Servicio:" : "Pieza:");
    Ui::pista(edDescLinea_, tipo == 1 ? "Ej. modelado 3D o pintura" : "nombre de la pieza");
    SetWindowTextW(btnAgregar_, lineaEditando_ >= 0 ? L"Actualizar" : L"+ Agregar");
    InvalidateRect(btnAgregar_, nullptr, FALSE);
    Ui::ponerTexto(lblLineas_,
                   lineaEditando_ >= 0
                       ? ("Editando línea #" + std::to_string(lineaEditando_ + 1) + " — pulsa Actualizar o Cancelar")
                       : "Piezas y servicios (clic en fila para editar)");
    RECT rcCli = {};
    GetClientRect(hwnd_, &rcCli);
    if (rcCli.right > 0 && rcCli.bottom > 0 && btnCancelarLinea_) {
        const bool visActual = IsWindowVisible(btnCancelarLinea_) != FALSE;
        const bool visNueva = (lineaEditando_ >= 0);
        if (visActual != visNueva) {
            alRedimensionar(rcCli.right - rcCli.left, rcCli.bottom - rcCli.top);
        }
    }
}

void OrdenesTab::seleccionarLinea(int indice) {
    if (!editable() || indice < 0 || static_cast<size_t>(indice) >= lineas_.size()) return;
    cargandoLinea_ = true;
    lineaEditando_ = indice;
    const DetalleOrden& d = lineas_[static_cast<size_t>(indice)];

    if (d.tipoLinea == TipoLinea::Filamento) {
        Ui::comboSeleccionar(cbTipo_, 0);
        llenarItems(d.filamentoId);
        int idxBobina = Ui::comboBuscarDato(cbItem_, static_cast<LPARAM>(d.filamentoId));
        if (idxBobina < 0) {
            std::string claveBuscada;
            for (const Filamento& f : filamentos_) {
                if ((d.filamentoId > 0 && f.id == d.filamentoId) ||
                    (!d.materialNombre.empty() && f.nombreCompleto() == d.materialNombre)) {
                    claveBuscada = Util::claveMaterialNormalizada(f.material) + "\n" +
                                   Util::claveMaterialNormalizada(f.marca) + "\n" +
                                   Util::claveMaterialNormalizada(f.color);
                    break;
                }
            }
            if (!claveBuscada.empty()) {
                const int n = Ui::comboCantidad(cbItem_);
                for (int i = 0; i < n; ++i) {
                    const Id candId = static_cast<Id>(Ui::comboDato(cbItem_, i));
                    for (const Filamento& f : filamentos_) {
                        if (f.id == candId) {
                            const std::string k = Util::claveMaterialNormalizada(f.material) + "\n" +
                                                  Util::claveMaterialNormalizada(f.marca) + "\n" +
                                                  Util::claveMaterialNormalizada(f.color);
                            if (k == claveBuscada) idxBobina = i;
                            break;
                        }
                    }
                    if (idxBobina >= 0) break;
                }
            }
        }
        if (idxBobina >= 0) Ui::comboSeleccionar(cbItem_, idxBobina);
        Ui::ponerTexto(edDescLinea_, d.descripcion);
        Ui::ponerTexto(edGramos_, Ui::numeroCorto(d.gramosPieza, 2));
        Ui::ponerTexto(edPurga_, d.gramosPurgaSoporte > 0 ? Ui::numeroCorto(d.gramosPurgaSoporte, 2) : std::string());
        Ui::ponerTexto(edCantidad_, Ui::numeroCorto(d.cantidad, 2));
        Ui::ponerTexto(edCosto_, d.precioManualUnitarioUsd > 0 ? Ui::numeroCorto(d.precioManualUnitarioUsd, 2) : std::string());
    } else {
        Ui::comboSeleccionar(cbTipo_, 1);
        llenarItems();
        Ui::ponerTexto(edDescLinea_, d.descripcion);
        Ui::ponerTexto(edGramos_, std::string());
        Ui::ponerTexto(edPurga_, std::string());
        Ui::ponerTexto(edCantidad_, Ui::numeroCorto(d.cantidad, 2));
        const double precioServ = d.precioManualUnitarioUsd > 0 ? d.precioManualUnitarioUsd : d.costoUnitarioUsd;
        Ui::ponerTexto(edCosto_, Ui::numeroCorto(precioServ, 2));
    }

    cargandoLinea_ = false;
    ajustarControlesLinea();
    recalcular();
}

void OrdenesTab::limpiarControlesLinea() {
    cargandoLinea_ = true;
    lineaEditando_ = -1;
    Ui::listaDeseleccionar(listaLineas_);
    Ui::ponerTexto(edDescLinea_, std::string());
    Ui::ponerTexto(edGramos_, std::string());
    Ui::ponerTexto(edPurga_, std::string());
    Ui::ponerTexto(edCantidad_, std::string());
    Ui::ponerTexto(edCosto_, std::string());
    cargandoLinea_ = false;
    ajustarControlesLinea();
}

bool OrdenesTab::construirLineaBorrador(DetalleOrden& out) const {
    const int tipo = Ui::comboSeleccion(cbTipo_);
    double cantidad = 1.0;
    if (!vacio(edCantidad_)) {
        if (!Ui::leerNumero(Ui::textoDe(edCantidad_), cantidad) || cantidad <= 0.0) return false;
    }

    if (tipo == 0) {
        const int item = Ui::comboSeleccion(cbItem_);
        if (item < 0) return false;
        const Id filId = static_cast<Id>(Ui::comboDato(cbItem_, item));

        double gramos = 0.0;
        double purga = 0.0;
        if (!vacio(edGramos_) && (!Ui::leerNumero(Ui::textoDe(edGramos_), gramos) || gramos < 0.0)) return false;
        if (!vacio(edPurga_) && (!Ui::leerNumero(Ui::textoDe(edPurga_), purga) || purga < 0.0)) return false;
        if (gramos + purga <= 0.0) return false;

        double precioManual = 0.0;
        if (!vacio(edCosto_)) {
            if (!Ui::leerNumero(Ui::textoDe(edCosto_), precioManual) || precioManual < 0.0) return false;
        }

        const Filamento* bobina = nullptr;
        for (const Filamento& f : filamentos_) {
            if (f.id == filId) {
                bobina = &f;
                break;
            }
        }
        if (!bobina) return false;

        out = DetalleOrden();
        out.tipoLinea = TipoLinea::Filamento;
        out.filamentoId = filId;
        out.materialNombre = bobina->nombreCompleto();
        out.descripcion = Util::recortar(Ui::textoDe(edDescLinea_));
        out.gramosPieza = gramos;
        out.gramosPurgaSoporte = purga;
        out.cantidad = cantidad;
        out.costoUnitarioUsd = bobina->costoPorGramo;
        out.subtotalUsd = Util::redondear(out.gramosTotales() * out.costoUnitarioUsd, 4);
        out.precioManualUnitarioUsd = Util::redondear(precioManual, 4);
        return true;
    }

    double costo = 0.0;
    if (vacio(edCosto_) || !Ui::leerNumero(Ui::textoDe(edCosto_), costo) || costo < 0.0) return false;
    const std::string desc = Util::recortar(Ui::textoDe(edDescLinea_));
    if (desc.empty() && costo <= 0.0) return false;

    out = DetalleOrden();
    out.tipoLinea = TipoLinea::Servicio;
    out.descripcion = desc.empty() ? "Servicio adicional" : desc;
    out.cantidad = cantidad;
    out.costoUnitarioUsd = costo;
    out.subtotalUsd = Util::redondear(cantidad * costo, 4);
    out.precioManualUnitarioUsd = Util::redondear(costo, 4);
    return true;
}

std::string OrdenesTab::nombreMaterial(const DetalleOrden& linea) const {
    if (linea.tipoLinea == TipoLinea::Filamento) {
        for (const Filamento& f : filamentos_) {
            if (f.id == linea.filamentoId) return f.nombreCompleto();
        }
        return !linea.materialNombre.empty() ? linea.materialNombre : "(material)";
    }
    return "Servicio adicional";
}

void OrdenesTab::mostrarLineas() {
    double horas = 0.0;
    double tarifa = cfg_.tarifaHoraMaquinaUsd;
    double margen = cfg_.margenDefectoPct;
    double v = 0.0;
    if (Ui::leerTiempoHoras(Ui::textoDe(edHoras_), v) && v >= 0) horas = v;
    if (Ui::leerNumero(Ui::textoDe(edTarifa_), v) && v >= 0) tarifa = v;
    if (Ui::leerNumero(Ui::textoDe(edMargen_), v) && v >= 0) margen = v;

    double finalManual = 0.0;
    if (!Ui::leerNumero(Ui::textoDe(edPrecioFinal_), finalManual) || finalManual < 0.0) finalManual = 0.0;

    std::vector<double> unitarios;
    std::vector<double> subtotales;
    ReporteExport::calcularPreciosVentaLineas(lineas_, horas, tarifa, margen, finalManual, unitarios, subtotales);

    const bool prevCargando = cargandoLinea_;
    cargandoLinea_ = true;

    const int filasActuales = static_cast<int>(SendMessageW(listaLineas_, LVM_GETITEMCOUNT, 0, 0));
    const bool mismoTamano = (filasActuales == static_cast<int>(lineas_.size()));
    if (!mismoTamano) {
        Ui::listaLimpiar(listaLineas_);
    }

    for (size_t i = 0; i < lineas_.size(); ++i) {
        const DetalleOrden& d = lineas_[i];
        std::string pesoUnitStr = "—";
        std::string pesoTotalStr = "—";
        if (d.tipoLinea == TipoLinea::Filamento) {
            const double pesoUnit = d.gramosPieza + d.gramosPurgaSoporte;
            pesoUnitStr = Ui::gramos(pesoUnit);
            pesoTotalStr = Ui::gramos(d.gramosTotales());
        }

        const std::vector<std::string> celdas = {nombreMaterial(d),
                                                 d.descripcion.empty() ? d.tipoLinea : d.descripcion,
                                                 pesoUnitStr,
                                                 Ui::numeroCorto(d.cantidad, 2),
                                                 pesoTotalStr,
                                                 Ui::usd(unitarios[i]),
                                                 Ui::usd(subtotales[i])};
        if (!mismoTamano) {
            Ui::listaAgregar(listaLineas_, celdas, static_cast<LPARAM>(i));
        } else {
            for (size_t col = 0; col < celdas.size(); ++col) {
                const std::wstring wTexto = Ui::w(celdas[col]);
                LVITEMW sub = {};
                sub.iSubItem = static_cast<int>(col);
                sub.pszText = const_cast<LPWSTR>(wTexto.c_str());
                SendMessageW(listaLineas_, LVM_SETITEMTEXTW, static_cast<WPARAM>(i), reinterpret_cast<LPARAM>(&sub));
            }
        }
    }

    if (!mismoTamano && lineaEditando_ >= 0 && static_cast<size_t>(lineaEditando_) < lineas_.size()) {
        Ui::listaSeleccionar(listaLineas_, lineaEditando_);
    }
    cargandoLinea_ = prevCargando;
}

void OrdenesTab::recalcular() {
    double horas = 0.0;
    double tarifa = cfg_.tarifaHoraMaquinaUsd;
    double margen = cfg_.margenDefectoPct;
    double v = 0.0;
    if (Ui::leerTiempoHoras(Ui::textoDe(edHoras_), v) && v >= 0) horas = v;
    if (Ui::leerNumero(Ui::textoDe(edTarifa_), v) && v >= 0) tarifa = v;
    if (Ui::leerNumero(Ui::textoDe(edMargen_), v) && v >= 0) margen = v;

    DetalleOrden borrador;
    const bool hayBorrador = editable() && construirLineaBorrador(borrador);

    std::vector<DetalleOrden> lineasParaCalculo = lineas_;
    if (hayBorrador) {
        if (lineaEditando_ >= 0 && static_cast<size_t>(lineaEditando_) < lineasParaCalculo.size()) {
            borrador.id = lineasParaCalculo[static_cast<size_t>(lineaEditando_)].id;
            borrador.ordenId = lineasParaCalculo[static_cast<size_t>(lineaEditando_)].ordenId;
            lineasParaCalculo[static_cast<size_t>(lineaEditando_)] = borrador;
        } else {
            lineasParaCalculo.push_back(borrador);
        }
    }

    cot_ = OrdenService::calcularCotizacion(horas, tarifa, margen, lineasParaCalculo);

    if (hayBorrador) {
        if (borrador.tipoLinea == TipoLinea::Filamento) {
            std::vector<DetalleOrden> lineasAuto = lineasParaCalculo;
            const size_t idxBorrador =
                (lineaEditando_ >= 0 && static_cast<size_t>(lineaEditando_) < lineasAuto.size())
                    ? static_cast<size_t>(lineaEditando_)
                    : (lineasAuto.size() - 1);
            lineasAuto[idxBorrador].precioManualUnitarioUsd = 0.0;
            const double subAuto = OrdenService::calcularSubtotalVentaLinea(
                lineasAuto[idxBorrador], horas, tarifa, margen, lineasAuto);
            const double cant = borrador.cantidad > 0 ? borrador.cantidad : 1.0;
            const double unitAuto = Util::redondear(subAuto / cant);
            Ui::pista(edCosto_, "Sug: " + Ui::usd(unitAuto));
        } else {
            Ui::pista(edCosto_, "0.00");
        }

        const double subEf = OrdenService::calcularSubtotalVentaLinea(borrador, horas, tarifa, margen, lineasParaCalculo);
        const double cantEf = borrador.cantidad > 0 ? borrador.cantidad : 1.0;
        const double unitEf = borrador.precioManualUnitarioUsd > 0.0
                                  ? Util::redondear(borrador.precioManualUnitarioUsd)
                                  : Util::redondear(subEf / cantEf);
        Ui::ponerTexto(lblPesoProyecto_,
                       "Línea: " + Ui::usd(unitEf) + "/u (Sub: " + Ui::usd(subEf) + ")  |  Peso: " +
                           Ui::gramos(cot_.gramosTotales));
    } else {
        Ui::pista(edCosto_, Ui::comboSeleccion(cbTipo_) == 0 ? "Auto" : "0.00");
        Ui::ponerTexto(lblPesoProyecto_, "Peso total del proyecto: " + Ui::gramos(cot_.gramosTotales));
    }

    mostrarLineas();
    InvalidateRect(hwnd_, &cotizacion_, FALSE);
    InvalidateRect(hwnd_, &cobrar_, FALSE);
}

void OrdenesTab::alPintar(HDC dc, const RECT& area) {
    (void)area;
    Ui::dibujarTarjeta(dc, cardLista_, L"Órdenes y Proyectos del Taller");

    const bool existe = actual_.id != 0;
    const bool entregada = actual_.estado == EstadoOrden::Entregado;
    const std::wstring tituloEd =
        existe ? (L"Orden de Trabajo N° " + std::to_wstring(actual_.id) + L"  —  Estado: " + Ui::w(actual_.estado))
               : L"Nueva Cotización / Orden de Trabajo 3D";
    Ui::dibujarTarjeta(dc, cardEditor_, tituloEd.c_str(), Ui::Color::Superficie, Ui::Color::BordeTarjeta,
                       entregada ? Ui::Color::Exito : Ui::Color::Primario);

    if (cotizacion_.right <= cotizacion_.left) return;

    SetBkMode(dc, TRANSPARENT);
    HGDIOBJ fuenteInicial = GetCurrentObject(dc, OBJ_FONT);

    Ui::dibujarTarjeta(dc, cotizacion_, nullptr, Ui::Color::FondoCampo, Ui::Color::BordeTarjeta);
    Ui::dibujarTarjeta(dc, cobrar_, nullptr, Ui::Color::ExitoFondo, Ui::Color::Exito);

    const int relleno = Ui::px(12);
    const int anchoCol = std::max(Ui::px(40), static_cast<int>((cotizacion_.right - cotizacion_.left - 3 * relleno) / 2));
    auto fila = [&](int columna, int numero, const wchar_t* concepto, const std::string& valor, bool destacada,
                    COLORREF colorVal = Ui::Color::TextoPrincipal) {
        const int x = cotizacion_.left + relleno + columna * (anchoCol + relleno);
        const int y = cotizacion_.top + Ui::px(10) + numero * Ui::px(24);
        const int wVal = std::min(Ui::px(76), anchoCol * 48 / 100);
        RECT rEtq = {x, y, std::max(x + Ui::px(20), x + anchoCol - wVal - Ui::px(4)), y + Ui::px(21)};
        RECT rVal = {std::max(x + Ui::px(20), x + anchoCol - wVal), y, x + anchoCol, y + Ui::px(21)};
        SelectObject(dc, Ui::fuente(destacada ? Ui::Fuente::Negrita : Ui::Fuente::Normal));
        SetTextColor(dc, destacada ? Ui::Color::TextoPrincipal : Ui::Color::TextoSecundario);
        DrawTextW(dc, concepto, -1, &rEtq, DT_SINGLELINE | DT_LEFT | DT_VCENTER | DT_END_ELLIPSIS | DT_NOPREFIX);
        SetTextColor(dc, colorVal);
        const std::wstring v = Ui::w(valor);
        DrawTextW(dc, v.c_str(), -1, &rVal, DT_SINGLELINE | DT_RIGHT | DT_VCENTER | DT_END_ELLIPSIS | DT_NOPREFIX);
    };

    double precio = cot_.precioSugeridoUsd;
    double final = 0.0;
    if (Ui::leerNumero(Ui::textoDe(edPrecioFinal_), final) && final > 0) precio = final;
    const double gananciaReal = Util::redondear(precio - cot_.costoTotalUsd);
    const COLORREF colorGan = gananciaReal >= 0.0 ? Ui::Color::ExitoHover : Ui::Color::PeligroHover;

    fila(0, 0, L"Peso total", Ui::gramos(cot_.gramosTotales), true);
    fila(0, 1, L"Filamento (costo)", Ui::usd(cot_.costoMaterialUsd), false);
    fila(0, 2, L"Fabricación (máq.)", Ui::usd(cot_.costoMaquinaUsd), false);
    fila(0, 3, L"Servicios extras", Ui::usd(cot_.costoExtrasUsd), false);
    fila(1, 0, L"Costo base total", Ui::usd(cot_.costoTotalUsd), true);
    fila(1, 1, L"Margen aplicado", Ui::numeroCorto(cot_.margenPorcentaje, 2) + " %", false);
    fila(1, 2, L"Precio sugerido", Ui::usd(cot_.precioSugeridoUsd), true);
    fila(1, 3, L"Ganancia estimada", Ui::usd(gananciaReal), true, colorGan);

    double tasaVista = cfg_.tasaCambio > 0.0 ? cfg_.tasaCambio : 1.0;
    double localVista = Util::redondear(precio * tasaVista);
    if (entregada && actual_.id > 0 && std::fabs(precio - actual_.precioEfectivoUsd()) < 0.005) {
        obtenerTasaDocumento(actual_, cfg_, tasaVista, localVista);
    }

    const int x1 = cobrar_.left + relleno;
    const int x2 = cobrar_.right - relleno;
    RECT r1 = {x1, cobrar_.top + Ui::px(3), x2, cobrar_.top + Ui::px(25)};
    SelectObject(dc, Ui::fuente(Ui::Fuente::Negrita));
    SetTextColor(dc, Ui::Color::ExitoHover);
    DrawTextW(dc, L"TOTAL REF. (USD)", -1, &r1, DT_SINGLELINE | DT_LEFT | DT_VCENTER | DT_NOPREFIX);
    SelectObject(dc, Ui::fuente(Ui::Fuente::Subtitulo));
    SetTextColor(dc, Ui::Color::Exito);
    const std::wstring principal = Ui::w(Ui::usd(precio));
    DrawTextW(dc, principal.c_str(), -1, &r1, DT_SINGLELINE | DT_RIGHT | DT_VCENTER | DT_NOPREFIX);

    RECT r2 = {x1, cobrar_.top + Ui::px(24), x2, cobrar_.bottom - Ui::px(3)};
    SelectObject(dc, Ui::fuente(Ui::Fuente::Normal));
    SetTextColor(dc, Ui::Color::TextoSecundario);
    const std::wstring local = Ui::w(Ui::local(localVista, cfg_.monedaLocal));
    DrawTextW(dc, local.c_str(), -1, &r2, DT_SINGLELINE | DT_RIGHT | DT_VCENTER | DT_END_ELLIPSIS | DT_NOPREFIX);

    SelectObject(dc, fuenteInicial);
}

void OrdenesTab::alComando(int id, int codigo, HWND origen) {
    (void)origen;
    switch (id) {
        case ID_FILTRO_ESTADO:
            if (codigo == CBN_SELCHANGE && !cargando_) Ui::ejecutarSeguro(hwnd_, [this] { recargarLista(); });
            break;
        case ID_BUSCAR:
            if (codigo == EN_CHANGE && !cargando_) Ui::ejecutarSeguro(hwnd_, [this] { recargarLista(); });
            break;
        case ID_CLIENTE:
            if (codigo == CBN_SELCHANGE && !cargando_) sucio_ = true;
            break;
        case ID_NUEVO_CLIENTE:
            if (codigo == BN_CLICKED) crearClienteRapido();
            break;
        case ID_TRABAJO:
        case ID_NOTAS:
        case ID_NOTAS_INTERNAS:
            if (codigo == EN_CHANGE && !cargando_) sucio_ = true;
            break;
        case ID_MAQUINA:
            if (codigo == CBN_SELCHANGE && !cargando_) {
                const int sel = Ui::comboSeleccion(cbMaquina_);
                const Id mqId = sel >= 0 ? static_cast<Id>(Ui::comboDato(cbMaquina_, sel)) : 0;
                actual_.maquinaId = mqId;
                if (mqId > 0) {
                    for (const Maquina& m : maquinas_) {
                        if (m.id == mqId) {
                            Ui::ponerTexto(edTarifa_, Ui::numeroCorto(m.tarifaHoraUsd, 4));
                            break;
                        }
                    }
                } else {
                    Ui::ponerTexto(edTarifa_, Ui::numeroCorto(cfg_.tarifaHoraMaquinaUsd, 4));
                }
                sucio_ = true;
                recalcular();
            }
            break;
        case ID_HORAS:
            if (codigo == EN_CHANGE && !cargando_) {
                sucio_ = true;
                recalcular();
            } else if (codigo == EN_KILLFOCUS && !cargando_) {
                const std::string txt = Ui::textoDe(edHoras_);
                double h = 0.0;
                if (!txt.empty() && Ui::leerTiempoHoras(txt, h) && h >= 0) {
                    cargando_ = true;
                    Ui::ponerTexto(edHoras_, Ui::numeroCorto(h, 2));
                    cargando_ = false;
                    recalcular();
                }
            }
            break;
        case ID_TARIFA:
        case ID_MARGEN:
        case ID_PRECIO_FINAL:
            if (codigo == EN_CHANGE && !cargando_) {
                sucio_ = true;
                recalcular();
            }
            break;
        case ID_TIPO:
            if (codigo == CBN_SELCHANGE && !cargando_ && !cargandoLinea_) {
                llenarItems();
                ajustarControlesLinea();
                recalcular();
            }
            break;
        case ID_ITEM:
            if (codigo == CBN_SELCHANGE && !cargando_ && !cargandoLinea_) {
                recalcular();
            }
            break;
        case ID_DESC_LINEA:
        case ID_GRAMOS:
        case ID_PURGA:
        case ID_CANTIDAD:
        case ID_COSTO:
            if (codigo == EN_CHANGE && !cargando_ && !cargandoLinea_) {
                recalcular();
            }
            break;
        case ID_AGREGAR:
            if (codigo == BN_CLICKED) agregarLinea();
            break;
        case ID_CANCELAR_LINEA:
            if (codigo == BN_CLICKED) {
                limpiarControlesLinea();
                recalcular();
            }
            break;
        case ID_QUITAR:
            if (codigo == BN_CLICKED) quitarLinea();
            break;
        case ID_NUEVA:
            if (codigo == BN_CLICKED) nueva();
            break;
        case ID_DUPLICAR:
            if (codigo == BN_CLICKED) duplicar();
            break;
        case ID_GUARDAR:
            if (codigo == BN_CLICKED) guardar();
            break;
        case ID_ENTREGAR:
            if (codigo == BN_CLICKED) entregarOrden();
            break;
        case ID_EXPORTAR:
            if (codigo == BN_CLICKED) exportarReciboHtml();
            break;
        case ID_WHATSAPP:
            if (codigo == BN_CLICKED) copiarWhatsApp();
            break;
        case ID_ELIMINAR:
            if (codigo == BN_CLICKED) eliminar();
            break;
    }
}

LRESULT OrdenesTab::alNotificar(NMHDR* aviso) {
    if (aviso->idFrom == static_cast<UINT_PTR>(ID_LISTA_LINEAS)) {
        if (aviso->code == static_cast<UINT>(NM_CUSTOMDRAW)) {
            NMLVCUSTOMDRAW* cd = reinterpret_cast<NMLVCUSTOMDRAW*>(aviso);
            if (cd->nmcd.dwDrawStage == CDDS_PREPAINT) return CDRF_NOTIFYITEMDRAW;
            if (cd->nmcd.dwDrawStage == CDDS_ITEMPREPAINT) {
                cd->clrTextBk = (cd->nmcd.dwItemSpec % 2 == 1) ? Ui::Color::FilaAlterna : Ui::Color::FondoCampo;
                cd->clrText = Ui::Color::TextoPrincipal;
                return CDRF_NEWFONT;
            }
        }
        if (aviso->code == static_cast<UINT>(LVN_ITEMCHANGED) && !cargando_ && !cargandoLinea_) {
            NMLISTVIEW* lv = reinterpret_cast<NMLISTVIEW*>(aviso);
            if (lv->uChanged & LVIF_STATE) {
                if (lv->uNewState & LVIS_SELECTED) {
                    seleccionarLinea(lv->iItem);
                } else if (Ui::listaSeleccion(listaLineas_) < 0 && lineaEditando_ >= 0) {
                    limpiarControlesLinea();
                    recalcular();
                }
            }
        }
        return 0;
    }
    if (aviso->idFrom != static_cast<UINT_PTR>(ID_LISTA_ORD)) return 0;
    if (aviso->code == static_cast<UINT>(NM_CUSTOMDRAW)) {
        NMLVCUSTOMDRAW* cd = reinterpret_cast<NMLVCUSTOMDRAW*>(aviso);
        if (cd->nmcd.dwDrawStage == CDDS_PREPAINT) return CDRF_NOTIFYITEMDRAW;
        if (cd->nmcd.dwDrawStage == CDDS_ITEMPREPAINT) {
            const size_t fila = static_cast<size_t>(cd->nmcd.dwItemSpec);
            cd->clrTextBk = (fila % 2 == 1) ? Ui::Color::FilaAlterna : Ui::Color::FondoCampo;
            if (fila < ordenes_.size()) {
                const std::string& e = ordenes_[fila].estado;
                if (e == EstadoOrden::Entregado) cd->clrText = Ui::Color::ExitoHover;
                else cd->clrText = Ui::Color::SidebarActivo;
            }
            return CDRF_NEWFONT;
        }
        return CDRF_DODEFAULT;
    }
    if (aviso->code == static_cast<UINT>(LVN_ITEMCHANGED) && !cargando_) {
        NMLISTVIEW* lv = reinterpret_cast<NMLISTVIEW*>(aviso);
        if ((lv->uChanged & LVIF_STATE) && (lv->uNewState & LVIS_SELECTED)) seleccionarFila(lv->iItem);
    }
    return 0;
}

void OrdenesTab::agregarLinea() {
    Ui::ejecutarSeguro(hwnd_, [this] {
        const int tipo = Ui::comboSeleccion(cbTipo_);
        DetalleOrden linea;

        if (tipo == 0) {
            const int item = Ui::comboSeleccion(cbItem_);
            if (item < 0) throw NegocioException("Elige la bobina de filamento que usará la pieza.");
            const double gramos = Ui::numeroNoNegativo(edGramos_, "Gramos de la pieza", 0.0);
            const double purga = Ui::numeroNoNegativo(edPurga_, "Purga y soportes (g)", 0.0);
            const double cantidad = Ui::numeroNoNegativo(edCantidad_, "Cantidad", 1.0);
            const double precioManual = Ui::numeroNoNegativo(edCosto_, "Precio unitario ($)", 0.0);
            linea = srv_.ordenes.crearLineaFilamento(static_cast<Id>(Ui::comboDato(cbItem_, item)),
                                                     Util::recortar(Ui::textoDe(edDescLinea_)), gramos, purga, cantidad,
                                                     precioManual);
        } else {
            const std::string descripcion = Util::recortar(Ui::textoDe(edDescLinea_));
            if (descripcion.empty()) throw NegocioException("Describe el servicio extra (ej. diseño o post-procesado).");
            if (vacio(edCosto_)) throw NegocioException("Indica el precio por unidad del servicio en USD.");
            const double costo = Ui::numeroNoNegativo(edCosto_, "Precio del servicio", 0.0);
            const double cantidad = Ui::numeroNoNegativo(edCantidad_, "Cantidad", 1.0);
            linea = OrdenService::crearLineaServicio(descripcion, costo, cantidad, costo);
        }

        if (lineaEditando_ >= 0 && static_cast<size_t>(lineaEditando_) < lineas_.size()) {
            linea.id = lineas_[static_cast<size_t>(lineaEditando_)].id;
            linea.ordenId = lineas_[static_cast<size_t>(lineaEditando_)].ordenId;
            lineas_[static_cast<size_t>(lineaEditando_)] = linea;
        } else {
            lineas_.push_back(linea);
        }

        sucio_ = true;
        limpiarControlesLinea();
        recalcular();
    });
}

void OrdenesTab::quitarLinea() {
    int fila = Ui::listaSeleccion(listaLineas_);
    if (fila < 0 && lineaEditando_ >= 0) fila = lineaEditando_;
    if (fila < 0 || static_cast<size_t>(fila) >= lineas_.size()) {
        Ui::aviso(hwnd_, "Elige primero una línea de la tabla para quitarla.");
        return;
    }
    lineas_.erase(lineas_.begin() + fila);
    sucio_ = true;
    limpiarControlesLinea();
    recalcular();
}

bool OrdenesTab::guardarInterno() {
    std::vector<std::string> avisos;
    const bool ok = Ui::ejecutarSeguro(hwnd_, [&] {
        if (lineaEditando_ >= 0 && static_cast<size_t>(lineaEditando_) < lineas_.size()) {
            DetalleOrden mod;
            if (construirLineaBorrador(mod)) {
                mod.id = lineas_[static_cast<size_t>(lineaEditando_)].id;
                mod.ordenId = lineas_[static_cast<size_t>(lineaEditando_)].ordenId;
                lineas_[static_cast<size_t>(lineaEditando_)] = mod;
            }
            limpiarControlesLinea();
        } else {
            DetalleOrden pendiente;
            if (construirLineaBorrador(pendiente)) {
                lineas_.push_back(pendiente);
                limpiarControlesLinea();
            }
        }

        Orden o = actual_;
        o.precioFinalUsd = Ui::numeroNoNegativo(edPrecioFinal_, "Precio final", 0.0);

        const int cliente = Ui::comboSeleccion(cbCliente_);
        o.clienteId = cliente >= 0 ? static_cast<Id>(Ui::comboDato(cbCliente_, cliente)) : 0;
        const int maquinaSel = Ui::comboSeleccion(cbMaquina_);
        o.maquinaId = maquinaSel >= 0 ? static_cast<Id>(Ui::comboDato(cbMaquina_, maquinaSel)) : 0;
        o.descripcion = Ui::textoDe(edTrabajo_);
        o.fechaEntregaEstimada.clear();
        o.horasImpresion = Ui::horasDe(edHoras_, "Horas de fabricación", 0.0);
        o.tarifaHoraUsd = Ui::numeroNoNegativo(edTarifa_, "Tarifa por hora", -1.0);
        o.margenPorcentaje = Ui::numeroNoNegativo(edMargen_, "Margen", -1.0);
        o.notas = Ui::textoDe(edNotas_);
        o.notasInternas = Ui::textoDe(edNotasInternas_);

        if (o.id == 0) {
            o.estado = EstadoOrden::Cotizado;
            avisos = srv_.ordenes.crearOrden(o, lineas_);
        } else {
            avisos = srv_.ordenes.actualizarOrden(o, lineas_);
        }

        recargarCatalogos();
        const std::optional<Orden> guardada = srv_.ordenes.obtener(o.id);
        if (!guardada) throw NegocioException("No se pudo leer la orden guardada.");
        cargarOrden(*guardada, srv_.ordenes.obtenerDetalles(o.id));
        llenarItems();
        recargarLista();
    });
    if (ok && !avisos.empty()) {
        std::string mensaje;
        for (const std::string& a : avisos) mensaje += (mensaje.empty() ? "" : "\n\n") + a;
        Ui::aviso(hwnd_, mensaje);
    }
    return ok;
}

void OrdenesTab::obtenerTasaDocumento(const Orden& o, const Configuracion& cfg,
                                      double& tasaOut, double& localOut) const {
    tasaOut = cfg.tasaCambio > 0.0 ? cfg.tasaCambio : 1.0;
    const double totalUsd = o.precioEfectivoUsd();
    localOut = Util::redondear(totalUsd * tasaOut);
    if (o.estado == EstadoOrden::Entregado && o.id > 0) {
        const auto cobro = srv_.ordenes.obtenerCobroOrden(o.id);
        if (cobro && cobro->tasaCambio > 0.0) {
            tasaOut = cobro->tasaCambio;
            localOut = cobro->montoLocal > 0.0 ? cobro->montoLocal : Util::redondear(totalUsd * tasaOut);
        }
    }
}

void OrdenesTab::guardar() {
    guardarInterno();
}

void OrdenesTab::entregarOrden() {
    DetalleOrden borradorPendiente;
    const bool hayBorrador = construirLineaBorrador(borradorPendiente);

    if (actual_.estado == EstadoOrden::Entregado && actual_.id != 0) {
        if (!Ui::confirmar(hwnd_,
                           "¿Revertir la orden N° " + std::to_string(actual_.id) +
                               " al estado Cotizado?\n\n"
                               "Se devolverá el filamento descontado a las bobinas y se retirará su cobro de Caja "
                               "(conservando la orden para que puedas seguir editándola).")) {
            return;
        }
        Ui::ejecutarSeguro(hwnd_, [this] {
            srv_.ordenes.revertirACotizado(actual_.id);
            recargarCatalogos();
            const std::optional<Orden> o = srv_.ordenes.obtener(actual_.id);
            if (o) cargarOrden(*o, srv_.ordenes.obtenerDetalles(o->id));
            llenarItems();
            recargarLista();
        });
        return;
    }

    // Calcular el total proyectado SIN guardar todavia para no modificar la BD si el usuario cancela
    double totalProyectado = cot_.precioSugeridoUsd;
    double finalManual = 0.0;
    if (Ui::leerNumero(Ui::textoDe(edPrecioFinal_), finalManual) && finalManual > 0.0) {
        totalProyectado = finalManual;
    }
    const std::string etqOrden = (actual_.id != 0)
                                     ? ("la orden N° " + std::to_string(actual_.id))
                                     : "esta nueva orden";
    if (!Ui::confirmar(hwnd_, "¿Marcar " + etqOrden +
                                  " como Entregada?\nEsto descontará el filamento de las bobinas y acreditará " +
                                  Ui::usd(totalProyectado) + " en Caja inmediatamente.")) {
        return;
    }

    if (actual_.id == 0 || sucio_ || hayBorrador) {
        if (!guardarInterno()) return;
    }

    std::vector<std::string> avisos;
    const bool ok = Ui::ejecutarSeguro(hwnd_, [&] {
        avisos = srv_.ordenes.entregarOrden(actual_.id);
        recargarCatalogos();
        const std::optional<Orden> o = srv_.ordenes.obtener(actual_.id);
        if (o) cargarOrden(*o, srv_.ordenes.obtenerDetalles(o->id));
        llenarItems();
        recargarLista();
    });
    if (ok && !avisos.empty()) {
        std::string mensaje;
        for (const std::string& a : avisos) mensaje += (mensaje.empty() ? "" : "\n\n") + a;
        Ui::aviso(hwnd_, mensaje);
    }
}

void OrdenesTab::exportarReciboHtml() {
    DetalleOrden borradorPendiente;
    const bool hayBorrador = construirLineaBorrador(borradorPendiente);
    if (actual_.id == 0 || sucio_ || hayBorrador) {
        if (!guardarInterno()) return;
    }

    Ui::ejecutarSeguro(hwnd_, [this] {
        const Configuracion cfg = srv_.config.cargar();
        const std::optional<Cliente> cli = srv_.clientes.obtener(actual_.clienteId);
        const std::string logoTallerUri = Ui::archivoImagenADataUri(cfg.logoTallerRuta);
        const std::string logoClienteUri = cli ? Ui::archivoImagenADataUri(cli->logoRuta) : std::string();
        const bool mostrarPeso = (SendMessageW(chkPesoFactura_, BM_GETCHECK, 0, 0) == BST_CHECKED);

        double tasaDoc = 1.0, localDoc = 0.0;
        obtenerTasaDocumento(actual_, cfg, tasaDoc, localDoc);

        const std::string html = ReporteExport::generarCotizacionHtml(
            actual_, lineas_, cli, cfg, tasaDoc, localDoc, mostrarPeso, logoTallerUri, logoClienteUri);
        const std::wstring rutaArchivo =
            Ui::carpetaExportaciones() + L"\\Cotizacion_Orden_" + std::to_wstring(actual_.id) + L".html";
        ReporteExport::escribirArchivoUtf8(rutaArchivo, html, false);

        HINSTANCE res = ShellExecuteW(hwnd_, L"open", rutaArchivo.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
        if (reinterpret_cast<INT_PTR>(res) <= 32) {
            ShellExecuteW(hwnd_, L"open", Ui::carpetaExportaciones().c_str(), nullptr, nullptr, SW_SHOWNORMAL);
        }
    });
}

void OrdenesTab::copiarWhatsApp() {
    DetalleOrden borradorPendiente;
    const bool hayBorrador = construirLineaBorrador(borradorPendiente);
    if (actual_.id == 0 || sucio_ || hayBorrador) {
        if (!guardarInterno()) return;
    }

    Ui::ejecutarSeguro(hwnd_, [this] {
        const Configuracion cfg = srv_.config.cargar();
        const std::optional<Cliente> cli = srv_.clientes.obtener(actual_.clienteId);
        const bool mostrarPeso = (SendMessageW(chkPesoFactura_, BM_GETCHECK, 0, 0) == BST_CHECKED);

        double tasaDoc = 1.0, localDoc = 0.0;
        obtenerTasaDocumento(actual_, cfg, tasaDoc, localDoc);

        const std::string txt = ReporteExport::generarResumenWhatsApp(
            actual_, lineas_, cli, cfg, tasaDoc, localDoc, mostrarPeso);

        const std::wstring wTxt = Ui::w(txt);
        if (!OpenClipboard(hwnd_)) {
            throw NegocioException("No se pudo acceder al portapapeles de Windows.");
        }
        EmptyClipboard();
        const size_t bytes = (wTxt.size() + 1) * sizeof(wchar_t);
        HGLOBAL hMem = GlobalAlloc(GMEM_MOVEABLE, bytes);
        if (hMem) {
            void* ptr = GlobalLock(hMem);
            if (ptr) {
                std::memcpy(ptr, wTxt.c_str(), bytes);
                GlobalUnlock(hMem);
                if (!SetClipboardData(CF_UNICODETEXT, hMem)) {
                    GlobalFree(hMem);
                }
            } else {
                GlobalFree(hMem);
            }
        }
        CloseClipboard();
        Ui::info(hwnd_, "Resumen de cotización copiado al portapapeles.\nYa puedes pegarlo (Ctrl + V) directamente en WhatsApp.");
    });
}

void OrdenesTab::eliminar() {
    if (actual_.id == 0) return;
    const std::string msg =
        actual_.estado == EstadoOrden::Entregado
            ? ("¿Eliminar definitivamente la orden entregada N° " + std::to_string(actual_.id) +
               "?\nSe devolverá el filamento descontado al inventario y se eliminará su registro de Caja.")
            : ("¿Eliminar definitivamente la orden N° " + std::to_string(actual_.id) + "?");
    if (!Ui::confirmar(hwnd_, msg)) {
        return;
    }
    Ui::ejecutarSeguro(hwnd_, [this] {
        srv_.ordenes.eliminar(actual_.id);
        recargarCatalogos();
        llenarItems();
        filaActual_ = -1;
        cargarOrden(Orden(), {});
        recargarLista();
    });
}
