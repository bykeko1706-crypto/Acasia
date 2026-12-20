// =============================================================================
//  Acasia - Pestana.h  (Pagina base de cada pestana)
//
//  Cada pestana es una ventana hija (contenedor) que vive encima del control de
//  pestanas. La clase base se encarga del ciclo de vida de la ventana y reenvia
//  los mensajes a metodos virtuales sencillos:
//     alCrear()         -> crear los controles hijos
//     alRedimensionar() -> acomodar los controles al tamano disponible
//     alComando()       -> botones, cuadros de texto (WM_COMMAND)
//     alNotificar()     -> tablas (WM_NOTIFY)
//     alPintar()        -> dibujo propio sobre el fondo blanco
//     actualizar()      -> recargar los datos desde la base de datos
// =============================================================================
#pragma once

#include <windows.h>
#include <commctrl.h>

#include "Servicios.h"

class Pestana {
public:
    explicit Pestana(Servicios& servicios) : srv_(servicios) {}
    virtual ~Pestana() = default;

    Pestana(const Pestana&) = delete;
    Pestana& operator=(const Pestana&) = delete;

    // Crea la ventana contenedora (oculta) como hija de "padre".
    bool crear(HWND padre, HINSTANCE instancia);
    HWND hwnd() const { return hwnd_; }

    virtual const wchar_t* titulo() const = 0;
    // Recarga los datos. Puede lanzar excepciones: quien la llame debe usar Ui::ejecutarSeguro.
    virtual void actualizar() {}
    // Limpia selecciones/borradores locales y recarga (tras restaurar o vaciar la BD).
    virtual void reiniciarEstado() { actualizar(); }

protected:
    virtual void alCrear() = 0;
    virtual void alRedimensionar(int ancho, int alto) = 0;
    virtual void alComando(int id, int codigo, HWND origen) {
        (void)id;
        (void)codigo;
        (void)origen;
    }
    virtual LRESULT alNotificar(NMHDR* aviso) {
        (void)aviso;
        return 0;
    }
    virtual void alPintar(HDC dc, const RECT& area) {
        (void)dc;
        (void)area;
    }

    Servicios& srv_;
    HWND hwnd_ = nullptr;

private:
    static LRESULT CALLBACK procVentana(HWND h, UINT mensaje, WPARAM wp, LPARAM lp);
    static bool registrarClase(HINSTANCE instancia);
};
