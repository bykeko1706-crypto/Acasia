// =============================================================================
//  Acasia - ConfiguracionTab.h  (Configuración del Taller y Respaldos)
// =============================================================================
#pragma once

#include <functional>
#include <string>

#include "Entidades.h"
#include "Pestana.h"

class ConfiguracionTab : public Pestana {
public:
    ConfiguracionTab(Servicios& servicios, std::wstring rutaBd,
                     std::function<void()> alGuardarCallback = nullptr,
                     std::function<void()> alCambiarBdCallback = nullptr)
        : Pestana(servicios),
          rutaBd_(std::move(rutaBd)),
          alGuardarCallback_(std::move(alGuardarCallback)),
          alCambiarBdCallback_(std::move(alCambiarBdCallback)) {}

    const wchar_t* titulo() const override { return L"Configuración"; }
    void actualizar() override;

protected:
    void alCrear() override;
    void alRedimensionar(int ancho, int alto) override;
    void alComando(int id, int codigo, HWND origen) override;
    void alPintar(HDC dc, const RECT& area) override;

private:
    void guardarConfiguracion();
    void cargarLogoTaller();
    void quitarLogoTaller();
    void crearRespaldo();
    void restaurarRespaldo();
    void abrirCarpetaExportaciones();
    void reiniciarBaseDatos();

    std::wstring rutaBd_;
    std::function<void()> alGuardarCallback_;
    std::function<void()> alCambiarBdCallback_;

    RECT cardTaller_ = {};
    RECT cardCalculo_ = {};
    RECT cardLogo_ = {};
    RECT rectPreviewLogo_ = {};
    RECT cardRespaldo_ = {};

    HWND lblNombre_ = nullptr;
    HWND edNombre_ = nullptr;
    HWND lblRif_ = nullptr;
    HWND edRif_ = nullptr;
    HWND lblTelefono_ = nullptr;
    HWND edTelefono_ = nullptr;
    HWND lblDireccion_ = nullptr;
    HWND edDireccion_ = nullptr;

    HWND lblMonedaLocal_ = nullptr;
    HWND cbMonedaLocal_ = nullptr;
    HWND lblTasa_ = nullptr;
    HWND edTasa_ = nullptr;
    HWND lblTarifaHora_ = nullptr;
    HWND edTarifaHora_ = nullptr;
    HWND lblMargen_ = nullptr;
    HWND edMargen_ = nullptr;
    HWND lblUmbral_ = nullptr;
    HWND edUmbral_ = nullptr;

    HWND btnGuardar_ = nullptr;
    HWND btnRestaurar_ = nullptr;

    HWND lblLogoInfo_ = nullptr;
    HWND btnCargarLogo_ = nullptr;
    HWND btnQuitarLogo_ = nullptr;
    std::string logoTallerActual_;

    HWND lblInfoBd_ = nullptr;
    HWND edRutaBd_ = nullptr;
    HWND lblNotaRespaldo_ = nullptr;
    HWND btnRespaldo_ = nullptr;
    HWND btnRestaurarBd_ = nullptr;
    HWND btnAbrirCarpeta_ = nullptr;
    HWND btnReiniciarBd_ = nullptr;
};
