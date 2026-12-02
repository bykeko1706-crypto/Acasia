// =============================================================================
//  Acasia - MermasTab.h  (Control de Mermas, Fallos y Pérdidas en Costos)
// =============================================================================
#pragma once

#include <string>
#include <vector>

#include "Entidades.h"
#include "Pestana.h"

class MermasTab : public Pestana {
public:
    explicit MermasTab(Servicios& servicios) : Pestana(servicios) {}

    const wchar_t* titulo() const override { return L"Mermas / Fallos"; }
    void actualizar() override;

protected:
    void alCrear() override;
    void alRedimensionar(int ancho, int alto) override;
    void alComando(int id, int codigo, HWND origen) override;
    LRESULT alNotificar(NMHDR* aviso) override;
    void alPintar(HDC dc, const RECT& area) override;

private:
    void llenarPeriodos();
    std::string periodoSeleccionado() const;
    void recargarCatalogos();
    void recargarMermas();
    void actualizarPreviewCosto();
    void registrarMerma();
    void eliminarMermaSeleccionada();
    void exportarCsv();

    RECT tarjetas_[4] = {};
    RECT cardHistorial_ = {};
    RECT cardRegistro_ = {};

    HWND lblPeriodo_ = nullptr;
    HWND cbPeriodo_ = nullptr;
    HWND btnExportarCsv_ = nullptr;
    HWND btnActualizar_ = nullptr;

    HWND lblBuscar_ = nullptr;
    HWND edBuscar_ = nullptr;
    HWND lblResumenLista_ = nullptr;
    HWND listaMermas_ = nullptr;

    HWND lblBobina_ = nullptr;
    HWND cbBobina_ = nullptr;
    HWND lblGramos_ = nullptr;
    HWND edGramos_ = nullptr;
    HWND lblPreviewCosto_ = nullptr;

    HWND lblMotivo_ = nullptr;
    HWND cbMotivo_ = nullptr;
    HWND lblMaquina_ = nullptr;
    HWND cbMaquina_ = nullptr;
    HWND lblFecha_ = nullptr;
    HWND edFecha_ = nullptr;

    HWND lblNotas_ = nullptr;
    HWND edNotas_ = nullptr;
    HWND btnRegistrar_ = nullptr;
    HWND btnEliminar_ = nullptr;

    std::vector<std::string> periodos_;
    std::vector<Filamento> bobinas_;
    std::vector<Maquina> maquinas_;
    std::vector<MermaFilamento> mermas_;
    ResumenMermas resumen_;
    std::string simbolo_ = "Bs";
    double tasa_ = 1.0;
    int xControlesTop_ = 0;
    bool cargandoPeriodos_ = false;
    bool cargandoLista_ = false;
};
