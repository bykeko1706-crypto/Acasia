// =============================================================================
//  Acasia - InventarioTab.h  (Gestión de Bobinas y Costos 3D)
// =============================================================================
#pragma once

#include <set>
#include <string>
#include <vector>

#include "Entidades.h"
#include "Pestana.h"

class InventarioTab : public Pestana {
public:
    explicit InventarioTab(Servicios& servicios) : Pestana(servicios) {}

    const wchar_t* titulo() const override { return L"Inventario 3D"; }
    void actualizar() override;
    void reiniciarEstado() override {
        filActual_ = Filamento();
        cargarFilamentoEnFormulario();
        actualizar();
    }

protected:
    void alCrear() override;
    void alRedimensionar(int ancho, int alto) override;
    void alComando(int id, int codigo, HWND origen) override;
    LRESULT alNotificar(NMHDR* aviso) override;
    void alPintar(HDC dc, const RECT& area) override;

private:
    void recargarFilamentos();
    void seleccionarFilamento(int indice);
    void cargarFilamentoEnFormulario();
    void actualizarDesdeCostoBobina();
    void actualizarDesdeCostoGramo();
    void descontarMerma();
    void nuevoFilamento();
    void guardarFilamento();
    void alternarActivoFilamento();
    void eliminarFilamento();
    void exportarInventarioCsv();

    RECT cardLista_ = {};
    RECT cardForm_ = {};

    HWND lblResumenInv_ = nullptr;
    HWND lblBuscarF_ = nullptr;
    HWND edBuscarF_ = nullptr;
    HWND chkCriticas_ = nullptr;
    HWND chkInactivasF_ = nullptr;
    HWND btnExportarInvCsv_ = nullptr;
    HWND listaFil_ = nullptr;

    HWND lblMaterial_ = nullptr;
    HWND cbMaterial_ = nullptr;
    HWND lblMarca_ = nullptr;
    HWND edMarca_ = nullptr;
    HWND lblColor_ = nullptr;
    HWND edColor_ = nullptr;
    HWND lblPesoIni_ = nullptr;
    HWND edPesoIni_ = nullptr;
    HWND lblPesoAct_ = nullptr;
    HWND edPesoAct_ = nullptr;
    HWND lblUmbral_ = nullptr;
    HWND edUmbral_ = nullptr;
    HWND lblCostoBobina_ = nullptr;
    HWND edCostoBobina_ = nullptr;
    HWND lblCostoG_ = nullptr;
    HWND edCostoG_ = nullptr;
    HWND lblMerma_ = nullptr;
    HWND edMerma_ = nullptr;
    HWND btnMerma_ = nullptr;
    HWND lblNotas_ = nullptr;
    HWND edNotas_ = nullptr;

    HWND chkCompraCaja_ = nullptr;
    HWND btnNuevoF_ = nullptr;
    HWND btnGuardarF_ = nullptr;
    HWND btnActivoF_ = nullptr;
    HWND btnEliminarF_ = nullptr;

    std::vector<Filamento> filamentos_;
    std::set<std::string> materialesCriticos_;
    std::set<std::string> materialesAgotados_;
    Filamento filActual_;
    bool cargando_ = false;
    bool sincronizandoCosto_ = false;
};
