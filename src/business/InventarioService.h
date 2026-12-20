// =============================================================================
//  Acasia - InventarioService.h  (Solo Bobinas de Filamento)
// =============================================================================
#pragma once

#include <optional>
#include <string>
#include <vector>

#include "CajaService.h"
#include "ConfiguracionService.h"
#include "DatabaseManager.h"
#include "Entidades.h"

class InventarioService {
public:
    explicit InventarioService(DatabaseManager& db) : db_(db), cfg_(db), caja_(db) {}

    Id crearFilamento(Filamento& filamento, bool registrarCompraEnCaja = false,
                      const std::string& monedaPago = MonedaPago::Local);
    void actualizarFilamento(const Filamento& filamento);
    std::optional<Filamento> obtenerFilamento(Id id);
    std::vector<Filamento> listarFilamentos(const std::string& filtro = "", bool soloActivos = true,
                                            bool soloCriticos = false);
    std::vector<Filamento> listarCriticos();
    int contarCriticos();

    void ajustarPesoFilamento(Id id, double nuevoPesoG);
    double consumirFilamento(Id id, double gramos);
    std::vector<Filamento> listarCoincidentes(const std::string& material, const std::string& marca,
                                              const std::string& color, bool soloActivos = true,
                                              bool ordenarPorMenorRestante = true);
    double stockTotalCoincidente(const std::string& material, const std::string& marca, const std::string& color);
    double stockTotalCoincidente(Id filamentoId);
    std::vector<ConsumoBobina> consumirEnCascada(Id filamentoReferenciaId, double gramos,
                                                 const std::string& descripcion = "");
    void cambiarActivoFilamento(Id id, bool activo);
    void eliminarFilamento(Id id);

    // ---- Mermas y fallos de impresion ----------------------------------------
    Id registrarMerma(MermaFilamento& merma);
    std::optional<MermaFilamento> obtenerMerma(Id id);
    std::vector<MermaFilamento> listarMermas(const std::string& desde = "", const std::string& hasta = "",
                                             const std::string& filtro = "", Id filamentoId = 0);
    ResumenMermas resumenMermas(const std::string& desde = "", const std::string& hasta = "");
    // Devuelve true si se devolvieron los gramos a una bobina existente.
    bool eliminarMerma(Id id, bool restaurarInventario = true);
    static std::vector<std::string> motivosMerma();

private:
    void validarFilamento(Filamento& f, bool esActualizacion = false);
    static Filamento leerFilamento(Statement& st);
    static MermaFilamento leerMerma(Statement& st);

    DatabaseManager& db_;
    ConfiguracionService cfg_;
    CajaService caja_;
};
