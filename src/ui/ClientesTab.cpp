// =============================================================================
//  Acasia - ClientesTab.cpp  (Directorio CRM e Historial de Clientes)
// =============================================================================
#include "ClientesTab.h"

#include <algorithm>
#include <string>
#include <vector>

#include "UiUtil.h"
#include "Util.h"

namespace {

enum : int {
    ID_BUSCAR = 3001,
    ID_INACTIVOS = 3002,
    ID_LISTA = 3003,
    ID_NOMBRE = 3004,
    ID_DOCUMENTO = 3005,
    ID_TELEFONO = 3006,
    ID_CORREO = 3007,
    ID_NOTAS = 3008,
    ID_NUEVO = 3009,
    ID_GUARDAR = 3010,
    ID_ACTIVO = 3011,
    ID_ELIMINAR = 3012,
    ID_HISTORIAL = 3013,
    ID_CARGAR_LOGO = 3014,
    ID_QUITAR_LOGO = 3015
};

}  // namespace

void ClientesTab::alCrear() {
    lblBuscar_ = Ui::etiqueta(hwnd_, "Buscar:");
    edBuscar_ = Ui::campoTexto(hwnd_, ID_BUSCAR);
    Ui::pista(edBuscar_, "Nombre, empresa, cédula/RIF, teléfono o correo...");
    chkInactivos_ = Ui::casilla(hwnd_, ID_INACTIVOS, L"Mostrar clientes inactivos");

    lista_ = Ui::crearLista(hwnd_, ID_LISTA);
    Ui::listaColumna(lista_, 0, L"Nombre / Empresa", 185);
    Ui::listaColumna(lista_, 1, L"Cédula / RIF", 105);
    Ui::listaColumna(lista_, 2, L"Teléfono", 105);
    Ui::listaColumna(lista_, 3, L"Correo", 165);

    lblNombre_ = Ui::etiqueta(hwnd_, "Nombre / Empresa:");
    edNombre_ = Ui::campoTexto(hwnd_, ID_NOMBRE);
    Ui::pista(edNombre_, "Nombre completo o razón social");

    lblDocumento_ = Ui::etiqueta(hwnd_, "Cédula / RIF / NIT:");
    edDocumento_ = Ui::campoTexto(hwnd_, ID_DOCUMENTO);

    lblTelefono_ = Ui::etiqueta(hwnd_, "Teléfono / WhatsApp:");
    edTelefono_ = Ui::campoTexto(hwnd_, ID_TELEFONO);

    lblCorreo_ = Ui::etiqueta(hwnd_, "Correo electrónico:");
    edCorreo_ = Ui::campoTexto(hwnd_, ID_CORREO);

    lblNotas_ = Ui::etiqueta(hwnd_, "Notas / Preferencias:");
    edNotas_ = Ui::campoTexto(hwnd_, ID_NOTAS, true);

    lblLogo_ = Ui::etiqueta(hwnd_, "Logo de empresa (PDF):");
    lblLogoArchivo_ = Ui::etiqueta(hwnd_, "Sin logo asignado (opcional)");
    btnCargarLogo_ = Ui::boton(hwnd_, ID_CARGAR_LOGO, L"Logo (PNG/JPG)");
    btnQuitarLogo_ = Ui::botonPeligro(hwnd_, ID_QUITAR_LOGO, L"Quitar");

    btnNuevo_ = Ui::boton(hwnd_, ID_NUEVO, L"Nuevo cliente");
    btnGuardar_ = Ui::botonPrimario(hwnd_, ID_GUARDAR, L"Guardar");
    btnActivo_ = Ui::boton(hwnd_, ID_ACTIVO, L"Desactivar");
    btnEliminar_ = Ui::botonPeligro(hwnd_, ID_ELIMINAR, L"Eliminar");

    lblCompradoT_ = Ui::etiqueta(hwnd_, "Facturación acumulada:");
    lblCompradoV_ = Ui::etiqueta(hwnd_, "Selecciona un cliente", Ui::Fuente::Negrita);

    historial_ = Ui::crearLista(hwnd_, ID_HISTORIAL);
    Ui::listaColumna(historial_, 0, L"N°", 50);
    Ui::listaColumna(historial_, 1, L"Fecha", 90);
    Ui::listaColumna(historial_, 2, L"Trabajo / Proyecto", 210);
    Ui::listaColumna(historial_, 3, L"Estado", 95);
    Ui::listaColumna(historial_, 4, L"Monto USD", 90, true);

    cargarEnFormulario();
}

void ClientesTab::alRedimensionar(int ancho, int alto) {
    const int m = Ui::px(16);
    const int gap = Ui::px(14);
    const int pad = Ui::px(14);

    const int anchoIzq = std::max(Ui::px(420), (ancho - 2 * m - gap) * 47 / 100);
    cardDirectorio_ = {m, m, m + anchoIzq, alto - m};

    const int xDer = cardDirectorio_.right + gap;
    const int anchoDer = std::max(Ui::px(380), ancho - xDer - m);
    const int altoFicha = Ui::px(364);
    cardFicha_ = {xDer, m, xDer + anchoDer, m + altoFicha};
    cardHistorial_ = {xDer, cardFicha_.bottom + gap, xDer + anchoDer, alto - m};

    // Controles dentro de cardDirectorio_
    const int xL = cardDirectorio_.left + pad;
    const int wL = anchoIzq - 2 * pad;
    const int yFiltro = cardDirectorio_.top + Ui::px(44);
    Ui::mover(lblBuscar_, xL, yFiltro + Ui::px(4), Ui::px(54), Ui::px(20));
    Ui::mover(edBuscar_, xL + Ui::px(56), yFiltro, wL - Ui::px(56), Ui::px(26));
    Ui::mover(chkInactivos_, xL, yFiltro + Ui::px(32), wL, Ui::px(22));

    const int yTablaDir = yFiltro + Ui::px(60);
    Ui::mover(lista_, xL, yTablaDir, wL, std::max(Ui::px(80), static_cast<int>(cardDirectorio_.bottom - pad - yTablaDir)));
    Ui::listaAjustarColumna(lista_, 3);

    // Controles dentro de cardFicha_
    const int xF = cardFicha_.left + pad;
    const int wF = anchoDer - 2 * pad;
    const int anchoEtiqueta = Ui::px(136);
    const int xCampo = xF + anchoEtiqueta + Ui::px(6);
    const int anchoCampo = wF - anchoEtiqueta - Ui::px(6);
    const int paso = Ui::px(33);

    HWND etiquetas[4] = {lblNombre_, lblDocumento_, lblTelefono_, lblCorreo_};
    HWND campos[4] = {edNombre_, edDocumento_, edTelefono_, edCorreo_};
    for (int i = 0; i < 4; ++i) {
        const int y = cardFicha_.top + Ui::px(46) + i * paso;
        Ui::mover(etiquetas[i], xF, y + Ui::px(4), anchoEtiqueta, Ui::px(20));
        Ui::mover(campos[i], xCampo, y, anchoCampo, Ui::px(26));
    }
    const int yNotas = cardFicha_.top + Ui::px(46) + 4 * paso;
    Ui::mover(lblNotas_, xF, yNotas + Ui::px(4), anchoEtiqueta, Ui::px(20));
    Ui::mover(edNotas_, xCampo, yNotas, anchoCampo, Ui::px(48));

    const int yLogo = yNotas + Ui::px(56);
    Ui::mover(lblLogo_, xF, yLogo + Ui::px(4), anchoEtiqueta, Ui::px(20));
    const int wPreview = std::min(Ui::px(102), anchoCampo * 36 / 100);
    rectPreviewLogo_ = {xCampo, yLogo, xCampo + wPreview, yLogo + Ui::px(50)};
    const int xInfoLogo = rectPreviewLogo_.right + Ui::px(10);
    const int wInfoLogo = std::max(Ui::px(100), xCampo + anchoCampo - xInfoLogo);
    Ui::mover(lblLogoArchivo_, xInfoLogo, yLogo + Ui::px(1), wInfoLogo, Ui::px(18));
    const int gapLogo = Ui::px(6);
    const int wBtnCargar = std::max(Ui::px(68), (wInfoLogo - gapLogo) * 62 / 100);
    const int wBtnQuitar = std::max(Ui::px(44), wInfoLogo - gapLogo - wBtnCargar);
    Ui::mover(btnCargarLogo_, xInfoLogo, yLogo + Ui::px(22), wBtnCargar, Ui::px(28));
    Ui::mover(btnQuitarLogo_, xInfoLogo + wBtnCargar + gapLogo, yLogo + Ui::px(22), wBtnQuitar, Ui::px(28));

    const int yBotones = cardFicha_.bottom - pad - Ui::px(32);
    const int anchoBoton = std::max(Ui::px(76), (wF - 3 * Ui::px(8)) / 4);
    HWND botones[4] = {btnNuevo_, btnGuardar_, btnActivo_, btnEliminar_};
    for (int i = 0; i < 4; ++i) {
        Ui::mover(botones[i], xF + i * (anchoBoton + Ui::px(8)), yBotones, anchoBoton, Ui::px(32));
    }

    // Controles dentro de cardHistorial_
    const int xH = cardHistorial_.left + pad;
    const int wH = anchoDer - 2 * pad;
    const int yR = cardHistorial_.top + Ui::px(44);
    Ui::mover(lblCompradoT_, xH, yR, Ui::px(145), Ui::px(20));
    Ui::mover(lblCompradoV_, xH + Ui::px(148), yR, wH - Ui::px(148), Ui::px(20));

    const int yTablaHist = yR + Ui::px(28);
    Ui::mover(historial_, xH, yTablaHist, wH,
              std::max(Ui::px(60), static_cast<int>(cardHistorial_.bottom - pad - yTablaHist)));
    Ui::listaAjustarColumna(historial_, 2);

    InvalidateRect(hwnd_, nullptr, FALSE);
}

void ClientesTab::alPintar(HDC dc, const RECT& area) {
    (void)area;
    Ui::dibujarTarjeta(dc, cardDirectorio_, L"Directorio de Clientes");
    const std::wstring tituloFicha = actual_.id != 0
                                         ? (L"Ficha del Cliente #" + std::to_wstring(actual_.id) + L" — " + Ui::w(actual_.nombre))
                                         : L"Registrar Nuevo Cliente";
    Ui::dibujarTarjeta(dc, cardFicha_, tituloFicha.c_str(), Ui::Color::Superficie, Ui::Color::BordeTarjeta,
                       Ui::Color::Primario);
    Ui::dibujarImagenAjustada(dc, rectPreviewLogo_, rutaLogoPreview(), Ui::Color::FondoCampo);
    Ui::dibujarTarjeta(dc, cardHistorial_, L"Historial de Proyectos (doble clic para abrir orden)");
}

void ClientesTab::actualizar() {
    if (actual_.id != 0 && !srv_.clientes.obtener(actual_.id)) {
        actual_ = Cliente();
        cargarEnFormulario();
    }
    recargarLista();
    cargarResumen();
}

void ClientesTab::alComando(int id, int codigo, HWND origen) {
    (void)origen;
    switch (id) {
        case ID_BUSCAR:
            if (codigo == EN_CHANGE && !cargando_) Ui::ejecutarSeguro(hwnd_, [this] { recargarLista(); });
            break;
        case ID_INACTIVOS:
            if (codigo == BN_CLICKED) Ui::ejecutarSeguro(hwnd_, [this] { recargarLista(); });
            break;
        case ID_NUEVO:
            if (codigo == BN_CLICKED) nuevo();
            break;
        case ID_GUARDAR:
            if (codigo == BN_CLICKED) guardar();
            break;
        case ID_ACTIVO:
            if (codigo == BN_CLICKED) alternarActivo();
            break;
        case ID_ELIMINAR:
            if (codigo == BN_CLICKED) eliminar();
            break;
        case ID_CARGAR_LOGO:
            if (codigo == BN_CLICKED) cargarLogo();
            break;
        case ID_QUITAR_LOGO:
            if (codigo == BN_CLICKED) quitarLogo();
            break;
    }
}

LRESULT ClientesTab::alNotificar(NMHDR* aviso) {
    if ((aviso->idFrom == static_cast<UINT_PTR>(ID_LISTA) || aviso->idFrom == static_cast<UINT_PTR>(ID_HISTORIAL)) &&
        aviso->code == static_cast<UINT>(NM_CUSTOMDRAW)) {
        NMLVCUSTOMDRAW* cd = reinterpret_cast<NMLVCUSTOMDRAW*>(aviso);
        if (cd->nmcd.dwDrawStage == CDDS_PREPAINT) return CDRF_NOTIFYITEMDRAW;
        if (cd->nmcd.dwDrawStage == CDDS_ITEMPREPAINT) {
            const size_t fila = static_cast<size_t>(cd->nmcd.dwItemSpec);
            cd->clrTextBk = (fila % 2 == 1) ? Ui::Color::FilaAlterna : Ui::Color::FondoCampo;
            cd->clrText = Ui::Color::TextoPrincipal;
            if (aviso->idFrom == static_cast<UINT_PTR>(ID_LISTA) && fila < clientes_.size() && !clientes_[fila].activo) {
                cd->clrText = Ui::Color::TextoSecundario;
            }
            return CDRF_NEWFONT;
        }
    }
    if (aviso->idFrom == static_cast<UINT_PTR>(ID_HISTORIAL) && aviso->code == static_cast<UINT>(NM_DBLCLK)) {
        const int fila = Ui::listaSeleccion(historial_);
        if (fila >= 0 && alAbrirOrden_) {
            LVITEMW item = {};
            item.mask = LVIF_PARAM;
            item.iItem = fila;
            if (SendMessageW(historial_, LVM_GETITEMW, 0, reinterpret_cast<LPARAM>(&item))) {
                const Id ordenId = static_cast<Id>(item.lParam);
                if (ordenId > 0) alAbrirOrden_(ordenId);
            }
        }
        return 0;
    }
    if (aviso->idFrom == static_cast<UINT_PTR>(ID_LISTA) && aviso->code == LVN_ITEMCHANGED && !cargando_) {
        NMLISTVIEW* lv = reinterpret_cast<NMLISTVIEW*>(aviso);
        if ((lv->uChanged & LVIF_STATE) && (lv->uNewState & LVIS_SELECTED)) {
            seleccionarFila(lv->iItem);
        }
    }
    return 0;
}

void ClientesTab::recargarLista() {
    const std::string filtro = Ui::textoDe(edBuscar_);
    const bool verInactivos = SendMessageW(chkInactivos_, BM_GETCHECK, 0, 0) == BST_CHECKED;

    cargando_ = true;
    try {
        clientes_ = srv_.clientes.listar(filtro, !verInactivos);
        Ui::listaLimpiar(lista_);
        int filaActual = -1;
        for (size_t i = 0; i < clientes_.size(); ++i) {
            const Cliente& c = clientes_[i];
            const std::string nombre = c.activo ? c.nombre : c.nombre + " (inactivo)";
            Ui::listaAgregar(lista_, {nombre, c.documento, c.telefono, c.correo}, static_cast<LPARAM>(i));
            if (actual_.id != 0 && c.id == actual_.id) filaActual = static_cast<int>(i);
        }
        if (filaActual >= 0) Ui::listaSeleccionar(lista_, filaActual);
    } catch (...) {
        cargando_ = false;
        throw;
    }
    cargando_ = false;
}

void ClientesTab::seleccionarFila(int indice) {
    if (indice < 0 || static_cast<size_t>(indice) >= clientes_.size()) return;
    actual_ = clientes_[static_cast<size_t>(indice)];
    logoPendienteOrigen_.clear();
    quitarLogoPendiente_ = false;
    cargarEnFormulario();
    Ui::ejecutarSeguro(hwnd_, [this] { cargarResumen(); });
    InvalidateRect(hwnd_, &cardFicha_, FALSE);
}

std::string ClientesTab::rutaLogoPreview() const {
    if (quitarLogoPendiente_) return "";
    if (!logoPendienteOrigen_.empty()) return Texto::aUtf8(logoPendienteOrigen_);
    return actual_.logoRuta;
}

void ClientesTab::cargarEnFormulario() {
    Ui::ponerTexto(edNombre_, actual_.nombre);
    Ui::ponerTexto(edDocumento_, actual_.documento);
    Ui::ponerTexto(edTelefono_, actual_.telefono);
    Ui::ponerTexto(edCorreo_, actual_.correo);
    Ui::ponerMultilinea(edNotas_, actual_.notas);

    const std::string preview = rutaLogoPreview();
    if (preview.empty()) {
        Ui::ponerTexto(lblLogoArchivo_, "Sin logo asignado (opcional)");
        EnableWindow(btnQuitarLogo_, FALSE);
    } else if (!logoPendienteOrigen_.empty()) {
        Ui::ponerTexto(lblLogoArchivo_, "Listo para guardar logo nuevo");
        EnableWindow(btnQuitarLogo_, TRUE);
    } else {
        Ui::ponerTexto(lblLogoArchivo_, preview);
        EnableWindow(btnQuitarLogo_, TRUE);
    }

    const bool existe = actual_.id != 0;
    EnableWindow(btnActivo_, existe ? TRUE : FALSE);
    EnableWindow(btnEliminar_, existe ? TRUE : FALSE);
    SetWindowTextW(btnActivo_, actual_.activo ? L"Desactivar" : L"Reactivar");
    SetWindowTextW(btnGuardar_, existe ? L"Guardar cambios" : L"Guardar");
}

void ClientesTab::cargarResumen() {
    Ui::listaLimpiar(historial_);
    if (actual_.id == 0) {
        Ui::ponerTexto(lblCompradoV_, "Selecciona un cliente de la lista");
        return;
    }

    const ResumenCliente r = srv_.clientes.resumen(actual_.id);
    Ui::ponerTexto(lblCompradoV_, Ui::usd(r.totalCompradoUsd) + "   (" + std::to_string(r.numEntregadas) +
                                      " entregadas de " + std::to_string(r.numOrdenes) + " órdenes)");

    const std::vector<Orden> ordenes = srv_.clientes.historialOrdenes(actual_.id);
    for (const Orden& o : ordenes) {
        Ui::listaAgregar(historial_,
                         {std::to_string(o.id), Ui::soloFecha(o.fechaCreacion), o.descripcion, o.estado,
                          Ui::usd(o.precioEfectivoUsd())},
                         static_cast<LPARAM>(o.id));
    }
}

void ClientesTab::nuevo() {
    actual_ = Cliente();
    logoPendienteOrigen_.clear();
    quitarLogoPendiente_ = false;
    Ui::listaDeseleccionar(lista_);
    cargarEnFormulario();
    Ui::ejecutarSeguro(hwnd_, [this] { cargarResumen(); });
    InvalidateRect(hwnd_, &cardFicha_, FALSE);
    SetFocus(edNombre_);
}

void ClientesTab::guardar() {
    Cliente c = actual_;
    c.nombre = Ui::textoDe(edNombre_);
    c.documento = Ui::textoDe(edDocumento_);
    c.telefono = Ui::textoDe(edTelefono_);
    c.correo = Ui::textoDe(edCorreo_);
    c.notas = Ui::multilineaDe(edNotas_);

    Ui::ejecutarSeguro(hwnd_, [this, &c] {
        const std::string logoAnterior = c.logoRuta;
        std::string nuevaLogoRuta;
        bool copiadoNuevo = false;

        if (quitarLogoPendiente_) {
            c.logoRuta.clear();
        } else if (!logoPendienteOrigen_.empty()) {
            const std::string pref = c.id > 0 ? ("cliente_" + std::to_string(c.id)) : "cliente";
            nuevaLogoRuta = Ui::copiarLogoAlProyecto(logoPendienteOrigen_, pref, "");
            copiadoNuevo = true;
            c.logoRuta = nuevaLogoRuta;
        }

        try {
            if (c.id == 0) srv_.clientes.crear(c);
            else srv_.clientes.actualizar(c);
        } catch (...) {
            if (copiadoNuevo) Ui::eliminarArchivoLogo(nuevaLogoRuta);
            throw;
        }

        // Solo borrar el logo anterior del disco una vez que la BD se guardo con exito
        if ((quitarLogoPendiente_ || copiadoNuevo) && !logoAnterior.empty() && logoAnterior != c.logoRuta) {
            Ui::eliminarArchivoLogo(logoAnterior);
        }

        logoPendienteOrigen_.clear();
        quitarLogoPendiente_ = false;
        const std::optional<Cliente> guardado = srv_.clientes.obtener(c.id);
        if (guardado) actual_ = *guardado;
        recargarLista();
        cargarEnFormulario();
        cargarResumen();
        InvalidateRect(hwnd_, &cardFicha_, FALSE);
    });
}

void ClientesTab::cargarLogo() {
    std::wstring origen;
    if (!Ui::seleccionarArchivoLogo(hwnd_, origen)) return;
    logoPendienteOrigen_ = origen;
    quitarLogoPendiente_ = false;
    cargarEnFormulario();
    InvalidateRect(hwnd_, &cardFicha_, FALSE);
}

void ClientesTab::quitarLogo() {
    logoPendienteOrigen_.clear();
    quitarLogoPendiente_ = true;
    cargarEnFormulario();
    InvalidateRect(hwnd_, &cardFicha_, FALSE);
}

void ClientesTab::alternarActivo() {
    if (actual_.id == 0) return;
    const bool nuevoEstado = !actual_.activo;
    if (!nuevoEstado && !Ui::confirmar(hwnd_, "¿Desactivar a \"" + actual_.nombre +
                                                  "\"?\nSu historial se conserva y podrás reactivarlo cuando quieras.")) {
        return;
    }
    Ui::ejecutarSeguro(hwnd_, [this, nuevoEstado] {
        srv_.clientes.cambiarActivo(actual_.id, nuevoEstado);
        const std::optional<Cliente> c = srv_.clientes.obtener(actual_.id);
        if (c) actual_ = *c;
        recargarLista();
        cargarEnFormulario();
    });
}

void ClientesTab::eliminar() {
    if (actual_.id == 0) return;
    if (!Ui::confirmar(hwnd_, "¿Eliminar definitivamente a \"" + actual_.nombre +
                                  "\"?\nEsta acción no se puede deshacer.")) {
        return;
    }
    Ui::ejecutarSeguro(hwnd_, [this] {
        const std::string logoBorrar = actual_.logoRuta;
        srv_.clientes.eliminar(actual_.id);
        Ui::eliminarArchivoLogo(logoBorrar);
        actual_ = Cliente();
        logoPendienteOrigen_.clear();
        quitarLogoPendiente_ = false;
        recargarLista();
        cargarEnFormulario();
        cargarResumen();
        InvalidateRect(hwnd_, &cardFicha_, FALSE);
    });
}
