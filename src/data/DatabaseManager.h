// =============================================================================
//  Acasia - DatabaseManager.h  (Capa de datos SQLite3)
// =============================================================================
#pragma once

#include <stdexcept>
#include <string>

#include "sqlite3.h"

class DatabaseException : public std::runtime_error {
public:
    DatabaseException(const std::string& mensaje, int codigo = 0, const std::string& sql = "")
        : std::runtime_error(mensaje), codigo_(codigo), sql_(sql) {}

    int codigo() const { return codigo_; }
    const std::string& sql() const { return sql_; }

private:
    int codigo_;
    std::string sql_;
};

namespace Texto {
    std::wstring aWide(const std::string& utf8);
    std::string aUtf8(const std::wstring& wide);
}

class Statement {
public:
    Statement(sqlite3* db, const std::string& sql);
    ~Statement();

    Statement(const Statement&) = delete;
    Statement& operator=(const Statement&) = delete;
    Statement(Statement&& otro) noexcept;
    Statement& operator=(Statement&& otro) noexcept;

    Statement& bindInt(int indice, int valor);
    Statement& bindInt64(int indice, sqlite3_int64 valor);
    Statement& bindDouble(int indice, double valor);
    Statement& bindText(int indice, const std::string& valor);
    Statement& bindNull(int indice);

    bool step();
    void execute();
    void reset();

    int columnCount() const;
    bool columnIsNull(int columna) const;
    int columnInt(int columna) const;
    sqlite3_int64 columnInt64(int columna) const;
    double columnDouble(int columna) const;
    std::string columnText(int columna) const;

private:
    void verificar(int rc) const;

    sqlite3* db_;
    sqlite3_stmt* stmt_;
    std::string sql_;
};

class DatabaseManager {
public:
    static DatabaseManager& instance();

    DatabaseManager(const DatabaseManager&) = delete;
    DatabaseManager& operator=(const DatabaseManager&) = delete;

    void open(const std::string& rutaUtf8);
    void close();
    bool isOpen() const { return db_ != nullptr; }

    void backupTo(const std::string& rutaDestinoUtf8);
    static bool validarArchivoRespaldo(const std::string& rutaUtf8, std::string& motivoError);

    void execute(const std::string& sql);
    Statement prepare(const std::string& sql);

    void begin();
    void commit();
    void rollback();
    int transactionDepth() const { return txDepth_; }

    sqlite3_int64 lastInsertId() const;
    int changes() const;
    int schemaVersion();
    sqlite3* handle() const { return db_; }

    std::string getConfig(const std::string& clave, const std::string& porDefecto = "");
    double getConfigDouble(const std::string& clave, double porDefecto = 0.0);
    void setConfig(const std::string& clave, const std::string& valor);

private:
    DatabaseManager();
    ~DatabaseManager();

    void requireOpen() const;
    void initializeSchema();
    void migrarV1aV2();
    void migrarDetalleYConsumoMaterial();
    bool tablaExiste(const std::string& nombre);
    bool columnaExiste(const std::string& tabla, const std::string& columna);
    void createTables();
    void createViews();
    void createIndexes();
    void insertDefaults();
    void inicializarMaquinas();

    sqlite3* db_;
    int txDepth_;
};

class Transaction {
public:
    explicit Transaction(DatabaseManager& db) : db_(db), activa_(true) { db_.begin(); }
    ~Transaction() {
        if (activa_) {
            try { db_.rollback(); } catch (...) {}
        }
    }
    Transaction(const Transaction&) = delete;
    Transaction& operator=(const Transaction&) = delete;

    void commit()   {
        try {
            db_.commit();
            activa_ = false;
        } catch (...) {
            activa_ = (db_.transactionDepth() > 0);
            throw;
        }
    }
    void rollback() { db_.rollback(); activa_ = false; }

private:
    DatabaseManager& db_;
    bool activa_;
};
