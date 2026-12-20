// =============================================================================
//  Acasia - Entidades.h  (Modelos de datos)
// =============================================================================
#pragma once

#include <cmath>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

using Id = long long;

class NegocioException : public std::runtime_error {
public:
    explicit NegocioException(const std::string& mensaje) : std::runtime_error(mensaje) {}
};

enum class Moneda { USD, Local };

namespace EstadoOrden {
    constexpr const char* Cotizado = "Cotizado";
    constexpr const char* Entregado = "Entregado";
}

namespace TipoLinea {
    constexpr const char* Filamento = "Filamento";
    constexpr const char* Servicio = "Servicio";
}

namespace TipoMovimiento {
    constexpr const char* Ingreso = "Ingreso";
    constexpr const char* Egreso = "Egreso";
}

// ---- Clientes ----------------------------------------------------------------
struct Cliente {
    Id id = 0;
    std::string nombre;
    std::string documento;
    std::string telefono;
    std::string correo;
    std::string notas;
    std::string logoRuta;
    bool activo = true;
    std::string fechaRegistro;
};

struct ResumenCliente {
    Id clienteId = 0;
    std::string nombre;
    double totalCompradoUsd = 0.0;
    int numOrdenes = 0;
    int numEntregadas = 0;
};

// ---- Inventario (Solo Bobinas) -----------------------------------------------
struct Filamento {
    Id id = 0;
    std::string material;
    std::string marca;
    std::string color;
    double pesoInicialG = 1000.0;
    double pesoActualG = -1.0;     // -1 = igual al peso inicial
    double costoPorGramo = 0.0;     // Costo real en USD por gramo
    double precioVentaGramo = -1.0; // Reservado (-1 = igual al costo real; el margen se aplica en la orden)
    double umbralCriticoG = -1.0;  // -1 = usar configuracion
    std::string fechaCompra;
    std::string notas;
    bool activo = true;

    bool estaAgotado() const { return pesoActualG <= 0.0005; }
    bool estaCritico() const {
        return !estaAgotado() && umbralCriticoG >= 0.0 && pesoActualG < umbralCriticoG;
    }
    std::string estadoStock() const {
        if (estaAgotado()) return "Agotado";
        if (estaCritico()) return "Crítico";
        return "OK";
    }
    double porcentajeRestante() const {
        return pesoInicialG > 0 ? pesoActualG / pesoInicialG * 100.0 : 0.0;
    }
    double valorRestanteUsd() const { return pesoActualG * costoPorGramo; }
    std::string nombreCompleto() const {
        std::string n = material;
        if (!color.empty()) n += " " + color;
        if (!marca.empty()) n += " (" + marca + ")";
        return n;
    }
};

struct ConsumoBobina {
    Id id = 0;
    Id ordenId = 0;
    Id filamentoId = 0;
    double gramosUsados = 0.0;
    double costoTotalUsd = 0.0;
    std::string fecha;
    std::string nombreBobina;
};

// ---- Mermas y fallos de impresion --------------------------------------------
struct MermaFilamento {
    Id id = 0;
    std::string fecha;
    Id filamentoId = 0;
    std::string materialNombre;
    Id maquinaId = 0;
    std::string maquinaNombre;
    double gramos = 0.0;
    double costoPorGramo = 0.0;
    double costoUsd = 0.0;
    double tasaCambio = 0.0;
    double costoLocal = 0.0;
    std::string motivo = "Fallo de impresión";
    std::string notas;
};

struct ResumenMermas {
    std::string desde;
    std::string hasta;
    int cantidad = 0;
    double gramosTotales = 0.0;
    double costoTotalUsd = 0.0;
    double costoTotalLocal = 0.0;
    std::string materialMasAfectado;
    double gramosMasAfectado = 0.0;
    double costoMasAfectadoUsd = 0.0;
};

// ---- Maquinas ----------------------------------------------------------------
struct Maquina {
    Id id = 0;
    std::string nombre;
    std::string modelo;
    std::string notas;
    double tarifaHoraUsd = 0.35;   // costo por hora de fabricacion de ESTA maquina
    bool activo = true;
    std::string fechaRegistro;
};

struct ResumenMaquina {
    Maquina maquina;
    double horasUso = 0.0;          // horas de ordenes entregadas
    int ordenesEntregadas = 0;
    double generadoUsd = 0.0;       // lo cobrado en ordenes entregadas
    double costoUsd = 0.0;          // costo base de esas ordenes
    int ordenesEnCola = 0;          // cotizadas con esta maquina
    double horasEnCola = 0.0;
    double generadoMesUsd = 0.0;    // cobrado en el mes en curso

    double gananciaUsd() const { return std::round((generadoUsd - costoUsd) * 100.0) / 100.0; }
    double usdPorHora() const { return horasUso > 0.0 ? generadoUsd / horasUso : 0.0; }
};

// ---- Ordenes de trabajo ------------------------------------------------------
struct DetalleOrden {
    Id id = 0;
    Id ordenId = 0;
    std::string tipoLinea = TipoLinea::Filamento;
    std::string descripcion;
    Id filamentoId = 0;
    std::string materialNombre;
    double gramosPieza = 0.0;
    double gramosPurgaSoporte = 0.0;
    double cantidad = 1.0;
    double costoUnitarioUsd = -1.0;
    double subtotalUsd = 0.0;
    double precioManualUnitarioUsd = 0.0;

    double gramosTotales() const {
        return tipoLinea == TipoLinea::Filamento ? (gramosPieza + gramosPurgaSoporte) * cantidad : 0.0;
    }
};

struct Orden {
    Id id = 0;
    Id clienteId = 0;
    std::string clienteNombre;
    std::string descripcion;
    std::string estado = EstadoOrden::Cotizado;
    std::string fechaCreacion;
    std::string fechaEntregaEstimada;
    std::string fechaCompletada;
    double horasImpresion = 0.0;
    double tarifaHoraUsd = -1.0;
    double margenPorcentaje = -1.0;
    double costoMaterialUsd = 0.0;
    double costoMaquinaUsd = 0.0;
    double costoExtrasUsd = 0.0;
    double costoTotalUsd = 0.0;
    double precioSugeridoUsd = 0.0;
    double precioFinalUsd = 0.0;
    bool inventarioDescontado = false;
    std::string notas;         // Nota visible para el cliente (factura / WhatsApp)
    std::string notasInternas; // Nota interna de taller (nunca visible al cliente)
    Id maquinaId = 0;          // 0 = sin maquina asignada
    std::string maquinaNombre;

    double precioEfectivoUsd() const { return precioFinalUsd > 0 ? precioFinalUsd : precioSugeridoUsd; }
};

struct Cotizacion {
    double gramosTotales = 0.0;
    double costoMaterialUsd = 0.0;
    double costoMaquinaUsd = 0.0;
    double costoExtrasUsd = 0.0;
    double costoTotalUsd = 0.0;
    double margenPorcentaje = 0.0;
    double precioSugeridoUsd = 0.0;
    double gananciaEstimadaUsd = 0.0;
};

namespace MonedaPago {
    constexpr const char* Local = "Local";
    constexpr const char* USDT = "USDT";
    constexpr const char* UsdFisico = "USD_Fisico";
}

// ---- Caja --------------------------------------------------------------------
struct MovimientoCaja {
    Id id = 0;
    std::string fecha;
    std::string tipo = TipoMovimiento::Ingreso;
    std::string categoria = "General";
    std::string concepto;
    double montoUsd = 0.0;
    double tasaCambio = 0.0;
    double montoLocal = 0.0;
    Id ordenId = 0;
    Id filamentoId = 0;
    std::string monedaPago = MonedaPago::Local;  // "Local", "USDT", "USD_Fisico"
    bool esCompraInventario = false;
    double tasaBcvRef = 0.0;                     // Snapshot tasa oficial al comprar divisas
    std::string notas;
};

struct ResumenCaja {
    std::string periodo;
    std::string desde;
    std::string hasta;
    double ingresosUsd = 0.0;
    double egresosUsd = 0.0;
    double gananciaNetaUsd = 0.0;
    double costoTallerUsd = 0.0;
    double mermaGramos = 0.0;
    double perdidaMermaUsd = 0.0;
    double perdidaMermaLocal = 0.0;
    int numMermas = 0;
    double gananciaRealTallerUsd = 0.0;
    // Saldos acumulados en caja (hasta el fin del periodo seleccionado)
    double divisasCompradasUsd = 0.0;
    double usdtCompradosUsd = 0.0;
    double fisicoCompradosUsd = 0.0;
    double bsConvertidos = 0.0;
    double bsDisponibles = 0.0;
    double valorRealCajaUsd = 0.0;   // divisas reales + Bs restantes valorados a tasa BCV
    // Movimiento de divisas dentro del periodo
    double divisasPeriodoUsd = 0.0;
    double bsConvertidosPeriodo = 0.0;
    double diferencialCambiarioUsd = 0.0;
    double ingresosLocal = 0.0;
    double egresosLocal = 0.0;
    double gananciaNetaLocal = 0.0;
    double tasaActual = 1.0;
    int numMovimientos = 0;
    std::vector<std::pair<std::string, double>> ingresosPorCategoria;
    std::vector<std::pair<std::string, double>> egresosPorCategoria;
};

// ---- Configuracion -----------------------------------------------------------
struct Configuracion {
    std::string nombreTaller = "Acasia";
    std::string rifTaller;
    std::string telefonoTaller;
    std::string direccionTaller;
    std::string logoTallerRuta;
    std::string monedaBase = "USD";
    std::string monedaLocal = "Bs";
    double tasaCambio = 1.0;
    double margenDefectoPct = 40.0;
    double tarifaHoraMaquinaUsd = 0.35;
    double umbralCriticoG = 150.0;
};
