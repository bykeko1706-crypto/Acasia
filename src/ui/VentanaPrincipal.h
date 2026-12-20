// =============================================================================
//  Acasia - VentanaPrincipal.h  (Ventana Principal con Barra Lateral Moderna)
// =============================================================================
#pragma once

#include <windows.h>
#include <commctrl.h>

#include <memory>
#include <string>
#include <vector>

#include "Pestana.h"
#include "Servicios.h"

class VentanaPrincipal {
public:
    VentanaPrincipal(Servicios& servicios, std::wstring rutaBaseDatos)
        : srv_(servicios), rutaBd_(std::move(rutaBaseDatos)) {}
    ~VentanaPrincipal();

    bool crear(HINSTANCE instancia, int modoVentana, bool mostrarAlCrear = true);
    void mostrar(int modoVentana);
    HWND hwnd() const { return hwnd_; }
    void refrescarActual();
    void cambiarTasaRapida();
    void irAPestana(int indice) { mostrarPestana(indice); }

private:
    static LRESULT CALLBACK procVentana(HWND h, UINT mensaje, WPARAM wp, LPARAM lp);
    LRESULT manejar(UINT mensaje, WPARAM wp, LPARAM lp);

    void alCrear();
    void distribuir();
    void mostrarPestana(int indice);
    void irAOrden(Id ordenId);
    void actualizarEstado();
    void pintarSidebar(HDC dc, const RECT& rcCliente);
    void pintarBarraEstado(HDC dc, const RECT& rcCliente);
    int indiceSidebarEnPunto(int x, int y) const;
    void acercaDe();
    void reiniciarEstadoPestanas();

    Servicios& srv_;
    std::wstring rutaBd_;
    HINSTANCE instancia_ = nullptr;
    HWND hwnd_ = nullptr;
    HICON iconoLogo_ = nullptr;
    bool iconoLogoPropio_ = false;
    std::vector<std::unique_ptr<Pestana>> paginas_;
    std::vector<RECT> itemsSidebar_;
    RECT rectTasaSidebar_ = {};
    int actual_ = -1;
    int hoverSidebar_ = -1;
    bool hoverTasa_ = false;
    bool rastreandoMouse_ = false;
    std::string nombreTaller_ = "Acasia";
    std::string simboloLocal_ = "Bs";
    std::string subtituloTasa_ = "1 USD = 1.00 Bs";
    std::string estadoTasaTxt_ = "Tasa activa: no disponible";
};
