// =============================================================================
//  Acasia - MaquinaService.h  (Registro de maquinas del taller)
//
//  Cada maquina tiene su propia tarifa por hora. Las ordenes se asignan a una
//  maquina y de ahi salen sus horas de uso y el dinero que ha generado.
// =============================================================================
#pragma once

#include <optional>
#include <string>
#include <vector>

#include "DatabaseManager.h"
#include "Entidades.h"

class MaquinaService {
public:
    explicit MaquinaService(DatabaseManager& db) : db_(db) {}

    Id crear(Maquina& maquina);
    void actualizar(const Maquina& maquina);
    std::optional<Maquina> obtener(Id id);
    std::vector<Maquina> listar(bool soloActivas = true);

    void cambiarActivo(Id id, bool activo);
    // Solo se elimina si no tiene ordenes ni mermas; si las tiene, hay que desactivarla (se conserva su historial).
    void eliminar(Id id);
    int contarOrdenes(Id id);
    int contarMermas(Id id);

    // Estadisticas de uso: horas, ordenes entregadas, dinero generado, costo y cola pendiente.
    std::vector<ResumenMaquina> resumenes(bool incluirInactivas = true);
    ResumenMaquina resumen(Id id);

private:
    void validar(Maquina& m, Id idActual);
    static Maquina leer(Statement& st, int offset = 0);

    DatabaseManager& db_;
};
