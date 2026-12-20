// =============================================================================
//  Acasia - ClientesTab.h  (Directorio CRM e Historial de Clientes)
// =============================================================================
#pragma once

#include <functional>
#include <string>
#include <vector>

#include "Entidades.h"
#include "Pestana.h"

class ClientesTab : public Pestana {
public:
    explicit ClientesTab(Servicios& servicios, std::function<void(Id)> alAbrirOrden = nullptr)
        : Pestana(servicios), alAbrirOrden_(std::move(alAbrirOrden)) {}

    const wchar_t* titulo() const override { return L"Clientes"; }
    void actualizar() override;
    void reiniciarEstado() override {
        actual_ = Cliente();
        logoPendienteOrigen_.clear();
        quitarLogoPendiente_ = false;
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
    void cargarResumen();
    void nuevo();
    void guardar();
    void alternarActivo();
    void eliminar();
    void cargarLogo();
    void quitarLogo();
    std::string rutaLogoPreview() const;

    RECT cardDirectorio_ = {};
    RECT cardFicha_ = {};
    RECT rectPreviewLogo_ = {};
    RECT cardHistorial_ = {};

    HWND lblBuscar_ = nullptr;
    HWND edBuscar_ = nullptr;
    HWND chkInactivos_ = nullptr;
    HWND lista_ = nullptr;

    HWND lblNombre_ = nullptr;
    HWND edNombre_ = nullptr;
    HWND lblDocumento_ = nullptr;
    HWND edDocumento_ = nullptr;
    HWND lblTelefono_ = nullptr;
    HWND edTelefono_ = nullptr;
    HWND lblCorreo_ = nullptr;
    HWND edCorreo_ = nullptr;
    HWND lblNotas_ = nullptr;
    HWND edNotas_ = nullptr;
    HWND lblLogo_ = nullptr;
    HWND lblLogoArchivo_ = nullptr;
    HWND btnCargarLogo_ = nullptr;
    HWND btnQuitarLogo_ = nullptr;
    HWND btnNuevo_ = nullptr;
    HWND btnGuardar_ = nullptr;
    HWND btnActivo_ = nullptr;
    HWND btnEliminar_ = nullptr;

    HWND lblCompradoT_ = nullptr;
    HWND lblCompradoV_ = nullptr;
    HWND historial_ = nullptr;

    std::vector<Cliente> clientes_;
    Cliente actual_;
    std::wstring logoPendienteOrigen_;
    bool quitarLogoPendiente_ = false;
    bool cargando_ = false;
    std::function<void(Id)> alAbrirOrden_;
};
