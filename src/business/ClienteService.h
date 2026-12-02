// =============================================================================
//  Pixel Studio - ClienteService.h  (CRM simplificado)
// =============================================================================
#pragma once

#include <optional>
#include <string>
#include <vector>

#include "DatabaseManager.h"
#include "Entidades.h"

class ClienteService {
public:
    explicit ClienteService(DatabaseManager& db) : db_(db) {}

    Id crear(Cliente& cliente);
    void actualizar(const Cliente& cliente);
    std::optional<Cliente> obtener(Id id);
    std::vector<Cliente> listar(const std::string& filtro = "", bool soloActivos = true);

    void cambiarActivo(Id id, bool activo);
    void eliminar(Id id);

    ResumenCliente resumen(Id id);
    std::vector<ResumenCliente> listarResumenes();

    std::vector<Orden> historialOrdenes(Id clienteId);

private:
    void validar(Cliente& c, Id idActual);
    static Cliente leer(Statement& st);

    DatabaseManager& db_;
};
