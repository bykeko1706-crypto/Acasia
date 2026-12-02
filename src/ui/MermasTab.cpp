// =============================================================================
//  Acasia - MermasTab.cpp  (Control de Mermas, Fallos y Pérdidas en Costos)
// =============================================================================
#include "MermasTab.h"

#include <shellapi.h>

#include <algorithm>
#include <cstdio>
#include <ctime>
#include <string>
#include <vector>

#include "UiUtil.h"
#include "Util.h"

namespace {

enum : int {
    ID_M_PERIODO = 6101,
    ID_M_EXPORTAR_CSV,
    ID_M_ACTUALIZAR,
    ID_M_BUSCAR,
    ID_M_LISTA,
    ID_M_BOBINA,
    ID_M_GRAMOS,
    ID_M_MOTIVO,
    ID_M_MAQUINA,
    ID_M_FECHA,
    ID_M_NOTAS,
    ID_M_REGISTRAR,
    ID_M_ELIMINAR
};

const char* nombreMesEspanol(int mes) {
    static const char* const kMeses[12] = {
        "Enero", "Febrero", "Marzo", "Abril", "Mayo", "Junio",
        "Julio", "Agosto", "Septiembre", "Octubre", "Noviembre", "Diciembre"
    };
    if (mes >= 1 && mes <= 12) return kMeses[mes - 1];
    return "";
}

void rangoMes(const std::string& ym, std::string& desde, std::string& hasta) {
    if (ym.size() != 7) {
        desde.clear();
        hasta.clear();
        return;
    }
    const int anio = std::atoi(ym.substr(0, 4).c_str());
    const int mes = std::atoi(ym.substr(5, 2).c_str());
    static const int kDias[12] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    const int idx = std::max(0, std::min(11, mes - 1));
    int dias = kDias[idx];
    if (mes == 2 && ((anio % 4 == 0 && anio % 100 != 0) || (anio % 400 == 0))) {
        dias = 29;
    }
    char buf[16] = "";
    std::snprintf(buf, sizeof(buf), "%04d-%02d-%02d", anio, mes, dias);
    desde = ym + "-01";
    hasta = buf;
}

}  // namespace

void MermasTab::alCrear() {
    lblPeriodo_ = Ui::etiqueta(hwnd_, "Mes:", Ui::Fuente::Negrita, false);
    cbPeriodo_ = Ui::combo(hwnd_, ID_M_PERIODO, false);
    llenarPeriodos();

    btnExportarCsv_ = Ui::botonExito(hwnd_, ID_M_EXPORTAR_CSV, L"Exportar Excel (CSV)");
    btnActualizar_ = Ui::boton(hwnd_, ID_M_ACTUALIZAR, L"Actualizar");

    lblBuscar_ = Ui::etiqueta(hwnd_, "Buscar:");
    edBuscar_ = Ui::campoTexto(hwnd_, ID_M_BUSCAR);
    Ui::pista(edBuscar_, "Filtrar por material, máquina, motivo o notas...");
    lblResumenLista_ = Ui::etiqueta(hwnd_, "", Ui::Fuente::Negrita);

    listaMermas_ = Ui::crearLista(hwnd_, ID_M_LISTA);
    Ui::listaColumna(listaMermas_, 0, L"Fecha", 88);
    Ui::listaColumna(listaMermas_, 1, L"Bobina / Material", 175);
    Ui::listaColumna(listaMermas_, 2, L"Máquina", 110);
    Ui::listaColumna(listaMermas_, 3, L"Motivo", 155);
    Ui::listaColumna(listaMermas_, 4, L"Gramos", 72, true);
    Ui::listaColumna(listaMermas_, 5, L"Costo/g", 68, true);
    Ui::listaColumna(listaMermas_, 6, L"Pérdida USD", 88, true);
    Ui::listaColumna(listaMermas_, 7, L"Pérdida Local", 95, true);
    Ui::listaColumna(listaMermas_, 8, L"Notas", 160);

    lblBobina_ = Ui::etiqueta(hwnd_, "Bobina:");
    cbBobina_ = Ui::combo(hwnd_, ID_M_BOBINA, false);
    lblGramos_ = Ui::etiqueta(hwnd_, "Gramos:");
    edGramos_ = Ui::campoTexto(hwnd_, ID_M_GRAMOS);
    Ui::pista(edGramos_, "Ej. 45.5");
    lblPreviewCosto_ = Ui::etiqueta(hwnd_, "", Ui::Fuente::Negrita);

    lblMotivo_ = Ui::etiqueta(hwnd_, "Motivo:");
    cbMotivo_ = Ui::combo(hwnd_, ID_M_MOTIVO, true);
    for (const std::string& mot : InventarioService::motivosMerma()) {
        Ui::comboAgregar(cbMotivo_, mot);
    }
    Ui::comboSeleccionar(cbMotivo_, 0);

    lblMaquina_ = Ui::etiqueta(hwnd_, "Máquina:");
    cbMaquina_ = Ui::combo(hwnd_, ID_M_MAQUINA, false);

    lblFecha_ = Ui::etiqueta(hwnd_, "Fecha:");
    edFecha_ = Ui::campoTexto(hwnd_, ID_M_FECHA);
    Ui::pista(edFecha_, "Hoy (AAAA-MM-DD)");

    lblNotas_ = Ui::etiqueta(hwnd_, "Notas:");
    edNotas_ = Ui::campoTexto(hwnd_, ID_M_NOTAS);
    Ui::pista(edNotas_, "Ej. Pieza despegada al 60%, nudo en bobina, corte eléctrico...");

    btnRegistrar_ = Ui::botonPrimario(hwnd_, ID_M_REGISTRAR, L"+ Registrar Merma");
    btnEliminar_ = Ui::botonPeligro(hwnd_, ID_M_ELIMINAR, L"Revertir / Eliminar");
    EnableWindow(btnEliminar_, FALSE);
}

void MermasTab::llenarPeriodos() {
    cargandoPeriodos_ = true;
    const std::string previo = periodoSeleccionado();
    periodos_.clear();
    Ui::comboLimpiar(cbPeriodo_);

    std::time_t ahora = std::time(nullptr);
    std::tm tmLocal = {};
    localtime_s(&tmLocal, &ahora);
    int anio = tmLocal.tm_year + 1900;
    int mes = tmLocal.tm_mon + 1;

    int indiceSeleccion = 0;
    for (int i = 0; i < 12; ++i) {
        char buf[16] = "";
        std::snprintf(buf, sizeof(buf), "%04d-%02d", anio, mes);
        std::string ym(buf);
        periodos_.push_back(ym);

        std::string etiqueta = std::string(nombreMesEspanol(mes)) + " " + std::to_string(anio);
        if (i == 0) etiqueta += " (Actual)";
        Ui::comboAgregar(cbPeriodo_, etiqueta);
        if (!previo.empty() && ym == previo) indiceSeleccion = i;

        --mes;
        if (mes < 1) {
            mes = 12;
            --anio;
        }
    }
    periodos_.push_back("");
    Ui::comboAgregar(cbPeriodo_, "Todo el historial");
    Ui::comboSeleccionar(cbPeriodo_, indiceSeleccion);
    cargandoPeriodos_ = false;
}

std::string MermasTab::periodoSeleccionado() const {
    if (!cbPeriodo_) return "";
    const int sel = Ui::comboSeleccion(cbPeriodo_);
    if (sel >= 0 && static_cast<size_t>(sel) < periodos_.size()) {
        return periodos_[static_cast<size_t>(sel)];
    }
    return "";
}

void MermasTab::alRedimensionar(int ancho, int alto) {
    const int m = Ui::px(16);
    const int espacio = Ui::px(12);

    // Barra superior
    const int wPeriodo = Ui::px(168);
    const int wExport = Ui::px(148);
    const int wAct = Ui::px(100);
    const int wTopBloque = Ui::px(36) + Ui::px(4) + wPeriodo + Ui::px(12) + wExport + Ui::px(8) + wAct;
    xControlesTop_ = std::max(m + Ui::px(260), ancho - m - wTopBloque);

    int cxTop = xControlesTop_;
    Ui::mover(lblPeriodo_, cxTop, m + Ui::px(5), Ui::px(36), Ui::px(20));
    cxTop += Ui::px(40);
    Ui::moverCombo(cbPeriodo_, cxTop, m + Ui::px(1), wPeriodo);
    cxTop += wPeriodo + Ui::px(12);
    Ui::mover(btnExportarCsv_, cxTop, m, wExport, Ui::px(28));
    cxTop += wExport + Ui::px(8);
    Ui::mover(btnActualizar_, cxTop, m, std::max(Ui::px(88), ancho - m - cxTop), Ui::px(28));

    // 4 Tarjetas KPI
    const int yTarjetas = m + Ui::px(38);
    const int altoTarjeta = Ui::px(90);
    const int anchoTarjeta = (ancho - 2 * m - 3 * espacio) / 4;
    for (int i = 0; i < 4; ++i) {
        const int x = m + i * (anchoTarjeta + espacio);
        tarjetas_[i] = {x, yTarjetas, (i == 3 ? ancho - m : x + anchoTarjeta), yTarjetas + altoTarjeta};
    }

    // Tarjeta inferior de registro y tarjeta central de historial
    const int altoRegistro = Ui::px(186);
    const int yReg = alto - m - altoRegistro;
    const int yHist = yTarjetas + altoTarjeta + espacio;

    cardHistorial_ = {m, yHist, ancho - m, yReg - espacio};
    cardRegistro_ = {m, yReg, ancho - m, alto - m};

    const int pad = Ui::px(14);
    const int xH = cardHistorial_.left + pad;
    const int wH = (cardHistorial_.right - cardHistorial_.left) - 2 * pad;
    const int yBarra = cardHistorial_.top + Ui::px(42);
    const int wRes = std::min(Ui::px(310), wH * 36 / 100);

    Ui::mover(lblBuscar_, xH, yBarra + Ui::px(4), Ui::px(52), Ui::px(20));
    Ui::mover(edBuscar_, xH + Ui::px(56), yBarra, std::max(Ui::px(140), wH - Ui::px(56) - wRes - Ui::px(14)), Ui::px(26));
    Ui::mover(lblResumenLista_, cardHistorial_.right - pad - wRes, yBarra + Ui::px(4), wRes, Ui::px(20));

    const int yTabla = yBarra + Ui::px(34);
    const int hTabla = std::max(Ui::px(60), static_cast<int>(cardHistorial_.bottom - pad - yTabla));
    Ui::mover(listaMermas_, xH, yTabla, wH, hTabla);
    Ui::listaAjustarColumna(listaMermas_, 8);

    // Formulario inferior (3 filas responsivas)
    const int xR = cardRegistro_.left + pad;
    const int wR = (cardRegistro_.right - cardRegistro_.left) - 2 * pad;

    const int y1 = cardRegistro_.top + Ui::px(44);
    const int wLblBob = Ui::px(54);
    const int wLblG = Ui::px(56);
    const int wEdG = Ui::px(82);
    const int wPreview = std::max(Ui::px(270), wR * 39 / 100);
    const int wCbBob = std::max(Ui::px(180), wR - wLblBob - wLblG - wEdG - wPreview - Ui::px(32));

    int cx = xR;
    Ui::mover(lblBobina_, cx, y1 + Ui::px(4), wLblBob, Ui::px(20));
    cx += wLblBob + Ui::px(4);
    Ui::moverCombo(cbBobina_, cx, y1, wCbBob);
    cx += wCbBob + Ui::px(12);
    Ui::mover(lblGramos_, cx, y1 + Ui::px(4), wLblG, Ui::px(20));
    cx += wLblG + Ui::px(4);
    Ui::mover(edGramos_, cx, y1, wEdG, Ui::px(26));
    cx += wEdG + Ui::px(12);
    Ui::mover(lblPreviewCosto_, cx, y1 + Ui::px(4), std::max(Ui::px(120), xR + wR - cx), Ui::px(20));

    const int y2 = y1 + Ui::px(38);
    const int wLblMot = Ui::px(54);
    const int wLblMaq = Ui::px(62);
    const int wLblFec = Ui::px(46);
    const int flex2 = std::max(Ui::px(240), wR - wLblMot - wLblMaq - wLblFec - Ui::px(36));
    const int wCbMot = flex2 * 40 / 100;
    const int wCbMaq = flex2 * 36 / 100;

    cx = xR;
    Ui::mover(lblMotivo_, cx, y2 + Ui::px(4), wLblMot, Ui::px(20));
    cx += wLblMot + Ui::px(4);
    Ui::moverCombo(cbMotivo_, cx, y2, wCbMot);
    cx += wCbMot + Ui::px(12);
    Ui::mover(lblMaquina_, cx, y2 + Ui::px(4), wLblMaq, Ui::px(20));
    cx += wLblMaq + Ui::px(4);
    Ui::moverCombo(cbMaquina_, cx, y2, wCbMaq);
    cx += wCbMaq + Ui::px(12);
    Ui::mover(lblFecha_, cx, y2 + Ui::px(4), wLblFec, Ui::px(20));
    cx += wLblFec + Ui::px(4);
    Ui::mover(edFecha_, cx, y2, std::max(Ui::px(90), xR + wR - cx), Ui::px(26));

    const int y3 = y2 + Ui::px(40);
    const int wLblNotas = Ui::px(54);
    const int wBtnReg = Ui::px(164);
    const int wBtnEli = Ui::px(154);
    const int wNotas = std::max(Ui::px(160), wR - wLblNotas - wBtnReg - wBtnEli - Ui::px(24));

    cx = xR;
    Ui::mover(lblNotas_, cx, y3 + Ui::px(5), wLblNotas, Ui::px(20));
    cx += wLblNotas + Ui::px(4);
    Ui::mover(edNotas_, cx, y3 + Ui::px(2), wNotas, Ui::px(26));
    cx += wNotas + Ui::px(12);
    Ui::mover(btnRegistrar_, cx, y3, wBtnReg, Ui::px(30));
    cx += wBtnReg + Ui::px(8);
    Ui::mover(btnEliminar_, cx, y3, std::max(Ui::px(120), xR + wR - cx), Ui::px(30));

    InvalidateRect(hwnd_, nullptr, FALSE);
}

void MermasTab::alPintar(HDC dc, const RECT& area) {
    (void)area;
    const int m = Ui::px(16);
    SetBkMode(dc, TRANSPARENT);
    HGDIOBJ fuenteIni = GetCurrentObject(dc, OBJ_FONT);

    SelectObject(dc, Ui::fuente(Ui::Fuente::Titulo));
    SetTextColor(dc, Ui::Color::TextoPrincipal);
    const int xLim = (xControlesTop_ > m + Ui::px(160)) ? (xControlesTop_ - Ui::px(10)) : (m + Ui::px(260));
    RECT rcTit = {m, m, xLim, m + Ui::px(30)};
    DrawTextW(dc, L"Control de Mermas y Fallos", -1, &rcTit,
              DT_SINGLELINE | DT_LEFT | DT_VCENTER | DT_END_ELLIPSIS | DT_NOPREFIX);

    struct KpiItem {
        const wchar_t* titulo;
        std::string valor;
        std::string sec;
        COLORREF colorTxt;
        COLORREF colorAcento;
    };

    const double promG = resumen_.cantidad > 0 ? (resumen_.gramosTotales / resumen_.cantidad) : 0.0;
    const double promUsd = resumen_.cantidad > 0 ? (resumen_.costoTotalUsd / resumen_.cantidad) : 0.0;
    const std::string txtMatAfectado =
        resumen_.materialMasAfectado.empty() ? std::string("Sin mermas") : resumen_.materialMasAfectado;
    const std::string txtSubAfectado =
        resumen_.materialMasAfectado.empty()
            ? std::string("Inventario sin pérdidas en el periodo")
            : (Ui::gramos(resumen_.gramosMasAfectado) + " · " + Ui::usd(resumen_.costoMasAfectadoUsd));

    const KpiItem kpis[4] = {
        {L"PÉRDIDA EN COSTOS", Ui::usd(resumen_.costoTotalUsd),
         Ui::local(resumen_.costoTotalLocal, simbolo_) + " (Hist. BCV)",
         Ui::Color::Peligro, Ui::Color::Peligro},
        {L"MATERIAL PERDIDO", Ui::gramos(resumen_.gramosTotales),
         Util::formato(resumen_.gramosTotales / 1000.0, 2) + " kg desperdiciados",
         Ui::Color::Alerta, Ui::Color::Alerta},
        {L"FALLOS REGISTRADOS", std::to_string(resumen_.cantidad),
         "Prom: " + Ui::gramos(promG) + " (" + Ui::usd(promUsd) + ") c/u",
         Ui::Color::Primario, Ui::Color::Primario},
        {L"MATERIAL MÁS AFECTADO", txtMatAfectado, txtSubAfectado,
         Ui::Color::SidebarActivo, Ui::Color::SidebarActivo},
    };

    for (int i = 0; i < 4; ++i) {
        const RECT& r = tarjetas_[i];
        Ui::dibujarTarjeta(dc, r, nullptr, Ui::Color::Superficie, Ui::Color::BordeTarjeta, kpis[i].colorAcento);

        const int x1 = r.left + Ui::px(14);
        const int x2 = r.right - Ui::px(14);
        const int y = r.top + Ui::px(10);

        SelectObject(dc, Ui::fuente(Ui::Fuente::Negrita));
        SetTextColor(dc, Ui::Color::TextoSecundario);
        RECT r1 = {x1, y, x2, y + Ui::px(18)};
        DrawTextW(dc, kpis[i].titulo, -1, &r1, DT_SINGLELINE | DT_LEFT | DT_VCENTER | DT_NOPREFIX);

        SelectObject(dc, Ui::fuente(i == 3 && txtMatAfectado.size() > 16 ? Ui::Fuente::Subtitulo : Ui::Fuente::Cifra));
        SetTextColor(dc, kpis[i].colorTxt);
        const std::wstring wVal = Ui::w(kpis[i].valor);
        RECT r2 = {x1, y + Ui::px(20), x2, y + Ui::px(52)};
        DrawTextW(dc, wVal.c_str(), -1, &r2, DT_SINGLELINE | DT_LEFT | DT_VCENTER | DT_END_ELLIPSIS | DT_NOPREFIX);

        SelectObject(dc, Ui::fuente(Ui::Fuente::Normal));
        SetTextColor(dc, Ui::Color::TextoSecundario);
        const std::wstring wSec = Ui::w(kpis[i].sec);
        RECT r3 = {x1, y + Ui::px(54), x2, r.bottom - Ui::px(6)};
        DrawTextW(dc, wSec.c_str(), -1, &r3, DT_SINGLELINE | DT_LEFT | DT_VCENTER | DT_END_ELLIPSIS | DT_NOPREFIX);
    }

    Ui::dibujarTarjeta(dc, cardHistorial_, L"Historial de Mermas y Costos de Pérdida");
    Ui::dibujarTarjeta(dc, cardRegistro_, L"Registrar Pérdida por Merma o Impresión Fallida",
                       Ui::Color::Superficie, Ui::Color::BordeTarjeta, Ui::Color::Peligro);

    SelectObject(dc, fuenteIni);
}

void MermasTab::alComando(int id, int codigo, HWND origen) {
    (void)origen;
    switch (id) {
        case ID_M_PERIODO:
            if (codigo == CBN_SELCHANGE && !cargandoPeriodos_) {
                Ui::ejecutarSeguro(hwnd_, [this] { actualizar(); });
            }
            break;
        case ID_M_ACTUALIZAR:
            if (codigo == BN_CLICKED) Ui::ejecutarSeguro(hwnd_, [this] { actualizar(); });
            break;
        case ID_M_EXPORTAR_CSV:
            if (codigo == BN_CLICKED) exportarCsv();
            break;
        case ID_M_BUSCAR:
            if (codigo == EN_CHANGE && !cargandoLista_) {
                Ui::ejecutarSeguro(hwnd_, [this] { recargarMermas(); });
            }
            break;
        case ID_M_BOBINA:
            if (codigo == CBN_SELCHANGE) actualizarPreviewCosto();
            break;
        case ID_M_GRAMOS:
            if (codigo == EN_CHANGE) actualizarPreviewCosto();
            break;
        case ID_M_REGISTRAR:
            if (codigo == BN_CLICKED) registrarMerma();
            break;
        case ID_M_ELIMINAR:
            if (codigo == BN_CLICKED) eliminarMermaSeleccionada();
            break;
    }
}

LRESULT MermasTab::alNotificar(NMHDR* aviso) {
    if (aviso->idFrom == static_cast<UINT_PTR>(ID_M_LISTA)) {
        if (aviso->code == static_cast<UINT>(NM_CUSTOMDRAW)) {
            NMLVCUSTOMDRAW* cd = reinterpret_cast<NMLVCUSTOMDRAW*>(aviso);
            if (cd->nmcd.dwDrawStage == CDDS_PREPAINT) return CDRF_NOTIFYITEMDRAW;
            if (cd->nmcd.dwDrawStage == CDDS_ITEMPREPAINT) {
                const size_t fila = static_cast<size_t>(cd->nmcd.dwItemSpec);
                cd->clrTextBk = (fila % 2 == 1) ? Ui::Color::FilaAlterna : Ui::Color::FondoCampo;
                cd->clrText = Ui::Color::TextoPrincipal;
                return CDRF_NEWFONT;
            }
            return CDRF_DODEFAULT;
        }
        if (aviso->code == static_cast<UINT>(LVN_ITEMCHANGED) && !cargandoLista_) {
            const int sel = Ui::listaSeleccion(listaMermas_);
            EnableWindow(btnEliminar_, sel >= 0 ? TRUE : FALSE);
        }
    }
    return 0;
}

void MermasTab::recargarCatalogos() {
    const int prevBobIdx = Ui::comboSeleccion(cbBobina_);
    const Id prevBobId = (prevBobIdx >= 0) ? static_cast<Id>(Ui::comboDato(cbBobina_, prevBobIdx)) : 0;

    const int prevMaqIdx = Ui::comboSeleccion(cbMaquina_);
    const Id prevMaqId = (prevMaqIdx >= 0) ? static_cast<Id>(Ui::comboDato(cbMaquina_, prevMaqIdx)) : 0;

    bobinas_ = srv_.inventario.listarFilamentos("", true, false);
    Ui::comboLimpiar(cbBobina_);
    for (const Filamento& f : bobinas_) {
        const std::string etq = f.nombreCompleto() + " [" + Ui::gramos(f.pesoActualG) + " disp · $" +
                                Ui::numeroCorto(f.costoPorGramo, 4) + "/g]";
        Ui::comboAgregar(cbBobina_, etq, static_cast<LPARAM>(f.id));
    }
    if (!bobinas_.empty()) {
        const int idx = (prevBobId > 0) ? Ui::comboBuscarDato(cbBobina_, static_cast<LPARAM>(prevBobId)) : 0;
        Ui::comboSeleccionar(cbBobina_, idx >= 0 ? idx : 0);
    }

    maquinas_ = srv_.maquinas.listar(true);
    Ui::comboLimpiar(cbMaquina_);
    Ui::comboAgregar(cbMaquina_, "(Sin especificar)", 0);
    for (const Maquina& m : maquinas_) {
        std::string etq = m.nombre;
        if (!m.modelo.empty()) etq += " — " + m.modelo;
        Ui::comboAgregar(cbMaquina_, etq, static_cast<LPARAM>(m.id));
    }
    const int idxM = (prevMaqId > 0) ? Ui::comboBuscarDato(cbMaquina_, static_cast<LPARAM>(prevMaqId)) : 0;
    Ui::comboSeleccionar(cbMaquina_, idxM >= 0 ? idxM : 0);
}

void MermasTab::recargarMermas() {
    std::string desde, hasta;
    rangoMes(periodoSeleccionado(), desde, hasta);
    const std::string filtro = Ui::textoDe(edBuscar_);

    cargandoLista_ = true;
    mermas_ = srv_.inventario.listarMermas(desde, hasta, filtro, 0);
    Ui::listaLimpiar(listaMermas_);

    double sumG = 0.0;
    double sumUsd = 0.0;
    for (const MermaFilamento& m : mermas_) {
        sumG += m.gramos;
        sumUsd += m.costoUsd;
        Ui::listaAgregar(listaMermas_,
                         {Ui::soloFecha(m.fecha), m.materialNombre,
                          m.maquinaNombre.empty() ? std::string("—") : m.maquinaNombre, m.motivo,
                          Ui::gramos(m.gramos), "$" + Ui::numeroCorto(m.costoPorGramo, 4),
                          Ui::usd(Util::redondear(m.costoUsd, 2)),
                          Ui::local(m.costoLocal, simbolo_), m.notas},
                         static_cast<LPARAM>(m.id));
    }
    cargandoLista_ = false;
    EnableWindow(btnEliminar_, FALSE);

    const std::string resumenTxt = "Mostrando " + std::to_string(mermas_.size()) +
                                   " registro(s)  ·  " + Ui::gramos(Util::redondear(sumG, 1)) +
                                   "  ·  " + Ui::usd(Util::redondear(sumUsd, 2));
    Ui::ponerTexto(lblResumenLista_, resumenTxt);
}

void MermasTab::actualizar() {
    const Configuracion cfg = srv_.config.cargar();
    simbolo_ = cfg.monedaLocal.empty() ? std::string("Bs") : cfg.monedaLocal;
    tasa_ = cfg.tasaCambio > 0.0 ? cfg.tasaCambio : 1.0;

    std::string desde, hasta;
    rangoMes(periodoSeleccionado(), desde, hasta);
    resumen_ = srv_.inventario.resumenMermas(desde, hasta);

    recargarCatalogos();
    recargarMermas();
    actualizarPreviewCosto();
    InvalidateRect(hwnd_, nullptr, FALSE);
}

void MermasTab::actualizarPreviewCosto() {
    const int idxBob = Ui::comboSeleccion(cbBobina_);
    if (idxBob < 0 || static_cast<size_t>(idxBob) >= bobinas_.size()) {
        Ui::ponerTexto(lblPreviewCosto_, "Sin bobinas activas en inventario.");
        return;
    }
    const Filamento& f = bobinas_[static_cast<size_t>(idxBob)];
    double gramos = 0.0;
    if (!Ui::leerNumero(Ui::textoDe(edGramos_), gramos) || gramos <= 0.0) {
        Ui::ponerTexto(lblPreviewCosto_,
                       "Disponible: " + Ui::gramos(f.pesoActualG) + " ($" + Ui::numeroCorto(f.costoPorGramo, 4) + "/g)");
        return;
    }
    if (gramos > f.pesoActualG + 1e-9) {
        Ui::ponerTexto(lblPreviewCosto_, "Excede el stock disponible (" + Ui::gramos(f.pesoActualG) + ")");
        return;
    }

    const double costoExacto = gramos * f.costoPorGramo;
    const double costoUsdMostrar = Util::redondear(costoExacto, 2);
    const double costoLocal = Util::redondear(costoExacto * tasa_, 2);
    const double quedaran = std::max(0.0, f.pesoActualG - gramos);

    const std::string usdTxt = (costoExacto > 0.0 && costoExacto < 0.01)
                                   ? ("$" + Ui::numeroCorto(costoExacto, 4))
                                   : Ui::usd(costoUsdMostrar);
    Ui::ponerTexto(lblPreviewCosto_, "Pérdida: " + usdTxt + " (" + Ui::local(costoLocal, simbolo_) +
                                         ")  ·  Quedarán: " + Ui::gramos(quedaran));
}

void MermasTab::registrarMerma() {
    Ui::ejecutarSeguro(hwnd_, [this] {
        const int idxBob = Ui::comboSeleccion(cbBobina_);
        if (idxBob < 0 || static_cast<size_t>(idxBob) >= bobinas_.size()) {
            throw NegocioException("Selecciona la bobina de filamento que tuvo la merma.");
        }
        const double gramos = Ui::numeroNoNegativo(edGramos_, "Gramos perdidos", 0.0);
        if (gramos <= 0.0) {
            throw NegocioException("Indica cuántos gramos de material se perdieron.");
        }

        MermaFilamento m;
        m.filamentoId = bobinas_[static_cast<size_t>(idxBob)].id;
        m.gramos = gramos;
        m.motivo = Util::recortar(Ui::textoDe(cbMotivo_));
        if (m.motivo.empty()) m.motivo = "Fallo de impresión / Despegue";

        const int idxMaq = Ui::comboSeleccion(cbMaquina_);
        if (idxMaq >= 0) {
            m.maquinaId = static_cast<Id>(Ui::comboDato(cbMaquina_, idxMaq));
        }
        m.fecha = Util::recortar(Ui::textoDe(edFecha_));
        m.notas = Util::recortar(Ui::textoDe(edNotas_));

        srv_.inventario.registrarMerma(m);

        Ui::ponerTexto(edGramos_, std::string());
        Ui::ponerTexto(edFecha_, std::string());
        Ui::ponerTexto(edNotas_, std::string());
        actualizar();
    });
}

void MermasTab::eliminarMermaSeleccionada() {
    const int sel = Ui::listaSeleccion(listaMermas_);
    if (sel < 0 || static_cast<size_t>(sel) >= mermas_.size()) {
        Ui::aviso(hwnd_, "Selecciona primero un registro de merma de la lista.");
        return;
    }
    const MermaFilamento& m = mermas_[static_cast<size_t>(sel)];
    const std::string pregunta =
        "¿Revertir y eliminar la merma de \"" + m.materialNombre + "\" (" + Ui::gramos(m.gramos) + " / " +
        Ui::usd(Util::redondear(m.costoUsd, 2)) + ")?\nLos gramos descontados se devolverán a la bobina.";
    if (!Ui::confirmar(hwnd_, pregunta)) return;

    Ui::ejecutarSeguro(hwnd_, [this, id = m.id] {
        srv_.inventario.eliminarMerma(id, true);
        actualizar();
    });
}

void MermasTab::exportarCsv() {
    Ui::ejecutarSeguro(hwnd_, [this] {
        const std::string per = periodoSeleccionado();
        const std::string sufijo = per.empty() ? "Historico" : per;
        const std::wstring ruta = Ui::carpetaExportaciones() + L"\\Reporte_Mermas_" + Ui::w(sufijo) + L".csv";

        FILE* f = _wfopen(ruta.c_str(), L"wb");
        if (!f) throw NegocioException("No se pudo crear el archivo CSV en la carpeta exports.");

        const unsigned char bom[3] = {0xEF, 0xBB, 0xBF};
        std::fwrite(bom, 1, 3, f);

        std::string contenido = "sep=;\r\n";
        contenido += "ID;Fecha;Bobina / Material;Máquina;Motivo;Gramos Perdidos;Costo/g USD;Pérdida USD;Tasa Cambio;Pérdida " +
                     simbolo_ + ";Notas\r\n";

        for (const MermaFilamento& m : mermas_) {
            contenido += std::to_string(m.id) + ";" +
                         Util::celdaCsv(Ui::soloFecha(m.fecha)) + ";" +
                         Util::celdaCsv(m.materialNombre) + ";" +
                         Util::celdaCsv(m.maquinaNombre.empty() ? std::string("Sin especificar") : m.maquinaNombre) + ";" +
                         Util::celdaCsv(m.motivo) + ";" +
                         Util::formato(m.gramos, 1) + ";" +
                         Util::formato(m.costoPorGramo, 4) + ";" +
                         Util::formato(m.costoUsd, 4) + ";" +
                         Util::formato(m.tasaCambio, 2) + ";" +
                         Util::formato(m.costoLocal, 2) + ";" +
                         Util::celdaCsv(m.notas) + "\r\n";
        }

        contenido += "\r\n";
        contenido += ";TOTAL DEL PERIODO (" + std::to_string(resumen_.cantidad) + " mermas);;;;" +
                     Util::formato(resumen_.gramosTotales, 1) + ";;" +
                     Util::formato(resumen_.costoTotalUsd, 2) + ";;" +
                     Util::formato(resumen_.costoTotalLocal, 2) + ";\r\n";

        std::fwrite(contenido.data(), 1, contenido.size(), f);
        std::fclose(f);

        HINSTANCE res = ShellExecuteW(hwnd_, L"open", ruta.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
        if (reinterpret_cast<INT_PTR>(res) <= 32) {
            ShellExecuteW(hwnd_, L"open", Ui::carpetaExportaciones().c_str(), nullptr, nullptr, SW_SHOWNORMAL);
        }
    });
}
