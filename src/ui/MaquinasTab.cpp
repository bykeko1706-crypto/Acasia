// =============================================================================
//  Acasia - MaquinasTab.cpp  (Gestión de Máquinas, Tarifas y Métricas de Uso)
// =============================================================================
#include "MaquinasTab.h"

#include <shellapi.h>

#include <algorithm>
#include <ctime>
#include <string>
#include <vector>

#include "UiUtil.h"
#include "Util.h"

namespace {

enum : int {
    ID_INACTIVAS = 4001,
    ID_LISTA = 4002,
    ID_NOMBRE = 4003,
    ID_MODELO = 4004,
    ID_TARIFA = 4005,
    ID_NOTAS = 4006,
    ID_NUEVA = 4007,
    ID_GUARDAR = 4008,
    ID_ACTIVO = 4009,
    ID_ELIMINAR = 4010,
    ID_HISTORIAL = 4011,
    ID_EXPORTAR_CSV = 4012
};

}  // namespace

void MaquinasTab::alCrear() {
    chkInactivas_ = Ui::casilla(hwnd_, ID_INACTIVAS, L"Mostrar máquinas fuera de servicio (inactivas)");
    btnExportarCsv_ = Ui::botonExito(hwnd_, ID_EXPORTAR_CSV, L"Exportar Excel (CSV)");

    lista_ = Ui::crearLista(hwnd_, ID_LISTA);
    Ui::listaColumna(lista_, 0, L"Máquina", 140);
    Ui::listaColumna(lista_, 1, L"Modelo", 95);
    Ui::listaColumna(lista_, 2, L"Tarifa/h", 75, true);
    Ui::listaColumna(lista_, 3, L"Horas Uso", 75, true);
    Ui::listaColumna(lista_, 4, L"Total Generado", 95, true);
    Ui::listaColumna(lista_, 5, L"Mes Actual", 80, true);
    Ui::listaColumna(lista_, 6, L"En Cola", 65, true);
    Ui::listaColumna(lista_, 7, L"Estado", 75);

    lblNombre_ = Ui::etiqueta(hwnd_, "Nombre identificador:");
    edNombre_ = Ui::campoTexto(hwnd_, ID_NOMBRE);
    Ui::pista(edNombre_, "Ej. Bambu Lab P1S #1, Ender 3 V3, Artillery...");

    lblModelo_ = Ui::etiqueta(hwnd_, "Modelo / Tecnología:");
    edModelo_ = Ui::campoTexto(hwnd_, ID_MODELO);
    Ui::pista(edModelo_, "FDM CoreXY / Resina MSLA / Direct Drive...");

    lblTarifa_ = Ui::etiqueta(hwnd_, "Tarifa por hora ($):");
    edTarifa_ = Ui::campoTexto(hwnd_, ID_TARIFA);
    Ui::pista(edTarifa_, "Costo de amortización + energía por hora (ej. 0.50)");

    lblNotas_ = Ui::etiqueta(hwnd_, "Notas y mantenimiento:");
    edNotas_ = Ui::campoTexto(hwnd_, ID_NOTAS, true);
    Ui::pista(edNotas_, "Boquilla instalada (0.4mm endurecida), fecha de último cambio de correas...");

    btnNueva_ = Ui::boton(hwnd_, ID_NUEVA, L"Nueva máquina");
    btnGuardar_ = Ui::botonPrimario(hwnd_, ID_GUARDAR, L"Guardar");
    btnActivo_ = Ui::boton(hwnd_, ID_ACTIVO, L"Desactivar");
    btnEliminar_ = Ui::botonPeligro(hwnd_, ID_ELIMINAR, L"Eliminar");

    historialOrdenes_ = Ui::crearLista(hwnd_, ID_HISTORIAL);
    Ui::listaColumna(historialOrdenes_, 0, L"N°", 45);
    Ui::listaColumna(historialOrdenes_, 1, L"Fecha", 85);
    Ui::listaColumna(historialOrdenes_, 2, L"Cliente", 125);
    Ui::listaColumna(historialOrdenes_, 3, L"Proyecto", 185);
    Ui::listaColumna(historialOrdenes_, 4, L"Horas", 60, true);
    Ui::listaColumna(historialOrdenes_, 5, L"Estado", 80);
    Ui::listaColumna(historialOrdenes_, 6, L"Monto USD", 85, true);

    cargarEnFormulario();
}

void MaquinasTab::alRedimensionar(int ancho, int alto) {
    const int m = Ui::px(16);
    const int gap = Ui::px(14);
    const int pad = Ui::px(14);

    const int anchoIzq = std::max(Ui::px(480), (ancho - 2 * m - gap) * 52 / 100);
    cardRegistro_ = {m, m, m + anchoIzq, alto - m};

    const int xDer = cardRegistro_.right + gap;
    const int anchoDer = std::max(Ui::px(380), ancho - xDer - m);
    const int altoFicha = Ui::px(275);
    cardFicha_ = {xDer, m, xDer + anchoDer, m + altoFicha};
    cardMetricas_ = {xDer, cardFicha_.bottom + gap, xDer + anchoDer, alto - m};

    // Controles dentro de cardRegistro_
    const int wExport = Ui::px(148);
    Ui::mover(btnExportarCsv_, cardRegistro_.right - pad - wExport, cardRegistro_.top + Ui::px(5), wExport, Ui::px(26));

    const int xL = cardRegistro_.left + pad;
    const int wL = anchoIzq - 2 * pad;
    const int yFiltro = cardRegistro_.top + Ui::px(44);
    Ui::mover(chkInactivas_, xL, yFiltro, wL, Ui::px(22));

    const int yTablaReg = yFiltro + Ui::px(30);
    Ui::mover(lista_, xL, yTablaReg, wL,
              std::max(Ui::px(80), static_cast<int>(cardRegistro_.bottom - pad - yTablaReg)));
    Ui::listaAjustarColumna(lista_, 0);

    // Controles dentro de cardFicha_
    const int xF = cardFicha_.left + pad;
    const int wF = anchoDer - 2 * pad;
    const int anchoEtiqueta = Ui::px(145);
    const int xCampo = xF + anchoEtiqueta + Ui::px(6);
    const int anchoCampo = wF - anchoEtiqueta - Ui::px(6);
    const int paso = Ui::px(32);

    HWND etiquetas[3] = {lblNombre_, lblModelo_, lblTarifa_};
    HWND campos[3] = {edNombre_, edModelo_, edTarifa_};
    for (int i = 0; i < 3; ++i) {
        const int y = cardFicha_.top + Ui::px(46) + i * paso;
        Ui::mover(etiquetas[i], xF, y + Ui::px(4), anchoEtiqueta, Ui::px(20));
        Ui::mover(campos[i], xCampo, y, anchoCampo, Ui::px(26));
    }
    const int yNotas = cardFicha_.top + Ui::px(46) + 3 * paso;
    Ui::mover(lblNotas_, xF, yNotas + Ui::px(4), anchoEtiqueta, Ui::px(20));
    Ui::mover(edNotas_, xCampo, yNotas, anchoCampo, Ui::px(50));

    const int yBotones = cardFicha_.bottom - pad - Ui::px(32);
    const int anchoBoton = std::max(Ui::px(76), (wF - 3 * Ui::px(8)) / 4);
    HWND botones[4] = {btnNueva_, btnGuardar_, btnActivo_, btnEliminar_};
    for (int i = 0; i < 4; ++i) {
        Ui::mover(botones[i], xF + i * (anchoBoton + Ui::px(8)), yBotones, anchoBoton, Ui::px(32));
    }

    // Controles dentro de cardMetricas_ (4 tarjetas mini-KPI + tabla historial)
    const int xM = cardMetricas_.left + pad;
    const int wM = anchoDer - 2 * pad;
    const int yKpi = cardMetricas_.top + Ui::px(42);
    const int altoKpi = Ui::px(56);
    const int gapKpi = Ui::px(8);
    const int anchoKpi = (wM - 3 * gapKpi) / 4;
    for (int i = 0; i < 4; ++i) {
        const int xk = xM + i * (anchoKpi + gapKpi);
        kpiCajas_[i] = {xk, yKpi, (i == 3 ? xM + wM : xk + anchoKpi), yKpi + altoKpi};
    }

    const int yTablaHist = yKpi + altoKpi + Ui::px(10);
    Ui::mover(historialOrdenes_, xM, yTablaHist, wM,
              std::max(Ui::px(60), static_cast<int>(cardMetricas_.bottom - pad - yTablaHist)));
    Ui::listaAjustarColumna(historialOrdenes_, 3);

    InvalidateRect(hwnd_, nullptr, FALSE);
}

void MaquinasTab::alPintar(HDC dc, const RECT& area) {
    (void)area;
    Ui::dibujarTarjeta(dc, cardRegistro_, L"Parque de Máquinas del Taller");
    const std::wstring tituloFicha =
        actual_.id != 0 ? (L"Ficha de Máquina #" + std::to_wstring(actual_.id) + L" — " + Ui::w(actual_.nombre))
                        : L"Registrar Nueva Máquina";
    Ui::dibujarTarjeta(dc, cardFicha_, tituloFicha.c_str(), Ui::Color::Superficie, Ui::Color::BordeTarjeta,
                       Ui::Color::Primario);
    Ui::dibujarTarjeta(dc, cardMetricas_, L"Rendimiento e Historial de Trabajos (doble clic para abrir orden)");

    if (kpiCajas_[0].right <= kpiCajas_[0].left) return;

    struct MiniKpi {
        const wchar_t* titulo;
        std::string valor;
        std::string detalle;
        COLORREF colorValor;
    };

    const bool hay = actual_.id != 0;
    const MiniKpi tarjetas[4] = {
        {L"HORAS USO",
         hay ? (Ui::numeroCorto(metricasActual_.horasUso, 1) + " h") : "—",
         hay ? (std::to_string(metricasActual_.ordenesEntregadas) + " entregadas") : "Sin selección",
         Ui::Color::TextoPrincipal},
        {L"GENERADO",
         hay ? Ui::usd(metricasActual_.generadoUsd) : "—",
         hay ? ("Mes: " + Ui::usd(metricasActual_.generadoMesUsd)) : "Sin selección",
         Ui::Color::Exito},
        {L"REND. $/HORA",
         hay ? (Ui::usd(metricasActual_.usdPorHora()) + "/h") : "—",
         hay ? ("Ganancia: " + Ui::usd(metricasActual_.gananciaUsd())) : "Sin selección",
         Ui::Color::SidebarActivo},
        {L"EN COLA",
         hay ? (std::to_string(metricasActual_.ordenesEnCola) + " cotiz.") : "—",
         hay ? (Ui::numeroCorto(metricasActual_.horasEnCola, 1) + " h pendientes") : "Sin selección",
         Ui::Color::Alerta}
    };

    SetBkMode(dc, TRANSPARENT);
    HGDIOBJ oldFn = GetCurrentObject(dc, OBJ_FONT);

    for (int i = 0; i < 4; ++i) {
        const RECT& r = kpiCajas_[i];
        Ui::dibujarTarjeta(dc, r, nullptr, Ui::Color::FondoCampo, Ui::Color::BordeTarjeta, tarjetas[i].colorValor);

        const int x1 = r.left + Ui::px(8);
        const int x2 = r.right - Ui::px(8);
        SelectObject(dc, Ui::fuente(Ui::Fuente::Normal));
        SetTextColor(dc, Ui::Color::TextoSecundario);
        RECT rt = {x1, r.top + Ui::px(6), x2, r.top + Ui::px(20)};
        DrawTextW(dc, tarjetas[i].titulo, -1, &rt, DT_SINGLELINE | DT_LEFT | DT_VCENTER | DT_END_ELLIPSIS | DT_NOPREFIX);

        SelectObject(dc, Ui::fuente(Ui::Fuente::Subtitulo));
        SetTextColor(dc, tarjetas[i].colorValor);
        const std::wstring wVal = Ui::w(tarjetas[i].valor);
        RECT rv = {x1, r.top + Ui::px(19), x2, r.top + Ui::px(38)};
        DrawTextW(dc, wVal.c_str(), -1, &rv, DT_SINGLELINE | DT_LEFT | DT_VCENTER | DT_END_ELLIPSIS | DT_NOPREFIX);

        SelectObject(dc, Ui::fuente(Ui::Fuente::Normal));
        SetTextColor(dc, Ui::Color::TextoSecundario);
        const std::wstring wDet = Ui::w(tarjetas[i].detalle);
        RECT rd = {x1, r.top + Ui::px(38), x2, r.bottom - Ui::px(3)};
        DrawTextW(dc, wDet.c_str(), -1, &rd, DT_SINGLELINE | DT_LEFT | DT_VCENTER | DT_END_ELLIPSIS | DT_NOPREFIX);
    }

    SelectObject(dc, oldFn);
}

void MaquinasTab::actualizar() {
    if (actual_.id != 0 && !srv_.maquinas.obtener(actual_.id)) {
        actual_ = Maquina();
        cargarEnFormulario();
    }
    recargarLista();
    cargarMetricas();
}

void MaquinasTab::alComando(int id, int codigo, HWND origen) {
    (void)origen;
    switch (id) {
        case ID_INACTIVAS:
            if (codigo == BN_CLICKED) Ui::ejecutarSeguro(hwnd_, [this] { recargarLista(); });
            break;
        case ID_EXPORTAR_CSV:
            if (codigo == BN_CLICKED) exportarCsv();
            break;
        case ID_NUEVA:
            if (codigo == BN_CLICKED) nueva();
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
    }
}

LRESULT MaquinasTab::alNotificar(NMHDR* aviso) {
    if ((aviso->idFrom == static_cast<UINT_PTR>(ID_LISTA) ||
         aviso->idFrom == static_cast<UINT_PTR>(ID_HISTORIAL)) &&
        aviso->code == static_cast<UINT>(NM_CUSTOMDRAW)) {
        NMLVCUSTOMDRAW* cd = reinterpret_cast<NMLVCUSTOMDRAW*>(aviso);
        if (cd->nmcd.dwDrawStage == CDDS_PREPAINT) return CDRF_NOTIFYITEMDRAW;
        if (cd->nmcd.dwDrawStage == CDDS_ITEMPREPAINT) {
            const size_t fila = static_cast<size_t>(cd->nmcd.dwItemSpec);
            cd->clrTextBk = (fila % 2 == 1) ? Ui::Color::FilaAlterna : Ui::Color::FondoCampo;
            cd->clrText = Ui::Color::TextoPrincipal;
            if (aviso->idFrom == static_cast<UINT_PTR>(ID_LISTA) && fila < resumenes_.size() &&
                !resumenes_[fila].maquina.activo) {
                cd->clrText = Ui::Color::TextoSecundario;
            }
            return CDRF_NEWFONT;
        }
    }
    if (aviso->idFrom == static_cast<UINT_PTR>(ID_HISTORIAL) && aviso->code == static_cast<UINT>(NM_DBLCLK)) {
        const int fila = Ui::listaSeleccion(historialOrdenes_);
        if (fila >= 0 && alAbrirOrden_) {
            LVITEMW item = {};
            item.mask = LVIF_PARAM;
            item.iItem = fila;
            if (SendMessageW(historialOrdenes_, LVM_GETITEMW, 0, reinterpret_cast<LPARAM>(&item))) {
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

void MaquinasTab::recargarLista() {
    const bool verInactivas = SendMessageW(chkInactivas_, BM_GETCHECK, 0, 0) == BST_CHECKED;
    cargando_ = true;
    try {
        resumenes_ = srv_.maquinas.resumenes(verInactivas);
        Ui::listaLimpiar(lista_);
        int filaActual = -1;
        for (size_t i = 0; i < resumenes_.size(); ++i) {
            const ResumenMaquina& r = resumenes_[i];
            const std::string estado = r.maquina.activo ? "Activa" : "Inactiva";
            const std::string nombre = r.maquina.activo ? r.maquina.nombre : (r.maquina.nombre + " [inactiva]");
            Ui::listaAgregar(lista_,
                             {nombre,
                              r.maquina.modelo.empty() ? "—" : r.maquina.modelo,
                              Ui::usd(r.maquina.tarifaHoraUsd) + "/h",
                              Ui::numeroCorto(r.horasUso, 1) + " h",
                              Ui::usd(r.generadoUsd),
                              Ui::usd(r.generadoMesUsd),
                              std::to_string(r.ordenesEnCola) + " ord.",
                              estado},
                             static_cast<LPARAM>(i));
            if (actual_.id != 0 && r.maquina.id == actual_.id) filaActual = static_cast<int>(i);
        }
        if (filaActual >= 0) Ui::listaSeleccionar(lista_, filaActual);
    } catch (...) {
        cargando_ = false;
        throw;
    }
    cargando_ = false;
}

void MaquinasTab::seleccionarFila(int indice) {
    if (indice < 0 || static_cast<size_t>(indice) >= resumenes_.size()) return;
    actual_ = resumenes_[static_cast<size_t>(indice)].maquina;
    cargarEnFormulario();
    Ui::ejecutarSeguro(hwnd_, [this] { cargarMetricas(); });
    InvalidateRect(hwnd_, &cardFicha_, FALSE);
}

void MaquinasTab::cargarEnFormulario() {
    Ui::ponerTexto(edNombre_, actual_.nombre);
    Ui::ponerTexto(edModelo_, actual_.modelo);
    Ui::ponerTexto(edTarifa_, actual_.id != 0 ? Ui::numeroCorto(actual_.tarifaHoraUsd, 4) : std::string());
    Ui::ponerMultilinea(edNotas_, actual_.notas);

    const bool existe = actual_.id != 0;
    EnableWindow(btnActivo_, existe ? TRUE : FALSE);
    EnableWindow(btnEliminar_, existe ? TRUE : FALSE);
    SetWindowTextW(btnActivo_, actual_.activo ? L"Desactivar" : L"Reactivar");
    SetWindowTextW(btnGuardar_, existe ? L"Guardar cambios" : L"Guardar");
}

void MaquinasTab::cargarMetricas() {
    Ui::listaLimpiar(historialOrdenes_);
    if (actual_.id == 0) {
        metricasActual_ = ResumenMaquina();
        InvalidateRect(hwnd_, &cardMetricas_, FALSE);
        return;
    }

    metricasActual_ = srv_.maquinas.resumen(actual_.id);
    InvalidateRect(hwnd_, &cardMetricas_, FALSE);

    const std::vector<Orden> ordenes = srv_.ordenes.listar("", 0, "");
    for (const Orden& o : ordenes) {
        if (o.maquinaId == actual_.id) {
            Ui::listaAgregar(historialOrdenes_,
                             {std::to_string(o.id),
                              Ui::soloFecha(o.fechaCreacion),
                              o.clienteNombre,
                              o.descripcion,
                              Ui::numeroCorto(o.horasImpresion, 1) + " h",
                              o.estado,
                              Ui::usd(o.precioEfectivoUsd())},
                             static_cast<LPARAM>(o.id));
        }
    }
}

void MaquinasTab::nueva() {
    actual_ = Maquina();
    Ui::listaDeseleccionar(lista_);
    cargarEnFormulario();
    Ui::ejecutarSeguro(hwnd_, [this] { cargarMetricas(); });
    InvalidateRect(hwnd_, &cardFicha_, FALSE);
    SetFocus(edNombre_);
}

void MaquinasTab::guardar() {
    Maquina m = actual_;
    m.nombre = Ui::textoDe(edNombre_);
    m.modelo = Ui::textoDe(edModelo_);
    m.tarifaHoraUsd = Ui::numeroNoNegativo(edTarifa_, "Tarifa por hora ($)", 0.35);
    m.notas = Ui::multilineaDe(edNotas_);

    Ui::ejecutarSeguro(hwnd_, [this, &m] {
        if (m.id == 0) srv_.maquinas.crear(m);
        else srv_.maquinas.actualizar(m);

        const std::optional<Maquina> guardada = srv_.maquinas.obtener(m.id);
        if (guardada) actual_ = *guardada;
        recargarLista();
        cargarEnFormulario();
        cargarMetricas();
        InvalidateRect(hwnd_, &cardFicha_, FALSE);
    });
}

void MaquinasTab::alternarActivo() {
    if (actual_.id == 0) return;
    const bool nuevoEstado = !actual_.activo;
    if (!nuevoEstado && !Ui::confirmar(hwnd_, "¿Desactivar a \"" + actual_.nombre +
                                                   "\"?\nSu historial se conserva y podrás reactivarla cuando vuelva a estar operativa.")) {
        return;
    }
    Ui::ejecutarSeguro(hwnd_, [this, nuevoEstado] {
        srv_.maquinas.cambiarActivo(actual_.id, nuevoEstado);
        const std::optional<Maquina> m = srv_.maquinas.obtener(actual_.id);
        if (m) actual_ = *m;
        recargarLista();
        cargarEnFormulario();
        cargarMetricas();
    });
}

void MaquinasTab::eliminar() {
    if (actual_.id == 0) return;
    if (!Ui::confirmar(hwnd_, "¿Eliminar definitivamente la máquina \"" + actual_.nombre +
                                  "\"?\nEsta acción no se puede deshacer.")) {
        return;
    }
    Ui::ejecutarSeguro(hwnd_, [this] {
        srv_.maquinas.eliminar(actual_.id);
        actual_ = Maquina();
        recargarLista();
        cargarEnFormulario();
        cargarMetricas();
        InvalidateRect(hwnd_, &cardFicha_, FALSE);
    });
}

void MaquinasTab::exportarCsv() {
    Ui::ejecutarSeguro(hwnd_, [this] {
        const std::wstring ruta = Ui::carpetaExportaciones() + L"\\Reporte_Maquinas.csv";

        FILE* f = _wfopen(ruta.c_str(), L"wb");
        if (!f) throw NegocioException("No se pudo crear el archivo CSV en la carpeta exports.");

        // UTF-8 BOM para que Microsoft Excel reconozca acentos automaticamente
        const unsigned char bom[3] = {0xEF, 0xBB, 0xBF};
        std::fwrite(bom, 1, 3, f);

        const Configuracion cfg = srv_.config.cargar();
        std::time_t t = std::time(nullptr);
        std::tm tmLocal = {};
        localtime_s(&tmLocal, &t);
        char bufFecha[64] = "";
        std::strftime(bufFecha, sizeof(bufFecha), "%Y-%m-%d %H:%M", &tmLocal);

        std::string contenido = "sep=;\r\n";
        contenido += "REPORTE GENERAL DE MÁQUINAS Y RENDIMIENTO OPERATIVO - " + Util::celdaCsv(cfg.nombreTaller) + "\r\n";
        contenido += "Generado el:;" + Util::celdaCsv(bufFecha) + "\r\n\r\n";

        contenido += "ID;Máquina;Modelo;Tarifa USD/h;Horas Uso Entregadas;Órdenes Entregadas;Total Generado USD;Generado Mes Actual USD;Ganancia Neta USD;Rendimiento USD/h;Órdenes en Cola;Horas en Cola;Estado;Notas / Mantenimiento\r\n";

        double totalHoras = 0.0;
        int totalEntregadas = 0;
        double totalGenerado = 0.0;
        double totalMes = 0.0;
        double totalGanancia = 0.0;
        int totalCola = 0;
        double totalHorasCola = 0.0;

        const std::vector<ResumenMaquina> todos = srv_.maquinas.resumenes(true);
        for (const ResumenMaquina& r : todos) {
            totalHoras += r.horasUso;
            totalEntregadas += r.ordenesEntregadas;
            totalGenerado += r.generadoUsd;
            totalMes += r.generadoMesUsd;
            totalGanancia += r.gananciaUsd();
            totalCola += r.ordenesEnCola;
            totalHorasCola += r.horasEnCola;

            contenido += std::to_string(r.maquina.id) + ";" +
                         Util::celdaCsv(r.maquina.nombre) + ";" +
                         Util::celdaCsv(r.maquina.modelo.empty() ? "—" : r.maquina.modelo) + ";" +
                         Util::formato(r.maquina.tarifaHoraUsd, 4) + ";" +
                         Util::formato(r.horasUso, 2) + ";" +
                         std::to_string(r.ordenesEntregadas) + ";" +
                         Util::formato(r.generadoUsd, 2) + ";" +
                         Util::formato(r.generadoMesUsd, 2) + ";" +
                         Util::formato(r.gananciaUsd(), 2) + ";" +
                         Util::formato(r.usdPorHora(), 2) + ";" +
                         std::to_string(r.ordenesEnCola) + ";" +
                         Util::formato(r.horasEnCola, 2) + ";" +
                         Util::celdaCsv(r.maquina.activo ? "Activa" : "Inactiva") + ";" +
                         Util::celdaCsv(r.maquina.notas) + "\r\n";
        }

        const double rendPromedio = totalHoras > 0 ? (totalGenerado / totalHoras) : 0.0;
        contenido += "\r\n";
        contenido += "TOTALES DEL TALLER;;;" +
                     Util::formato(totalHoras, 2) + ";" +
                     std::to_string(totalEntregadas) + ";" +
                     Util::formato(totalGenerado, 2) + ";" +
                     Util::formato(totalMes, 2) + ";" +
                     Util::formato(totalGanancia, 2) + ";" +
                     Util::formato(rendPromedio, 2) + ";" +
                     std::to_string(totalCola) + ";" +
                     Util::formato(totalHorasCola, 2) + ";;\r\n";

        // Historial detallado de trabajos por máquina
        contenido += "\r\n\r\n";
        contenido += "HISTORIAL DETALLADO DE TRABAJOS POR MÁQUINA\r\n";
        contenido += "ID Máquina;Nombre Máquina;N° Orden;Fecha;Cliente;Proyecto;Horas Fabricación;Estado;Total USD\r\n";

        const std::vector<Orden> ordenes = srv_.ordenes.listar("", 0, "");
        for (const Orden& o : ordenes) {
            std::string nombreMq = "(Sin asignar)";
            for (const ResumenMaquina& r : todos) {
                if (r.maquina.id == o.maquinaId) {
                    nombreMq = r.maquina.nombre;
                    break;
                }
            }
            contenido += std::to_string(o.maquinaId) + ";" +
                         Util::celdaCsv(nombreMq) + ";" +
                         std::to_string(o.id) + ";" +
                         Util::celdaCsv(Ui::soloFecha(o.fechaCreacion)) + ";" +
                         Util::celdaCsv(o.clienteNombre) + ";" +
                         Util::celdaCsv(o.descripcion) + ";" +
                         Util::formato(o.horasImpresion, 2) + ";" +
                         Util::celdaCsv(o.estado) + ";" +
                         Util::formato(o.precioEfectivoUsd(), 2) + "\r\n";
        }

        std::fwrite(contenido.data(), 1, contenido.size(), f);
        std::fclose(f);

        Ui::info(hwnd_, "Reporte de máquinas exportado correctamente en:\n" + Texto::aUtf8(ruta) +
                            "\n\nSe abrirá el archivo en Excel.");
        ShellExecuteW(hwnd_, L"open", ruta.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
    });
}
