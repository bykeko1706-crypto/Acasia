// =============================================================================
//  Acasia - MaquinaService.cpp  (Registro de maquinas del taller)
// =============================================================================
#include "MaquinaService.h"

#include "Util.h"

namespace {

const char* const kColumnas = "m.id, m.nombre, m.modelo, m.notas, m.tarifa_hora_usd, m.activo, m.fecha_registro";

// Precio cobrado de una orden: el precio final manual si existe, si no el sugerido.
const char* const kPrecioOrden = "(CASE WHEN o.precio_final_usd > 0 THEN o.precio_final_usd ELSE o.precio_sugerido_usd END)";

std::string sqlResumen() {
    return std::string("SELECT ") + kColumnas + ", "
           "COALESCE(SUM(CASE WHEN o.estado = 'Entregado' THEN o.horas_impresion END), 0), "
           "COALESCE(SUM(CASE WHEN o.estado = 'Entregado' THEN 1 END), 0), "
           "COALESCE(SUM(CASE WHEN o.estado = 'Entregado' THEN " + kPrecioOrden + " END), 0), "
           "COALESCE(SUM(CASE WHEN o.estado = 'Entregado' THEN o.costo_total_usd END), 0), "
           "COALESCE(SUM(CASE WHEN o.estado = 'Cotizado' THEN 1 END), 0), "
           "COALESCE(SUM(CASE WHEN o.estado = 'Cotizado' THEN o.horas_impresion END), 0), "
           "COALESCE(SUM(CASE WHEN o.estado = 'Entregado' "
           "  AND strftime('%Y-%m', o.fecha_completada) = strftime('%Y-%m', 'now', 'localtime') "
           "  THEN " + kPrecioOrden + " END), 0) "
           "FROM Maquinas m LEFT JOIN Ordenes o ON o.maquina_id = m.id ";
}

ResumenMaquina leerResumen(Statement& st, Maquina m) {
    ResumenMaquina r;
    r.maquina = std::move(m);
    r.horasUso = Util::redondear(st.columnDouble(7), 2);
    r.ordenesEntregadas = st.columnInt(8);
    r.generadoUsd = Util::redondear(st.columnDouble(9));
    r.costoUsd = Util::redondear(st.columnDouble(10));
    r.ordenesEnCola = st.columnInt(11);
    r.horasEnCola = Util::redondear(st.columnDouble(12), 2);
    r.generadoMesUsd = Util::redondear(st.columnDouble(13));
    return r;
}

}  // namespace

Maquina MaquinaService::leer(Statement& st, int o) {
    Maquina m;
    m.id = st.columnInt64(o + 0);
    m.nombre = st.columnText(o + 1);
    m.modelo = st.columnText(o + 2);
    m.notas = st.columnText(o + 3);
    m.tarifaHoraUsd = st.columnDouble(o + 4);
    m.activo = st.columnInt(o + 5) != 0;
    m.fechaRegistro = st.columnText(o + 6);
    return m;
}

void MaquinaService::validar(Maquina& m, Id idActual) {
    m.nombre = Util::recortar(m.nombre);
    m.modelo = Util::recortar(m.modelo);
    m.notas = Util::recortar(m.notas);
    if (m.nombre.empty()) throw NegocioException("Indica el nombre de la máquina (ej. Bambu P1S #1).");
    if (!Util::esFinito(m.tarifaHoraUsd) || m.tarifaHoraUsd < 0) {
        throw NegocioException("La tarifa por hora no puede ser negativa.");
    }
    m.tarifaHoraUsd = Util::redondear(m.tarifaHoraUsd, 4);

    Statement st = db_.prepare("SELECT COUNT(*) FROM Maquinas WHERE nombre = ?1 COLLATE NOCASE AND id <> ?2;");
    st.bindText(1, m.nombre).bindInt64(2, idActual);
    if (st.step() && st.columnInt(0) > 0) {
        throw NegocioException("Ya existe una máquina llamada \"" + m.nombre + "\". Usa un nombre distinto.");
    }
}

Id MaquinaService::crear(Maquina& m) {
    validar(m, 0);
    Statement st = db_.prepare(
        "INSERT INTO Maquinas (nombre, modelo, tarifa_hora_usd, notas, activo) VALUES (?1, ?2, ?3, ?4, ?5);");
    st.bindText(1, m.nombre).bindText(2, m.modelo).bindDouble(3, m.tarifaHoraUsd).bindText(4, m.notas);
    st.bindInt(5, m.activo ? 1 : 0);
    st.execute();
    m.id = db_.lastInsertId();
    return m.id;
}

void MaquinaService::actualizar(const Maquina& datos) {
    Maquina m = datos;
    validar(m, m.id);
    Statement st = db_.prepare(
        "UPDATE Maquinas SET nombre = ?1, modelo = ?2, tarifa_hora_usd = ?3, notas = ?4, activo = ?5 WHERE id = ?6;");
    st.bindText(1, m.nombre).bindText(2, m.modelo).bindDouble(3, m.tarifaHoraUsd).bindText(4, m.notas);
    st.bindInt(5, m.activo ? 1 : 0).bindInt64(6, m.id);
    st.execute();
    if (db_.changes() == 0) throw NegocioException("La máquina no existe.");
}

std::optional<Maquina> MaquinaService::obtener(Id id) {
    Statement st = db_.prepare(std::string("SELECT ") + kColumnas + " FROM Maquinas m WHERE m.id = ?1;");
    st.bindInt64(1, id);
    if (!st.step()) return std::nullopt;
    return leer(st);
}

std::vector<Maquina> MaquinaService::listar(bool soloActivas) {
    Statement st = db_.prepare(std::string("SELECT ") + kColumnas +
                               " FROM Maquinas m WHERE (?1 = 0 OR m.activo = 1) "
                               "ORDER BY m.activo DESC, m.nombre COLLATE NOCASE, m.id;");
    st.bindInt(1, soloActivas ? 1 : 0);
    std::vector<Maquina> lista;
    while (st.step()) lista.push_back(leer(st));
    return lista;
}

void MaquinaService::cambiarActivo(Id id, bool activo) {
    Statement st = db_.prepare("UPDATE Maquinas SET activo = ?1 WHERE id = ?2;");
    st.bindInt(1, activo ? 1 : 0).bindInt64(2, id);
    st.execute();
    if (db_.changes() == 0) throw NegocioException("La máquina no existe.");
}

int MaquinaService::contarOrdenes(Id id) {
    Statement st = db_.prepare("SELECT COUNT(*) FROM Ordenes WHERE maquina_id = ?1;");
    st.bindInt64(1, id);
    return st.step() ? st.columnInt(0) : 0;
}

int MaquinaService::contarMermas(Id id) {
    Statement st = db_.prepare("SELECT COUNT(*) FROM MermasFilamento WHERE maquina_id = ?1;");
    st.bindInt64(1, id);
    return st.step() ? st.columnInt(0) : 0;
}

void MaquinaService::eliminar(Id id) {
    if (!obtener(id)) throw NegocioException("La máquina no existe.");
    const int n = contarOrdenes(id);
    if (n > 0) {
        throw NegocioException("Esta máquina tiene " + std::to_string(n) +
                               " orden(es) en su historial y no se puede eliminar.\n"
                               "Desactívala para retirarla: se conservan sus horas y ventas.");
    }
    const int nm = contarMermas(id);
    if (nm > 0) {
        throw NegocioException("Esta máquina tiene " + std::to_string(nm) +
                               " merma(s) registrada(s) en su historial y no se puede eliminar.\n"
                               "Desactívala para conservar la trazabilidad de pérdidas.");
    }
    Statement st = db_.prepare("DELETE FROM Maquinas WHERE id = ?1;");
    st.bindInt64(1, id);
    st.execute();
}

std::vector<ResumenMaquina> MaquinaService::resumenes(bool incluirInactivas) {
    Statement st = db_.prepare(sqlResumen() +
                               "WHERE (?1 = 1 OR m.activo = 1) GROUP BY m.id "
                               "ORDER BY m.activo DESC, m.nombre COLLATE NOCASE, m.id;");
    st.bindInt(1, incluirInactivas ? 1 : 0);
    std::vector<ResumenMaquina> lista;
    while (st.step()) lista.push_back(leerResumen(st, leer(st)));
    return lista;
}

ResumenMaquina MaquinaService::resumen(Id id) {
    Statement st = db_.prepare(sqlResumen() + "WHERE m.id = ?1 GROUP BY m.id;");
    st.bindInt64(1, id);
    if (!st.step()) throw NegocioException("La máquina no existe.");
    return leerResumen(st, leer(st));
}
