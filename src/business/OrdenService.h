// =============================================================================
//  Acasia - OrdenService.h  (Cotizado y Entregado con cobro directo)
// =============================================================================
#pragma once

#include <optional>
#include <string>
#include <vector>

#include "CajaService.h"
#include "ConfiguracionService.h"
#include "DatabaseManager.h"
#include "Entidades.h"
#include "InventarioService.h"

class OrdenService {
public:
    explicit OrdenService(DatabaseManager& db) : db_(db), cfg_(db), inv_(db), caja_(db) {}

    // ---------------- Cotizador ----------------
    static double calcularSubtotalVentaLinea(const DetalleOrden& linea, double horasImpresion, double tarifaHoraUsd,
                                             double margenPorcentaje, const std::vector<DetalleOrden>& detalles);
    static Cotizacion calcularCotizacion(double horasImpresion, double tarifaHoraUsd, double margenPorcentaje,
                                         const std::vector<DetalleOrden>& detalles);

    DetalleOrden crearLineaFilamento(Id filamentoId, const std::string& descripcion, double gramosPieza,
                                     double gramosPurgaSoporte = 0.0, double cantidad = 1.0,
                                     double precioManualUnitarioUsd = 0.0);
    static DetalleOrden crearLineaServicio(const std::string& descripcion, double costoUnitarioUsd,
                                           double cantidad = 1.0, double precioManualUnitarioUsd = 0.0);

    // ---------------- Ordenes ----------------
    // Crea la orden en estado Cotizado o Entregado. Si es Entregado, descuenta filamento
    // y acredita el monto en Caja automaticamente. Devuelve avisos de stock critico.
    std::vector<std::string> crearOrden(Orden& orden, std::vector<DetalleOrden>& detalles);

    // Actualiza ordenes Cotizadas o Entregadas (si es Entregada ajusta inventario solo cuando
    // cambia el filamento requerido y sincroniza su cobro en Caja). Devuelve avisos de stock critico.
    std::vector<std::string> actualizarOrden(Orden& orden, std::vector<DetalleOrden>& detalles);

    // Pasa una orden de Cotizado a Entregado: descuenta filamento y registra ingreso en Caja.
    std::vector<std::string> entregarOrden(Id ordenId);

    // Revierte una orden Entregada a Cotizado: devuelve el filamento a las bobinas y retira el cobro de Caja.
    void revertirACotizado(Id ordenId);

    std::vector<std::string> verificarDisponibilidad(Id ordenId);

    std::optional<Orden> obtener(Id id);
    std::optional<MovimientoCaja> obtenerCobroOrden(Id ordenId);
    std::vector<DetalleOrden> obtenerDetalles(Id ordenId);
    std::vector<ConsumoBobina> obtenerConsumos(Id ordenId);
    std::vector<Orden> listar(const std::string& estado = "", Id clienteId = 0,
                              const std::string& filtro = "", Id maquinaId = 0);

    // Elimina la orden. Si estaba Entregada, devuelve su filamento al inventario y borra su cobro en Caja.
    void eliminar(Id ordenId);

private:
    void validarCabecera(Orden& orden, Id maquinaInactivaPermitida = 0, Id clienteInactivoPermitido = 0);
    void normalizarLinea(DetalleOrden& linea, bool verificarExistencia = true);
    void insertarDetalles(Id ordenId, std::vector<DetalleOrden>& detalles);
    std::vector<std::string> calcularFaltantes(const std::vector<DetalleOrden>& detalles);
    void descontarInventario(Id ordenId, const std::vector<DetalleOrden>& detalles,
                             std::vector<std::string>& avisos);
    void devolverInventario(Id ordenId);
    void registrarIngresoOrden(const Orden& o);
    static Orden leerOrden(Statement& st);
    static DetalleOrden leerDetalle(Statement& st);

    DatabaseManager& db_;
    ConfiguracionService cfg_;
    InventarioService inv_;
    CajaService caja_;
};
