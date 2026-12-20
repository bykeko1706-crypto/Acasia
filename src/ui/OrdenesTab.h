// =============================================================================
//  Acasia - OrdenesTab.h  (Cotizador 3D, Trabajos y Proyectos del Taller)
// =============================================================================
#pragma once

#include <string>
#include <vector>

#include "Entidades.h"
#include "Pestana.h"

class OrdenesTab : public Pestana {
public:
    explicit OrdenesTab(Servicios& servicios) : Pestana(servicios) {}

    const wchar_t* titulo() const override { return L"Órdenes y Proyectos"; }
    void actualizar() override;
    void reiniciarEstado() override {
        filaActual_ = -1;
        lineaEditando_ = -1;
        sucio_ = false;
        cargarOrden(Orden(), {});
        actualizar();
    }
    void abrirOrdenPorId(Id ordenId);

protected:
    void alCrear() override;
    void alRedimensionar(int ancho, int alto) override;
    void alComando(int id, int codigo, HWND origen) override;
    LRESULT alNotificar(NMHDR* aviso) override;
    void alPintar(HDC dc, const RECT& area) override;

private:
    void recargarCatalogos();
    void llenarClientes();
    void llenarMaquinas();
    void llenarItems(Id filamentoInactivoPermitido = 0);
    void recargarLista();
    void seleccionarFila(int indice);
    bool confirmarDescartar();

    void nueva();
    void duplicar();
    void crearClienteRapido();
    void cargarOrden(const Orden& orden, const std::vector<DetalleOrden>& detalles, bool esDuplicado = false);
    void aplicarModo();
    void ajustarControlesLinea();
    void seleccionarLinea(int indice);
    void limpiarControlesLinea();
    bool construirLineaBorrador(DetalleOrden& out) const;
    void mostrarLineas();
    void recalcular();
    void obtenerTasaDocumento(const Orden& o, const Configuracion& cfg, double& tasaOut, double& localOut) const;

    void agregarLinea();
    void quitarLinea();
    bool guardarInterno();
    void guardar();
    void entregarOrden();
    void exportarReciboHtml();
    void copiarWhatsApp();
    void eliminar();

    std::string nombreMaterial(const DetalleOrden& linea) const;
    bool editable() const;

    RECT cardLista_ = {};
    RECT cardEditor_ = {};
    RECT cotizacion_ = {};
    RECT cobrar_ = {};

    HWND lblFiltroEstado_ = nullptr;
    HWND cbFiltroEstado_ = nullptr;
    HWND lblBuscar_ = nullptr;
    HWND edBuscar_ = nullptr;
    HWND listaOrd_ = nullptr;

    HWND lblCliente_ = nullptr;
    HWND cbCliente_ = nullptr;
    HWND btnNuevoCliente_ = nullptr;
    HWND lblTrabajo_ = nullptr;
    HWND edTrabajo_ = nullptr;
    HWND lblMaquina_ = nullptr;
    HWND cbMaquina_ = nullptr;
    HWND lblHoras_ = nullptr;
    HWND edHoras_ = nullptr;
    HWND lblTarifa_ = nullptr;
    HWND edTarifa_ = nullptr;
    HWND lblMargen_ = nullptr;
    HWND edMargen_ = nullptr;
    HWND lblNotas_ = nullptr;
    HWND edNotas_ = nullptr;
    HWND lblNotasInternas_ = nullptr;
    HWND edNotasInternas_ = nullptr;

    HWND lblLineas_ = nullptr;
    HWND lblPesoProyecto_ = nullptr;
    HWND listaLineas_ = nullptr;
    HWND lblTipo_ = nullptr;
    HWND cbTipo_ = nullptr;
    HWND lblItem_ = nullptr;
    HWND cbItem_ = nullptr;
    HWND lblDescLinea_ = nullptr;
    HWND edDescLinea_ = nullptr;
    HWND lblGramos_ = nullptr;
    HWND edGramos_ = nullptr;
    HWND lblPurga_ = nullptr;
    HWND edPurga_ = nullptr;
    HWND lblCantidad_ = nullptr;
    HWND edCantidad_ = nullptr;
    HWND lblCosto_ = nullptr;
    HWND edCosto_ = nullptr;
    HWND btnAgregar_ = nullptr;
    HWND btnCancelarLinea_ = nullptr;
    HWND btnQuitar_ = nullptr;

    HWND lblPrecioFinal_ = nullptr;
    HWND edPrecioFinal_ = nullptr;
    HWND chkPesoFactura_ = nullptr;
    HWND btnNueva_ = nullptr;
    HWND btnDuplicar_ = nullptr;
    HWND btnGuardar_ = nullptr;
    HWND btnEntregar_ = nullptr;
    HWND btnExportar_ = nullptr;
    HWND btnWhatsapp_ = nullptr;
    HWND btnEliminar_ = nullptr;

    std::vector<Orden> ordenes_;
    std::vector<Cliente> clientes_;
    std::vector<Maquina> maquinas_;
    std::vector<Filamento> filamentos_;
    std::vector<DetalleOrden> lineas_;
    Orden actual_;
    Cotizacion cot_;
    Configuracion cfg_;
    int filaActual_ = -1;
    int lineaEditando_ = -1;
    bool cargando_ = false;
    bool cargandoLinea_ = false;
    bool sucio_ = false;
};
