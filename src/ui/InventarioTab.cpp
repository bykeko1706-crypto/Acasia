// =============================================================================
//  Acasia - InventarioTab.cpp  (Gestión de Bobinas y Calculadora de Costos)
// =============================================================================
#include "InventarioTab.h"

#include <shellapi.h>

#include <algorithm>
#include <string>
#include <vector>

#include "ReporteExport.h"
#include "UiUtil.h"
#include "Util.h"

namespace {

enum : int {
    ID_F_BUSCAR = 4001,
    ID_F_CRITICAS,
    ID_F_INACTIVAS,
    ID_F_EXPORTAR_CSV,
    ID_F_LISTA,
    ID_F_MATERIAL,
    ID_F_MARCA,
    ID_F_COLOR,
    ID_F_PESOINI,
    ID_F_PESOACT,
    ID_F_COSTO_BOBINA,
    ID_F_COSTO,
    ID_F_MERMA,
    ID_F_BTN_MERMA,
    ID_F_UMBRAL,
    ID_F_NOTAS,
    ID_F_COMPRA,
    ID_F_NUEVO,
    ID_F_GUARDAR,
    ID_F_ACTIVO,
    ID_F_ELIMINAR
};

bool marcada(HWND casilla) { return SendMessageW(casilla, BM_GETCHECK, 0, 0) == BST_CHECKED; }

}  // namespace

void InventarioTab::alCrear() {
    lblBuscarF_ = Ui::etiqueta(hwnd_, "Buscar:");
    edBuscarF_ = Ui::campoTexto(hwnd_, ID_F_BUSCAR);
    Ui::pista(edBuscarF_, "Filtrar por material, marca o color...");
    chkCriticas_ = Ui::casilla(hwnd_, ID_F_CRITICAS, L"Solo nivel crítico");
    chkInactivasF_ = Ui::casilla(hwnd_, ID_F_INACTIVAS, L"Mostrar inactivas");
    btnExportarInvCsv_ = Ui::botonExito(hwnd_, ID_F_EXPORTAR_CSV, L"Exportar Excel (CSV)");
    lblResumenInv_ = Ui::etiqueta(hwnd_, "", Ui::Fuente::Negrita);

    listaFil_ = Ui::crearLista(hwnd_, ID_F_LISTA);
    Ui::listaColumna(listaFil_, 0, L"Material", 110);
    Ui::listaColumna(listaFil_, 1, L"Marca", 105);
    Ui::listaColumna(listaFil_, 2, L"Color", 115);
    Ui::listaColumna(listaFil_, 3, L"Disponible", 95, true);
    Ui::listaColumna(listaFil_, 4, L"%", 55, true);
    Ui::listaColumna(listaFil_, 5, L"Costo/g", 85, true);
    Ui::listaColumna(listaFil_, 6, L"Valor Stock", 95, true);
    Ui::listaColumna(listaFil_, 7, L"Estado / Notas", 150);

    lblMaterial_ = Ui::etiqueta(hwnd_, "Material:");
    cbMaterial_ = Ui::combo(hwnd_, ID_F_MATERIAL, true);
    for (const char* m : {"PLA", "PLA+", "PLA-CF", "PETG", "PETG-CF", "TPU 85A", "TPU 95A", "ABS", "ASA", "Nylon",
                          "Policarbonato", "Silk PLA", "Resina Estándar"}) {
        Ui::comboAgregar(cbMaterial_, m);
    }
    lblMarca_ = Ui::etiqueta(hwnd_, "Marca:");
    edMarca_ = Ui::campoTexto(hwnd_, ID_F_MARCA);
    Ui::pista(edMarca_, "Ej. eSUN, Sunlu, Bambu, Polymaker");

    lblColor_ = Ui::etiqueta(hwnd_, "Color:");
    edColor_ = Ui::campoTexto(hwnd_, ID_F_COLOR);
    Ui::pista(edColor_, "Ej. Negro Mate, Blanco, Rojo");

    lblPesoIni_ = Ui::etiqueta(hwnd_, "Peso inicial (g):");
    edPesoIni_ = Ui::campoTexto(hwnd_, ID_F_PESOINI);

    lblPesoAct_ = Ui::etiqueta(hwnd_, "Peso actual (g):");
    edPesoAct_ = Ui::campoTexto(hwnd_, ID_F_PESOACT);

    lblUmbral_ = Ui::etiqueta(hwnd_, "Umbral crítico (g):");
    edUmbral_ = Ui::campoTexto(hwnd_, ID_F_UMBRAL);

    lblCostoBobina_ = Ui::etiqueta(hwnd_, "Costo bobina ($):");
    edCostoBobina_ = Ui::campoTexto(hwnd_, ID_F_COSTO_BOBINA);
    Ui::pista(edCostoBobina_, "Ej. 20.00 (calcula $/g)");

    lblCostoG_ = Ui::etiqueta(hwnd_, "Costo real/g ($):");
    edCostoG_ = Ui::campoTexto(hwnd_, ID_F_COSTO);

    lblMerma_ = Ui::etiqueta(hwnd_, "Merma / fallo (g):");
    edMerma_ = Ui::campoTexto(hwnd_, ID_F_MERMA);
    Ui::pista(edMerma_, "Gramos perdidos");
    btnMerma_ = Ui::botonPeligro(hwnd_, ID_F_BTN_MERMA, L"- Descontar");

    lblNotas_ = Ui::etiqueta(hwnd_, "Notas / Temp.:");
    edNotas_ = Ui::campoTexto(hwnd_, ID_F_NOTAS);
    Ui::pista(edNotas_, "Ej. 210°C / Cama 60°C, proveedor local...");

    chkCompraCaja_ = Ui::casilla(hwnd_, ID_F_COMPRA, L"Registrar compra como gasto en Caja");

    btnNuevoF_ = Ui::boton(hwnd_, ID_F_NUEVO, L"Nueva bobina");
    btnGuardarF_ = Ui::botonPrimario(hwnd_, ID_F_GUARDAR, L"Guardar bobina");
    btnActivoF_ = Ui::boton(hwnd_, ID_F_ACTIVO, L"Desactivar");
    btnEliminarF_ = Ui::botonPeligro(hwnd_, ID_F_ELIMINAR, L"Eliminar");

    cargarFilamentoEnFormulario();
}

void InventarioTab::alRedimensionar(int ancho, int alto) {
    const int m = Ui::px(16);
    const int gap = Ui::px(14);
    const int altoForm = Ui::px(248);

    cardForm_ = {m, alto - m - altoForm, ancho - m, alto - m};
    cardLista_ = {m, m, ancho - m, cardForm_.top - gap};

    const int pad = Ui::px(14);
    const int xL = cardLista_.left + pad;
    const int wL = (cardLista_.right - cardLista_.left) - 2 * pad;

    // Resumen en el encabezado derecho de cardLista_
    Ui::mover(lblResumenInv_, cardLista_.left + Ui::px(300), cardLista_.top + Ui::px(10),
              wL - Ui::px(290), Ui::px(22));

    const int yFiltro = cardLista_.top + Ui::px(44);
    Ui::mover(lblBuscarF_, xL, yFiltro + Ui::px(4), Ui::px(52), Ui::px(20));
    const int wExport = Ui::px(142);
    const int wChecks = Ui::px(296) + wExport + Ui::px(8);
    Ui::mover(edBuscarF_, xL + Ui::px(54), yFiltro, std::max(Ui::px(120), wL - Ui::px(54) - wChecks - Ui::px(12)), Ui::px(26));
    Ui::mover(chkCriticas_, xL + wL - wChecks, yFiltro + Ui::px(2), Ui::px(144), Ui::px(22));
    Ui::mover(chkInactivasF_, xL + wL - wChecks + Ui::px(148), yFiltro + Ui::px(2), Ui::px(144), Ui::px(22));
    Ui::mover(btnExportarInvCsv_, xL + wL - wExport, yFiltro - Ui::px(1), wExport, Ui::px(28));

    const int yTabla = yFiltro + Ui::px(34);
    const int altoTabla = std::max(Ui::px(80), static_cast<int>(cardLista_.bottom - pad - yTabla));
    Ui::mover(listaFil_, xL, yTabla, wL, altoTabla);
    Ui::listaAjustarColumna(listaFil_, 7);

    // Formulario inferior en 3 columnas limpias
    const int xF = cardForm_.left + pad;
    const int wF = (cardForm_.right - cardForm_.left) - 2 * pad;
    const int colGap = Ui::px(16);
    const int wCol = (wF - 2 * colGap) / 3;
    const int xCol1 = xF;
    const int xCol2 = xCol1 + wCol + colGap;
    const int xCol3 = xCol2 + wCol + colGap;
    const int etq = Ui::px(122);
    const int paso = Ui::px(33);

    auto par = [&](HWND lbl, HWND ctl, int x, int y, int anchoTotal, bool esCombo = false) {
        Ui::mover(lbl, x, y + Ui::px(4), etq, Ui::px(20));
        const int xc = x + etq + Ui::px(4);
        const int wc = std::max(Ui::px(60), anchoTotal - etq - Ui::px(4));
        if (esCombo) Ui::moverCombo(ctl, xc, y, wc);
        else Ui::mover(ctl, xc, y, wc, Ui::px(26));
    };

    int y = cardForm_.top + Ui::px(46);
    par(lblMaterial_, cbMaterial_, xCol1, y, wCol, true);
    par(lblMarca_, edMarca_, xCol2, y, wCol);
    par(lblColor_, edColor_, xCol3, y, wCol);

    y += paso;
    par(lblPesoIni_, edPesoIni_, xCol1, y, wCol);
    par(lblPesoAct_, edPesoAct_, xCol2, y, wCol);
    par(lblUmbral_, edUmbral_, xCol3, y, wCol);

    y += paso;
    par(lblCostoBobina_, edCostoBobina_, xCol1, y, wCol);
    par(lblCostoG_, edCostoG_, xCol2, y, wCol);
    {
        const int wBtnMerma = Ui::px(88);
        Ui::mover(lblMerma_, xCol3, y + Ui::px(4), etq, Ui::px(20));
        const int xc = xCol3 + etq + Ui::px(4);
        const int wc = std::max(Ui::px(48), wCol - etq - Ui::px(4) - wBtnMerma - Ui::px(6));
        Ui::mover(edMerma_, xc, y, wc, Ui::px(26));
        Ui::mover(btnMerma_, xc + wc + Ui::px(6), y - Ui::px(1), wBtnMerma, Ui::px(28));
    }

    y += paso;
    Ui::mover(lblNotas_, xCol1, y + Ui::px(4), etq, Ui::px(20));
    Ui::mover(edNotas_, xCol1 + etq + Ui::px(4), y, wCol * 2 + colGap - etq - Ui::px(4), Ui::px(26));
    Ui::mover(chkCompraCaja_, xCol3, y + Ui::px(2), wCol, Ui::px(22));

    y += Ui::px(36);
    const int anchoBoton = std::min(Ui::px(170), (wF - 3 * Ui::px(10)) / 4);
    HWND botonesF[4] = {btnNuevoF_, btnGuardarF_, btnActivoF_, btnEliminarF_};
    for (int i = 0; i < 4; ++i) {
        Ui::mover(botonesF[i], xF + i * (anchoBoton + Ui::px(10)), y, anchoBoton, Ui::px(32));
    }

    InvalidateRect(hwnd_, nullptr, FALSE);
}

void InventarioTab::alPintar(HDC dc, const RECT& area) {
    (void)area;
    Ui::dibujarTarjeta(dc, cardLista_, L"Inventario de Bobinas de Filamento");
    const std::wstring tituloForm = filActual_.id != 0
                                        ? (L"Editar Bobina #" + std::to_wstring(filActual_.id) + L" — " +
                                           Ui::w(filActual_.nombreCompleto()))
                                        : L"Registrar Nueva Bobina en Inventario";
    Ui::dibujarTarjeta(dc, cardForm_, tituloForm.c_str(), Ui::Color::Superficie, Ui::Color::BordeTarjeta,
                       Ui::Color::Primario);
}

void InventarioTab::actualizar() {
    if (filActual_.id != 0 && !srv_.inventario.obtenerFilamento(filActual_.id)) {
        filActual_ = Filamento();
        cargarFilamentoEnFormulario();
    }
    recargarFilamentos();
}

void InventarioTab::alComando(int id, int codigo, HWND origen) {
    (void)origen;
    switch (id) {
        case ID_F_BUSCAR:
            if (codigo == EN_CHANGE && !cargando_) Ui::ejecutarSeguro(hwnd_, [this] { recargarFilamentos(); });
            break;
        case ID_F_PESOINI:
        case ID_F_COSTO_BOBINA:
            if (codigo == EN_CHANGE && !cargando_ && !sincronizandoCosto_) actualizarDesdeCostoBobina();
            break;
        case ID_F_COSTO:
            if (codigo == EN_CHANGE && !cargando_ && !sincronizandoCosto_) actualizarDesdeCostoGramo();
            break;
        case ID_F_BTN_MERMA:
            if (codigo == BN_CLICKED) descontarMerma();
            break;
        case ID_F_CRITICAS:
        case ID_F_INACTIVAS:
            if (codigo == BN_CLICKED) Ui::ejecutarSeguro(hwnd_, [this] { recargarFilamentos(); });
            break;
        case ID_F_EXPORTAR_CSV:
            if (codigo == BN_CLICKED) exportarInventarioCsv();
            break;
        case ID_F_NUEVO:
            if (codigo == BN_CLICKED) nuevoFilamento();
            break;
        case ID_F_GUARDAR:
            if (codigo == BN_CLICKED) guardarFilamento();
            break;
        case ID_F_ACTIVO:
            if (codigo == BN_CLICKED) alternarActivoFilamento();
            break;
        case ID_F_ELIMINAR:
            if (codigo == BN_CLICKED) eliminarFilamento();
            break;
    }
}

LRESULT InventarioTab::alNotificar(NMHDR* aviso) {
    if (aviso->idFrom == static_cast<UINT_PTR>(ID_F_LISTA)) {
        if (aviso->code == static_cast<UINT>(NM_CUSTOMDRAW)) {
            NMLVCUSTOMDRAW* cd = reinterpret_cast<NMLVCUSTOMDRAW*>(aviso);
            if (cd->nmcd.dwDrawStage == CDDS_PREPAINT) return CDRF_NOTIFYITEMDRAW;
            if (cd->nmcd.dwDrawStage == CDDS_ITEMPREPAINT) {
                const size_t fila = static_cast<size_t>(cd->nmcd.dwItemSpec);
                cd->clrTextBk = (fila % 2 == 1) ? Ui::Color::FilaAlterna : Ui::Color::FondoCampo;
                cd->clrText = Ui::Color::TextoPrincipal;
                if (fila < filamentos_.size()) {
                    const Filamento& f = filamentos_[fila];
                    const std::string k = Util::claveMaterialNormalizada(f.material) + "\n" +
                                          Util::claveMaterialNormalizada(f.marca) + "\n" +
                                          Util::claveMaterialNormalizada(f.color);
                    const bool seleccionado = (cd->nmcd.uItemState & CDIS_SELECTED) != 0;
                    if (!seleccionado) {
                        if (!f.activo) {
                            cd->clrText = Ui::Color::TextoSecundario;
                        } else if (materialesAgotados_.count(k) > 0) {
                            cd->clrText = Ui::Color::PeligroHover;
                            cd->clrTextBk = Ui::Color::PeligroFondo;
                        } else if (materialesCriticos_.count(k) > 0) {
                            cd->clrText = Ui::Color::Alerta;
                            cd->clrTextBk = Ui::Color::AlertaFondo;
                        } else if (f.estaAgotado()) {
                            cd->clrText = Ui::Color::TextoSecundario;
                        }
                    }
                }
                return CDRF_NEWFONT;
            }
            return CDRF_DODEFAULT;
        }
        if (aviso->code == static_cast<UINT>(LVN_ITEMCHANGED) && !cargando_) {
            NMLISTVIEW* lv = reinterpret_cast<NMLISTVIEW*>(aviso);
            if ((lv->uChanged & LVIF_STATE) && (lv->uNewState & LVIS_SELECTED)) seleccionarFilamento(lv->iItem);
        }
    }
    return 0;
}

void InventarioTab::recargarFilamentos() {
    const std::string filtro = Ui::textoDe(edBuscarF_);
    const bool soloCriticas = marcada(chkCriticas_);
    const bool verInactivas = marcada(chkInactivasF_);

    double totalGramos = 0.0;
    double totalValorUsd = 0.0;

    const std::vector<Filamento> criticos = srv_.inventario.listarCriticos();
    materialesCriticos_.clear();
    materialesAgotados_.clear();
    for (const Filamento& m : criticos) {
        const std::string k = Util::claveMaterialNormalizada(m.material) + "\n" +
                              Util::claveMaterialNormalizada(m.marca) + "\n" +
                              Util::claveMaterialNormalizada(m.color);
        if (m.estaAgotado()) materialesAgotados_.insert(k);
        else materialesCriticos_.insert(k);
    }

    cargando_ = true;
    try {
        filamentos_ = srv_.inventario.listarFilamentos(filtro, !verInactivas, soloCriticas);
        Ui::listaLimpiar(listaFil_);
        int filaActual = -1;
        for (size_t i = 0; i < filamentos_.size(); ++i) {
            const Filamento& f = filamentos_[i];
            if (f.activo) {
                totalGramos += f.pesoActualG;
                totalValorUsd += f.valorRestanteUsd();
            }
            const std::string k = Util::claveMaterialNormalizada(f.material) + "\n" +
                                  Util::claveMaterialNormalizada(f.marca) + "\n" +
                                  Util::claveMaterialNormalizada(f.color);
            std::string estadoNotas;
            if (!f.activo) {
                estadoNotas = "Inactiva";
            } else if (materialesAgotados_.count(k) > 0) {
                estadoNotas = "Material agotado";
            } else if (materialesCriticos_.count(k) > 0) {
                estadoNotas = f.estaAgotado() ? "Vacía (mat. crítico)" : "Material crítico";
            } else if (f.estaAgotado()) {
                estadoNotas = "Vacía (hay stock)";
            } else {
                estadoNotas = "OK";
            }
            if (!f.notas.empty()) estadoNotas += " — " + f.notas;

            Ui::listaAgregar(listaFil_,
                             {f.material, f.marca, f.color, Ui::gramos(f.pesoActualG),
                              Util::formato(f.porcentajeRestante(), 0) + "%",
                              "$" + Ui::numeroCorto(f.costoPorGramo, 4),
                              Ui::usd(f.valorRestanteUsd()),
                              estadoNotas},
                             static_cast<LPARAM>(i));
            if (filActual_.id != 0 && f.id == filActual_.id) filaActual = static_cast<int>(i);
        }
        if (filaActual >= 0) Ui::listaSeleccionar(listaFil_, filaActual);
    } catch (...) {
        cargando_ = false;
        throw;
    }
    cargando_ = false;

    const int criticas = static_cast<int>(criticos.size());
    const std::string resumenTxt = "Bobinas: " + std::to_string(filamentos_.size()) +
                                   "   |   Disponible: " + Util::formato(totalGramos / 1000.0, 2) + " kg" +
                                   "   |   Valor Stock: " + Ui::usd(totalValorUsd) +
                                   (criticas > 0
                                        ? ("   |   Alertas: " + std::to_string(criticas) +
                                           (criticas == 1 ? " material crítico" : " materiales críticos"))
                                        : "");
    Ui::ponerTexto(lblResumenInv_, resumenTxt);
}

void InventarioTab::seleccionarFilamento(int indice) {
    if (indice < 0 || static_cast<size_t>(indice) >= filamentos_.size()) return;
    filActual_ = filamentos_[static_cast<size_t>(indice)];
    cargarFilamentoEnFormulario();
    InvalidateRect(hwnd_, &cardForm_, FALSE);
}

void InventarioTab::actualizarDesdeCostoBobina() {
    sincronizandoCosto_ = true;
    double costoBobina = 0.0;
    double pesoIni = 1000.0;
    if (!Ui::leerNumero(Ui::textoDe(edPesoIni_), pesoIni) || pesoIni <= 0.0) pesoIni = 1000.0;
    if (Ui::leerNumero(Ui::textoDe(edCostoBobina_), costoBobina) && costoBobina >= 0.0) {
        const double costoG = Util::redondear(costoBobina / pesoIni, 4);
        Ui::ponerTexto(edCostoG_, Ui::numeroCorto(costoG, 4));
    }
    sincronizandoCosto_ = false;
}

void InventarioTab::actualizarDesdeCostoGramo() {
    sincronizandoCosto_ = true;
    double costoG = 0.0;
    double pesoIni = 1000.0;
    if (!Ui::leerNumero(Ui::textoDe(edPesoIni_), pesoIni) || pesoIni <= 0.0) pesoIni = 1000.0;
    if (Ui::leerNumero(Ui::textoDe(edCostoG_), costoG) && costoG >= 0.0) {
        const double costoBobina = Util::redondear(costoG * pesoIni, 2);
        Ui::ponerTexto(edCostoBobina_, Ui::numeroCorto(costoBobina, 2));
    }
    sincronizandoCosto_ = false;
}

void InventarioTab::descontarMerma() {
    if (filActual_.id == 0) {
        Ui::aviso(hwnd_, "Selecciona primero una bobina de la tabla para descontar merma o fallo de impresión.");
        return;
    }
    Ui::ejecutarSeguro(hwnd_, [this] {
        const double gramosMerma = Ui::numeroNoNegativo(edMerma_, "Gramos de merma", 0.0);
        if (gramosMerma <= 0.0) {
            throw NegocioException("Indica cuántos gramos de filamento deseas descontar por merma o prueba fallida.");
        }
        MermaFilamento merma;
        merma.filamentoId = filActual_.id;
        merma.gramos = gramosMerma;
        merma.motivo = "Merma rápida desde Inventario";
        srv_.inventario.registrarMerma(merma);

        const std::optional<Filamento> f = srv_.inventario.obtenerFilamento(filActual_.id);
        if (f) filActual_ = *f;
        const double restante = filActual_.pesoActualG;
        const std::string simbolo = srv_.config.cargar().monedaLocal;
        const std::string costoTxt = (merma.costoUsd > 0.0 && merma.costoUsd < 0.01)
                                         ? ("$" + Ui::numeroCorto(merma.costoUsd, 4))
                                         : Ui::usd(Util::redondear(merma.costoUsd, 2));

        Ui::ponerTexto(edMerma_, std::string());
        recargarFilamentos();
        cargarFilamentoEnFormulario();
        InvalidateRect(hwnd_, &cardForm_, FALSE);
        Ui::info(hwnd_, "Se descontaron " + Ui::gramos(gramosMerma) + " por merma.\nPérdida en costo: " +
                            costoTxt + " (" + Ui::local(merma.costoLocal, simbolo) + ").\nPeso restante en la bobina: " +
                            Ui::gramos(restante) + ".");
    });
}

void InventarioTab::cargarFilamentoEnFormulario() {
    const bool existe = filActual_.id != 0;
    cargando_ = true;
    Ui::ponerTexto(cbMaterial_, filActual_.material);
    Ui::ponerTexto(edMarca_, filActual_.marca);
    Ui::ponerTexto(edColor_, filActual_.color);
    Ui::ponerTexto(edPesoIni_, existe ? Ui::numeroCorto(filActual_.pesoInicialG, 1) : std::string("1000"));
    Ui::ponerTexto(edPesoAct_, existe ? Ui::numeroCorto(filActual_.pesoActualG, 1) : std::string());
    const double costoBobina = Util::redondear(filActual_.pesoInicialG * filActual_.costoPorGramo, 2);
    Ui::ponerTexto(edCostoBobina_, existe ? Ui::numeroCorto(costoBobina, 2) : std::string());
    Ui::ponerTexto(edCostoG_, existe ? Ui::numeroCorto(filActual_.costoPorGramo, 4) : std::string());
    Ui::ponerTexto(edMerma_, std::string());
    Ui::ponerTexto(edUmbral_, existe ? Ui::numeroCorto(filActual_.umbralCriticoG, 1) : std::string());
    Ui::ponerTexto(edNotas_, filActual_.notas);
    cargando_ = false;

    Ui::pista(edPesoAct_, "= peso inicial");
    Ui::pista(edUmbral_, "por defecto (config.)");

    SendMessageW(chkCompraCaja_, BM_SETCHECK, existe ? BST_UNCHECKED : BST_CHECKED, 0);
    EnableWindow(chkCompraCaja_, existe ? FALSE : TRUE);
    EnableWindow(edMerma_, existe ? TRUE : FALSE);
    EnableWindow(btnMerma_, existe ? TRUE : FALSE);
    EnableWindow(btnActivoF_, existe ? TRUE : FALSE);
    EnableWindow(btnEliminarF_, existe ? TRUE : FALSE);
    SetWindowTextW(btnActivoF_, filActual_.activo ? L"Desactivar" : L"Reactivar");
    SetWindowTextW(btnGuardarF_, existe ? L"Guardar cambios" : L"Guardar bobina");
}

void InventarioTab::nuevoFilamento() {
    filActual_ = Filamento();
    cargando_ = true;
    Ui::listaDeseleccionar(listaFil_);
    cargando_ = false;
    cargarFilamentoEnFormulario();
    InvalidateRect(hwnd_, &cardForm_, FALSE);
    SetFocus(cbMaterial_);
}

void InventarioTab::guardarFilamento() {
    Ui::ejecutarSeguro(hwnd_, [this] {
        Filamento f = filActual_;
        const bool nueva = f.id == 0;
        f.material = Ui::textoDe(cbMaterial_);
        f.marca = Ui::textoDe(edMarca_);
        f.color = Ui::textoDe(edColor_);
        f.pesoInicialG = Ui::numeroNoNegativo(edPesoIni_, "Peso inicial (g)", 0.0);
        f.costoPorGramo = Ui::numeroNoNegativo(edCostoG_, "Costo real/g (USD)", 0.0);
        f.precioVentaGramo = f.costoPorGramo;  // Costo real exacto de reposicion (el margen se aplica en la orden)
        f.pesoActualG = Ui::numeroNoNegativo(edPesoAct_, "Peso actual (g)", nueva ? -1.0 : f.pesoActualG);
        f.umbralCriticoG = Ui::numeroNoNegativo(edUmbral_, "Umbral crítico (g)", -1.0);
        f.notas = Util::recortar(Ui::textoDe(edNotas_));

        if (nueva) srv_.inventario.crearFilamento(f, marcada(chkCompraCaja_));
        else srv_.inventario.actualizarFilamento(f);

        const std::optional<Filamento> guardada = srv_.inventario.obtenerFilamento(f.id);
        if (guardada) filActual_ = *guardada;
        recargarFilamentos();
        cargarFilamentoEnFormulario();
        InvalidateRect(hwnd_, &cardForm_, FALSE);
    });
}

void InventarioTab::alternarActivoFilamento() {
    if (filActual_.id == 0) return;
    const bool nuevoEstado = !filActual_.activo;
    if (!nuevoEstado && !Ui::confirmar(hwnd_, "¿Desactivar la bobina \"" + filActual_.nombreCompleto() +
                                                  "\"?\nDejará de ofrecerse al cotizar, pero su historial se conserva.")) {
        return;
    }
    Ui::ejecutarSeguro(hwnd_, [this, nuevoEstado] {
        srv_.inventario.cambiarActivoFilamento(filActual_.id, nuevoEstado);
        const std::optional<Filamento> f = srv_.inventario.obtenerFilamento(filActual_.id);
        if (f) filActual_ = *f;
        recargarFilamentos();
        cargarFilamentoEnFormulario();
    });
}

void InventarioTab::eliminarFilamento() {
    if (filActual_.id == 0) return;
    if (!Ui::confirmar(hwnd_, "¿Eliminar definitivamente la bobina \"" + filActual_.nombreCompleto() +
                                  "\"?\nLas cotizaciones pendientes se reasignarán automáticamente si tienes otra "
                                  "bobina activa del mismo material, y el historial de órdenes entregadas se conservará.")) {
        return;
    }
    Ui::ejecutarSeguro(hwnd_, [this] {
        srv_.inventario.eliminarFilamento(filActual_.id);
        filActual_ = Filamento();
        recargarFilamentos();
        cargarFilamentoEnFormulario();
        InvalidateRect(hwnd_, &cardForm_, FALSE);
    });
}

void InventarioTab::exportarInventarioCsv() {
    Ui::ejecutarSeguro(hwnd_, [this] {
        const std::vector<Filamento> todas = srv_.inventario.listarFilamentos("", false, false);
        const std::wstring ruta = Ui::carpetaExportaciones() + L"\\Reporte_Inventario_Filamentos.csv";
        const std::string contenido = ReporteExport::generarInventarioCsv(todas);
        ReporteExport::escribirArchivoUtf8(ruta, contenido, true);

        HINSTANCE res = ShellExecuteW(hwnd_, L"open", ruta.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
        if (reinterpret_cast<INT_PTR>(res) <= 32) {
            ShellExecuteW(hwnd_, L"open", Ui::carpetaExportaciones().c_str(), nullptr, nullptr, SW_SHOWNORMAL);
        }
    });
}
