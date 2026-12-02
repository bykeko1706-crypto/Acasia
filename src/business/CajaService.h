// =============================================================================
//  Pixel Studio - CajaService.h  (Flujo de caja)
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
                        const std::string& fecha = "");
    Id registrarEgreso(const std::string& categoria, const std::string& concepto, double monto,
                       Moneda moneda = Moneda::USD, const std::string& notas = "",
                       const std::string& fecha = "");
    Id registrarCompraDivisa(const std::string& destino, double montoUsdComprado, double tasaCompra,
                             const std::string& notas = "", const std::string& fecha = "");
    static bool esCompraDivisa(const std::string& categoria);

    std::optional<MovimientoCaja> obtener(Id id);

    std::vector<MovimientoCaja> listar(const std::string& desde = "", const std::string& hasta = "",
                                       const std::string& tipo = "", const std::string& categoria = "");

    void actualizar(const MovimientoCaja& movimiento);  // solo movimientos manuales
    void eliminar(Id id);                               // solo movimientos manuales

    ResumenCaja resumenMes(const std::string& anioMes = "");
    ResumenCaja resumenRango(const std::string& desde, const std::string& hasta);

    static std::vector<std::string> categoriasIngreso();
    static std::vector<std::string> categoriasEgreso();

private:
    Id registrarSimple(const char* tipo, const std::string& categoria, const std::string& concepto,
                       double monto, Moneda moneda, const std::string& notas, const std::string& fecha);
    static MovimientoCaja leer(Statement& st);

    DatabaseManager& db_;
    ConfiguracionService cfg_;
};
