// =============================================================================
//  Acasia - MaquinasTab.h  (Gestión de Máquinas, Tarifas y Métricas de Uso)
// =============================================================================
#pragma once

#include <functional>
#include <string>
#include <vector>

#include "Entidades.h"
#include "Pestana.h"

class MaquinasTab : public Pestana {
public:
    explicit MaquinasTab(Servicios& servicios, std::function<void(Id)> alAbrirOrden = nullptr)
        : Pestana(servicios), alAbrirOrden_(std::move(alAbrirOrden)) {}

    const wchar_t* titulo() const override { return L"Máquinas"; }
    void actualizar() override;
    void reiniciarEstado() override {
        actual_ = Maquina();
        metricasActual_ = ResumenMaquina();
        cargarEnFormulario();
        actualizar();
    }

protected:
    void alCrear() override;
    void alRedimensionar(int ancho, int alto) override;
    void alComando(int id, int codigo, HWND origen) override;
    LRESULT alNotificar(NMHDR* aviso) override;
    void alPintar(HDC dc, const RECT& area) override;

private:
    void recargarLista();
    void seleccionarFila(int indice);
    void cargarEnFormulario();
    void cargarMetricas();
    void nueva();
    void guardar();
    void alternarActivo();
    void eliminar();
    void exportarCsv();

    RECT cardRegistro_ = {};
    RECT cardFicha_ = {};
    RECT cardMetricas_ = {};
    RECT kpiCajas_[4] = {};

    HWND chkInactivas_ = nullptr;
    HWND btnExportarCsv_ = nullptr;
    HWND lista_ = nullptr;

    HWND lblNombre_ = nullptr;
    HWND edNombre_ = nullptr;
    HWND lblModelo_ = nullptr;
    HWND edModelo_ = nullptr;
    HWND lblTarifa_ = nullptr;
    HWND edTarifa_ = nullptr;
    HWND lblNotas_ = nullptr;
    HWND edNotas_ = nullptr;
    HWND btnNueva_ = nullptr;
    HWND btnGuardar_ = nullptr;
    HWND btnActivo_ = nullptr;
    HWND btnEliminar_ = nullptr;

    HWND historialOrdenes_ = nullptr;

    std::vector<ResumenMaquina> resumenes_;
    Maquina actual_;
    ResumenMaquina metricasActual_;
    bool cargando_ = false;
    std::function<void(Id)> alAbrirOrden_;
};
