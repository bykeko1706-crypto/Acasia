// =============================================================================
//  Acasia - ConfiguracionService.cpp
// =============================================================================
#include "ConfiguracionService.h"

#include "Util.h"

Configuracion ConfiguracionService::cargar() {
    Configuracion c;
    c.nombreTaller = db_.getConfig("nombre_taller", c.nombreTaller);
    c.rifTaller = db_.getConfig("rif_taller", "");
    c.telefonoTaller = db_.getConfig("telefono_taller", "");
    c.direccionTaller = db_.getConfig("direccion_taller", "");
    c.logoTallerRuta = db_.getConfig("logo_taller_ruta", "");
    c.monedaBase = db_.getConfig("moneda_base", c.monedaBase);
    c.monedaLocal = db_.getConfig("moneda_local", c.monedaLocal);
    c.tasaCambio = tasaCambio();
    c.margenDefectoPct = db_.getConfigDouble("margen_defecto_pct", c.margenDefectoPct);
    c.tarifaHoraMaquinaUsd = db_.getConfigDouble("tarifa_hora_maquina_usd", c.tarifaHoraMaquinaUsd);
    c.umbralCriticoG = db_.getConfigDouble("umbral_critico_g", c.umbralCriticoG);
    return c;
}

void ConfiguracionService::guardar(const Configuracion& c) {
    if (Util::vacio(c.nombreTaller)) throw NegocioException("El nombre del taller no puede estar vacío.");
    if (Util::vacio(c.monedaBase)) throw NegocioException("La moneda base no puede estar vacía.");
    if (Util::vacio(c.monedaLocal)) throw NegocioException("El símbolo de moneda local no puede estar vacío.");
    if (!Util::esFinito(c.tasaCambio) || c.tasaCambio <= 0) {
        throw NegocioException("La tasa de cambio debe ser mayor que cero.");
    }
    if (!Util::esFinito(c.margenDefectoPct) || c.margenDefectoPct < 0) {
        throw NegocioException("El margen de ganancia no puede ser negativo.");
    }
    if (!Util::esFinito(c.tarifaHoraMaquinaUsd) || c.tarifaHoraMaquinaUsd < 0) {
        throw NegocioException("La tarifa por hora no puede ser negativa.");
    }
    if (!Util::esFinito(c.umbralCriticoG) || c.umbralCriticoG < 0) {
        throw NegocioException("El umbral crítico no puede ser negativo.");
    }

    Transaction tx(db_);
    db_.setConfig("nombre_taller", Util::recortar(c.nombreTaller));
    db_.setConfig("rif_taller", Util::recortar(c.rifTaller));
    db_.setConfig("telefono_taller", Util::recortar(c.telefonoTaller));
    db_.setConfig("direccion_taller", Util::recortar(c.direccionTaller));
    db_.setConfig("logo_taller_ruta", Util::recortar(c.logoTallerRuta));
    db_.setConfig("moneda_base", Util::recortar(c.monedaBase));
    db_.setConfig("moneda_local", Util::recortar(c.monedaLocal));
    db_.setConfig("tasa_cambio", Util::numeroATexto(c.tasaCambio));
    db_.setConfig("margen_defecto_pct", Util::numeroATexto(c.margenDefectoPct));
    db_.setConfig("tarifa_hora_maquina_usd", Util::numeroATexto(c.tarifaHoraMaquinaUsd));
    db_.setConfig("umbral_critico_g", Util::numeroATexto(c.umbralCriticoG));
    tx.commit();
}

double ConfiguracionService::tasaCambio() {
    double t = db_.getConfigDouble("tasa_cambio", 1.0);
    return t > 0 ? t : 1.0;
}

void ConfiguracionService::setTasaCambio(double tasa) {
    if (!Util::esFinito(tasa) || tasa <= 0) throw NegocioException("La tasa de cambio debe ser mayor que cero.");
    db_.setConfig("tasa_cambio", Util::numeroATexto(tasa));
}

double ConfiguracionService::aLocal(double montoUsd) { return Util::redondear(montoUsd * tasaCambio()); }

double ConfiguracionService::aUsd(double montoLocal) { return Util::redondear(montoLocal / tasaCambio()); }
