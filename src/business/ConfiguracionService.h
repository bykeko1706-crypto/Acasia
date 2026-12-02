// =============================================================================
//  Pixel Studio - ConfiguracionService.h  (Fase 2)
//  Lee y guarda la configuracion del taller (tasa de cambio, margen, tarifa...).
//  Los contadores de numeracion de facturas NO se tocan desde aqui.
// =============================================================================
#pragma once

#include "DatabaseManager.h"
#include "Entidades.h"

class ConfiguracionService {
public:
    explicit ConfiguracionService(DatabaseManager& db) : db_(db) {}

    Configuracion cargar();
    void guardar(const Configuracion& config);

    // Tasa de cambio: unidades de moneda local por 1 USD (siempre > 0).
    double tasaCambio();
    void setTasaCambio(double tasa);

    // Conversiones con la tasa actual, redondeadas a centavos.
    double aLocal(double montoUsd);
    double aUsd(double montoLocal);

private:
    DatabaseManager& db_;
};
