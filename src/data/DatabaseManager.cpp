// =============================================================================
//  Acasia - DatabaseManager.cpp  (Capa de datos SQLite3)
// =============================================================================
#include "DatabaseManager.h"

#include <windows.h>

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <locale>
#include <sstream>
#include <utility>

namespace Texto {

std::wstring aWide(const std::string& utf8) {
    if (utf8.empty()) return std::wstring();
    int n = MultiByteToWideChar(CP_UTF8, 0, utf8.data(), static_cast<int>(utf8.size()), nullptr, 0);
    if (n <= 0) return std::wstring();
    std::wstring wide(static_cast<size_t>(n), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, utf8.data(), static_cast<int>(utf8.size()), &wide[0], n);
    return wide;
}

std::string aUtf8(const std::wstring& wide) {
    if (wide.empty()) return std::string();
    int n = WideCharToMultiByte(CP_UTF8, 0, wide.data(), static_cast<int>(wide.size()),
                                nullptr, 0, nullptr, nullptr);
    if (n <= 0) return std::string();
    std::string utf8(static_cast<size_t>(n), '\0');
    WideCharToMultiByte(CP_UTF8, 0, wide.data(), static_cast<int>(wide.size()),
                        &utf8[0], n, nullptr, nullptr);
    return utf8;
}

}  // namespace Texto

// =============================================================================
//  Statement
// =============================================================================
Statement::Statement(sqlite3* db, const std::string& sql) : db_(db), stmt_(nullptr), sql_(sql) {
    int rc = sqlite3_prepare_v2(db_, sql_.c_str(), -1, &stmt_, nullptr);
    if (rc != SQLITE_OK) {
        throw DatabaseException(std::string("No se pudo preparar la sentencia: ") + sqlite3_errmsg(db_),
                                rc, sql_);
    }
    if (stmt_ == nullptr) {
        throw DatabaseException("La sentencia SQL esta vacia.", SQLITE_MISUSE, sql_);
    }
}

Statement::~Statement() {
    if (stmt_) sqlite3_finalize(stmt_);
}

Statement::Statement(Statement&& otro) noexcept
    : db_(otro.db_), stmt_(otro.stmt_), sql_(std::move(otro.sql_)) {
    otro.stmt_ = nullptr;
}

Statement& Statement::operator=(Statement&& otro) noexcept {
    if (this != &otro) {
        if (stmt_) sqlite3_finalize(stmt_);
        db_ = otro.db_;
        stmt_ = otro.stmt_;
        sql_ = std::move(otro.sql_);
        otro.stmt_ = nullptr;
    }
    return *this;
}

void Statement::verificar(int rc) const {
    if (rc != SQLITE_OK) {
        throw DatabaseException(std::string("Error de SQLite: ") + sqlite3_errmsg(db_), rc, sql_);
    }
}

Statement& Statement::bindInt(int indice, int valor) {
    verificar(sqlite3_bind_int(stmt_, indice, valor));
    return *this;
}

Statement& Statement::bindInt64(int indice, sqlite3_int64 valor) {
    verificar(sqlite3_bind_int64(stmt_, indice, valor));
    return *this;
}

Statement& Statement::bindDouble(int indice, double valor) {
    verificar(sqlite3_bind_double(stmt_, indice, valor));
    return *this;
}

Statement& Statement::bindText(int indice, const std::string& valor) {
    verificar(sqlite3_bind_text(stmt_, indice, valor.c_str(), static_cast<int>(valor.size()),
                                SQLITE_TRANSIENT));
    return *this;
}

Statement& Statement::bindNull(int indice) {
    verificar(sqlite3_bind_null(stmt_, indice));
    return *this;
}

bool Statement::step() {
    int rc = sqlite3_step(stmt_);
    if (rc == SQLITE_ROW) return true;
    if (rc == SQLITE_DONE) return false;
    std::string msg = std::string("Error al ejecutar la sentencia: ") + sqlite3_errmsg(db_);
    sqlite3_reset(stmt_);
    throw DatabaseException(msg, rc, sql_);
}

void Statement::execute() {
    while (step()) {}
}

void Statement::reset() {
    sqlite3_reset(stmt_);
    sqlite3_clear_bindings(stmt_);
}

int Statement::columnCount() const { return sqlite3_column_count(stmt_); }

bool Statement::columnIsNull(int columna) const {
    return sqlite3_column_type(stmt_, columna) == SQLITE_NULL;
}

int Statement::columnInt(int columna) const { return sqlite3_column_int(stmt_, columna); }

sqlite3_int64 Statement::columnInt64(int columna) const {
    return sqlite3_column_int64(stmt_, columna);
}

double Statement::columnDouble(int columna) const { return sqlite3_column_double(stmt_, columna); }

std::string Statement::columnText(int columna) const {
    const unsigned char* texto = sqlite3_column_text(stmt_, columna);
    if (!texto) return std::string();
    const int bytes = sqlite3_column_bytes(stmt_, columna);
    if (bytes <= 0) return std::string();
    return std::string(reinterpret_cast<const char*>(texto), static_cast<size_t>(bytes));
}

// =============================================================================
//  DatabaseManager
// =============================================================================
DatabaseManager::DatabaseManager() : db_(nullptr), txDepth_(0) {}

DatabaseManager::~DatabaseManager() { close(); }

DatabaseManager& DatabaseManager::instance() {
    static DatabaseManager unica;
    return unica;
}

void DatabaseManager::requireOpen() const {
    if (!db_) throw DatabaseException("La base de datos no esta abierta.", SQLITE_MISUSE);
}

void DatabaseManager::open(const std::string& rutaUtf8) {
    if (db_) close();

    int rc = sqlite3_open_v2(rutaUtf8.c_str(), &db_,
                             SQLITE_OPEN_READWRITE | SQLITE_OPEN_CREATE | SQLITE_OPEN_FULLMUTEX,
                             nullptr);
    if (rc != SQLITE_OK) {
        std::string msg = db_ ? sqlite3_errmsg(db_) : "memoria insuficiente";
        if (db_) {
            sqlite3_close(db_);
            db_ = nullptr;
        }
        throw DatabaseException("No se pudo abrir la base de datos '" + rutaUtf8 + "': " + msg, rc);
    }

    try {
        sqlite3_busy_timeout(db_, 5000);
        execute("PRAGMA foreign_keys = ON;");
        execute("PRAGMA journal_mode = WAL;");
        execute("PRAGMA synchronous = NORMAL;");
        initializeSchema();
    } catch (...) {
        close();
        throw;
    }
}

void DatabaseManager::close() {
    if (!db_) return;
    if (txDepth_ > 0) {
        try { sqlite3_exec(db_, "ROLLBACK;", nullptr, nullptr, nullptr); } catch (...) {}
        txDepth_ = 0;
    }
    sqlite3_close_v2(db_);
    db_ = nullptr;
}

void DatabaseManager::backupTo(const std::string& rutaDestinoUtf8) {
    requireOpen();
    sqlite3* destino = nullptr;
    int rc = sqlite3_open_v2(rutaDestinoUtf8.c_str(), &destino,
                             SQLITE_OPEN_READWRITE | SQLITE_OPEN_CREATE, nullptr);
    if (rc != SQLITE_OK) {
        std::string msg = destino ? sqlite3_errmsg(destino) : "memoria insuficiente";
        if (destino) sqlite3_close(destino);
        throw DatabaseException("No se pudo crear el archivo de respaldo: " + msg, rc);
    }

    sqlite3_backup* bk = sqlite3_backup_init(destino, "main", db_, "main");
    if (!bk) {
        std::string msg = sqlite3_errmsg(destino);
        sqlite3_close(destino);
        throw DatabaseException("No se pudo iniciar el respaldo en caliente de SQLite: " + msg, rc);
    }
    rc = sqlite3_backup_step(bk, -1);
    const int rcFin = sqlite3_backup_finish(bk);
    sqlite3_close(destino);

    if (rc != SQLITE_DONE && rc != SQLITE_OK) {
        throw DatabaseException("Error al copiar los datos durante el respaldo (SQLite).", rc);
    }
    if (rcFin != SQLITE_OK) {
        throw DatabaseException("Error al finalizar el archivo de respaldo (SQLite).", rcFin);
    }
}

bool DatabaseManager::validarArchivoRespaldo(const std::string& rutaUtf8, std::string& motivoError) {
    motivoError.clear();
    sqlite3* test = nullptr;
    const int rc = sqlite3_open_v2(rutaUtf8.c_str(), &test, SQLITE_OPEN_READONLY, nullptr);
    if (rc != SQLITE_OK) {
        motivoError = test ? sqlite3_errmsg(test) : "No se pudo abrir el archivo.";
        if (test) sqlite3_close(test);
        return false;
    }

    bool valido = false;
    {
        sqlite3_stmt* st = nullptr;
        if (sqlite3_prepare_v2(test, "PRAGMA quick_check;", -1, &st, nullptr) == SQLITE_OK && st) {
            if (sqlite3_step(st) == SQLITE_ROW) {
                const unsigned char* txt = sqlite3_column_text(st, 0);
                if (txt && std::string(reinterpret_cast<const char*>(txt)) == "ok") {
                    valido = true;
                } else {
                    motivoError = txt ? std::string(reinterpret_cast<const char*>(txt)) : "quick_check falló.";
                }
            } else {
                motivoError = "El archivo no es una base de datos SQLite válida.";
            }
            sqlite3_finalize(st);
        } else {
            motivoError = "El archivo no es una base de datos SQLite válida.";
        }
    }

    if (valido) {
        const char* requeridas[] = {"Clientes", "InventarioFilamentos", "Ordenes", "Configuracion"};
        for (const char* tabla : requeridas) {
            sqlite3_stmt* st = nullptr;
            if (sqlite3_prepare_v2(test,
                                   "SELECT 1 FROM sqlite_master WHERE type='table' AND name=?1;",
                                   -1, &st, nullptr) != SQLITE_OK || !st) {
                valido = false;
                motivoError = "No se pudo inspeccionar las tablas del respaldo.";
                break;
            }
            sqlite3_bind_text(st, 1, tabla, -1, SQLITE_STATIC);
            const bool existe = (sqlite3_step(st) == SQLITE_ROW);
            sqlite3_finalize(st);
            if (!existe) {
                valido = false;
                motivoError = std::string("El archivo no parece ser un respaldo de Acasia (falta tabla ") + tabla + ").";
                break;
            }
        }
    }

    sqlite3_close(test);
    return valido;
}

void DatabaseManager::execute(const std::string& sql) {
    requireOpen();
    char* err = nullptr;
    int rc = sqlite3_exec(db_, sql.c_str(), nullptr, nullptr, &err);
    if (rc != SQLITE_OK) {
        std::string msg = err ? err : "error desconocido";
        sqlite3_free(err);
        throw DatabaseException("Error al ejecutar SQL: " + msg, rc, sql);
    }
}

Statement DatabaseManager::prepare(const std::string& sql) {
    requireOpen();
    return Statement(db_, sql);
}

void DatabaseManager::begin() {
    requireOpen();
    if (txDepth_ == 0) {
        execute("BEGIN IMMEDIATE;");
    } else {
        execute("SAVEPOINT sp_" + std::to_string(txDepth_) + ";");
    }
    ++txDepth_;
}

void DatabaseManager::commit() {
    requireOpen();
    if (txDepth_ == 0) throw DatabaseException("No hay una transaccion activa para confirmar.");
    try {
        if (txDepth_ == 1) {
            execute("COMMIT;");
        } else {
            execute("RELEASE SAVEPOINT sp_" + std::to_string(txDepth_ - 1) + ";");
        }
        --txDepth_;
    } catch (...) {
        if (sqlite3_get_autocommit(db_) != 0) txDepth_ = 0;
        throw;
    }
    if (sqlite3_get_autocommit(db_) != 0) txDepth_ = 0;
}

void DatabaseManager::rollback() {
    requireOpen();
    if (txDepth_ == 0) return;
    if (sqlite3_get_autocommit(db_) != 0) {
        txDepth_ = 0;
        return;
    }
    try {
        if (txDepth_ == 1) {
            execute("ROLLBACK;");
        } else {
            const std::string nombre = "sp_" + std::to_string(txDepth_ - 1);
            execute("ROLLBACK TO SAVEPOINT " + nombre + ";");
            execute("RELEASE SAVEPOINT " + nombre + ";");
        }
        --txDepth_;
    } catch (...) {
        if (sqlite3_get_autocommit(db_) != 0) txDepth_ = 0;
        throw;
    }
    if (sqlite3_get_autocommit(db_) != 0) txDepth_ = 0;
}

sqlite3_int64 DatabaseManager::lastInsertId() const {
    requireOpen();
    return sqlite3_last_insert_rowid(db_);
}

int DatabaseManager::changes() const {
    requireOpen();
    return sqlite3_changes(db_);
}

int DatabaseManager::schemaVersion() {
    Statement st = prepare("PRAGMA user_version;");
    return st.step() ? st.columnInt(0) : 0;
}

std::string DatabaseManager::getConfig(const std::string& clave, const std::string& porDefecto) {
    Statement st = prepare("SELECT valor FROM Configuracion WHERE clave = ?;");
    st.bindText(1, clave);
    if (st.step()) return st.columnText(0);
    return porDefecto;
}

double DatabaseManager::getConfigDouble(const std::string& clave, double porDefecto) {
    std::string texto = getConfig(clave, "");
    if (texto.empty()) return porDefecto;
    std::istringstream is(texto);
    is.imbue(std::locale::classic());
    double valor = porDefecto;
    if (!(is >> valor) || !std::isfinite(valor)) return porDefecto;
    return valor;
}

void DatabaseManager::setConfig(const std::string& clave, const std::string& valor) {
    Statement st = prepare(
        "INSERT INTO Configuracion (clave, valor) VALUES (?, ?) "
        "ON CONFLICT(clave) DO UPDATE SET valor = excluded.valor, "
        "actualizado = datetime('now','localtime');");
    st.bindText(1, clave).bindText(2, valor);
    st.execute();
}

// =============================================================================
//  Esquema Simplificado (Version 2)
// =============================================================================
bool DatabaseManager::tablaExiste(const std::string& nombre) {
    Statement st = prepare("SELECT 1 FROM (SELECT type, name FROM sqlite_master UNION ALL "
        "SELECT type, name FROM sqlite_temp_master) WHERE type = 'table' AND name = ?1;");
    st.bindText(1, nombre);
    return st.step();
}

bool DatabaseManager::columnaExiste(const std::string& tabla, const std::string& columna) {
    Statement st = prepare("SELECT 1 FROM pragma_table_info(?1) WHERE name = ?2;");
    st.bindText(1, tabla).bindText(2, columna);
    return st.step();
}

// Convierte una base de datos de la version 1 (con facturas, pagos, insumos y 6 estados)
// al esquema simplificado de la version 2, conservando clientes, bobinas, ordenes y caja.
void DatabaseManager::migrarV1aV2() {
    if (tablaExiste("Ordenes")) {
        // Copias temporales de lo que se conserva (se leen con el esquema viejo).
        execute("DROP TABLE IF EXISTS temp.m_ordenes;");
        execute("DROP TABLE IF EXISTS temp.m_detalle;");
        execute("DROP TABLE IF EXISTS temp.m_caja;");

        // Estados: Cancelado se descarta; En Cola -> Cotizado; Imprimiendo/Post-procesado
        // -> Entregado solo si ya tenian el filamento descontado, si no vuelven a Cotizado.
        execute(
            "CREATE TEMP TABLE m_ordenes AS SELECT id, cliente_id, descripcion, "
            "CASE WHEN estado = 'Entregado' THEN 'Entregado' "
            "     WHEN estado IN ('Imprimiendo','Post-procesado') AND inventario_descontado = 1 THEN 'Entregado' "
            "     ELSE 'Cotizado' END AS estado, "
            "fecha_creacion, fecha_entrega_estimada, "
            "CASE WHEN (estado = 'Entregado' OR (estado IN ('Imprimiendo','Post-procesado') AND inventario_descontado = 1)) "
            "     THEN COALESCE(fecha_completada, fecha_creacion) ELSE fecha_completada END AS fecha_completada, "
            "horas_impresion, tarifa_hora_usd, "
            "margen_porcentaje, costo_material_usd, costo_maquina_usd, costo_extras_usd, costo_total_usd, "
            "precio_sugerido_usd, precio_final_usd, inventario_descontado, notas "
            "FROM Ordenes WHERE estado <> 'Cancelado';");

        if (tablaExiste("DetalleOrden")) {
            // Las lineas de insumo pasan a ser lineas de servicio (sin vinculo a stock).
            execute(
                "CREATE TEMP TABLE m_detalle AS SELECT d.id, d.orden_id, "
                "CASE WHEN d.tipo_linea = 'Insumo' THEN 'Servicio' ELSE d.tipo_linea END AS tipo_linea, "
                "d.descripcion, "
                "CASE WHEN d.tipo_linea = 'Filamento' THEN d.filamento_id ELSE NULL END AS filamento_id, "
                "CASE WHEN d.tipo_linea = 'Filamento' AND f.id IS NOT NULL THEN TRIM(f.material "
                "  || CASE WHEN COALESCE(f.color,'') <> '' THEN ' ' || f.color ELSE '' END "
                "  || CASE WHEN COALESCE(f.marca,'') <> '' THEN ' (' || f.marca || ')' ELSE '' END) ELSE '' END AS material_nombre, "
                "d.gramos_pieza, d.gramos_purga_soporte, d.cantidad, d.costo_unitario_usd, d.subtotal_usd "
                "FROM DetalleOrden d "
                "LEFT JOIN InventarioFilamentos f ON f.id = d.filamento_id "
                "WHERE d.orden_id IN (SELECT id FROM m_ordenes);");
        }
    }

    if (tablaExiste("MovimientosCaja")) {
        std::string ordenExpr = "NULL";
        if (columnaExiste("MovimientosCaja", "factura_id") && tablaExiste("Facturas")) {
            ordenExpr = "(SELECT f.orden_id FROM Facturas f WHERE f.id = MovimientosCaja.factura_id)";
        }
        execute(
            "CREATE TEMP TABLE m_caja AS SELECT id, fecha, tipo, categoria, concepto, monto_usd, tasa_cambio, "
            "monto_local, " + ordenExpr + " AS orden_id, filamento_id, notas FROM MovimientosCaja;");
    }

    // Tablas viejas fuera.
    execute("DROP VIEW IF EXISTS vw_saldo_facturas;");
    execute("DROP VIEW IF EXISTS vw_resumen_clientes;");
    execute("DROP TABLE IF EXISTS MovimientosCaja;");
    execute("DROP TABLE IF EXISTS Pagos;");
    execute("DROP TABLE IF EXISTS Facturas;");
    execute("DROP TABLE IF EXISTS DetalleOrden;");
    execute("DROP TABLE IF EXISTS Ordenes;");
    execute("DROP TABLE IF EXISTS Insumos;");

    // Bobinas: columna precio_venta_gramo igual al costo real (el margen se aplica en la orden).
    if (tablaExiste("InventarioFilamentos") && !columnaExiste("InventarioFilamentos", "precio_venta_gramo")) {
        execute("ALTER TABLE InventarioFilamentos ADD COLUMN precio_venta_gramo REAL NOT NULL DEFAULT 0;");
        execute("UPDATE InventarioFilamentos SET precio_venta_gramo = costo_por_gramo;");
    }

    // Esquema nuevo y devolver los datos.
    createTables();
    if (tablaExiste("m_ordenes")) {
        execute(
            "INSERT INTO Ordenes (id, cliente_id, descripcion, estado, fecha_creacion, fecha_entrega_estimada, "
            "fecha_completada, horas_impresion, tarifa_hora_usd, margen_porcentaje, costo_material_usd, "
            "costo_maquina_usd, costo_extras_usd, costo_total_usd, precio_sugerido_usd, precio_final_usd, "
            "inventario_descontado, notas) SELECT * FROM m_ordenes;");
        execute("DROP TABLE m_ordenes;");
    }
    if (tablaExiste("m_detalle")) {
        execute(
            "INSERT INTO DetalleOrden (id, orden_id, tipo_linea, descripcion, filamento_id, material_nombre, "
            "gramos_pieza, gramos_purga_soporte, cantidad, costo_unitario_usd, subtotal_usd) SELECT * FROM m_detalle;");
        execute("DROP TABLE m_detalle;");
    }
    if (tablaExiste("m_caja")) {
        // Un ingreso ligado a una orden que ya no existe (cancelada) pierde el vinculo, no el dinero.
        execute(
            "INSERT INTO MovimientosCaja (id, fecha, tipo, categoria, concepto, monto_usd, tasa_cambio, "
            "monto_local, orden_id, filamento_id, notas) "
            "SELECT id, fecha, tipo, categoria, concepto, monto_usd, tasa_cambio, monto_local, "
            "CASE WHEN orden_id IN (SELECT id FROM Ordenes) THEN orden_id ELSE NULL END, "
            "CASE WHEN filamento_id IN (SELECT id FROM InventarioFilamentos) THEN filamento_id ELSE NULL END, "
            "notas FROM m_caja;");
        execute("DROP TABLE m_caja;");
    }
}

void DatabaseManager::migrarDetalleYConsumoMaterial() {
    auto necesitaMigracion = [this](const std::string& tabla, bool exigirSinNotNullFil) {
        if (!tablaExiste(tabla)) return false;
        if (!columnaExiste(tabla, "material_nombre")) return true;
        Statement st = prepare("SELECT sql FROM sqlite_master WHERE type = 'table' AND name = ?1;");
        st.bindText(1, tabla);
        if (!st.step()) return false;
        const std::string sql = st.columnText(0);
        if (sql.find("RESTRICT") != std::string::npos) return true;
        if (exigirSinNotNullFil && sql.find("filamento_id IS NOT NULL") != std::string::npos) return true;
        return false;
    };

    const char* const kExprNombreMat =
        "COALESCE(CASE WHEN f.id IS NULL THEN '' ELSE TRIM(f.material "
        "|| CASE WHEN COALESCE(f.color,'') <> '' THEN ' ' || f.color ELSE '' END "
        "|| CASE WHEN COALESCE(f.marca,'') <> '' THEN ' (' || f.marca || ')' ELSE '' END) END, '')";

    if (necesitaMigracion("DetalleOrden", true)) {
        const bool teniaColMat = columnaExiste("DetalleOrden", "material_nombre");
        execute("DROP TABLE IF EXISTS DetalleOrden_new;");
        execute(R"SQL(
CREATE TABLE DetalleOrden_new (
    id                   INTEGER PRIMARY KEY AUTOINCREMENT,
    orden_id             INTEGER NOT NULL REFERENCES Ordenes(id) ON UPDATE CASCADE ON DELETE CASCADE,
    tipo_linea           TEXT    NOT NULL CHECK (tipo_linea IN ('Filamento','Servicio')),
    descripcion          TEXT    NOT NULL DEFAULT '',
    filamento_id         INTEGER REFERENCES InventarioFilamentos(id) ON UPDATE CASCADE ON DELETE SET NULL,
    material_nombre      TEXT    NOT NULL DEFAULT '',
    gramos_pieza         REAL    NOT NULL DEFAULT 0 CHECK (gramos_pieza >= 0),
    gramos_purga_soporte REAL    NOT NULL DEFAULT 0 CHECK (gramos_purga_soporte >= 0),
    cantidad             REAL    NOT NULL DEFAULT 1 CHECK (cantidad > 0),
    costo_unitario_usd   REAL    NOT NULL DEFAULT 0 CHECK (costo_unitario_usd >= 0),
    subtotal_usd         REAL    NOT NULL DEFAULT 0 CHECK (subtotal_usd >= 0),
    precio_manual_usd    REAL    NOT NULL DEFAULT 0 CHECK (precio_manual_usd >= 0)
);
)SQL");
        const std::string matSelect =
            teniaColMat
                ? (std::string("CASE WHEN TRIM(COALESCE(d.material_nombre,'')) <> '' THEN d.material_nombre ELSE ") +
                   kExprNombreMat + " END")
                : std::string(kExprNombreMat);
        execute(
            "INSERT INTO DetalleOrden_new (id, orden_id, tipo_linea, descripcion, filamento_id, material_nombre, "
            "gramos_pieza, gramos_purga_soporte, cantidad, costo_unitario_usd, subtotal_usd, precio_manual_usd) "
            "SELECT d.id, d.orden_id, d.tipo_linea, d.descripcion, d.filamento_id, " +
            matSelect +
            ", d.gramos_pieza, d.gramos_purga_soporte, d.cantidad, d.costo_unitario_usd, d.subtotal_usd, "
            "COALESCE(d.precio_manual_usd, 0) FROM DetalleOrden d "
            "LEFT JOIN InventarioFilamentos f ON f.id = d.filamento_id;");
        execute("DROP TABLE DetalleOrden;");
        execute("ALTER TABLE DetalleOrden_new RENAME TO DetalleOrden;");
    }

    if (necesitaMigracion("ConsumoFilamentoOrden", false)) {
        const bool teniaColMat = columnaExiste("ConsumoFilamentoOrden", "material_nombre");
        execute("DROP TABLE IF EXISTS ConsumoFilamentoOrden_new;");
        execute(R"SQL(
CREATE TABLE ConsumoFilamentoOrden_new (
    id              INTEGER PRIMARY KEY AUTOINCREMENT,
    orden_id        INTEGER NOT NULL REFERENCES Ordenes(id) ON UPDATE CASCADE ON DELETE CASCADE,
    filamento_id    INTEGER REFERENCES InventarioFilamentos(id) ON UPDATE CASCADE ON DELETE SET NULL,
    material_nombre TEXT    NOT NULL DEFAULT '',
    gramos_usados   REAL    NOT NULL CHECK (gramos_usados > 0),
    costo_total_usd REAL    NOT NULL DEFAULT 0 CHECK (costo_total_usd >= 0),
    fecha           TEXT    NOT NULL DEFAULT (datetime('now','localtime'))
);
)SQL");
        const std::string matSelect =
            teniaColMat
                ? (std::string("CASE WHEN TRIM(COALESCE(c.material_nombre,'')) <> '' THEN c.material_nombre ELSE ") +
                   kExprNombreMat + " END")
                : std::string(kExprNombreMat);
        execute(
            "INSERT INTO ConsumoFilamentoOrden_new (id, orden_id, filamento_id, material_nombre, "
            "gramos_usados, costo_total_usd, fecha) "
            "SELECT c.id, c.orden_id, c.filamento_id, " +
            matSelect +
            ", c.gramos_usados, c.costo_total_usd, c.fecha FROM ConsumoFilamentoOrden c "
            "LEFT JOIN InventarioFilamentos f ON f.id = c.filamento_id;");
        execute("DROP TABLE ConsumoFilamentoOrden;");
        execute("ALTER TABLE ConsumoFilamentoOrden_new RENAME TO ConsumoFilamentoOrden;");
    }
}

void DatabaseManager::initializeSchema() {
    // La migracion reconstruye tablas, y SQLite exige foreign_keys=OFF fuera de transaccion.
    bool hayEsquemaViejo = false;
    bool requiereFKOff = false;
    if (tablaExiste("Ordenes")) {
        Statement st = prepare("SELECT sql FROM sqlite_master WHERE type = 'table' AND name = 'Ordenes';");
        if (st.step() && st.columnText(0).find("En Cola") != std::string::npos) hayEsquemaViejo = true;
        if (tablaExiste("InventarioFilamentos") && !columnaExiste("InventarioFilamentos", "precio_venta_gramo")) {
            hayEsquemaViejo = true;
        }
        if (tablaExiste("MovimientosCaja") && columnaExiste("MovimientosCaja", "factura_id")) hayEsquemaViejo = true;
    }
    if (hayEsquemaViejo) requiereFKOff = true;
    if (!requiereFKOff && tablaExiste("DetalleOrden")) {
        if (!columnaExiste("DetalleOrden", "material_nombre")) requiereFKOff = true;
        else {
            Statement st = prepare("SELECT sql FROM sqlite_master WHERE type = 'table' AND name = 'DetalleOrden';");
            if (st.step() && (st.columnText(0).find("RESTRICT") != std::string::npos ||
                              st.columnText(0).find("filamento_id IS NOT NULL") != std::string::npos)) {
                requiereFKOff = true;
            }
        }
    }
    if (!requiereFKOff && tablaExiste("ConsumoFilamentoOrden")) {
        if (!columnaExiste("ConsumoFilamentoOrden", "material_nombre")) requiereFKOff = true;
        else {
            Statement st =
                prepare("SELECT sql FROM sqlite_master WHERE type = 'table' AND name = 'ConsumoFilamentoOrden';");
            if (st.step() && st.columnText(0).find("RESTRICT") != std::string::npos) {
                requiereFKOff = true;
            }
        }
    }
    if (requiereFKOff) execute("PRAGMA foreign_keys = OFF;");
    try {
        const int versionPrevia = schemaVersion();
        Transaction tx(*this);
        if (hayEsquemaViejo) migrarV1aV2();
        createTables();
        if (tablaExiste("DetalleOrden") && !columnaExiste("DetalleOrden", "precio_manual_usd")) {
            execute("ALTER TABLE DetalleOrden ADD COLUMN precio_manual_usd REAL NOT NULL DEFAULT 0;");
        }
        if (tablaExiste("Ordenes") && !columnaExiste("Ordenes", "maquina_id")) {
            execute("ALTER TABLE Ordenes ADD COLUMN maquina_id INTEGER "
                    "REFERENCES Maquinas(id) ON UPDATE CASCADE ON DELETE SET NULL;");
        }
        if (tablaExiste("Ordenes") && !columnaExiste("Ordenes", "notas_internas")) {
            execute("ALTER TABLE Ordenes ADD COLUMN notas_internas TEXT NOT NULL DEFAULT '';");
        }
        if (tablaExiste("Clientes") && !columnaExiste("Clientes", "logo_ruta")) {
            execute("ALTER TABLE Clientes ADD COLUMN logo_ruta TEXT NOT NULL DEFAULT '';");
        }
        if (tablaExiste("MovimientosCaja") && !columnaExiste("MovimientosCaja", "moneda_pago")) {
            execute("ALTER TABLE MovimientosCaja ADD COLUMN moneda_pago TEXT NOT NULL DEFAULT 'Local' "
                    "CHECK (moneda_pago IN ('Local','USDT','USD_Fisico'));");
        }
        if (tablaExiste("MovimientosCaja") && !columnaExiste("MovimientosCaja", "es_compra_inventario")) {
            execute("ALTER TABLE MovimientosCaja ADD COLUMN es_compra_inventario INTEGER NOT NULL DEFAULT 0 "
                    "CHECK (es_compra_inventario IN (0,1));");
        }
        if (tablaExiste("MovimientosCaja") && !columnaExiste("MovimientosCaja", "tasa_bcv_ref")) {
            execute("ALTER TABLE MovimientosCaja ADD COLUMN tasa_bcv_ref REAL NOT NULL DEFAULT 0 "
                    "CHECK (tasa_bcv_ref >= 0);");
        }
        if (tablaExiste("MermasFilamento") && !columnaExiste("MermasFilamento", "maquina_nombre")) {
            execute("ALTER TABLE MermasFilamento ADD COLUMN maquina_nombre TEXT NOT NULL DEFAULT '';");
        }
        migrarDetalleYConsumoMaterial();
        if (versionPrevia < 3) {
            execute("UPDATE MovimientosCaja SET es_compra_inventario = 1 "
                    "WHERE tipo = 'Egreso' AND (filamento_id IS NOT NULL OR categoria = 'Compra filamento');");
            execute("UPDATE InventarioFilamentos SET precio_venta_gramo = costo_por_gramo "
                    "WHERE ABS(precio_venta_gramo - costo_por_gramo) > 0.00001;");
            execute("UPDATE MermasFilamento SET maquina_nombre = COALESCE("
                    "(SELECT nombre FROM Maquinas WHERE Maquinas.id = MermasFilamento.maquina_id), '') "
                    "WHERE TRIM(COALESCE(maquina_nombre,'')) = '' AND maquina_id IS NOT NULL;");
        }
        createViews();
        createIndexes();
        insertDefaults();
        inicializarMaquinas();
        execute("PRAGMA user_version = 3;");
        tx.commit();
    } catch (...) {
        if (requiereFKOff) { try { execute("PRAGMA foreign_keys = ON;"); } catch (...) {} }
        throw;
    }
    if (requiereFKOff) execute("PRAGMA foreign_keys = ON;");
}

void DatabaseManager::createTables() {
    execute(R"SQL(
CREATE TABLE IF NOT EXISTS Maquinas (
    id               INTEGER PRIMARY KEY AUTOINCREMENT,
    nombre           TEXT    NOT NULL CHECK (length(trim(nombre)) > 0),
    modelo           TEXT    NOT NULL DEFAULT '',
    tarifa_hora_usd  REAL    NOT NULL DEFAULT 0 CHECK (tarifa_hora_usd >= 0),
    notas            TEXT    NOT NULL DEFAULT '',
    activo           INTEGER NOT NULL DEFAULT 1 CHECK (activo IN (0,1)),
    fecha_registro   TEXT    NOT NULL DEFAULT (datetime('now','localtime'))
);
)SQL");

    execute(R"SQL(
CREATE TABLE IF NOT EXISTS Clientes (
    id              INTEGER PRIMARY KEY AUTOINCREMENT,
    nombre          TEXT    NOT NULL CHECK (length(trim(nombre)) > 0),
    documento       TEXT    NOT NULL DEFAULT '',
    telefono        TEXT    NOT NULL DEFAULT '',
    correo          TEXT    NOT NULL DEFAULT '',
    notas           TEXT    NOT NULL DEFAULT '',
    logo_ruta       TEXT    NOT NULL DEFAULT '',
    activo          INTEGER NOT NULL DEFAULT 1 CHECK (activo IN (0,1)),
    fecha_registro  TEXT    NOT NULL DEFAULT (datetime('now','localtime'))
);
)SQL");

   execute(R"SQL(
CREATE TABLE IF NOT EXISTS InventarioFilamentos (
    id                 INTEGER PRIMARY KEY AUTOINCREMENT,
    material           TEXT    NOT NULL CHECK (length(trim(material)) > 0),
    marca              TEXT    NOT NULL DEFAULT '',
    color              TEXT    NOT NULL DEFAULT '',
    peso_inicial_g     REAL    NOT NULL CHECK (peso_inicial_g > 0),
    peso_actual_g      REAL    NOT NULL CHECK (peso_actual_g >= 0),
    costo_por_gramo    REAL    NOT NULL CHECK (costo_por_gramo >= 0),
    precio_venta_gramo REAL    NOT NULL DEFAULT 0 CHECK (precio_venta_gramo >= 0),
    umbral_critico_g   REAL    NOT NULL DEFAULT 150 CHECK (umbral_critico_g >= 0),
    fecha_compra       TEXT    NOT NULL DEFAULT (date('now','localtime')),
    notas              TEXT    NOT NULL DEFAULT '',
    activo             INTEGER NOT NULL DEFAULT 1 CHECK (activo IN (0,1)),
    CHECK (peso_actual_g <= peso_inicial_g * 1.05)
);
)SQL");

    execute(R"SQL(
CREATE TABLE IF NOT EXISTS Ordenes (
    id                     INTEGER PRIMARY KEY AUTOINCREMENT,
    cliente_id             INTEGER NOT NULL REFERENCES Clientes(id) ON UPDATE CASCADE ON DELETE RESTRICT,
    descripcion            TEXT    NOT NULL CHECK (length(trim(descripcion)) > 0),
    estado                 TEXT    NOT NULL DEFAULT 'Cotizado'
                           CHECK (estado IN ('Cotizado','Entregado')),
    fecha_creacion         TEXT    NOT NULL DEFAULT (datetime('now','localtime')),
    fecha_entrega_estimada TEXT,
    fecha_completada       TEXT,
    horas_impresion        REAL    NOT NULL DEFAULT 0 CHECK (horas_impresion >= 0),
    tarifa_hora_usd        REAL    NOT NULL DEFAULT 0 CHECK (tarifa_hora_usd >= 0),
    margen_porcentaje      REAL    NOT NULL DEFAULT 40 CHECK (margen_porcentaje >= 0),
    costo_material_usd     REAL    NOT NULL DEFAULT 0 CHECK (costo_material_usd >= 0),
    costo_maquina_usd      REAL    NOT NULL DEFAULT 0 CHECK (costo_maquina_usd >= 0),
    costo_extras_usd       REAL    NOT NULL DEFAULT 0 CHECK (costo_extras_usd >= 0),
    costo_total_usd        REAL    NOT NULL DEFAULT 0 CHECK (costo_total_usd >= 0),
    precio_sugerido_usd    REAL    NOT NULL DEFAULT 0 CHECK (precio_sugerido_usd >= 0),
    precio_final_usd       REAL    NOT NULL DEFAULT 0 CHECK (precio_final_usd >= 0),
    inventario_descontado  INTEGER NOT NULL DEFAULT 0 CHECK (inventario_descontado IN (0,1)),
    notas                  TEXT    NOT NULL DEFAULT '',
    notas_internas         TEXT    NOT NULL DEFAULT '',
    maquina_id             INTEGER REFERENCES Maquinas(id) ON UPDATE CASCADE ON DELETE SET NULL
);
)SQL");

    execute(R"SQL(
CREATE TABLE IF NOT EXISTS DetalleOrden (
    id                   INTEGER PRIMARY KEY AUTOINCREMENT,
    orden_id             INTEGER NOT NULL REFERENCES Ordenes(id) ON UPDATE CASCADE ON DELETE CASCADE,
    tipo_linea           TEXT    NOT NULL CHECK (tipo_linea IN ('Filamento','Servicio')),
    descripcion          TEXT    NOT NULL DEFAULT '',
    filamento_id         INTEGER REFERENCES InventarioFilamentos(id) ON UPDATE CASCADE ON DELETE SET NULL,
    material_nombre      TEXT    NOT NULL DEFAULT '',
    gramos_pieza         REAL    NOT NULL DEFAULT 0 CHECK (gramos_pieza >= 0),
    gramos_purga_soporte REAL    NOT NULL DEFAULT 0 CHECK (gramos_purga_soporte >= 0),
    cantidad             REAL    NOT NULL DEFAULT 1 CHECK (cantidad > 0),
    costo_unitario_usd   REAL    NOT NULL DEFAULT 0 CHECK (costo_unitario_usd >= 0),
    subtotal_usd         REAL    NOT NULL DEFAULT 0 CHECK (subtotal_usd >= 0),
    precio_manual_usd    REAL    NOT NULL DEFAULT 0 CHECK (precio_manual_usd >= 0)
);
)SQL");

    execute(R"SQL(
CREATE TABLE IF NOT EXISTS MovimientosCaja (
    id                   INTEGER PRIMARY KEY AUTOINCREMENT,
    fecha                TEXT    NOT NULL DEFAULT (datetime('now','localtime')),
    tipo                 TEXT    NOT NULL CHECK (tipo IN ('Ingreso','Egreso')),
    categoria            TEXT    NOT NULL DEFAULT 'General',
    concepto             TEXT    NOT NULL DEFAULT '',
    monto_usd            REAL    NOT NULL CHECK (monto_usd > 0),
    tasa_cambio          REAL    NOT NULL DEFAULT 1 CHECK (tasa_cambio > 0),
    monto_local          REAL    NOT NULL DEFAULT 0 CHECK (monto_local >= 0),
    orden_id             INTEGER REFERENCES Ordenes(id)               ON UPDATE CASCADE ON DELETE CASCADE,
    filamento_id         INTEGER REFERENCES InventarioFilamentos(id)  ON UPDATE CASCADE ON DELETE SET NULL,
    moneda_pago          TEXT    NOT NULL DEFAULT 'Local' CHECK (moneda_pago IN ('Local','USDT','USD_Fisico')),
    es_compra_inventario INTEGER NOT NULL DEFAULT 0 CHECK (es_compra_inventario IN (0,1)),
    tasa_bcv_ref         REAL    NOT NULL DEFAULT 0 CHECK (tasa_bcv_ref >= 0),
    notas                TEXT    NOT NULL DEFAULT ''
);
)SQL");

    execute(R"SQL(
CREATE TABLE IF NOT EXISTS MermasFilamento (
    id                INTEGER PRIMARY KEY AUTOINCREMENT,
    fecha             TEXT    NOT NULL DEFAULT (datetime('now','localtime')),
    filamento_id      INTEGER REFERENCES InventarioFilamentos(id) ON UPDATE CASCADE ON DELETE SET NULL,
    material_nombre   TEXT    NOT NULL DEFAULT '',
    maquina_id        INTEGER REFERENCES Maquinas(id) ON UPDATE CASCADE ON DELETE SET NULL,
    maquina_nombre    TEXT    NOT NULL DEFAULT '',
    gramos            REAL    NOT NULL CHECK (gramos > 0),
    costo_por_gramo   REAL    NOT NULL DEFAULT 0 CHECK (costo_por_gramo >= 0),
    costo_usd         REAL    NOT NULL DEFAULT 0 CHECK (costo_usd >= 0),
    tasa_cambio       REAL    NOT NULL DEFAULT 1 CHECK (tasa_cambio > 0),
    costo_local       REAL    NOT NULL DEFAULT 0 CHECK (costo_local >= 0),
    motivo            TEXT    NOT NULL DEFAULT 'Fallo de impresión',
    notas             TEXT    NOT NULL DEFAULT ''
);
)SQL");

    execute(R"SQL(
CREATE TABLE IF NOT EXISTS ConsumoFilamentoOrden (
    id              INTEGER PRIMARY KEY AUTOINCREMENT,
    orden_id        INTEGER NOT NULL REFERENCES Ordenes(id)              ON UPDATE CASCADE ON DELETE CASCADE,
    filamento_id    INTEGER REFERENCES InventarioFilamentos(id)          ON UPDATE CASCADE ON DELETE SET NULL,
    material_nombre TEXT    NOT NULL DEFAULT '',
    gramos_usados   REAL    NOT NULL CHECK (gramos_usados > 0),
    costo_total_usd REAL    NOT NULL DEFAULT 0 CHECK (costo_total_usd >= 0),
    fecha           TEXT    NOT NULL DEFAULT (datetime('now','localtime'))
);
)SQL");

    execute(R"SQL(
CREATE TABLE IF NOT EXISTS Configuracion (
    clave        TEXT PRIMARY KEY,
    valor        TEXT NOT NULL DEFAULT '',
    descripcion  TEXT NOT NULL DEFAULT '',
    actualizado  TEXT NOT NULL DEFAULT (datetime('now','localtime'))
);
)SQL");
}

void DatabaseManager::createViews() {
    execute(R"SQL(
CREATE VIEW IF NOT EXISTS vw_resumen_clientes AS
SELECT c.id     AS cliente_id,
       c.nombre AS nombre,
       COALESCE((SELECT SUM(CASE WHEN o.precio_final_usd > 0 THEN o.precio_final_usd ELSE o.precio_sugerido_usd END)
                 FROM Ordenes o WHERE o.cliente_id = c.id AND o.estado = 'Entregado'), 0) AS total_comprado_usd,
       (SELECT COUNT(*) FROM Ordenes o WHERE o.cliente_id = c.id) AS num_ordenes,
       (SELECT COUNT(*) FROM Ordenes o WHERE o.cliente_id = c.id AND o.estado = 'Entregado') AS num_entregadas
FROM Clientes c;
)SQL");
}

void DatabaseManager::createIndexes() {
    execute(R"SQL(
CREATE INDEX IF NOT EXISTS idx_filamentos_material  ON InventarioFilamentos(material);
CREATE INDEX IF NOT EXISTS idx_filamentos_grupo     ON InventarioFilamentos(material, marca, color);
CREATE INDEX IF NOT EXISTS idx_ordenes_cliente      ON Ordenes(cliente_id);
CREATE INDEX IF NOT EXISTS idx_ordenes_estado       ON Ordenes(estado);
CREATE INDEX IF NOT EXISTS idx_ordenes_maquina      ON Ordenes(maquina_id);
CREATE INDEX IF NOT EXISTS idx_ordenes_completada   ON Ordenes(fecha_completada);
CREATE INDEX IF NOT EXISTS idx_detalle_orden        ON DetalleOrden(orden_id);
CREATE INDEX IF NOT EXISTS idx_detalle_filamento    ON DetalleOrden(filamento_id);
CREATE INDEX IF NOT EXISTS idx_caja_fecha           ON MovimientosCaja(fecha);
CREATE INDEX IF NOT EXISTS idx_caja_tipo            ON MovimientosCaja(tipo);
CREATE INDEX IF NOT EXISTS idx_caja_orden           ON MovimientosCaja(orden_id);
CREATE INDEX IF NOT EXISTS idx_caja_filamento       ON MovimientosCaja(filamento_id);
CREATE INDEX IF NOT EXISTS idx_caja_categoria       ON MovimientosCaja(categoria);
CREATE INDEX IF NOT EXISTS idx_mermas_fecha         ON MermasFilamento(fecha);
CREATE INDEX IF NOT EXISTS idx_mermas_filamento     ON MermasFilamento(filamento_id);
CREATE INDEX IF NOT EXISTS idx_mermas_maquina       ON MermasFilamento(maquina_id);
CREATE INDEX IF NOT EXISTS idx_consumo_orden        ON ConsumoFilamentoOrden(orden_id);
CREATE INDEX IF NOT EXISTS idx_consumo_filamento    ON ConsumoFilamentoOrden(filamento_id);
)SQL");
}

void DatabaseManager::inicializarMaquinas() {
    // Solo la primera vez: crea una "Maquina principal" con la tarifa configurada y le asigna
    // las ordenes historicas, para que sus horas y ventas aparezcan desde el primer dia.
    if (!getConfig("maquinas_inicializadas").empty()) return;
    int existentes = 0;
    {
        Statement st = prepare("SELECT COUNT(*) FROM Maquinas;");
        if (st.step()) existentes = st.columnInt(0);
    }
    if (existentes == 0) {
        execute(
            "INSERT INTO Maquinas (nombre, tarifa_hora_usd) VALUES ('Máquina principal', "
            "COALESCE((SELECT CASE WHEN CAST(valor AS REAL) >= 0 THEN CAST(valor AS REAL) ELSE 0.35 END "
            "FROM Configuracion WHERE clave = 'tarifa_hora_maquina_usd'), 0.35));");
        execute("UPDATE Ordenes SET maquina_id = (SELECT MIN(id) FROM Maquinas) WHERE maquina_id IS NULL;");
    }
    execute(
        "INSERT OR REPLACE INTO Configuracion (clave, valor, descripcion) "
        "VALUES ('maquinas_inicializadas', '1', 'Registro de maquinas creado');");
}

void DatabaseManager::insertDefaults() {
    struct Valor {
        const char* clave;
        const char* valor;
        const char* descripcion;
    };
    static const Valor defectos[] = {
        {"nombre_taller",           "Acasia",       "Nombre comercial del taller"},
        {"rif_taller",              "",             "RIF o documento fiscal del taller"},
        {"telefono_taller",         "",             "Telefono de contacto del taller"},
        {"direccion_taller",        "",             "Direccion del taller"},
        {"logo_taller_ruta",        "",             "Ruta relativa del logo del taller para PDFs y vistas previas"},
        {"moneda_base",             "USD",          "Moneda base del sistema"},
        {"moneda_local",            "Bs",           "Simbolo de la moneda local"},
        {"tasa_cambio",             "1.00",         "Unidades de moneda local por 1 USD"},
        {"margen_defecto_pct",      "40",           "Margen de ganancia por defecto (%)"},
        {"tarifa_hora_maquina_usd", "0.35",         "Tarifa electrica + desgaste de maquina por hora (USD)"},
        {"umbral_critico_g",        "150",          "Gramos restantes para alerta de bobina critica"},
    };

    Statement st = prepare(
        "INSERT OR IGNORE INTO Configuracion (clave, valor, descripcion) VALUES (?, ?, ?);");
    for (const Valor& v : defectos) {
        st.bindText(1, v.clave).bindText(2, v.valor).bindText(3, v.descripcion);
        st.execute();
        st.reset();
    }
}
