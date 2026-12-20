// =============================================================================
//  Acasia - tests/test_database.cpp
//  Pruebas de la base de datos (esquema v3). No es parte de la app.
//  Compilar y ejecutar con:  compile.bat test
// =============================================================================
#include <cstdio>
#include <fstream>
#include <iostream>
#include <string>

#include "DatabaseManager.h"

static int fallos = 0;

static void verificar(bool ok, const std::string& descripcion) {
    std::cout << (ok ? "[OK]    " : "[FALLO] ") << descripcion << "\n";
    if (!ok) ++fallos;
}

static int contar(DatabaseManager& db, const std::string& sql) {
    Statement st = db.prepare(sql);
    return st.step() ? st.columnInt(0) : -1;
}

static bool existeTabla(DatabaseManager& db, const char* t) {
    Statement st = db.prepare("SELECT COUNT(*) FROM sqlite_master WHERE type='table' AND name=?;");
    st.bindText(1, t);
    st.step();
    return st.columnInt(0) == 1;
}

int main() {
    try {
        DatabaseManager& db = DatabaseManager::instance();

        // ---------- Base nueva ----------
        db.open(":memory:");
        const char* tablas[] = {"Clientes", "InventarioFilamentos", "Ordenes", "DetalleOrden",
                                "MovimientosCaja", "MermasFilamento", "ConsumoFilamentoOrden", "Configuracion"};
        for (const char* t : tablas) verificar(existeTabla(db, t), std::string("Tabla ") + t);
        verificar(!existeTabla(db, "Insumos") && !existeTabla(db, "Facturas") && !existeTabla(db, "Pagos"),
                  "Ya no existen Insumos / Facturas / Pagos");
        verificar(db.schemaVersion() == 3, "Version de esquema = 3");
        verificar(contar(db, "SELECT COUNT(*) FROM Clientes;") == 0, "Se puede consultar Clientes (era el error)");
        verificar(contar(db, "SELECT COUNT(*) FROM vw_resumen_clientes;") == 0, "Vista vw_resumen_clientes funciona");
        verificar(db.getConfig("nombre_taller") == "Acasia", "Configuracion: nombre_taller");
        verificar(contar(db, "SELECT COUNT(*) FROM Configuracion WHERE clave='logo_taller_ruta';") == 1,
                  "Configuracion: existe logo_taller_ruta");
        verificar(db.getConfigDouble("umbral_critico_g") == 150.0, "Configuracion: umbral_critico_g = 150");

        bool fk = false;
        try { db.execute("INSERT INTO Ordenes (cliente_id, descripcion) VALUES (9999, 'x');"); }
        catch (const DatabaseException&) { fk = true; }
        verificar(fk, "Clave foranea rechaza orden con cliente inexistente");

        bool estadoMalo = false;
        db.execute("INSERT INTO Clientes (nombre) VALUES ('Ana');");
        try { db.execute("INSERT INTO Ordenes (cliente_id, descripcion, estado) VALUES (1, 'x', 'En Cola');"); }
        catch (const DatabaseException&) { estadoMalo = true; }
        verificar(estadoMalo, "Solo se aceptan los estados Cotizado y Entregado");

        bool checkNegOrden = false;
        try { db.execute("INSERT INTO Ordenes (cliente_id, descripcion, costo_total_usd) VALUES (1, 'neg', -5);"); }
        catch (const DatabaseException&) { checkNegOrden = true; }
        verificar(checkNegOrden, "CHECK rechaza costo_total_usd negativo en Ordenes");

        bool checkNegCaja = false;
        try { db.execute("INSERT INTO MovimientosCaja (tipo, monto_usd, monto_local) VALUES ('Ingreso', 10, -40);"); }
        catch (const DatabaseException&) { checkNegCaja = true; }
        verificar(checkNegCaja, "CHECK rechaza monto_local negativo en MovimientosCaja");

        db.execute("INSERT INTO Ordenes (cliente_id, descripcion, notas, notas_internas) VALUES (1, 'Con notas', 'Pub', 'Priv');");
        verificar(contar(db, "SELECT COUNT(*) FROM Ordenes WHERE notas='Pub' AND notas_internas='Priv';") == 1,
                  "Columna notas_internas operativa en Ordenes");

        { Transaction tx(db); db.execute("INSERT INTO Clientes (nombre) VALUES ('Temporal');"); }
        verificar(contar(db, "SELECT COUNT(*) FROM Clientes;") == 1, "Rollback automatico sin commit");

        // ---------- Respaldo en caliente y validacion ----------
        const char* rutaBak = "test_backup_v3.db";
        const char* rutaCorrupto = "test_corrupto.db";
        std::remove(rutaBak);
        std::remove(rutaCorrupto);
        db.backupTo(rutaBak);
        std::string errVal;
        verificar(DatabaseManager::validarArchivoRespaldo(rutaBak, errVal),
                  "backupTo + validarArchivoRespaldo aceptan respaldo valido");
        {
            std::ofstream out(rutaCorrupto, std::ios::binary);
            out << "esto no es una base sqlite valida";
        }
        verificar(!DatabaseManager::validarArchivoRespaldo(rutaCorrupto, errVal) && !errVal.empty(),
                  "validarArchivoRespaldo rechaza archivo corrupto con motivo");
        std::remove(rutaBak);
        std::remove(rutaCorrupto);
        db.close();

        // ---------- Migracion desde la version 1 ----------
        const char* ruta = "test_migracion_v1.db";
        std::remove(ruta);
        std::remove("test_migracion_v1.db-wal");
        std::remove("test_migracion_v1.db-shm");
        {
            sqlite3* raw = nullptr;
            sqlite3_open(ruta, &raw);
            const char* v1 = R"SQL(
PRAGMA foreign_keys = ON;
CREATE TABLE Clientes (id INTEGER PRIMARY KEY AUTOINCREMENT, nombre TEXT NOT NULL, documento TEXT NOT NULL DEFAULT '',
  telefono TEXT NOT NULL DEFAULT '', correo TEXT NOT NULL DEFAULT '', notas TEXT NOT NULL DEFAULT '',
  activo INTEGER NOT NULL DEFAULT 1, fecha_registro TEXT NOT NULL DEFAULT (datetime('now','localtime')));
CREATE TABLE InventarioFilamentos (id INTEGER PRIMARY KEY AUTOINCREMENT, material TEXT NOT NULL, marca TEXT NOT NULL DEFAULT '',
  color TEXT NOT NULL DEFAULT '', peso_inicial_g REAL NOT NULL, peso_actual_g REAL NOT NULL, costo_por_gramo REAL NOT NULL,
  umbral_critico_g REAL NOT NULL DEFAULT 150, fecha_compra TEXT NOT NULL DEFAULT (date('now')), notas TEXT NOT NULL DEFAULT '',
  activo INTEGER NOT NULL DEFAULT 1);
CREATE TABLE Insumos (id INTEGER PRIMARY KEY AUTOINCREMENT, nombre TEXT NOT NULL);
CREATE TABLE Ordenes (id INTEGER PRIMARY KEY AUTOINCREMENT, cliente_id INTEGER NOT NULL REFERENCES Clientes(id),
  descripcion TEXT NOT NULL, estado TEXT NOT NULL DEFAULT 'Cotizado'
  CHECK (estado IN ('Cotizado','En Cola','Imprimiendo','Post-procesado','Entregado','Cancelado')),
  fecha_creacion TEXT NOT NULL DEFAULT (datetime('now','localtime')), fecha_entrega_estimada TEXT, fecha_completada TEXT,
  horas_impresion REAL NOT NULL DEFAULT 0, tarifa_hora_usd REAL NOT NULL DEFAULT 0, margen_porcentaje REAL NOT NULL DEFAULT 40,
  costo_material_usd REAL NOT NULL DEFAULT 0, costo_maquina_usd REAL NOT NULL DEFAULT 0, costo_extras_usd REAL NOT NULL DEFAULT 0,
  costo_total_usd REAL NOT NULL DEFAULT 0, precio_sugerido_usd REAL NOT NULL DEFAULT 0, precio_final_usd REAL NOT NULL DEFAULT 0,
  inventario_descontado INTEGER NOT NULL DEFAULT 0, notas TEXT NOT NULL DEFAULT '');
CREATE TABLE DetalleOrden (id INTEGER PRIMARY KEY AUTOINCREMENT, orden_id INTEGER NOT NULL REFERENCES Ordenes(id) ON DELETE CASCADE,
  tipo_linea TEXT NOT NULL, descripcion TEXT NOT NULL DEFAULT '', filamento_id INTEGER REFERENCES InventarioFilamentos(id),
  insumo_id INTEGER REFERENCES Insumos(id), gramos_pieza REAL NOT NULL DEFAULT 0, gramos_purga_soporte REAL NOT NULL DEFAULT 0,
  cantidad REAL NOT NULL DEFAULT 1, costo_unitario_usd REAL NOT NULL DEFAULT 0, subtotal_usd REAL NOT NULL DEFAULT 0);
CREATE TABLE Facturas (id INTEGER PRIMARY KEY AUTOINCREMENT, numero TEXT NOT NULL UNIQUE, cliente_id INTEGER NOT NULL REFERENCES Clientes(id),
  orden_id INTEGER NOT NULL REFERENCES Ordenes(id), total_usd REAL NOT NULL DEFAULT 0);
CREATE TABLE Pagos (id INTEGER PRIMARY KEY AUTOINCREMENT, factura_id INTEGER NOT NULL REFERENCES Facturas(id), monto_usd REAL NOT NULL);
CREATE TABLE MovimientosCaja (id INTEGER PRIMARY KEY AUTOINCREMENT, fecha TEXT NOT NULL DEFAULT (datetime('now','localtime')),
  tipo TEXT NOT NULL, categoria TEXT NOT NULL DEFAULT 'General', concepto TEXT NOT NULL DEFAULT '', monto_usd REAL NOT NULL,
  tasa_cambio REAL NOT NULL DEFAULT 1, monto_local REAL NOT NULL DEFAULT 0, pago_id INTEGER REFERENCES Pagos(id),
  factura_id INTEGER REFERENCES Facturas(id), filamento_id INTEGER REFERENCES InventarioFilamentos(id),
  insumo_id INTEGER REFERENCES Insumos(id), notas TEXT NOT NULL DEFAULT '');
CREATE TABLE Configuracion (clave TEXT PRIMARY KEY, valor TEXT NOT NULL DEFAULT '', descripcion TEXT NOT NULL DEFAULT '',
  actualizado TEXT NOT NULL DEFAULT (datetime('now','localtime')));
PRAGMA user_version = 1;
INSERT INTO Clientes (nombre) VALUES ('Ana'), ('Beto');
INSERT INTO InventarioFilamentos (material, peso_inicial_g, peso_actual_g, costo_por_gramo) VALUES ('PLA', 1000, 800, 0.02);
INSERT INTO Insumos (nombre) VALUES ('Boquilla');
INSERT INTO Ordenes (cliente_id, descripcion, estado, inventario_descontado, precio_final_usd) VALUES
  (1,'o1','Cotizado',0,10),(1,'o2','En Cola',0,10),(1,'o3','Imprimiendo',1,10),(1,'o4','Entregado',1,10),(1,'o5','Cancelado',0,10);
INSERT INTO DetalleOrden (orden_id, tipo_linea, descripcion, filamento_id, gramos_pieza) VALUES
  (1,'Filamento','p',1,10),(4,'Filamento','p',1,10),(5,'Filamento','p',1,10);
INSERT INTO DetalleOrden (orden_id, tipo_linea, descripcion, insumo_id) VALUES (4,'Insumo','boquilla',1);
INSERT INTO Facturas (numero, cliente_id, orden_id, total_usd) VALUES ('F1',1,4,10);
INSERT INTO Pagos (factura_id, monto_usd) VALUES (1,10);
INSERT INTO MovimientosCaja (tipo, categoria, monto_usd, pago_id, factura_id) VALUES ('Ingreso','Abono',10,1,1);
INSERT INTO MovimientosCaja (tipo, categoria, monto_usd, filamento_id) VALUES ('Egreso','Compra filamento',346,1);
)SQL";
            char* err = nullptr;
            int rc = sqlite3_exec(raw, v1, nullptr, nullptr, &err);
            verificar(rc == SQLITE_OK, "Se creo una base de datos v1 de prueba");
            sqlite3_free(err);
            sqlite3_close(raw);
        }
        db.open(ruta);
        verificar(db.schemaVersion() == 3, "Migracion v1->v3: version pasa a 3");
        verificar(contar(db, "SELECT COUNT(*) FROM Clientes;") == 2, "Migracion: conserva los clientes");
        verificar(contar(db, "SELECT COUNT(*) FROM InventarioFilamentos;") == 1, "Migracion: conserva las bobinas");
        verificar(contar(db, "SELECT CAST(ROUND(precio_venta_gramo*1000) AS INT) FROM InventarioFilamentos;") == 20,
                  "Migracion v1->v3: precio_venta_gramo = costo_por_gramo (sin sobreprecio oculto)");
        verificar(contar(db, "SELECT COUNT(*) FROM Ordenes;") == 4, "Migracion: la orden Cancelada se descarta (quedan 4)");
        verificar(contar(db, "SELECT COUNT(*) FROM Ordenes WHERE estado='Entregado';") == 2,
                  "Migracion: Entregado + Imprimiendo(ya descontado) -> Entregado");
        verificar(contar(db, "SELECT COUNT(*) FROM Ordenes WHERE estado='Cotizado';") == 2,
                  "Migracion: Cotizado y En Cola -> Cotizado");
        verificar(contar(db, "SELECT COUNT(*) FROM Ordenes WHERE estado='Entregado' AND (fecha_completada IS NULL OR fecha_completada='');") == 0,
                  "Migracion v1->v3: rellena fecha_completada en ordenes entregadas");
        verificar(contar(db, "SELECT COUNT(*) FROM DetalleOrden WHERE tipo_linea='Servicio';") == 1,
                  "Migracion: linea de insumo pasa a servicio");
        verificar(contar(db, "SELECT COUNT(*) FROM DetalleOrden;") == 3, "Migracion: detalles de la orden cancelada se descartan");
        verificar(contar(db, "SELECT COUNT(*) FROM MovimientosCaja;") == 2, "Migracion: conserva todos los movimientos de caja");
        verificar(contar(db, "SELECT orden_id FROM MovimientosCaja WHERE tipo='Ingreso';") == 4,
                  "Migracion: el ingreso queda ligado a su orden");
        verificar(contar(db, "SELECT COUNT(*) FROM MovimientosCaja WHERE categoria='Compra filamento' AND es_compra_inventario=1;") == 1,
                  "Migracion v1->v3: marca es_compra_inventario=1 en compras de filamento");
        verificar(contar(db, "SELECT COUNT(*) FROM pragma_foreign_key_check;") == 0, "Migracion: sin claves foraneas rotas");
        verificar(existeTabla(db, "MermasFilamento"), "Migracion: tabla MermasFilamento creada");
        verificar(existeTabla(db, "ConsumoFilamentoOrden"), "Migracion: tabla ConsumoFilamentoOrden creada");
        db.execute("INSERT INTO Clientes (nombre, logo_ruta) VALUES ('Logo Co', 'assets/logos/logo.png');");
        verificar(contar(db, "SELECT COUNT(*) FROM Clientes WHERE logo_ruta = 'assets/logos/logo.png';") == 1,
                  "Migracion: columna logo_ruta en Clientes operativa");
        db.execute("DELETE FROM Clientes WHERE nombre = 'Logo Co';");
        verificar(!existeTabla(db, "Facturas") && !existeTabla(db, "Insumos"), "Migracion: tablas viejas eliminadas");
        db.close();
        db.open(ruta);
        verificar(contar(db, "SELECT COUNT(*) FROM Clientes;") == 2, "Reabrir la base ya migrada no pierde datos");
        db.close();
        std::remove(ruta);
        std::remove("test_migracion_v1.db-wal");
        std::remove("test_migracion_v1.db-shm");

        // ---------- Migracion desde v2 (ON DELETE RESTRICT sin material_nombre) ----------
        const char* rutaOldMat = "test_migracion_mat.db";
        std::remove(rutaOldMat);
        std::remove("test_migracion_mat.db-wal");
        std::remove("test_migracion_mat.db-shm");
        {
            sqlite3* raw = nullptr;
            sqlite3_open(rutaOldMat, &raw);
            const char* sqlOld = R"SQL(
PRAGMA foreign_keys = ON;
CREATE TABLE Clientes (id INTEGER PRIMARY KEY AUTOINCREMENT, nombre TEXT NOT NULL, documento TEXT NOT NULL DEFAULT '',
  telefono TEXT NOT NULL DEFAULT '', correo TEXT NOT NULL DEFAULT '', notas TEXT NOT NULL DEFAULT '',
  logo_ruta TEXT NOT NULL DEFAULT '', activo INTEGER NOT NULL DEFAULT 1,
  fecha_registro TEXT NOT NULL DEFAULT (datetime('now','localtime')));
CREATE TABLE InventarioFilamentos (id INTEGER PRIMARY KEY AUTOINCREMENT, material TEXT NOT NULL, marca TEXT NOT NULL DEFAULT '',
  color TEXT NOT NULL DEFAULT '', peso_inicial_g REAL NOT NULL, peso_actual_g REAL NOT NULL, costo_por_gramo REAL NOT NULL,
  precio_venta_gramo REAL NOT NULL DEFAULT 0, umbral_critico_g REAL NOT NULL DEFAULT 150,
  fecha_compra TEXT NOT NULL DEFAULT (date('now')), notas TEXT NOT NULL DEFAULT '', activo INTEGER NOT NULL DEFAULT 1);
CREATE TABLE Maquinas (id INTEGER PRIMARY KEY AUTOINCREMENT, nombre TEXT NOT NULL, modelo TEXT NOT NULL DEFAULT '',
  tarifa_hora_usd REAL NOT NULL DEFAULT 0, notas TEXT NOT NULL DEFAULT '', activo INTEGER NOT NULL DEFAULT 1,
  fecha_registro TEXT NOT NULL DEFAULT (datetime('now','localtime')));
CREATE TABLE Ordenes (id INTEGER PRIMARY KEY AUTOINCREMENT, cliente_id INTEGER NOT NULL REFERENCES Clientes(id),
  descripcion TEXT NOT NULL, estado TEXT NOT NULL DEFAULT 'Cotizado' CHECK (estado IN ('Cotizado','Entregado')),
  fecha_creacion TEXT NOT NULL DEFAULT (datetime('now','localtime')), fecha_entrega_estimada TEXT, fecha_completada TEXT,
  horas_impresion REAL NOT NULL DEFAULT 0, tarifa_hora_usd REAL NOT NULL DEFAULT 0, margen_porcentaje REAL NOT NULL DEFAULT 40,
  costo_material_usd REAL NOT NULL DEFAULT 0, costo_maquina_usd REAL NOT NULL DEFAULT 0, costo_extras_usd REAL NOT NULL DEFAULT 0,
  costo_total_usd REAL NOT NULL DEFAULT 0, precio_sugerido_usd REAL NOT NULL DEFAULT 0, precio_final_usd REAL NOT NULL DEFAULT 0,
  inventario_descontado INTEGER NOT NULL DEFAULT 0, notas TEXT NOT NULL DEFAULT '',
  maquina_id INTEGER REFERENCES Maquinas(id));
CREATE TABLE DetalleOrden (id INTEGER PRIMARY KEY AUTOINCREMENT, orden_id INTEGER NOT NULL REFERENCES Ordenes(id) ON DELETE CASCADE,
  tipo_linea TEXT NOT NULL CHECK (tipo_linea IN ('Filamento','Servicio')), descripcion TEXT NOT NULL DEFAULT '',
  filamento_id INTEGER REFERENCES InventarioFilamentos(id) ON UPDATE CASCADE ON DELETE RESTRICT,
  gramos_pieza REAL NOT NULL DEFAULT 0, gramos_purga_soporte REAL NOT NULL DEFAULT 0,
  cantidad REAL NOT NULL DEFAULT 1, costo_unitario_usd REAL NOT NULL DEFAULT 0,
  subtotal_usd REAL NOT NULL DEFAULT 0, precio_manual_usd REAL NOT NULL DEFAULT 0,
  CHECK ((tipo_linea = 'Filamento' AND filamento_id IS NOT NULL) OR (tipo_linea = 'Servicio')));
CREATE TABLE ConsumoFilamentoOrden (id INTEGER PRIMARY KEY AUTOINCREMENT,
  orden_id INTEGER NOT NULL REFERENCES Ordenes(id) ON DELETE CASCADE,
  filamento_id INTEGER NOT NULL REFERENCES InventarioFilamentos(id) ON UPDATE CASCADE ON DELETE RESTRICT,
  gramos_usados REAL NOT NULL, costo_total_usd REAL NOT NULL DEFAULT 0,
  fecha TEXT NOT NULL DEFAULT (datetime('now','localtime')));
CREATE TABLE Configuracion (clave TEXT PRIMARY KEY, valor TEXT NOT NULL DEFAULT '', descripcion TEXT NOT NULL DEFAULT '',
  actualizado TEXT NOT NULL DEFAULT (datetime('now','localtime')));
PRAGMA user_version = 2;
INSERT INTO Clientes (nombre) VALUES ('Cliente Hist');
INSERT INTO InventarioFilamentos (material, marca, color, peso_inicial_g, peso_actual_g, costo_por_gramo, precio_venta_gramo)
  VALUES ('PLA', 'Kingroon', 'Negro', 1000, 0, 0.02, 0.02);
INSERT INTO Ordenes (cliente_id, descripcion, estado, inventario_descontado, precio_final_usd) VALUES (1, 'Trabajo Entregado', 'Entregado', 1, 20);
INSERT INTO DetalleOrden (orden_id, tipo_linea, descripcion, filamento_id, gramos_pieza, subtotal_usd)
  VALUES (1, 'Filamento', 'Pieza', 1, 1000, 20);
INSERT INTO ConsumoFilamentoOrden (orden_id, filamento_id, gramos_usados, costo_total_usd) VALUES (1, 1, 1000, 20);
)SQL";
            char* err = nullptr;
            sqlite3_exec(raw, sqlOld, nullptr, nullptr, &err);
            sqlite3_free(err);
            sqlite3_close(raw);
        }
        db.open(rutaOldMat);
        verificar(db.schemaVersion() == 3, "Migracion v2->v3: version pasa a 3");
        db.execute("DELETE FROM InventarioFilamentos WHERE id = 1;");
        verificar(contar(db, "SELECT COUNT(*) FROM DetalleOrden WHERE filamento_id IS NULL AND material_nombre = 'PLA Negro (Kingroon)';") == 1,
                  "Migracion material: DetalleOrden pasa a ON DELETE SET NULL y conserva material_nombre");
        verificar(contar(db, "SELECT COUNT(*) FROM ConsumoFilamentoOrden WHERE filamento_id IS NULL AND material_nombre = 'PLA Negro (Kingroon)';") == 1,
                  "Migracion material: ConsumoFilamentoOrden pasa a ON DELETE SET NULL y conserva material_nombre");
        db.execute("UPDATE Ordenes SET notas_internas = 'ok' WHERE id = 1;");
        verificar(contar(db, "SELECT COUNT(*) FROM Ordenes WHERE notas_internas = 'ok';") == 1,
                  "Migracion v2->v3: agrega notas_internas a Ordenes");
        verificar(contar(db, "SELECT COUNT(*) FROM pragma_table_info('MovimientosCaja') WHERE name IN ('moneda_pago','es_compra_inventario','tasa_bcv_ref');") == 3,
                  "Migracion v2->v3: agrega columnas de billetera/inventario/tasa a MovimientosCaja");
        verificar(contar(db, "SELECT COUNT(*) FROM pragma_table_info('MermasFilamento') WHERE name='maquina_nombre';") == 1,
                  "Migracion v2->v3: agrega maquina_nombre a MermasFilamento");
        db.close();
        std::remove(rutaOldMat);
        std::remove("test_migracion_mat.db-wal");
        std::remove("test_migracion_mat.db-shm");
    } catch (const std::exception& e) {
        std::cout << "[FALLO] Excepcion: " << e.what() << "\n";
        ++fallos;
    }
    std::cout << "\n" << (fallos == 0 ? "TODAS LAS PRUEBAS PASARON" : "HAY PRUEBAS FALLIDAS") << "\n";
    return fallos == 0 ? 0 : 1;
}
