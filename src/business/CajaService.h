// =============================================================================
//  Acasia - CajaService.h  (Flujo de caja multimoneda)
// =============================================================================
#pragma once

#include <optional>
#include <string>
#include <vector>

#include "ConfiguracionService.h"
#include "DatabaseManager.h"
#include "Entidades.h"

class CajaService {
public:
    explicit CajaService(DatabaseManager& db) : db_(db), cfg_(db) {}

    Id registrar(MovimientoCaja& movimiento);

    Id registrarIngreso(const std::string& categoria, const std::string& concepto, double monto,
                        Moneda moneda = Moneda::USD, const std::string& notas = "",
                        const std::string& fecha = "", const std::string& monedaPago = MonedaPago::Local);
    Id registrarEgreso(const std::string& categoria, const std::string& concepto, double monto,
                       Moneda moneda = Moneda::USD, const std::string& notas = "",
                       const std::string& fecha = "", const std::string& monedaPago = MonedaPago::Local);
    Id registrarCompraDivisa(const std::string& destino, double montoUsdComprado, double tasaCompra,
                             const std::string& notas = "", const std::string& fecha = "");
    static bool esCompraDivisa(const std::string& categoria);
    static bool esMonedaPagoValida(const std::string& monedaPago);

    std::optional<MovimientoCaja> obtener(Id id);
    std::optional<MovimientoCaja> obtenerPorOrden(Id ordenId);

    std::vector<MovimientoCaja> listar(const std::string& desde = "", const std::string& hasta = "",
                                       const std::string& tipo = "", const std::string& categoria = "");

    // Protege cobros ligados a ordenes entregadas (deben editarse/revertirse desde Ordenes).
    void actualizar(const MovimientoCaja& movimiento);
    void eliminar(Id id);

    ResumenCaja resumenMes(const std::string& anioMes = "");
    ResumenCaja resumenRango(const std::string& desde, const std::string& hasta);

    static std::vector<std::string> categoriasIngreso();
    static std::vector<std::string> categoriasEgreso();

private:
    Id registrarSimple(const char* tipo, const std::string& categoria, const std::string& concepto,
                       double monto, Moneda moneda, const std::string& notas, const std::string& fecha,
                       const std::string& monedaPago);
    static MovimientoCaja leer(Statement& st);

    DatabaseManager& db_;
    ConfiguracionService cfg_;
};
