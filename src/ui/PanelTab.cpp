// =============================================================================
//  Acasia - PanelTab.cpp  (Tablero Ejecutivo, Filtro Mensual y Reportes)
// =============================================================================
#include "PanelTab.h"

#include <shellapi.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <ctime>
#include <string>
#include <vector>

#include "UiUtil.h"
#include "Util.h"

namespace {

enum : int {
    ID_ACTUALIZAR = 2001,
    ID_LISTA_BOBINAS = 2002,
    ID_LISTA_MOVIMIENTOS = 2003,
    ID_ED_TASA = 2004,
    ID_BTN_TASA = 2005,
    ID_TIPO_MOV = 2006,
    ID_CAT_MOV = 2007,
    ID_DESC_MOV = 2008,
    ID_MONTO_MOV = 2009,
    ID_MONEDA_MOV = 2010,
    ID_BTN_REGISTRAR_MOV = 2011,
    ID_BTN_ELIMINAR_MOV = 2012,
    ID_FILTRO_MOV = 2013,
    ID_CB_PERIODO = 2014,
    ID_BTN_EXPORTAR_CSV = 2015,
    ID_ED_TASA_COMPRA = 2016,
    ID_ED_BS_COMPRA = 2017,
    ID_BTN_INFORME_HTML = 2018
};

struct DatosTarjeta {
    const wchar_t* titulo;
    std::string valor;
    std::string secundario;
    COLORREF colorTexto;
    COLORREF colorAcento;
};

const char* nombreMesEspanol(int mes) {
    static const char* const kMeses[12] = {
        "Enero", "Febrero", "Marzo", "Abril", "Mayo", "Junio",
        "Julio", "Agosto", "Septiembre", "Octubre", "Noviembre", "Diciembre"
    };
    if (mes >= 1 && mes <= 12) return kMeses[mes - 1];
    return "";
}

}  // namespace

void PanelTab::alCrear() {
    lblPeriodo_ = Ui::etiqueta(hwnd_, "Mes:", Ui::Fuente::Negrita, false);
    cbPeriodo_ = Ui::combo(hwnd_, ID_CB_PERIODO, false);
    llenarPeriodos();

    lblTasa_ = Ui::etiqueta(hwnd_, "Tasa (Local/USD):", Ui::Fuente::Negrita, false);
    edTasa_ = Ui::campoTexto(hwnd_, ID_ED_TASA);
    btnTasa_ = Ui::botonPrimario(hwnd_, ID_BTN_TASA, L"Guardar Tasa");
    btnActualizar_ = Ui::boton(hwnd_, ID_ACTUALIZAR, L"Actualizar");

    lblFiltroMov_ = Ui::etiqueta(hwnd_, "Ver:");
    cbFiltroMov_ = Ui::combo(hwnd_, ID_FILTRO_MOV, false);
    Ui::comboAgregar(cbFiltroMov_, "Todos los movimientos");
    Ui::comboAgregar(cbFiltroMov_, "Solo Ingresos (+)");
    Ui::comboAgregar(cbFiltroMov_, "Solo Salidas / Gastos (-)");
    Ui::comboAgregar(cbFiltroMov_, "Solo Compras de Divisas (USDT / $)");
    Ui::comboSeleccionar(cbFiltroMov_, 0);

    btnInformeHtml_ = Ui::botonPrimario(hwnd_, ID_BTN_INFORME_HTML, L"Informe Mes (HTML)");
    btnExportarCsv_ = Ui::botonExito(hwnd_, ID_BTN_EXPORTAR_CSV, L"Exportar Excel (CSV)");

    listaBobinas_ = Ui::crearLista(hwnd_, ID_LISTA_BOBINAS);
    Ui::listaColumna(listaBobinas_, 0, L"Bobina / Material", 165);
    Ui::listaColumna(listaBobinas_, 1, L"Disponible", 75, true);
    Ui::listaColumna(listaBobinas_, 2, L"Estado", 75);

    listaMovimientos_ = Ui::crearLista(hwnd_, ID_LISTA_MOVIMIENTOS);
    Ui::listaColumna(listaMovimientos_, 0, L"Fecha", 86);
    Ui::listaColumna(listaMovimientos_, 1, L"Tipo", 70);
    Ui::listaColumna(listaMovimientos_, 2, L"Categoría", 125);
    Ui::listaColumna(listaMovimientos_, 3, L"Concepto / Detalle", 180);
    Ui::listaColumna(listaMovimientos_, 4, L"Monto USD", 85, true);
    Ui::listaColumna(listaMovimientos_, 5, L"Moneda Local", 95, true);

    lblTipoMov_ = Ui::etiqueta(hwnd_, "Operación:");
    cbTipoMov_ = Ui::combo(hwnd_, ID_TIPO_MOV, false);
    Ui::comboAgregar(cbTipoMov_, "Salida / Gasto (-)");
    Ui::comboAgregar(cbTipoMov_, "Ingreso (+)");
    Ui::comboAgregar(cbTipoMov_, "Comprar Divisas (Bs → USDT / $)");
    Ui::comboSeleccionar(cbTipoMov_, 0);

    lblCatMov_ = Ui::etiqueta(hwnd_, "Categoría:");
    cbCatMov_ = Ui::combo(hwnd_, ID_CAT_MOV, true);

    lblMontoMov_ = Ui::etiqueta(hwnd_, "Monto:");
    edMontoMov_ = Ui::campoTexto(hwnd_, ID_MONTO_MOV);
    Ui::pista(edMontoMov_, "0.00");

    cbMonedaMov_ = Ui::combo(hwnd_, ID_MONEDA_MOV, false);
    Ui::comboAgregar(cbMonedaMov_, "USD ($)");
    Ui::comboAgregar(cbMonedaMov_, "Local (Bs)");
    Ui::comboSeleccionar(cbMonedaMov_, 0);

    lblTasaCompra_ = Ui::etiqueta(hwnd_, "Tasa:");
    edTasaCompra_ = Ui::campoTexto(hwnd_, ID_ED_TASA_COMPRA);
    Ui::pista(edTasaCompra_, "Bs/$");

    lblBsCompra_ = Ui::etiqueta(hwnd_, "Bs:");
    edBsCompra_ = Ui::campoTexto(hwnd_, ID_ED_BS_COMPRA);
    Ui::pista(edBsCompra_, "Total Bs");

    lblDescMov_ = Ui::etiqueta(hwnd_, "Concepto:");
    edDescMov_ = Ui::campoTexto(hwnd_, ID_DESC_MOV);
    Ui::pista(edDescMov_, "Ej. Compra de repuestos, servicio, electricidad...");

    btnRegistrarMov_ = Ui::botonPrimario(hwnd_, ID_BTN_REGISTRAR_MOV, L"+ Registrar en Caja");
    btnEliminarMov_ = Ui::botonPeligro(hwnd_, ID_BTN_ELIMINAR_MOV, L"Eliminar mov.");

    llenarCategoriasMovimiento();
    ajustarModoFormulario();
}

void PanelTab::llenarPeriodos() {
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
    periodos_.push_back("");  // Todos los meses
    Ui::comboAgregar(cbPeriodo_, "Todo el historial");
    if (previo.empty() && !periodos_.empty() && false) {
        indiceSeleccion = 0;
    }

    Ui::comboSeleccionar(cbPeriodo_, indiceSeleccion);
    cargandoPeriodos_ = false;
}

std::string PanelTab::periodoSeleccionado() const {
    if (!cbPeriodo_) return "";
    const int sel = Ui::comboSeleccion(cbPeriodo_);
    if (sel >= 0 && static_cast<size_t>(sel) < periodos_.size()) {
        return periodos_[static_cast<size_t>(sel)];
    }
    return "";
}

void PanelTab::llenarCategoriasMovimiento() {
    const int tipoIdx = Ui::comboSeleccion(cbTipoMov_);
    Ui::comboLimpiar(cbCatMov_);
    if (tipoIdx == 2) {
        Ui::comboAgregar(cbCatMov_, "USDT (Binance)");
        Ui::comboAgregar(cbCatMov_, "USD en Físico");
        Ui::comboSeleccionar(cbCatMov_, 0);
        return;
    }
    const std::vector<std::string> cats =
        (tipoIdx == 1) ? CajaService::categoriasIngreso() : CajaService::categoriasEgreso();
    for (const std::string& cat : cats) {
        Ui::comboAgregar(cbCatMov_, cat);
    }
    if (!cats.empty()) Ui::comboSeleccionar(cbCatMov_, 0);
}

void PanelTab::ajustarModoFormulario() {
    const int tipoIdx = Ui::comboSeleccion(cbTipoMov_);
    const bool esDivisa = (tipoIdx == 2);

    Ui::ponerTexto(lblCatMov_, esDivisa ? "Destino:" : "Categoría:");
    Ui::ponerTexto(lblMontoMov_, esDivisa ? "USD ($):" : "Monto:");
    Ui::ponerTexto(lblDescMov_, esDivisa ? "Detalle:" : "Concepto:");
    Ui::pista(edDescMov_, esDivisa ? "Se genera automáticamente: Se compraron $XX a tasa YY Bs/$"
                                   : "Ej. Compra de repuestos, servicio, electricidad...");

    ShowWindow(cbMonedaMov_, esDivisa ? SW_HIDE : SW_SHOW);
    ShowWindow(lblTasaCompra_, esDivisa ? SW_SHOW : SW_HIDE);
    ShowWindow(edTasaCompra_, esDivisa ? SW_SHOW : SW_HIDE);
    ShowWindow(lblBsCompra_, esDivisa ? SW_SHOW : SW_HIDE);
    ShowWindow(edBsCompra_, esDivisa ? SW_SHOW : SW_HIDE);

    if (esDivisa && movimientoEditando_ == 0) {
        if (Util::vacio(Ui::textoDe(edBsCompra_)) && resumen_.bsDisponibles > 0.0) {
            calculandoDivisa_ = true;
            Ui::ponerTexto(edBsCompra_, Ui::numeroCorto(resumen_.bsDisponibles, 2));
            calculandoDivisa_ = false;
        }
        actualizarConceptoAutomaticoDivisa();
    }
}

void PanelTab::actualizarConceptoAutomaticoDivisa() {
    if (Ui::comboSeleccion(cbTipoMov_) != 2 || calculandoDivisa_) return;
    double usd = 0.0;
    double tasaC = 0.0;
    const bool okUsd = Ui::leerNumero(Ui::textoDe(edMontoMov_), usd) && usd > 0.0;
    const bool okTasa = Ui::leerNumero(Ui::textoDe(edTasaCompra_), tasaC) && tasaC > 0.0;
    if (!okUsd || !okTasa) return;

    const std::string destTexto = Util::recortar(Ui::textoDe(cbCatMov_));
    const bool esUsdt = (destTexto.find("USDT") != std::string::npos || destTexto.find("Binance") != std::string::npos);
    const std::string destLabel = esUsdt ? "USDT (Binance)" : "USD en Físico";
    const double bsGastados = Util::redondear(usd * tasaC);

    const std::string autoTxt = "Se compraron $" + Util::formato(Util::redondear(usd), 2) + " en " + destLabel +
                                " a tasa " + Util::formato(Util::redondear(tasaC), 2) + " " + simbolo_ + "/$ (" +
                                Util::formato(bsGastados, 2) + " " + simbolo_ + ")";
    calculandoDivisa_ = true;
    Ui::ponerTexto(edDescMov_, autoTxt);
    calculandoDivisa_ = false;
}

void PanelTab::recalcularConversionDesdeUsdOTasa() {
    if (Ui::comboSeleccion(cbTipoMov_) != 2 || calculandoDivisa_) return;
    double usd = 0.0;
    double tasaC = 0.0;
    double bs = 0.0;
    const bool okUsd = Ui::leerNumero(Ui::textoDe(edMontoMov_), usd) && usd > 0.0;
    const bool okTasa = Ui::leerNumero(Ui::textoDe(edTasaCompra_), tasaC) && tasaC > 0.0;
    const bool okBs = Ui::leerNumero(Ui::textoDe(edBsCompra_), bs) && bs > 0.0;

    calculandoDivisa_ = true;
    if (okUsd && okTasa) {
        Ui::ponerTexto(edBsCompra_, Ui::numeroCorto(Util::redondear(usd * tasaC), 2));
    } else if (!okUsd && okBs && okTasa) {
        Ui::ponerTexto(edMontoMov_, Ui::numeroCorto(Util::redondear(bs / tasaC), 2));
    }
    calculandoDivisa_ = false;
    actualizarConceptoAutomaticoDivisa();
}

void PanelTab::recalcularConversionDesdeBs() {
    if (Ui::comboSeleccion(cbTipoMov_) != 2 || calculandoDivisa_) return;
    double bs = 0.0;
    double tasaC = 0.0;
    double usd = 0.0;
    const bool okBs = Ui::leerNumero(Ui::textoDe(edBsCompra_), bs) && bs > 0.0;
    const bool okTasa = Ui::leerNumero(Ui::textoDe(edTasaCompra_), tasaC) && tasaC > 0.0;
    const bool okUsd = Ui::leerNumero(Ui::textoDe(edMontoMov_), usd) && usd > 0.0;

    calculandoDivisa_ = true;
    if (okBs && okTasa) {
        Ui::ponerTexto(edMontoMov_, Ui::numeroCorto(Util::redondear(bs / tasaC), 2));
    } else if (okBs && okUsd && !okTasa) {
        Ui::ponerTexto(edTasaCompra_, Ui::numeroCorto(Util::redondear(bs / usd), 2));
    }
    calculandoDivisa_ = false;
    actualizarConceptoAutomaticoDivisa();
}

void PanelTab::alRedimensionar(int ancho, int alto) {
    anchoActual_ = ancho;
    altoActual_ = alto;
    const int m = Ui::px(16);
    const int espacio = Ui::px(12);

    // Barra superior: Selector de Mes + Tasa de cambio rapida + Actualizar
    xControlesTop_ = std::max(m + Ui::px(210), ancho - m - Ui::px(625));
    Ui::mover(lblPeriodo_, xControlesTop_, m + Ui::px(5), Ui::px(36), Ui::px(20));
    Ui::moverCombo(cbPeriodo_, xControlesTop_ + Ui::px(38), m + Ui::px(1), Ui::px(165));

    const int xTasa = xControlesTop_ + Ui::px(214);
    Ui::mover(lblTasa_, xTasa, m + Ui::px(5), Ui::px(118), Ui::px(20));
    Ui::mover(edTasa_, xTasa + Ui::px(120), m + Ui::px(1), Ui::px(76), Ui::px(26));
    Ui::mover(btnTasa_, xTasa + Ui::px(202), m, Ui::px(102), Ui::px(28));
    Ui::mover(btnActualizar_, ancho - m - Ui::px(98), m, Ui::px(98), Ui::px(28));

    // 4 Tarjetas principales de KPI
    const int yTarjetas = m + Ui::px(38);
    const int altoTarjeta = Ui::px(90);
    const int anchoTarjeta = (ancho - 2 * m - 3 * espacio) / 4;
    for (int i = 0; i < 4; ++i) {
        const int x = m + i * (anchoTarjeta + espacio);
        tarjetas_[i] = {x, yTarjetas, (i == 3 ? ancho - m : x + anchoTarjeta), yTarjetas + altoTarjeta};
    }

    // Division inferior: Izquierda (Movimientos + Formulario Caja), Derecha (Ganancia/Reposicion + Alertas Stock)
    const int yCuerpo = yTarjetas + altoTarjeta + espacio;
    const bool esDivisa = cbTipoMov_ && (Ui::comboSeleccion(cbTipoMov_) == 2);
    const int altoForm = Ui::px(esDivisa ? 156 : 124);
    const int yForm = alto - m - altoForm;

    const int anchoIzq = (ancho - 2 * m - espacio) * 63 / 100;
    const int xDer = m + anchoIzq + espacio;
    const int anchoDer = ancho - xDer - m;

    const int altoGanancia = Ui::px(166);
    cardMovimientos_ = {m, yCuerpo, m + anchoIzq, yForm - espacio};
    cardFormulario_ = {m, yForm, m + anchoIzq, alto - m};
    cardGanancia_ = {xDer, yCuerpo, xDer + anchoDer, yCuerpo + altoGanancia};
    cardBobinas_ = {xDer, cardGanancia_.bottom + espacio, xDer + anchoDer, alto - m};

    // Controles dentro de cardMovimientos_ (barra de filtro y exportacion bajo el titulo)
    const int pad = Ui::px(12);
    const int yBarraMov = cardMovimientos_.top + Ui::px(42);
    Ui::mover(lblFiltroMov_, cardMovimientos_.left + pad, yBarraMov + Ui::px(4), Ui::px(28), Ui::px(20));
    Ui::moverCombo(cbFiltroMov_, cardMovimientos_.left + pad + Ui::px(30), yBarraMov, Ui::px(205));

    const int wExport = Ui::px(136);
    const int wInforme = Ui::px(132);
    Ui::mover(btnExportarCsv_, cardMovimientos_.right - pad - wExport, yBarraMov - Ui::px(1),
              wExport, Ui::px(26));
    Ui::mover(btnInformeHtml_, cardMovimientos_.right - pad - wExport - Ui::px(6) - wInforme,
              yBarraMov - Ui::px(1), wInforme, Ui::px(26));

    const int yTablaMov = cardMovimientos_.top + Ui::px(74);
    const int altoTablaMov = std::max(Ui::px(60), static_cast<int>(cardMovimientos_.bottom - pad - yTablaMov));
    Ui::mover(listaMovimientos_, cardMovimientos_.left + pad, yTablaMov, anchoIzq - 2 * pad, altoTablaMov);
    Ui::listaAjustarColumna(listaMovimientos_, 3);

    // Controles dentro de cardBobinas_
    const int yTablaBob = cardBobinas_.top + Ui::px(42);
    const int altoTablaBob = std::max(Ui::px(60), static_cast<int>(cardBobinas_.bottom - pad - yTablaBob));
    Ui::mover(listaBobinas_, cardBobinas_.left + pad, yTablaBob, anchoDer - 2 * pad, altoTablaBob);
    Ui::listaAjustarColumna(listaBobinas_, 2);

    // Controles dentro de cardFormulario_ (responsivo sin desbordes)
    const int xF = cardFormulario_.left + pad;
    const int wF = anchoIzq - 2 * pad;
    const int yF1 = cardFormulario_.top + Ui::px(44);
    int yFinal = yF1 + Ui::px(34);

    if (esDivisa) {
        const int wLblTipo = Ui::px(56);
        const int wLblCat = Ui::px(52);
        const int flex1 = std::max(Ui::px(160), wF - wLblTipo - wLblCat - Ui::px(16));
        const int wCbTipo = flex1 * 56 / 100;
        const int wCbCat = flex1 - wCbTipo;

        int cx = xF;
        Ui::mover(lblTipoMov_, cx, yF1 + Ui::px(4), wLblTipo, Ui::px(20));
        cx += wLblTipo + Ui::px(2);
        Ui::moverCombo(cbTipoMov_, cx, yF1, wCbTipo);
        cx += wCbTipo + Ui::px(10);
        Ui::mover(lblCatMov_, cx, yF1 + Ui::px(4), wLblCat, Ui::px(20));
        cx += wLblCat + Ui::px(2);
        Ui::moverCombo(cbCatMov_, cx, yF1, wCbCat);

        const int yF2Div = yF1 + Ui::px(32);
        const int wLblUsd = Ui::px(50);
        const int wLblTc = Ui::px(44);
        const int wLblBs = Ui::px(30);
        const int flex2 = std::max(Ui::px(180), wF - wLblUsd - wLblTc - wLblBs - Ui::px(24));
        const int wCampoDiv = flex2 / 3;

        cx = xF;
        Ui::mover(lblMontoMov_, cx, yF2Div + Ui::px(4), wLblUsd, Ui::px(20));
        cx += wLblUsd + Ui::px(2);
        Ui::mover(edMontoMov_, cx, yF2Div, wCampoDiv, Ui::px(26));
        cx += wCampoDiv + Ui::px(10);
        Ui::mover(lblTasaCompra_, cx, yF2Div + Ui::px(4), wLblTc, Ui::px(20));
        cx += wLblTc + Ui::px(2);
        Ui::mover(edTasaCompra_, cx, yF2Div, wCampoDiv, Ui::px(26));
        cx += wCampoDiv + Ui::px(10);
        Ui::mover(lblBsCompra_, cx, yF2Div + Ui::px(4), wLblBs, Ui::px(20));
        cx += wLblBs + Ui::px(2);
        Ui::mover(edBsCompra_, cx, yF2Div, std::max(Ui::px(60), xF + wF - cx), Ui::px(26));

        yFinal = yF2Div + Ui::px(34);
    } else {
        const int wLblTipo = Ui::px(50);
        const int wLblCat = Ui::px(52);
        const int wLblMonto = Ui::px(38);
        const int wEdMonto = Ui::px(62);
        const int wMoneda = Ui::px(78);
        const int gaps = Ui::px(26);
        const int flex = std::max(Ui::px(160), wF - wLblTipo - wLblCat - wLblMonto - wEdMonto - wMoneda - gaps);
        const int wCbTipo = flex * 56 / 100;
        const int wCbCat = flex - wCbTipo;

        int cx = xF;
        Ui::mover(lblTipoMov_, cx, yF1 + Ui::px(4), wLblTipo, Ui::px(20));
        cx += wLblTipo + Ui::px(2);
        Ui::moverCombo(cbTipoMov_, cx, yF1, wCbTipo);
        cx += wCbTipo + Ui::px(8);
        Ui::mover(lblCatMov_, cx, yF1 + Ui::px(4), wLblCat, Ui::px(20));
        cx += wLblCat + Ui::px(2);
        Ui::moverCombo(cbCatMov_, cx, yF1, wCbCat);
        cx += wCbCat + Ui::px(8);
        Ui::mover(lblMontoMov_, cx, yF1 + Ui::px(4), wLblMonto, Ui::px(20));
        cx += wLblMonto + Ui::px(2);
        Ui::mover(edMontoMov_, cx, yF1, wEdMonto, Ui::px(26));
        cx += wEdMonto + Ui::px(6);
        Ui::moverCombo(cbMonedaMov_, cx, yF1, std::max(Ui::px(74), xF + wF - cx));
    }

    Ui::mover(lblDescMov_, xF, yFinal + Ui::px(4), Ui::px(56), Ui::px(20));
    const int wBotones = Ui::px(248);
    Ui::mover(edDescMov_, xF + Ui::px(58), yFinal, std::max(Ui::px(80), wF - Ui::px(58) - wBotones - Ui::px(8)), Ui::px(26));
    Ui::mover(btnRegistrarMov_, xF + wF - wBotones, yFinal - Ui::px(1), Ui::px(140), Ui::px(28));
    Ui::mover(btnEliminarMov_, xF + wF - Ui::px(100), yFinal - Ui::px(1), Ui::px(100), Ui::px(28));

    InvalidateRect(hwnd_, nullptr, FALSE);
}

void PanelTab::alComando(int id, int codigo, HWND origen) {
    (void)origen;
    switch (id) {
        case ID_ACTUALIZAR:
            if (codigo == BN_CLICKED) Ui::ejecutarSeguro(hwnd_, [this] { actualizar(); });
            break;
        case ID_CB_PERIODO:
            if (codigo == CBN_SELCHANGE && !cargandoPeriodos_) {
                Ui::ejecutarSeguro(hwnd_, [this] { actualizar(); });
            }
            break;
        case ID_BTN_TASA:
            if (codigo == BN_CLICKED) guardarTasa();
            break;
        case ID_TIPO_MOV:
            if (codigo == CBN_SELCHANGE && !cargandoMov_) {
                // Cambiar el tipo de operacion SIEMPRE inicia un registro nuevo: asi nunca se
                // sobrescribe por accidente un movimiento que estaba seleccionado en la tabla.
                if (movimientoEditando_ > 0) limpiarFormularioMovimiento();
                llenarCategoriasMovimiento();
                ajustarModoFormulario();
                if (anchoActual_ > 0 && altoActual_ > 0) alRedimensionar(anchoActual_, altoActual_);
                InvalidateRect(hwnd_, nullptr, FALSE);
            }
            break;
        case ID_CAT_MOV:
            if ((codigo == CBN_SELCHANGE || codigo == CBN_EDITCHANGE) && !cargandoMov_) {
                actualizarConceptoAutomaticoDivisa();
            }
            break;
        case ID_MONTO_MOV:
        case ID_ED_TASA_COMPRA:
            if (codigo == EN_CHANGE && !cargandoMov_ && !calculandoDivisa_) {
                recalcularConversionDesdeUsdOTasa();
            }
            break;
        case ID_ED_BS_COMPRA:
            if (codigo == EN_CHANGE && !cargandoMov_ && !calculandoDivisa_) {
                recalcularConversionDesdeBs();
            }
            break;
        case ID_FILTRO_MOV:
            if (codigo == CBN_SELCHANGE) Ui::ejecutarSeguro(hwnd_, [this] { recargarMovimientos(); });
            break;
        case ID_BTN_INFORME_HTML:
            if (codigo == BN_CLICKED) exportarInformeHtml();
            break;
        case ID_BTN_EXPORTAR_CSV:
            if (codigo == BN_CLICKED) exportarCajaCsv();
            break;
        case ID_BTN_REGISTRAR_MOV:
            if (codigo == BN_CLICKED) registrarMovimiento();
            break;
        case ID_BTN_ELIMINAR_MOV:
            if (codigo == BN_CLICKED) eliminarMovimientoSeleccionado();
            break;
    }
}

LRESULT PanelTab::alNotificar(NMHDR* aviso) {
    if (aviso->idFrom == static_cast<UINT_PTR>(ID_LISTA_MOVIMIENTOS)) {
        if (aviso->code == static_cast<UINT>(NM_CUSTOMDRAW)) {
            NMLVCUSTOMDRAW* cd = reinterpret_cast<NMLVCUSTOMDRAW*>(aviso);
            if (cd->nmcd.dwDrawStage == CDDS_PREPAINT) return CDRF_NOTIFYITEMDRAW;
            if (cd->nmcd.dwDrawStage == CDDS_ITEMPREPAINT) {
                const size_t fila = static_cast<size_t>(cd->nmcd.dwItemSpec);
                cd->clrTextBk = (fila % 2 == 1) ? Ui::Color::FilaAlterna : Ui::Color::FondoCampo;
                if (fila < movimientos_.size()) {
                    if (CajaService::esCompraDivisa(movimientos_[fila].categoria)) {
                        cd->clrText = Ui::Color::Alerta;
                    } else if (movimientos_[fila].tipo == TipoMovimiento::Ingreso) {
                        cd->clrText = Ui::Color::ExitoHover;
                    } else {
                        cd->clrText = Ui::Color::PeligroHover;
                    }
                }
                return CDRF_NEWFONT;
            }
        }
        if (aviso->code == static_cast<UINT>(LVN_ITEMCHANGED) && !cargandoMov_) {
            NMLISTVIEW* lv = reinterpret_cast<NMLISTVIEW*>(aviso);
            if (lv->uChanged & LVIF_STATE) {
                if (lv->uNewState & LVIS_SELECTED) {
                    seleccionarMovimiento(lv->iItem);
                } else if (Ui::listaSeleccion(listaMovimientos_) < 0 && movimientoEditando_ > 0) {
                    limpiarFormularioMovimiento();
                }
            }
        }
        return 0;
    }
    if (aviso->idFrom == static_cast<UINT_PTR>(ID_LISTA_BOBINAS) &&
        aviso->code == static_cast<UINT>(NM_CUSTOMDRAW)) {
        NMLVCUSTOMDRAW* cd = reinterpret_cast<NMLVCUSTOMDRAW*>(aviso);
        if (cd->nmcd.dwDrawStage == CDDS_PREPAINT) return CDRF_NOTIFYITEMDRAW;
        if (cd->nmcd.dwDrawStage == CDDS_ITEMPREPAINT) {
            cd->clrText = Ui::Color::PeligroHover;
            cd->clrTextBk = Ui::Color::PeligroFondo;
            return CDRF_NEWFONT;
        }
    }
    return 0;
}

void PanelTab::seleccionarMovimiento(int fila) {
    if (fila < 0 || static_cast<size_t>(fila) >= movimientos_.size()) return;
    cargandoMov_ = true;
    const MovimientoCaja& m = movimientos_[static_cast<size_t>(fila)];
    movimientoEditando_ = m.id;
    if (CajaService::esCompraDivisa(m.categoria)) {
        Ui::comboSeleccionar(cbTipoMov_, 2);
        llenarCategoriasMovimiento();
        Ui::comboSeleccionar(cbCatMov_, m.categoria == "Compra USDT (Binance)" ? 0 : 1);
        ajustarModoFormulario();
        calculandoDivisa_ = true;
        Ui::ponerTexto(edMontoMov_, Ui::numeroCorto(m.montoUsd, 2));
        Ui::ponerTexto(edTasaCompra_, Ui::numeroCorto(m.tasaCambio, 2));
        Ui::ponerTexto(edBsCompra_, Ui::numeroCorto(m.montoLocal, 2));
        Ui::ponerTexto(edDescMov_, m.concepto);
        calculandoDivisa_ = false;
    } else {
        Ui::comboSeleccionar(cbTipoMov_, m.tipo == TipoMovimiento::Ingreso ? 1 : 0);
        llenarCategoriasMovimiento();
        ajustarModoFormulario();
        Ui::ponerTexto(cbCatMov_, m.categoria);
        Ui::comboSeleccionar(cbMonedaMov_, 0);
        Ui::ponerTexto(edMontoMov_, Ui::numeroCorto(m.montoUsd, 2));
        Ui::ponerTexto(edDescMov_, m.concepto);
    }
    SetWindowTextW(btnRegistrarMov_, L"Guardar cambios");
    if (anchoActual_ > 0 && altoActual_ > 0) alRedimensionar(anchoActual_, altoActual_);
    InvalidateRect(btnRegistrarMov_, nullptr, FALSE);
    InvalidateRect(hwnd_, nullptr, FALSE);
    cargandoMov_ = false;
}

void PanelTab::limpiarFormularioMovimiento() {
    cargandoMov_ = true;
    calculandoDivisa_ = true;
    movimientoEditando_ = 0;
    Ui::listaDeseleccionar(listaMovimientos_);
    Ui::ponerTexto(edDescMov_, std::string());
    Ui::ponerTexto(edMontoMov_, std::string());
    Ui::ponerTexto(edTasaCompra_, std::string());
    Ui::ponerTexto(edBsCompra_, std::string());
    SetWindowTextW(btnRegistrarMov_, L"+ Registrar en Caja");
    calculandoDivisa_ = false;
    ajustarModoFormulario();
    if (anchoActual_ > 0 && altoActual_ > 0) alRedimensionar(anchoActual_, altoActual_);
    InvalidateRect(btnRegistrarMov_, nullptr, FALSE);
    InvalidateRect(hwnd_, nullptr, FALSE);
    cargandoMov_ = false;
}

void PanelTab::recargarMovimientos() {
    std::string tipoFiltro;
    const int sel = Ui::comboSeleccion(cbFiltroMov_);
    if (sel == 1 || sel == 3) tipoFiltro = TipoMovimiento::Ingreso;
    else if (sel == 2) tipoFiltro = TipoMovimiento::Egreso;

    const std::string per = periodoSeleccionado();
    const std::string desde = per.empty() ? "" : resumen_.desde;
    const std::string hasta = per.empty() ? "" : resumen_.hasta;

    cargandoMov_ = true;
    std::vector<MovimientoCaja> crudos = srv_.caja.listar(desde, hasta, tipoFiltro, "");
    movimientos_.clear();
    for (const MovimientoCaja& m : crudos) {
        const bool esDivisa = CajaService::esCompraDivisa(m.categoria);
        if (sel == 1 && esDivisa) continue;
        if (sel == 3 && !esDivisa) continue;
        movimientos_.push_back(m);
    }

    Ui::listaLimpiar(listaMovimientos_);
    for (const MovimientoCaja& m : movimientos_) {
        const bool esDivisa = CajaService::esCompraDivisa(m.categoria);
        const std::string etiquetaTipo = esDivisa ? "Cambio $" : m.tipo;
        const std::string signoUsd = (m.tipo == TipoMovimiento::Egreso ? "-" : "+");
        const std::string montoUsdStr = signoUsd + Ui::usd(m.montoUsd);
        const double localVal = m.montoLocal > 0 ? m.montoLocal : Util::redondear(m.montoUsd * tasa_);
        const std::string signoLocal = (m.tipo == TipoMovimiento::Egreso || esDivisa) ? "-" : "+";
        const std::string montoLocalStr = signoLocal + Ui::local(localVal, simbolo_);
        Ui::listaAgregar(listaMovimientos_,
                         {Ui::soloFecha(m.fecha), etiquetaTipo, m.categoria, m.concepto, montoUsdStr, montoLocalStr},
                         static_cast<LPARAM>(m.id));
    }
    cargandoMov_ = false;
    limpiarFormularioMovimiento();
}

void PanelTab::actualizar() {
    const Configuracion cfg = srv_.config.cargar();
    simbolo_ = cfg.monedaLocal;
    tasa_ = cfg.tasaCambio;

    const std::string per = periodoSeleccionado();
    if (!per.empty()) {
        resumen_ = srv_.caja.resumenMes(per);
    } else {
        resumen_ = srv_.caja.resumenRango("2000-01-01", "2099-12-31");
        resumen_.periodo = "Histórico total";
    }

    Ui::ponerTexto(edTasa_, Ui::numeroCorto(tasa_, 2));

    ordenesPendientes_ = static_cast<int>(srv_.ordenes.listar(EstadoOrden::Cotizado, 0, "").size());
    const std::vector<Filamento> todasBobinas = srv_.inventario.listarFilamentos("", true, false);
    valorInventarioUsd_ = 0.0;
    for (const Filamento& f : todasBobinas) {
        valorInventarioUsd_ += f.valorRestanteUsd();
    }

    const std::vector<Filamento> criticas = srv_.inventario.listarCriticos();
    bobinasCriticas_ = static_cast<int>(criticas.size());

    Ui::listaLimpiar(listaBobinas_);
    for (const Filamento& f : criticas) {
        Ui::listaAgregar(listaBobinas_, {f.nombreCompleto(), Ui::gramos(f.pesoActualG), f.estadoStock()},
                         static_cast<LPARAM>(f.id));
    }

    recargarMovimientos();
    InvalidateRect(hwnd_, nullptr, FALSE);
}

void PanelTab::guardarTasa() {
    Ui::ejecutarSeguro(hwnd_, [this] {
        const double nuevaTasa = Ui::numeroNoNegativo(edTasa_, "Tasa de cambio", 1.0);
        if (nuevaTasa <= 0) throw NegocioException("La tasa de cambio debe ser mayor que cero.");
        srv_.config.setTasaCambio(nuevaTasa);
        actualizar();
        if (alCambiarConfig_) alCambiarConfig_();
        Ui::info(hwnd_, "Tasa de cambio actualizada correctamente.");
    });
}

void PanelTab::registrarMovimiento() {
    Ui::ejecutarSeguro(hwnd_, [this] {
        const int tipoIdx = Ui::comboSeleccion(cbTipoMov_);
        if (tipoIdx == 2) {
            const std::string destino = Util::recortar(Ui::textoDe(cbCatMov_));
            double tasaCompra = Ui::numeroNoNegativo(edTasaCompra_, "Tasa de compra (Bs/$)", 0.0);
            double usdComprado = Ui::numeroNoNegativo(edMontoMov_, "Dólares comprados ($)", 0.0);
            const double bsGastados = Ui::numeroNoNegativo(edBsCompra_, "Bolívares (Bs)", 0.0);

            if (usdComprado <= 0.0 && bsGastados > 0.0 && tasaCompra > 0.0) {
                usdComprado = Util::redondear(bsGastados / tasaCompra);
            } else if (tasaCompra <= 0.0 && bsGastados > 0.0 && usdComprado > 0.0) {
                tasaCompra = Util::redondear(bsGastados / usdComprado);
            }
            if (usdComprado <= 0.0) {
                throw NegocioException("Indica cuántos dólares ($) se compraron o cuántos bolívares (Bs) se convirtieron.");
            }
            if (tasaCompra <= 0.0) {
                throw NegocioException("Indica la tasa a la que se compraron los dólares (Bs/$).");
            }

            const bool esUsdt = (destino.find("USDT") != std::string::npos || destino.find("Binance") != std::string::npos);
            const std::string categoria = esUsdt ? "Compra USDT (Binance)" : "Compra USD Físico";
            const std::string destLabel = esUsdt ? "USDT (Binance)" : "USD en Físico";
            const double montoLocal = Util::redondear(usdComprado * tasaCompra);

            std::string concepto = Util::recortar(Ui::textoDe(edDescMov_));
            if (concepto.empty() || concepto.find("Se compraron $") == 0) {
                concepto = "Se compraron $" + Util::formato(Util::redondear(usdComprado), 2) + " en " + destLabel +
                           " a tasa " + Util::formato(Util::redondear(tasaCompra), 2) + " " + simbolo_ + "/$ (" +
                           Util::formato(montoLocal, 2) + " " + simbolo_ + ")";
            }

            if (movimientoEditando_ > 0) {
                MovimientoCaja editado;
                editado.id = movimientoEditando_;
                editado.tipo = TipoMovimiento::Ingreso;
                editado.categoria = categoria;
                editado.concepto = concepto;
                editado.montoUsd = Util::redondear(usdComprado);
                editado.tasaCambio = Util::redondear(tasaCompra);
                editado.montoLocal = montoLocal;
                srv_.caja.actualizar(editado);
            } else {
                srv_.caja.registrarCompraDivisa(destino, usdComprado, tasaCompra);
            }
            limpiarFormularioMovimiento();
            actualizar();
            return;
        }

        const bool esIngreso = (tipoIdx == 1);
        std::string categoria = Util::recortar(Ui::textoDe(cbCatMov_));
        if (categoria.empty()) categoria = "General";

        const std::string concepto = Util::recortar(Ui::textoDe(edDescMov_));
        if (concepto.empty()) throw NegocioException("Indica el concepto o descripción del movimiento.");
        const double monto = Ui::numeroNoNegativo(edMontoMov_, "Monto", 0.0);
        if (monto <= 0) throw NegocioException("El monto debe ser mayor que cero.");

        const Moneda moneda = (Ui::comboSeleccion(cbMonedaMov_) == 1) ? Moneda::Local : Moneda::USD;
        if (movimientoEditando_ > 0) {
            const std::optional<MovimientoCaja> orig = srv_.caja.obtener(movimientoEditando_);
            MovimientoCaja editado;
            editado.id = movimientoEditando_;
            editado.tipo = esIngreso ? TipoMovimiento::Ingreso : TipoMovimiento::Egreso;
            editado.categoria = categoria;
            editado.concepto = concepto;
            editado.tasaCambio = (orig && orig->tasaCambio > 0.0) ? orig->tasaCambio : (tasa_ > 0 ? tasa_ : 1.0);
            if (moneda == Moneda::Local) {
                editado.montoLocal = Util::redondear(monto);
                editado.montoUsd = Util::redondear(monto / editado.tasaCambio);
            } else {
                editado.montoUsd = Util::redondear(monto);
                if (orig && std::fabs(editado.montoUsd - orig->montoUsd) < 0.005 && orig->montoLocal > 0.0) {
                    editado.montoLocal = orig->montoLocal;
                } else {
                    editado.montoLocal = Util::redondear(monto * editado.tasaCambio);
                }
            }
            srv_.caja.actualizar(editado);
        } else {
            if (esIngreso) {
                srv_.caja.registrarIngreso(categoria, concepto, monto, moneda);
            } else {
                srv_.caja.registrarEgreso(categoria, concepto, monto, moneda);
            }
        }

        limpiarFormularioMovimiento();
        actualizar();
    });
}

void PanelTab::eliminarMovimientoSeleccionado() {
    const int fila = Ui::listaSeleccion(listaMovimientos_);
    if (fila < 0 || static_cast<size_t>(fila) >= movimientos_.size()) {
        Ui::aviso(hwnd_, "Selecciona primero un movimiento de la tabla para eliminarlo.");
        return;
    }
    const MovimientoCaja& mov = movimientos_[static_cast<size_t>(fila)];
    if (!Ui::confirmar(hwnd_, "¿Eliminar el movimiento \"" + mov.concepto + "\" por " + Ui::usd(mov.montoUsd) + "?")) {
        return;
    }
    Ui::ejecutarSeguro(hwnd_, [this, id = mov.id] {
        srv_.caja.eliminar(id);
        limpiarFormularioMovimiento();
        actualizar();
    });
}

void PanelTab::exportarCajaCsv() {
    Ui::ejecutarSeguro(hwnd_, [this] {
        const std::string per = periodoSeleccionado();
        const std::string sufijo = per.empty() ? "Historico" : per;
        const std::wstring ruta = Ui::carpetaExportaciones() + L"\\Libro_Caja_" + Ui::w(sufijo) + L".csv";

        FILE* f = _wfopen(ruta.c_str(), L"wb");
        if (!f) throw NegocioException("No se pudo crear el archivo CSV en la carpeta exports.");

        // UTF-8 BOM para que Microsoft Excel reconozca acentos automaticamente
        const unsigned char bom[3] = {0xEF, 0xBB, 0xBF};
        std::fwrite(bom, 1, 3, f);

        std::string contenido = "sep=;\r\n";
        contenido += "ID;Fecha;Tipo;Categoría;Concepto;Monto USD;Tasa Cambio;Monto " + simbolo_ + "\r\n";

        for (const MovimientoCaja& m : movimientos_) {
            const bool esDivisa = CajaService::esCompraDivisa(m.categoria);
            const double signoUsd = (m.tipo == TipoMovimiento::Egreso) ? -1.0 : 1.0;
            const double signoLoc = (m.tipo == TipoMovimiento::Egreso || esDivisa) ? -1.0 : 1.0;
            const double usdVal = signoUsd * m.montoUsd;
            const double locVal = signoLoc * (m.montoLocal > 0 ? m.montoLocal : Util::redondear(m.montoUsd * tasa_));

            contenido += std::to_string(m.id) + ";" +
                         Util::celdaCsv(Ui::soloFecha(m.fecha)) + ";" +
                         Util::celdaCsv(esDivisa ? "Compra Divisa" : m.tipo) + ";" +
                         Util::celdaCsv(m.categoria) + ";" +
                         Util::celdaCsv(m.concepto) + ";" +
                         Util::formato(usdVal, 2) + ";" +
                         Util::formato(m.tasaCambio, 2) + ";" +
                         Util::formato(locVal, 2) + "\r\n";
        }

        contenido += "\r\n";
        contenido += ";;;RESUMEN DEL PERIODO;Ingresos Totales;" + Util::formato(resumen_.ingresosUsd, 2) + ";;" +
                     Util::formato(resumen_.ingresosLocal, 2) + "\r\n";
        contenido += ";;;RESUMEN DEL PERIODO;Salidas / Compras en Caja;-" + Util::formato(resumen_.egresosUsd, 2) + ";;-" +
                     Util::formato(resumen_.egresosLocal, 2) + "\r\n";
        contenido += ";;;RESUMEN DEL PERIODO;Divisas Compradas (USDT / USD Físico);" +
                     Util::formato(resumen_.divisasCompradasUsd, 2) + ";;-" +
                     Util::formato(resumen_.bsConvertidos, 2) + "\r\n";
        contenido += ";;;RESUMEN DEL PERIODO;Bolívares Disponibles por Convertir;;;" +
                     Util::formato(resumen_.bsDisponibles, 2) + "\r\n";
        const double costeProduccionGastos = std::max(0.0, Util::redondear(resumen_.costoTallerUsd - resumen_.perdidaMermaUsd));
        contenido += ";;;RESUMEN DEL PERIODO;Coste Producción y Gastos;-" + Util::formato(costeProduccionGastos, 2) + ";;-" +
                     Util::formato(Util::redondear(costeProduccionGastos * tasa_), 2) + "\r\n";
        contenido += ";;;RESUMEN DEL PERIODO;Pérdida por Merma (" + Util::formato(resumen_.mermaGramos, 1) + " g);-" +
                     Util::formato(resumen_.perdidaMermaUsd, 2) + ";;-" +
                     Util::formato(resumen_.perdidaMermaLocal, 2) + "\r\n";
        contenido += ";;;RESUMEN DEL PERIODO;Diferencial Compra Divisas;-" + Util::formato(resumen_.diferencialCambiarioUsd, 2) + ";;\r\n";
        contenido += ";;;RESUMEN DEL PERIODO;Ganancia Neta Real;" + Util::formato(resumen_.gananciaRealTallerUsd, 2) + ";;" +
                     Util::formato(Util::redondear(resumen_.gananciaRealTallerUsd * tasa_), 2) + "\r\n";
        contenido += ";;;RESUMEN DEL PERIODO;Valor Real en Caja (USD);" + Util::formato(resumen_.valorRealCajaUsd, 2) + ";;" +
                     Util::formato(Util::redondear(resumen_.valorRealCajaUsd * tasa_), 2) + "\r\n";

        std::fwrite(contenido.data(), 1, contenido.size(), f);
        std::fclose(f);

        HINSTANCE res = ShellExecuteW(hwnd_, L"open", ruta.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
        if (reinterpret_cast<INT_PTR>(res) <= 32) {
            ShellExecuteW(hwnd_, L"open", Ui::carpetaExportaciones().c_str(), nullptr, nullptr, SW_SHOWNORMAL);
        }
    });
}

void PanelTab::exportarInformeHtml() {
    Ui::ejecutarSeguro(hwnd_, [this] {
        const Configuracion cfg = srv_.config.cargar();
        const std::string per = periodoSeleccionado();
        const ResumenCaja r = per.empty() ? srv_.caja.resumenRango("2000-01-01", "2099-12-31")
                                          : srv_.caja.resumenMes(per);
        const std::string etiquetaPeriodo = per.empty() ? "Histórico Total" : r.periodo;
        const std::string sufijo = per.empty() ? "Historico" : per;

        const std::vector<ResumenMaquina> maqs = srv_.maquinas.resumenes(true);
        const std::vector<Filamento> todasBobinas = srv_.inventario.listarFilamentos("", true, false);
        const std::vector<Filamento> criticas = srv_.inventario.listarCriticos();
        const std::vector<MermaFilamento> mermasPeriodo = srv_.inventario.listarMermas(r.desde, r.hasta, "", 0);
        const double costeProdGastos = std::max(0.0, Util::redondear(r.costoTallerUsd - r.perdidaMermaUsd));

        double valorInvUsd = 0.0;
        double kgTotales = 0.0;
        for (const Filamento& f : todasBobinas) {
            valorInvUsd += f.valorRestanteUsd();
            kgTotales += f.pesoActualG / 1000.0;
        }

        std::time_t ahora = std::time(nullptr);
        std::tm tmLocal = {};
        localtime_s(&tmLocal, &ahora);
        char fechaEmision[32] = "";
        std::snprintf(fechaEmision, sizeof(fechaEmision), "%04d-%02d-%02d %02d:%02d",
                      tmLocal.tm_year + 1900, tmLocal.tm_mon + 1, tmLocal.tm_mday,
                      tmLocal.tm_hour, tmLocal.tm_min);

        const double tasaRef = cfg.tasaCambio > 0.0 ? cfg.tasaCambio : 1.0;
        const std::string sim = cfg.monedaLocal.empty() ? std::string("Bs") : cfg.monedaLocal;
        const std::string nombreTaller = cfg.nombreTaller.empty() ? std::string("Acasia") : cfg.nombreTaller;
        const std::string logoTallerUri = Ui::archivoImagenADataUri(cfg.logoTallerRuta);

        std::string html = R"HTML(<!DOCTYPE html>
<html lang="es">
<head>
<meta charset="UTF-8">
<title>Informe Ejecutivo — )HTML" + Util::escaparHtml(nombreTaller) + R"HTML(</title>
<style>
  * { box-sizing: border-box; }
  body { font-family: 'Segoe UI', Arial, sans-serif; color: #1c1917; background: #f5f5f4; margin: 0; padding: 26px; }
  .acciones { text-align: center; margin-bottom: 18px; }
  .btn { background: #c45c4c; color: #fff; border: none; padding: 10px 22px; border-radius: 8px; font-weight: 600; cursor: pointer; font-size: 14px; }
  .hoja { max-width: 960px; margin: 0 auto; background: #fff; border-radius: 12px; padding: 34px 38px; box-shadow: 0 10px 30px rgba(0,0,0,0.08); }
  .cabecera { display: flex; justify-content: space-between; align-items: flex-start; border-bottom: 2px solid #e7e5e4; padding-bottom: 16px; margin-bottom: 22px; gap: 16px; }
  .cabecera-izq { display: flex; align-items: center; gap: 14px; }
  .logo-taller { max-width: 140px; max-height: 70px; width: auto; height: auto; object-fit: contain; border-radius: 6px; }
  h1 { margin: 0 0 4px 0; font-size: 24px; color: #181a24; }
  .sub { margin: 2px 0; color: #57534e; font-size: 13px; }
  .badge { display: inline-block; padding: 6px 12px; border-radius: 999px; font-size: 12px; font-weight: 700; background: #fef3c7; color: #92400e; }
  .grid4 { display: grid; grid-template-columns: repeat(4, 1fr); gap: 12px; margin-bottom: 20px; }
  .kpi { background: #fafaf9; border: 1px solid #e7e5e4; border-top: 3px solid #e07a68; border-radius: 8px; padding: 12px 14px; }
  .kpi.verde { border-top-color: #16a34a; }
  .kpi.rojo { border-top-color: #dc2626; }
  .kpi.azul { border-top-color: #2563eb; }
  .kpi .lbl { font-size: 11px; text-transform: uppercase; letter-spacing: .5px; color: #78716c; font-weight: 700; }
  .kpi .val { font-size: 20px; font-weight: 700; margin: 5px 0 3px 0; color: #1c1917; }
  .kpi .sec { font-size: 12px; color: #57534e; }
  h2 { font-size: 15px; margin: 22px 0 10px 0; color: #181a24; border-left: 4px solid #e07a68; padding-left: 10px; }
  .grid2 { display: grid; grid-template-columns: 1fr 1fr; gap: 16px; margin-bottom: 18px; }
  .caja-info { background: #fafaf9; border: 1px solid #e7e5e4; border-radius: 8px; padding: 14px 16px; }
  .fila { display: flex; justify-content: space-between; padding: 5px 0; font-size: 13px; border-bottom: 1px dashed #e7e5e4; }
  .fila:last-child { border-bottom: none; }
  .fila.total { font-weight: 700; font-size: 14px; color: #15803d; padding-top: 8px; }
  table { width: 100%; border-collapse: collapse; margin-top: 6px; font-size: 13px; }
  th { background: #f5f5f4; color: #44403c; text-align: left; padding: 8px 10px; border-bottom: 2px solid #d6d3d1; font-size: 11px; text-transform: uppercase; }
  td { padding: 8px 10px; border-bottom: 1px solid #e7e5e4; }
  .der { text-align: right; }
  .tag-ok { color: #15803d; font-weight: 600; }
  .tag-warn { color: #b45309; font-weight: 600; }
  .tag-crit { color: #dc2626; font-weight: 700; }
  .nota-pie { margin-top: 22px; font-size: 12px; color: #78716c; text-align: center; border-top: 1px solid #e7e5e4; padding-top: 12px; }
  @media print { body { background: #fff; padding: 0; } .hoja { box-shadow: none; padding: 12px; } .acciones { display: none; } }
</style>
</head>
<body>
<div class="acciones">
  <button class="btn" onclick="window.print()">Imprimir / Guardar Informe como PDF</button>
</div>
<div class="hoja">
  <div class="cabecera">
    <div class="cabecera-izq">)HTML" + (logoTallerUri.empty() ? std::string() : ("<img class=\"logo-taller\" src=\"" + logoTallerUri + "\" alt=\"Logo del taller\">")) + R"HTML(
      <div>
        <h1>)HTML" + Util::escaparHtml(nombreTaller) + R"HTML( — Informe Ejecutivo</h1>
        <p class="sub">Reporte Operativo, Financiero, Multimoneda y de Producción 3D</p>)HTML";

        if (!cfg.rifTaller.empty()) html += "<p class=\"sub\">RIF / NIT: " + Util::escaparHtml(cfg.rifTaller) + "</p>";
        html += R"HTML(
      </div>
    </div>
    <div style="text-align:right;">
      <span class="badge">PERIODO: )HTML" + Util::escaparHtml(etiquetaPeriodo) + R"HTML(</span>
      <p class="sub" style="margin-top:8px;">Emitido: )HTML" + Util::escaparHtml(fechaEmision) + R"HTML(</p>
      <p class="sub">Tasa BCV vigente: <strong>1 USD = )HTML" + Ui::numeroCorto(tasaRef, 2) + " " + Util::escaparHtml(sim) + R"HTML(</strong></p>
    </div>
  </div>

  <div class="grid4">
    <div class="kpi verde">
      <div class="lbl">Ingresos del Periodo</div>
      <div class="val">)HTML" + Util::escaparHtml(Ui::usd(r.ingresosUsd)) + R"HTML(</div>
      <div class="sec">)HTML" + Util::escaparHtml(Ui::local(r.ingresosLocal, sim)) + R"HTML( (Hist. BCV)</div>
    </div>
    <div class="kpi rojo">
      <div class="lbl">Salidas / Gastos</div>
      <div class="val">)HTML" + Util::escaparHtml(Ui::usd(r.egresosUsd)) + R"HTML(</div>
      <div class="sec">)HTML" + Util::escaparHtml(Ui::local(r.egresosLocal, sim)) + R"HTML(</div>
    </div>
    <div class="kpi azul">
      <div class="lbl">Divisas Adquiridas</div>
      <div class="val">)HTML" + Util::escaparHtml(Ui::usd(r.divisasCompradasUsd)) + R"HTML(</div>
      <div class="sec">USDT: )HTML" + Util::escaparHtml(Ui::usd(r.usdtCompradosUsd)) + " | Físico: " + Util::escaparHtml(Ui::usd(r.fisicoCompradosUsd)) + R"HTML(</div>
    </div>
    <div class="kpi">
      <div class="lbl">Bs por Convertir</div>
      <div class="val">)HTML" + Util::escaparHtml(Ui::local(r.bsDisponibles, sim)) + R"HTML(</div>
      <div class="sec">Convertidos: )HTML" + Util::escaparHtml(Ui::local(r.bsConvertidos, sim)) + R"HTML(</div>
    </div>
  </div>

  <div class="grid2">
    <div class="caja-info">
      <h2 style="margin-top:0;">Rentabilidad Real y Reposición</h2>
      <div class="fila"><span>Ingresos operativos del periodo</span><strong>)HTML" + Util::escaparHtml(Ui::usd(r.ingresosUsd)) + R"HTML(</strong></div>
      <div class="fila"><span>Salidas / compras registradas en caja</span><span>-)HTML" + Util::escaparHtml(Ui::usd(r.egresosUsd)) + R"HTML(</span></div>
      <div class="fila"><span>Coste producción y gastos (filamento + luz + desgaste)</span><span>-)HTML" + Util::escaparHtml(Ui::usd(costeProdGastos)) + R"HTML(</span></div>
      <div class="fila"><span>Pérdida por merma / fallos ()HTML" + Util::formato(r.mermaGramos, 1) + " g · " + std::to_string(r.numMermas) + R"HTML( reg.)</span><span>-)HTML" + Util::escaparHtml(Ui::usd(r.perdidaMermaUsd)) + R"HTML(</span></div>
      <div class="fila"><span>Diferencial por tasa en compra de divisas</span><span>-)HTML" + Util::escaparHtml(Ui::usd(r.diferencialCambiarioUsd)) + R"HTML(</span></div>
      <div class="fila total"><span>Ganancia neta que queda al taller</span><span>)HTML" + Util::escaparHtml(Ui::usd(r.gananciaRealTallerUsd)) +
            " (" + Util::escaparHtml(Ui::local(Util::redondear(r.gananciaRealTallerUsd * tasaRef), sim)) + R"HTML()</span></div>
    </div>
    <div class="caja-info">
      <h2 style="margin-top:0;">Patrimonio en Caja e Inventario</h2>
      <div class="fila"><span>Divisas resguardadas (USDT Binance + USD Físico)</span><strong>)HTML" + Util::escaparHtml(Ui::usd(r.divisasCompradasUsd)) + R"HTML(</strong></div>
      <div class="fila"><span>Bolívares netos en cuenta/efectivo</span><span>)HTML" + Util::escaparHtml(Ui::local(r.bsDisponibles, sim)) + R"HTML(</span></div>
      <div class="fila"><span>Valor real estimado en caja (USD)</span><strong>)HTML" + Util::escaparHtml(Ui::usd(r.valorRealCajaUsd)) + R"HTML(</strong></div>
      <div class="fila"><span>Filamento activo disponible</span><span>)HTML" + Util::formato(kgTotales, 2) + " kg (" + std::to_string(todasBobinas.size()) + R"HTML( bobinas)</span></div>
      <div class="fila total"><span>Capital invertido en stock 3D</span><span>)HTML" + Util::escaparHtml(Ui::usd(valorInvUsd)) + R"HTML(</span></div>
    </div>
  </div>

  <h2>Rendimiento del Parque de Máquinas 3D</h2>
  <table>
    <thead>
      <tr>
        <th>Máquina / Impresora</th>
        <th>Estado</th>
        <th class="der">Tarifa/h</th>
        <th class="der">Órdenes Entreg.</th>
        <th class="der">Horas Uso</th>
        <th class="der">Generado Mes</th>
        <th class="der">Histórico</th>
        <th class="der">Rend. $/h</th>
        <th class="der">Cola Pend.</th>
      </tr>
    </thead>
    <tbody>)HTML";

        if (maqs.empty()) {
            html += "<tr><td colspan=\"9\" style=\"text-align:center;color:#78716c;\">Sin máquinas registradas todavía.</td></tr>";
        } else {
            double totHoras = 0.0, totMes = 0.0, totHist = 0.0;
            int totEnt = 0, totCola = 0;
            for (const ResumenMaquina& rm : maqs) {
                totHoras += rm.horasUso;
                totMes += rm.generadoMesUsd;
                totHist += rm.generadoUsd;
                totEnt += rm.ordenesEntregadas;
                totCola += rm.ordenesEnCola;

                std::string nombreM = rm.maquina.nombre;
                if (!rm.maquina.modelo.empty()) nombreM += " (" + rm.maquina.modelo + ")";

                html += "<tr><td><strong>" + Util::escaparHtml(nombreM) + "</strong></td>";
                html += "<td>" + std::string(rm.maquina.activo ? "<span class=\"tag-ok\">Activa</span>"
                                                               : "<span class=\"tag-warn\">Inactiva</span>") + "</td>";
                html += "<td class=\"der\">" + Util::escaparHtml(Ui::usd(rm.maquina.tarifaHoraUsd)) + "</td>";
                html += "<td class=\"der\">" + std::to_string(rm.ordenesEntregadas) + "</td>";
                html += "<td class=\"der\">" + Ui::numeroCorto(rm.horasUso, 2) + " h</td>";
                html += "<td class=\"der\"><strong>" + Util::escaparHtml(Ui::usd(rm.generadoMesUsd)) + "</strong></td>";
                html += "<td class=\"der\">" + Util::escaparHtml(Ui::usd(rm.generadoUsd)) + "</td>";
                html += "<td class=\"der\">" + Util::escaparHtml(Ui::usd(rm.usdPorHora())) + "/h</td>";
                html += "<td class=\"der\">" + std::to_string(rm.ordenesEnCola) + " (" + Ui::numeroCorto(rm.horasEnCola, 1) + " h)</td></tr>";
            }
            html += "<tr style=\"background:#fafaf9;font-weight:700;\"><td>TOTAL PARQUE (" + std::to_string(maqs.size()) + ")</td>"
                    "<td>—</td><td>—</td>"
                    "<td class=\"der\">" + std::to_string(totEnt) + "</td>"
                    "<td class=\"der\">" + Ui::numeroCorto(totHoras, 2) + " h</td>"
                    "<td class=\"der\">" + Util::escaparHtml(Ui::usd(totMes)) + "</td>"
                    "<td class=\"der\">" + Util::escaparHtml(Ui::usd(totHist)) + "</td>"
                    "<td class=\"der\">" + Util::escaparHtml(Ui::usd(totHoras > 0 ? totHist / totHoras : 0.0)) + "/h</td>"
                    "<td class=\"der\">" + std::to_string(totCola) + "</td></tr>";
        }

        html += R"HTML(
    </tbody>
  </table>

  <h2>Alertas de Inventario Crítico / Reposición (por Material)</h2>
  <table>
    <thead>
      <tr>
        <th>Material</th>
        <th class="der">Stock Inicial</th>
        <th class="der">Disponible Total</th>
        <th class="der">% Restante</th>
        <th class="der">Estado</th>
      </tr>
    </thead>
    <tbody>)HTML";

        if (criticas.empty()) {
            html += "<tr><td colspan=\"5\" style=\"text-align:center;color:#15803d;font-weight:600;\">"
                    "Inventario saludable: ningún material por debajo del umbral crítico.</td></tr>";
        } else {
            for (const Filamento& f : criticas) {
                const std::string cls = f.estaAgotado() ? "tag-crit" : "tag-warn";
                html += "<tr><td><strong>" + Util::escaparHtml(f.nombreCompleto()) + "</strong></td>";
                html += "<td class=\"der\">" + Util::escaparHtml(Ui::gramos(f.pesoInicialG)) + "</td>";
                html += "<td class=\"der\">" + Util::escaparHtml(Ui::gramos(f.pesoActualG)) + "</td>";
                html += "<td class=\"der\">" + Util::formato(f.porcentajeRestante(), 0) + "%</td>";
                html += "<td class=\"der\"><span class=\"" + cls + "\">" + Util::escaparHtml(f.estadoStock()) + "</span></td></tr>";
            }
        }

        html += R"HTML(
    </tbody>
  </table>

  <h2>Registro de Mermas y Fallos del Periodo</h2>
  <table>
    <thead>
      <tr>
        <th>Fecha</th>
        <th>Bobina / Material</th>
        <th>Máquina</th>
        <th>Motivo</th>
        <th class="der">Gramos</th>
        <th class="der">Pérdida USD</th>
        <th class="der">Pérdida Local</th>
      </tr>
    </thead>
    <tbody>)HTML";

        if (mermasPeriodo.empty()) {
            html += "<tr><td colspan=\"7\" style=\"text-align:center;color:#15803d;font-weight:600;\">"
                    "Sin mermas ni fallos de impresión registrados en este periodo.</td></tr>";
        } else {
            double totMG = 0.0, totMUsd = 0.0, totMLoc = 0.0;
            for (const MermaFilamento& m : mermasPeriodo) {
                totMG += m.gramos;
                totMUsd += m.costoUsd;
                totMLoc += m.costoLocal;
                html += "<tr><td>" + Util::escaparHtml(Ui::soloFecha(m.fecha)) + "</td>";
                html += "<td><strong>" + Util::escaparHtml(m.materialNombre) + "</strong></td>";
                html += "<td>" + Util::escaparHtml(m.maquinaNombre.empty() ? std::string("—") : m.maquinaNombre) + "</td>";
                html += "<td>" + Util::escaparHtml(m.motivo) + "</td>";
                html += "<td class=\"der\">" + Util::escaparHtml(Ui::gramos(m.gramos)) + "</td>";
                html += "<td class=\"der\"><span class=\"tag-crit\">-" + Util::escaparHtml(Ui::usd(Util::redondear(m.costoUsd, 2))) + "</span></td>";
                html += "<td class=\"der\">-" + Util::escaparHtml(Ui::local(m.costoLocal, sim)) + "</td></tr>";
            }
            html += "<tr style=\"background:#fafaf9;font-weight:700;\"><td colspan=\"4\">TOTAL MERMAS (" +
                    std::to_string(mermasPeriodo.size()) + ")</td>"
                    "<td class=\"der\">" + Util::escaparHtml(Ui::gramos(Util::redondear(totMG, 1))) + "</td>"
                    "<td class=\"der\">-" + Util::escaparHtml(Ui::usd(Util::redondear(totMUsd, 2))) + "</td>"
                    "<td class=\"der\">-" + Util::escaparHtml(Ui::local(Util::redondear(totMLoc, 2), sim)) + "</td></tr>";
        }

        html += R"HTML(
    </tbody>
  </table>

  <div class="nota-pie">
    Generado automáticamente por <strong>Acasia</strong> — Gestión Operativa 3D · )HTML" +
                std::to_string(r.numMovimientos) + R"HTML( movimientos registrados en el periodo.
  </div>
</div>
</body>
</html>)HTML";

        const std::wstring ruta = Ui::carpetaExportaciones() + L"\\Informe_Ejecutivo_" + Ui::w(sufijo) + L".html";
        FILE* f = _wfopen(ruta.c_str(), L"wb");
        if (!f) throw NegocioException("No se pudo crear el archivo HTML en la carpeta exports.");
        std::fwrite(html.data(), 1, html.size(), f);
        std::fclose(f);

        HINSTANCE res = ShellExecuteW(hwnd_, L"open", ruta.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
        if (reinterpret_cast<INT_PTR>(res) <= 32) {
            ShellExecuteW(hwnd_, L"open", Ui::carpetaExportaciones().c_str(), nullptr, nullptr, SW_SHOWNORMAL);
        }
    });
}

void PanelTab::alPintar(HDC dc, const RECT& area) {
    (void)area;
    const int m = Ui::px(16);
    SetBkMode(dc, TRANSPARENT);
    HGDIOBJ fuenteInicial = GetCurrentObject(dc, OBJ_FONT);

    SelectObject(dc, Ui::fuente(Ui::Fuente::Titulo));
    SetTextColor(dc, Ui::Color::TextoPrincipal);
    const std::wstring titulo =
        L"Flujo de Caja (" +
        Ui::w(resumen_.periodo.empty() ? std::string("Mes actual") : resumen_.periodo) + L")";
    const int xLimTitulo = (xControlesTop_ > m + Ui::px(140)) ? (xControlesTop_ - Ui::px(10)) : (m + Ui::px(220));
    RECT rt = {m, m, xLimTitulo, m + Ui::px(30)};
    DrawTextW(dc, titulo.c_str(), -1, &rt, DT_SINGLELINE | DT_LEFT | DT_VCENTER | DT_END_ELLIPSIS | DT_NOPREFIX);

    const std::string subDivisas = "USDT: " + Ui::usd(resumen_.usdtCompradosUsd) +
                                   "  |  Físico: " + Ui::usd(resumen_.fisicoCompradosUsd);
    const std::string subBolivares = "Convertidos: " + Ui::local(resumen_.bsConvertidos, simbolo_);

    const DatosTarjeta kpis[4] = {
        {L"INGRESOS DEL PERIODO", Ui::usd(resumen_.ingresosUsd),
         Ui::local(resumen_.ingresosLocal, simbolo_) + " (Ref. BCV)",
         Ui::Color::Exito, Ui::Color::Exito},
        {L"SALIDAS / GASTOS", Ui::usd(resumen_.egresosUsd),
         Ui::local(resumen_.egresosLocal, simbolo_),
         Ui::Color::Peligro, Ui::Color::Peligro},
        {L"DIVISAS (USDT / FÍSICO)", Ui::usd(resumen_.divisasCompradasUsd),
         subDivisas, Ui::Color::SidebarActivo, Ui::Color::SidebarActivo},
        {L"BOLÍVARES POR CONVERTIR", Ui::local(resumen_.bsDisponibles, simbolo_),
         subBolivares, Ui::Color::Alerta, Ui::Color::Alerta},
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

        SelectObject(dc, Ui::fuente(Ui::Fuente::Cifra));
        SetTextColor(dc, kpis[i].colorTexto);
        const std::wstring valor = Ui::w(kpis[i].valor);
        RECT r2 = {x1, y + Ui::px(20), x2, y + Ui::px(52)};
        DrawTextW(dc, valor.c_str(), -1, &r2, DT_SINGLELINE | DT_LEFT | DT_VCENTER | DT_NOPREFIX);

        SelectObject(dc, Ui::fuente(Ui::Fuente::Normal));
        SetTextColor(dc, Ui::Color::TextoSecundario);
        const std::wstring secundario = Ui::w(kpis[i].secundario);
        RECT r3 = {x1, y + Ui::px(54), x2, r.bottom - Ui::px(6)};
        DrawTextW(dc, secundario.c_str(), -1, &r3, DT_SINGLELINE | DT_LEFT | DT_VCENTER | DT_END_ELLIPSIS | DT_NOPREFIX);
    }

    Ui::dibujarTarjeta(dc, cardMovimientos_, L"Libro de Caja (clic en fila para editar o eliminar)");
    Ui::dibujarTarjeta(dc, cardGanancia_, L"Desglose de Ganancia y Reposición",
                       Ui::Color::Superficie, Ui::Color::BordeTarjeta, Ui::Color::Primario);
    Ui::dibujarTarjeta(dc, cardBobinas_, L"Alertas de Inventario Crítico (por Material)");
    Ui::dibujarTarjeta(dc, cardFormulario_,
                       movimientoEditando_ > 0 ? L"Editar Movimiento Seleccionado de Caja"
                                               : L"Registrar Ingreso, Gasto o Compra de Divisas (USDT / $ Físico)");

    // Filas compactas dentro de cardGanancia_
    if (cardGanancia_.right > cardGanancia_.left) {
        const int xG1 = cardGanancia_.left + Ui::px(14);
        const int xG2 = cardGanancia_.right - Ui::px(14);
        int yG = cardGanancia_.top + Ui::px(38);
        const int pasoG = Ui::px(23);

        auto filaGanancia = [&](const wchar_t* etiqueta, double montoUsd, COLORREF colorMonto, bool negrita) {
            RECT rEtq = {xG1, yG, xG2 - Ui::px(142), yG + Ui::px(21)};
            RECT rVal = {xG2 - Ui::px(142), yG, xG2, yG + Ui::px(21)};
            SelectObject(dc, Ui::fuente(negrita ? Ui::Fuente::Negrita : Ui::Fuente::Normal));
            SetTextColor(dc, negrita ? Ui::Color::TextoPrincipal : Ui::Color::TextoSecundario);
            DrawTextW(dc, etiqueta, -1, &rEtq,
                      DT_SINGLELINE | DT_LEFT | DT_VCENTER | DT_END_ELLIPSIS | DT_NOPREFIX);

            SelectObject(dc, Ui::fuente(Ui::Fuente::Negrita));
            SetTextColor(dc, colorMonto);
            const std::string txt = Ui::usd(montoUsd) + " (" +
                                    Ui::local(Util::redondear(montoUsd * tasa_), simbolo_) + ")";
            const std::wstring wTxt = Ui::w(txt);
            DrawTextW(dc, wTxt.c_str(), -1, &rVal, DT_SINGLELINE | DT_RIGHT | DT_VCENTER | DT_NOPREFIX);
            yG += pasoG;
        };

        const double costeProdGastos = std::max(0.0, Util::redondear(resumen_.costoTallerUsd - resumen_.perdidaMermaUsd));
        const std::wstring wEtqMerma =
            Ui::w("Pérdida por merma (" + Ui::numeroCorto(resumen_.mermaGramos, 1) + " g):");

        filaGanancia(L"Coste producción y gastos:", costeProdGastos, Ui::Color::Alerta, false);
        filaGanancia(wEtqMerma.c_str(), resumen_.perdidaMermaUsd,
                     resumen_.perdidaMermaUsd > 0.005 ? Ui::Color::PeligroHover : Ui::Color::TextoSecundario, false);
        filaGanancia(L"Diferencial compra divisas:", resumen_.diferencialCambiarioUsd, Ui::Color::PeligroHover, false);
        filaGanancia(L"Ganancia neta que queda:", resumen_.gananciaRealTallerUsd,
                     resumen_.gananciaRealTallerUsd >= 0 ? Ui::Color::Exito : Ui::Color::Peligro, true);
        filaGanancia(L"Valor real en caja (USD):", resumen_.valorRealCajaUsd, Ui::Color::SidebarActivo, true);
    }

    SelectObject(dc, fuenteInicial);
}
