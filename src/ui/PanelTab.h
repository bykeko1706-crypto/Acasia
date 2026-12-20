// =============================================================================
//  Acasia - PanelTab.h  (Tablero Ejecutivo, Filtro Mensual y Exportación CSV)
// =============================================================================
#pragma once

#include <functional>
#include <string>
#include <vector>

#include "Entidades.h"
#include "Pestana.h"

class PanelTab : public Pestana {
public:
    explicit PanelTab(Servicios& servicios, std::function<void()> alCambiarConfig = {})
        : Pestana(servicios), alCambiarConfig_(std::move(alCambiarConfig)) {}

    const wchar_t* titulo() const override { return L"Panel y Caja"; }
    void actualizar() override;
    void reiniciarEstado() override {
        movimientoEditando_ = 0;
        limpiarFormularioMovimiento();
        actualizar();
    }

protected:
    void alCrear() override;
    void alRedimensionar(int ancho, int alto) override;
    void alComando(int id, int codigo, HWND origen) override;
    LRESULT alNotificar(NMHDR* aviso) override;
    void alPintar(HDC dc, const RECT& area) override;

private:
    void llenarPeriodos();
    std::string periodoSeleccionado() const;
    void guardarTasa();
    void llenarCategoriasMovimiento();
    void ajustarModoFormulario();
    void recalcularConversionDesdeUsdOTasa();
    void recalcularConversionDesdeBs();
    void actualizarConceptoAutomaticoDivisa();
    void seleccionarMovimiento(int fila);
    void limpiarFormularioMovimiento();
    void registrarMovimiento();
    void eliminarMovimientoSeleccionado();
    void recargarMovimientos();
    void exportarCajaCsv();
    void exportarInformeHtml();

    std::function<void()> alCambiarConfig_;
    HWND lblPeriodo_ = nullptr;
    HWND cbPeriodo_ = nullptr;
    HWND btnActualizar_ = nullptr;
    HWND lblTasa_ = nullptr;
    HWND edTasa_ = nullptr;
    HWND btnTasa_ = nullptr;

    HWND lblFiltroMov_ = nullptr;
    HWND cbFiltroMov_ = nullptr;
    HWND btnInformeHtml_ = nullptr;
    HWND btnExportarCsv_ = nullptr;
    HWND listaBobinas_ = nullptr;
    HWND listaMovimientos_ = nullptr;

    HWND lblTipoMov_ = nullptr;
    HWND cbTipoMov_ = nullptr;
    HWND lblCatMov_ = nullptr;
    HWND cbCatMov_ = nullptr;
    HWND lblDescMov_ = nullptr;
    HWND edDescMov_ = nullptr;
    HWND lblMontoMov_ = nullptr;
    HWND edMontoMov_ = nullptr;
    HWND cbMonedaMov_ = nullptr;
    HWND lblTasaCompra_ = nullptr;
    HWND edTasaCompra_ = nullptr;
    HWND lblBsCompra_ = nullptr;
    HWND edBsCompra_ = nullptr;
    HWND btnRegistrarMov_ = nullptr;
    HWND btnCancelarMov_ = nullptr;
    HWND btnEliminarMov_ = nullptr;

    RECT tarjetas_[4] = {};
    RECT cardMovimientos_ = {};
    RECT cardGanancia_ = {};
    RECT cardBobinas_ = {};
    RECT cardFormulario_ = {};

    std::vector<std::string> periodos_;
    ResumenCaja resumen_;
    std::vector<MovimientoCaja> movimientos_;
    std::string simbolo_ = "Bs";
    double tasa_ = 1.0;
    int anchoActual_ = 0;
    int altoActual_ = 0;
    int xControlesTop_ = 0;
    Id movimientoEditando_ = 0;
    bool cargandoPeriodos_ = false;
    bool cargandoMov_ = false;
    bool calculandoDivisa_ = false;
};
