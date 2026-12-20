// =============================================================================
//  Acasia - Servicios.h  (Contenedor de servicios de negocio)
// =============================================================================
#pragma once

#include "CajaService.h"
#include "ClienteService.h"
#include "ConfiguracionService.h"
#include "DatabaseManager.h"
#include "InventarioService.h"
#include "MaquinaService.h"
#include "OrdenService.h"

struct Servicios {
    explicit Servicios(DatabaseManager& baseDatos)
        : db(baseDatos),
          config(baseDatos),
          clientes(baseDatos),
          inventario(baseDatos),
          maquinas(baseDatos),
          ordenes(baseDatos),
          caja(baseDatos) {}

    DatabaseManager& db;
    ConfiguracionService config;
    ClienteService clientes;
    InventarioService inventario;
    MaquinaService maquinas;
    OrdenService ordenes;
    CajaService caja;
};
