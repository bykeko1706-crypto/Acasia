// =============================================================================
//  Acasia - ClienteService.cpp  (CRM simplificado)
// =============================================================================
#include "ClienteService.h"

#include "OrdenService.h"
#include "Util.h"

namespace {

const char* const kColumnas = "id, nombre, documento, telefono, correo, notas, logo_ruta, activo, fecha_registro";

}  // namespace

Cliente ClienteService::leer(Statement& st) {
    Cliente c;
    c.id = st.columnInt64(0);
    c.nombre = st.columnText(1);
    c.documento = st.columnText(2);
    c.telefono = st.columnText(3);
    c.correo = st.columnText(4);
    c.notas = st.columnText(5);
    c.logoRuta = st.columnText(6);
    c.activo = st.columnInt(7) != 0;
    c.fechaRegistro = st.columnText(8);
    return c;
}

void ClienteService::validar(Cliente& c, Id idActual) {
    c.nombre = Util::recortar(c.nombre);
    c.documento = Util::recortar(c.documento);
    c.telefono = Util::recortar(c.telefono);
    c.correo = Util::recortar(c.correo);
    c.notas = Util::recortar(c.notas);
    c.logoRuta = Util::recortar(c.logoRuta);
    if (c.nombre.empty()) throw NegocioException("Indica el nombre o la empresa del cliente.");
    if (!c.correo.empty()) {
        const size_t arroba = c.correo.find('@');
        const bool sinEspacios = c.correo.find_first_of(" \t\r\n") == std::string::npos;
        const bool dominioOk = (arroba != std::string::npos && arroba > 0 &&
                                c.correo.find('.', arroba + 1) != std::string::npos &&
                                arroba + 2 < c.correo.size() && c.correo.back() != '.');
        if (!sinEspacios || !dominioOk) {
            throw NegocioException("El correo no parece válido (ej. cliente@empresa.com).");
        }
    }
    if (!c.documento.empty()) {
        Statement st = db_.prepare(
            "SELECT nombre FROM Clientes WHERE documento = ?1 COLLATE NOCASE AND id <> ?2;");
        st.bindText(1, c.documento).bindInt64(2, idActual);
        if (st.step()) {
            throw NegocioException("Ya existe un cliente con la Cédula/RIF " + c.documento + " (" +
                                   st.columnText(0) + ").");
        }
    }
}

Id ClienteService::crear(Cliente& c) {
    validar(c, 0);
    Statement st = db_.prepare(
        "INSERT INTO Clientes (nombre, documento, telefono, correo, notas, logo_ruta, activo) "
        "VALUES (?1, ?2, ?3, ?4, ?5, ?6, ?7);");
    st.bindText(1, c.nombre).bindText(2, c.documento).bindText(3, c.telefono).bindText(4, c.correo);
    st.bindText(5, c.notas).bindText(6, Util::recortar(c.logoRuta)).bindInt(7, c.activo ? 1 : 0);
    st.execute();
    c.id = db_.lastInsertId();
    return c.id;
}

void ClienteService::actualizar(const Cliente& datos) {
    Cliente c = datos;
    validar(c, c.id);
    Statement st = db_.prepare(
        "UPDATE Clientes SET nombre = ?1, documento = ?2, telefono = ?3, correo = ?4, notas = ?5, "
        "logo_ruta = ?6, activo = ?7 WHERE id = ?8;");
    st.bindText(1, c.nombre).bindText(2, c.documento).bindText(3, c.telefono).bindText(4, c.correo);
    st.bindText(5, c.notas).bindText(6, Util::recortar(c.logoRuta)).bindInt(7, c.activo ? 1 : 0).bindInt64(8, c.id);
    st.execute();
    if (db_.changes() == 0) throw NegocioException("El cliente no existe.");
}

std::optional<Cliente> ClienteService::obtener(Id id) {
    Statement st = db_.prepare(std::string("SELECT ") + kColumnas + " FROM Clientes WHERE id = ?1;");
    st.bindInt64(1, id);
    if (!st.step()) return std::nullopt;
    return leer(st);
}

std::vector<Cliente> ClienteService::listar(const std::string& filtro, bool soloActivos) {
    Statement st = db_.prepare(
        std::string("SELECT ") + kColumnas + " FROM Clientes "
        "WHERE (?1 = 0 OR activo = 1) "
        "AND (?2 = '' OR nombre LIKE ?3 ESCAPE '\\' OR documento LIKE ?3 ESCAPE '\\' "
        "OR telefono LIKE ?3 ESCAPE '\\' OR correo LIKE ?3 ESCAPE '\\') "
        "ORDER BY nombre COLLATE NOCASE, id;");
    st.bindInt(1, soloActivos ? 1 : 0).bindText(2, Util::recortar(filtro)).bindText(3, Util::patronLike(filtro));
    std::vector<Cliente> lista;
    while (st.step()) lista.push_back(leer(st));
    return lista;
}

void ClienteService::cambiarActivo(Id id, bool activo) {
    Statement st = db_.prepare("UPDATE Clientes SET activo = ?1 WHERE id = ?2;");
    st.bindInt(1, activo ? 1 : 0).bindInt64(2, id);
    st.execute();
    if (db_.changes() == 0) throw NegocioException("El cliente no existe.");
}

void ClienteService::eliminar(Id id) {
    {
        Statement st = db_.prepare("SELECT COUNT(*) FROM Ordenes WHERE cliente_id = ?1;");
        st.bindInt64(1, id);
        st.step();
        if (st.columnInt(0) > 0) {
            throw NegocioException("Este cliente tiene órdenes en su historial y no se puede eliminar. "
                                   "Desactívalo para ocultarlo de la lista.");
        }
    }
    Statement st = db_.prepare("DELETE FROM Clientes WHERE id = ?1;");
    st.bindInt64(1, id);
    st.execute();
    if (db_.changes() == 0) throw NegocioException("El cliente no existe.");
}

ResumenCliente ClienteService::resumen(Id id) {
    Statement st = db_.prepare(
        "SELECT cliente_id, nombre, total_comprado_usd, num_ordenes, num_entregadas "
        "FROM vw_resumen_clientes WHERE cliente_id = ?1;");
    st.bindInt64(1, id);
    if (!st.step()) throw NegocioException("El cliente no existe.");
    ResumenCliente r;
    r.clienteId = st.columnInt64(0);
    r.nombre = st.columnText(1);
    r.totalCompradoUsd = Util::redondear(st.columnDouble(2));
    r.numOrdenes = st.columnInt(3);
    r.numEntregadas = st.columnInt(4);
    return r;
}

std::vector<ResumenCliente> ClienteService::listarResumenes() {
    Statement st = db_.prepare(
        "SELECT r.cliente_id, r.nombre, r.total_comprado_usd, r.num_ordenes, r.num_entregadas "
        "FROM vw_resumen_clientes r JOIN Clientes c ON c.id = r.cliente_id "
        "WHERE c.activo = 1 ORDER BY r.total_comprado_usd DESC, r.nombre COLLATE NOCASE;");
    std::vector<ResumenCliente> lista;
    while (st.step()) {
        ResumenCliente r;
        r.clienteId = st.columnInt64(0);
        r.nombre = st.columnText(1);
        r.totalCompradoUsd = Util::redondear(st.columnDouble(2));
        r.numOrdenes = st.columnInt(3);
        r.numEntregadas = st.columnInt(4);
        lista.push_back(r);
    }
    return lista;
}

std::vector<Orden> ClienteService::historialOrdenes(Id clienteId) {
    OrdenService ordenes(db_);
    return ordenes.listar("", clienteId, "");
}
