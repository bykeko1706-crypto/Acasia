// =============================================================================
//  Acasia - CajaService.cpp  (Flujo de caja multimoneda)
// =============================================================================
#include "CajaService.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <map>

#include "Util.h"

namespace {

const char* const kColumnas =
    "id, fecha, tipo, categoria, concepto, monto_usd, tasa_cambio, monto_local, "
    "orden_id, filamento_id, moneda_pago, es_compra_inventario, tasa_bcv_ref, notas";

bool formatoAnioMes(const std::string& s) {
    if (s.size() != 7 || s[4] != '-') return false;
    for (size_t i = 0; i < 7; ++i) {
        if (i == 4) continue;
        if (!std::isdigit(static_cast<unsigned char>(s[i]))) return false;
    }
    int mes = (s[5] - '0') * 10 + (s[6] - '0');
    return mes >= 1 && mes <= 12;
}

}  // namespace

bool CajaService::esMonedaPagoValida(const std::string& monedaPago) {
    return monedaPago == MonedaPago::Local ||
           monedaPago == MonedaPago::USDT ||
           monedaPago == MonedaPago::UsdFisico;
}

MovimientoCaja CajaService::leer(Statement& st) {
    MovimientoCaja m;
    m.id = st.columnInt64(0);
    m.fecha = st.columnText(1);
    m.tipo = st.columnText(2);
    m.categoria = st.columnText(3);
    m.concepto = st.columnText(4);
    m.montoUsd = st.columnDouble(5);
    m.tasaCambio = st.columnDouble(6);
    m.montoLocal = st.columnDouble(7);
    m.ordenId = st.columnIsNull(8) ? 0 : st.columnInt64(8);
    m.filamentoId = st.columnIsNull(9) ? 0 : st.columnInt64(9);
    m.monedaPago = st.columnText(10);
    if (!esMonedaPagoValida(m.monedaPago)) m.monedaPago = MonedaPago::Local;
    m.esCompraInventario = st.columnInt(11) != 0;
    m.tasaBcvRef = st.columnDouble(12);
    m.notas = st.columnText(13);
    return m;
}

Id CajaService::registrar(MovimientoCaja& m) {
    if (m.tipo != TipoMovimiento::Ingreso && m.tipo != TipoMovimiento::Egreso) {
        throw NegocioException("El tipo de movimiento debe ser Ingreso o Egreso.");
    }
    if (!Util::esFinito(m.montoUsd) || !Util::esFinito(m.tasaCambio) ||
        !Util::esFinito(m.montoLocal) || !Util::esFinito(m.tasaBcvRef)) {
        throw NegocioException("Los montos y tasas deben ser números válidos.");
    }
    m.montoUsd = Util::redondear(m.montoUsd);
    if (m.montoUsd <= 0) throw NegocioException("El monto del movimiento debe ser mayor que cero.");

    m.categoria = Util::recortar(m.categoria);
    if (m.categoria.empty()) m.categoria = "General";
    m.concepto = Util::recortar(m.concepto);
    m.notas = Util::recortar(m.notas);
    m.fecha = Util::recortar(m.fecha);
    if (!m.fecha.empty() && !Util::fechaValida(db_, m.fecha)) {
        throw NegocioException("La fecha '" + m.fecha + "' no es válida (usa AAAA-MM-DD).");
    }

    const bool esDivisa = esCompraDivisa(m.categoria);
    if (esDivisa && m.tipo != TipoMovimiento::Ingreso) {
        throw NegocioException("Una compra de divisas debe registrarse como operación de cambio (Ingreso de USD).");
    }
    if (!esMonedaPagoValida(m.monedaPago)) m.monedaPago = MonedaPago::Local;
    if (esDivisa) {
        m.monedaPago = MonedaPago::Local;
        m.esCompraInventario = false;
        if (m.tasaBcvRef <= 0.0) m.tasaBcvRef = cfg_.tasaCambio();
    } else if (m.tipo == TipoMovimiento::Egreso && (m.filamentoId > 0 || m.categoria == "Compra filamento")) {
        m.esCompraInventario = true;
    }

    if (m.tasaCambio <= 0) m.tasaCambio = cfg_.tasaCambio();
    if (m.montoLocal < 0) throw NegocioException("El monto local no puede ser negativo.");
    if (m.montoLocal == 0) m.montoLocal = Util::redondear(m.montoUsd * m.tasaCambio);
    else m.montoLocal = Util::redondear(m.montoLocal);

    Statement st = db_.prepare(
        "INSERT INTO MovimientosCaja (fecha, tipo, categoria, concepto, monto_usd, tasa_cambio, monto_local, "
        "orden_id, filamento_id, moneda_pago, es_compra_inventario, tasa_bcv_ref, notas) "
        "VALUES (COALESCE(NULLIF(?1,''), datetime('now','localtime')), ?2, ?3, ?4, ?5, ?6, ?7, "
        "?8, ?9, ?10, ?11, ?12, ?13);");
    st.bindText(1, m.fecha).bindText(2, m.tipo).bindText(3, m.categoria).bindText(4, m.concepto);
    st.bindDouble(5, m.montoUsd).bindDouble(6, m.tasaCambio).bindDouble(7, m.montoLocal);
    Util::bindId(st, 8, m.ordenId);
    Util::bindId(st, 9, m.filamentoId);
    st.bindText(10, m.monedaPago)
        .bindInt(11, m.esCompraInventario ? 1 : 0)
        .bindDouble(12, std::max(0.0, m.tasaBcvRef))
        .bindText(13, m.notas);
    st.execute();
    m.id = db_.lastInsertId();
    return m.id;
}

Id CajaService::registrarSimple(const char* tipo, const std::string& categoria, const std::string& concepto,
                                double monto, Moneda moneda, const std::string& notas,
                                const std::string& fecha, const std::string& monedaPago) {
    if (!Util::esFinito(monto) || monto <= 0) throw NegocioException("El monto debe ser mayor que cero.");
    MovimientoCaja m;
    m.tipo = tipo;
    m.categoria = categoria;
    m.concepto = concepto;
    m.notas = notas;
    m.fecha = fecha;
    m.monedaPago = esMonedaPagoValida(monedaPago) ? monedaPago : MonedaPago::Local;
    m.tasaCambio = cfg_.tasaCambio();
    if (moneda == Moneda::Local) {
        m.monedaPago = MonedaPago::Local;
        m.montoLocal = Util::redondear(monto);
        m.montoUsd = Util::redondear(monto / m.tasaCambio);
        if (m.montoUsd <= 0.0) {
            throw NegocioException("El monto en moneda local es demasiado pequeño para la tasa actual (equivale a $0.00).");
        }
    } else {
        m.montoUsd = monto;
    }
    return registrar(m);
}

Id CajaService::registrarIngreso(const std::string& categoria, const std::string& concepto, double monto,
                                 Moneda moneda, const std::string& notas, const std::string& fecha,
                                 const std::string& monedaPago) {
    return registrarSimple(TipoMovimiento::Ingreso, categoria, concepto, monto, moneda, notas, fecha, monedaPago);
}

Id CajaService::registrarEgreso(const std::string& categoria, const std::string& concepto, double monto,
                                Moneda moneda, const std::string& notas, const std::string& fecha,
                                const std::string& monedaPago) {
    return registrarSimple(TipoMovimiento::Egreso, categoria, concepto, monto, moneda, notas, fecha, monedaPago);
}

bool CajaService::esCompraDivisa(const std::string& categoria) {
    return categoria == "Compra USDT (Binance)" || categoria == "Compra USD Físico";
}

Id CajaService::registrarCompraDivisa(const std::string& destino, double montoUsdComprado, double tasaCompra,
                                      const std::string& notas, const std::string& fecha) {
    if (!Util::esFinito(montoUsdComprado) || montoUsdComprado <= 0.0) {
        throw NegocioException("La cantidad de dólares comprados debe ser mayor que cero.");
    }
    if (!Util::esFinito(tasaCompra) || tasaCompra <= 0.0) {
        throw NegocioException("La tasa de compra debe ser mayor que cero.");
    }

    const bool esUsdt = (destino.find("USDT") != std::string::npos || destino.find("Binance") != std::string::npos);
    const std::string categoria = esUsdt ? "Compra USDT (Binance)" : "Compra USD Físico";
    const std::string destLabel = esUsdt ? "USDT (Binance)" : "USD en Físico";
    const Configuracion cfg = cfg_.cargar();
    const std::string simbolo = cfg.monedaLocal.empty() ? "Bs" : cfg.monedaLocal;

    MovimientoCaja m;
    m.tipo = TipoMovimiento::Ingreso;
    m.categoria = categoria;
    m.montoUsd = Util::redondear(montoUsdComprado);
    m.tasaCambio = Util::redondear(tasaCompra, 4);
    if (m.tasaCambio <= 0.0) {
        throw NegocioException("La tasa de compra es demasiado pequeña.");
    }
    m.montoLocal = Util::redondear(m.montoUsd * m.tasaCambio);
    m.tasaBcvRef = cfg.tasaCambio > 0.0 ? cfg.tasaCambio : 1.0;
    m.monedaPago = MonedaPago::Local;
    m.fecha = fecha;
    m.notas = Util::recortar(notas);

    std::string detalle = "Se compraron $" + Util::formato(m.montoUsd, 2) + " en " + destLabel +
                          " a tasa " + Util::formato(m.tasaCambio, 2) + " " + simbolo + "/$ (" +
                          Util::formato(m.montoLocal, 2) + " " + simbolo + ")";
    if (!m.notas.empty()) {
        detalle += " — " + m.notas;
    }
    m.concepto = detalle;
    return registrar(m);
}

std::optional<MovimientoCaja> CajaService::obtener(Id id) {
    Statement st = db_.prepare(std::string("SELECT ") + kColumnas + " FROM MovimientosCaja WHERE id = ?1;");
    st.bindInt64(1, id);
    if (!st.step()) return std::nullopt;
    return leer(st);
}

std::optional<MovimientoCaja> CajaService::obtenerPorOrden(Id ordenId) {
    Statement st = db_.prepare(std::string("SELECT ") + kColumnas +
                               " FROM MovimientosCaja WHERE orden_id = ?1 AND tipo = 'Ingreso' ORDER BY id DESC LIMIT 1;");
    st.bindInt64(1, ordenId);
    if (!st.step()) return std::nullopt;
    return leer(st);
}

std::vector<MovimientoCaja> CajaService::listar(const std::string& desde, const std::string& hasta,
                                                const std::string& tipo, const std::string& categoria) {
    const std::string d = Util::recortar(desde);
    const std::string h = Util::recortar(hasta);
    if (!d.empty() && !Util::fechaValida(db_, d)) {
        throw NegocioException("La fecha inicial '" + d + "' no es válida (usa AAAA-MM-DD).");
    }
    if (!h.empty() && !Util::fechaValida(db_, h)) {
        throw NegocioException("La fecha final '" + h + "' no es válida (usa AAAA-MM-DD).");
    }
    if (!d.empty() && !h.empty() && d > h) {
        throw NegocioException("La fecha inicial no puede ser posterior a la fecha final.");
    }
    Statement st = db_.prepare(
        std::string("SELECT ") + kColumnas + " FROM MovimientosCaja "
        "WHERE (?1 = '' OR fecha >= ?1) "
        "AND (?2 = '' OR fecha < date(?2, '+1 day')) "
        "AND (?3 = '' OR tipo = ?3) "
        "AND (?4 = '' OR categoria = ?4) "
        "ORDER BY fecha DESC, id DESC;");
    st.bindText(1, d).bindText(2, h);
    st.bindText(3, tipo).bindText(4, categoria);
    std::vector<MovimientoCaja> lista;
    while (st.step()) lista.push_back(leer(st));
    return lista;
}

void CajaService::actualizar(const MovimientoCaja& nuevo) {
    auto actual = obtener(nuevo.id);
    if (!actual) throw NegocioException("El movimiento no existe.");
    if (actual->ordenId > 0) {
        throw NegocioException("Este movimiento pertenece al cobro de la Orden #" +
                               std::to_string(actual->ordenId) +
                               ". Edita o revierte la orden desde la pestaña Órdenes para mantener la contabilidad exacta.");
    }
    if (nuevo.tipo != TipoMovimiento::Ingreso && nuevo.tipo != TipoMovimiento::Egreso) {
        throw NegocioException("El tipo de movimiento debe ser Ingreso o Egreso.");
    }
    if (!Util::esFinito(nuevo.montoUsd) || !Util::esFinito(nuevo.tasaCambio) ||
        !Util::esFinito(nuevo.montoLocal) || !Util::esFinito(nuevo.tasaBcvRef)) {
        throw NegocioException("Los montos y tasas deben ser números válidos.");
    }
    const double usd = Util::redondear(nuevo.montoUsd);
    if (usd <= 0) throw NegocioException("El monto del movimiento debe ser mayor que cero.");
    std::string fecha = Util::recortar(nuevo.fecha);
    if (fecha.empty()) fecha = actual->fecha;
    else if (!Util::fechaValida(db_, fecha)) throw NegocioException("La fecha '" + fecha + "' no es válida.");

    const double tasa = nuevo.tasaCambio > 0 ? Util::redondear(nuevo.tasaCambio, 4) : actual->tasaCambio;
    double local = 0.0;
    if (nuevo.montoLocal > 0.0 &&
        std::fabs(nuevo.montoLocal - actual->montoLocal) > 0.0001) {
        local = Util::redondear(nuevo.montoLocal);
    } else if (std::fabs(usd - actual->montoUsd) < 0.005 &&
               std::fabs(tasa - actual->tasaCambio) < 0.0001 &&
               actual->montoLocal > 0.0) {
        local = actual->montoLocal;
    } else {
        local = Util::redondear(usd * tasa);
    }

    std::string categoria = Util::recortar(nuevo.categoria);
    if (categoria.empty()) categoria = "General";
    if (esCompraDivisa(categoria) && nuevo.tipo != TipoMovimiento::Ingreso) {
        throw NegocioException("Una compra de divisas debe ser un movimiento de Ingreso de USD.");
    }
    if (esCompraDivisa(actual->categoria) && !esCompraDivisa(categoria)) {
        throw NegocioException("Una compra de divisas no puede cambiarse a otro tipo de movimiento. Elimínala y regístrala de nuevo.");
    }
    if (!esCompraDivisa(actual->categoria) && esCompraDivisa(categoria)) {
        throw NegocioException("No puedes convertir un movimiento operativo en compra de divisas. Elimínalo y regístralo como cambio.");
    }

    const std::string monedaPago = esCompraDivisa(categoria)
                                       ? std::string(MonedaPago::Local)
                                       : (esMonedaPagoValida(nuevo.monedaPago) ? nuevo.monedaPago : actual->monedaPago);
    const bool esCompraInv = (nuevo.tipo == TipoMovimiento::Egreso) &&
                             (actual->filamentoId > 0 || categoria == "Compra filamento" || nuevo.esCompraInventario);
    const double tasaBcvRef = nuevo.tasaBcvRef > 0.0 ? nuevo.tasaBcvRef : actual->tasaBcvRef;

    Statement st = db_.prepare(
        "UPDATE MovimientosCaja SET fecha = ?1, tipo = ?2, categoria = ?3, concepto = ?4, monto_usd = ?5, "
        "tasa_cambio = ?6, monto_local = ?7, moneda_pago = ?8, es_compra_inventario = ?9, "
        "tasa_bcv_ref = ?10, notas = ?11 WHERE id = ?12;");
    st.bindText(1, fecha)
        .bindText(2, nuevo.tipo)
        .bindText(3, categoria)
        .bindText(4, Util::recortar(nuevo.concepto))
        .bindDouble(5, usd)
        .bindDouble(6, tasa)
        .bindDouble(7, local)
        .bindText(8, monedaPago)
        .bindInt(9, esCompraInv ? 1 : 0)
        .bindDouble(10, std::max(0.0, tasaBcvRef))
        .bindText(11, Util::recortar(nuevo.notas))
        .bindInt64(12, nuevo.id);
    st.execute();
}

void CajaService::eliminar(Id id) {
    auto actual = obtener(id);
    if (!actual) throw NegocioException("El movimiento no existe.");
    if (actual->ordenId > 0) {
        throw NegocioException("Este movimiento pertenece al cobro de la Orden #" +
                               std::to_string(actual->ordenId) +
                               ". Revierte la orden a Cotizado o elimínala desde la pestaña Órdenes.");
    }
    Statement st = db_.prepare("DELETE FROM MovimientosCaja WHERE id = ?1;");
    st.bindInt64(1, id);
    st.execute();
}

ResumenCaja CajaService::resumenMes(const std::string& anioMes) {
    std::string periodo = Util::recortar(anioMes);
    if (periodo.empty()) {
        Statement st = db_.prepare("SELECT strftime('%Y-%m', 'now', 'localtime');");
        st.step();
        periodo = st.columnText(0);
    }
    if (!formatoAnioMes(periodo)) throw NegocioException("El periodo debe tener el formato AAAA-MM (ej. 2026-11).");

    std::string desde = periodo + "-01";
    std::string hasta;
    {
        Statement st = db_.prepare("SELECT date(?1, '+1 month', '-1 day');");
        st.bindText(1, desde);
        st.step();
        hasta = st.columnText(0);
    }
    ResumenCaja r = resumenRango(desde, hasta);
    r.periodo = periodo;
    return r;
}

ResumenCaja CajaService::resumenRango(const std::string& desde, const std::string& hasta) {
    if (!Util::fechaValida(db_, desde) || !Util::fechaValida(db_, hasta)) {
        throw NegocioException("El rango de fechas no es válido (usa AAAA-MM-DD).");
    }
    if (desde > hasta) {
        throw NegocioException("La fecha inicial no puede ser posterior a la fecha final.");
    }
    ResumenCaja r;
    r.periodo = "rango";
    r.desde = desde;
    r.hasta = hasta;
    r.tasaActual = cfg_.tasaCambio();
    if (r.tasaActual <= 0.0) r.tasaActual = 1.0;

    // ---- 1) Flujo operativo del periodo (consulta unica agrupada) ----
    {
        Statement st = db_.prepare(
            "SELECT tipo, categoria, COALESCE(SUM(monto_usd), 0), COALESCE(SUM(monto_local), 0), COUNT(*) "
            "FROM MovimientosCaja WHERE fecha >= ?1 AND fecha < date(?2, '+1 day') "
            "GROUP BY tipo, categoria ORDER BY SUM(monto_usd) DESC;");
        st.bindText(1, desde).bindText(2, hasta);
        while (st.step()) {
            const std::string tipo = st.columnText(0);
            const std::string cat = st.columnText(1);
            const double usd = st.columnDouble(2);
            const double loc = st.columnDouble(3);
            r.numMovimientos += st.columnInt(4);

            if (tipo == TipoMovimiento::Ingreso && esCompraDivisa(cat)) {
                r.divisasPeriodoUsd += usd;
                r.bsConvertidosPeriodo += loc;
            } else if (tipo == TipoMovimiento::Ingreso) {
                r.ingresosUsd += usd;
                r.ingresosLocal += loc;
                r.ingresosPorCategoria.emplace_back(cat, Util::redondear(usd));
            } else {
                r.egresosUsd += usd;
                r.egresosLocal += loc;
                r.egresosPorCategoria.emplace_back(cat, Util::redondear(usd));
            }
        }
        r.ingresosUsd = Util::redondear(r.ingresosUsd);
        r.ingresosLocal = Util::redondear(r.ingresosLocal);
        r.egresosUsd = Util::redondear(r.egresosUsd);
        r.egresosLocal = Util::redondear(r.egresosLocal);
        r.divisasPeriodoUsd = Util::redondear(r.divisasPeriodoUsd);
        r.bsConvertidosPeriodo = Util::redondear(r.bsConvertidosPeriodo);
    }

    // ---- 2) Saldos acumulados por billetera hasta 'hasta' ----
    double acumIngLocal = 0.0;
    double acumEgLocal = 0.0;
    double saldoUsdt = 0.0;
    double saldoFisico = 0.0;
    {
        Statement st = db_.prepare(
            "SELECT tipo, categoria, moneda_pago, COALESCE(SUM(monto_usd), 0), COALESCE(SUM(monto_local), 0) "
            "FROM MovimientosCaja WHERE fecha < date(?1, '+1 day') "
            "GROUP BY tipo, categoria, moneda_pago;");
        st.bindText(1, hasta);
        while (st.step()) {
            const std::string tipo = st.columnText(0);
            const std::string cat = st.columnText(1);
            const std::string mp = st.columnText(2);
            const double usd = st.columnDouble(3);
            const double loc = st.columnDouble(4);

            if (tipo == TipoMovimiento::Ingreso && esCompraDivisa(cat)) {
                if (cat == "Compra USDT (Binance)") saldoUsdt += usd;
                else saldoFisico += usd;
                r.bsConvertidos += loc;
            } else if (mp == MonedaPago::USDT) {
                if (tipo == TipoMovimiento::Ingreso) saldoUsdt += usd;
                else saldoUsdt -= usd;
            } else if (mp == MonedaPago::UsdFisico) {
                if (tipo == TipoMovimiento::Ingreso) saldoFisico += usd;
                else saldoFisico -= usd;
            } else {
                if (tipo == TipoMovimiento::Ingreso) acumIngLocal += loc;
                else acumEgLocal += loc;
            }
        }
    }
    r.usdtCompradosUsd = Util::redondear(std::max(0.0, saldoUsdt));
    r.fisicoCompradosUsd = Util::redondear(std::max(0.0, saldoFisico));
    r.divisasCompradasUsd = Util::redondear(r.usdtCompradosUsd + r.fisicoCompradosUsd);
    r.bsConvertidos = Util::redondear(r.bsConvertidos);

    const double bsNetosAcum = acumIngLocal - acumEgLocal;
    r.bsDisponibles = Util::redondear(std::max(0.0, bsNetosAcum - r.bsConvertidos));
    // Valorar Bs restantes siempre a la tasa oficial vigente (r.tasaActual)
    r.valorRealCajaUsd = Util::redondear(r.divisasCompradasUsd + (r.bsDisponibles / r.tasaActual));

    // ---- 3) Diferencial cambiario exacto por compra de divisas del periodo ----
    // Usa la tasa oficial snapshot (tasa_bcv_ref) guardada al momento de cada compra.
    if (r.bsConvertidosPeriodo > 0.0) {
        const double bsAntesDelPeriodo = std::max(0.0, bsNetosAcum - (r.bsConvertidos - r.bsConvertidosPeriodo));
        const double bsDeCaja = std::min(r.bsConvertidosPeriodo, bsAntesDelPeriodo);
        const double proporcion = bsDeCaja / r.bsConvertidosPeriodo;

        double diffAcum = 0.0;
        Statement st = db_.prepare(
            "SELECT monto_usd, monto_local, tasa_bcv_ref FROM MovimientosCaja "
            "WHERE tipo = 'Ingreso' AND categoria IN ('Compra USDT (Binance)','Compra USD Físico') "
            "AND fecha >= ?1 AND fecha < date(?2, '+1 day');");
        st.bindText(1, desde).bindText(2, hasta);
        while (st.step()) {
            const double usd = st.columnDouble(0);
            const double loc = st.columnDouble(1);
            const double tRef = st.columnDouble(2) > 0.0 ? st.columnDouble(2) : r.tasaActual;
            if (tRef > 0.0) {
                diffAcum += (loc / tRef) - usd;
            }
        }
        r.diferencialCambiarioUsd = Util::redondear(diffAcum * proporcion);
    }

    r.gananciaNetaLocal = Util::redondear(r.ingresosLocal - r.egresosLocal);
    r.gananciaNetaUsd = Util::redondear(r.ingresosUsd - r.egresosUsd);

    // ---- 4) Costo de produccion real (evita doble conteo si se borran bobinas) ----
    double costoOrdenes = 0.0;
    {
        Statement st = db_.prepare(
            "SELECT COALESCE(SUM(o.costo_total_usd), 0) FROM Ordenes o "
            "WHERE o.id IN ("
            "  SELECT m.orden_id FROM MovimientosCaja m "
            "  WHERE m.tipo = 'Ingreso' AND m.orden_id IS NOT NULL "
            "  GROUP BY m.orden_id "
            "  HAVING MIN(m.fecha) >= ?1 AND MIN(m.fecha) < date(?2, '+1 day'));");
        st.bindText(1, desde).bindText(2, hasta);
        if (st.step()) costoOrdenes = Util::redondear(st.columnDouble(0));
    }
    double gastosOperativos = 0.0;
    {
        Statement st = db_.prepare(
            "SELECT COALESCE(SUM(monto_usd), 0) FROM MovimientosCaja "
            "WHERE tipo = 'Egreso' AND es_compra_inventario = 0 AND categoria <> 'Compra filamento' "
            "  AND fecha >= ?1 AND fecha < date(?2, '+1 day');");
        st.bindText(1, desde).bindText(2, hasta);
        if (st.step()) gastosOperativos = Util::redondear(st.columnDouble(0));
    }
    {
        Statement st = db_.prepare(
            "SELECT COUNT(*), COALESCE(SUM(gramos), 0), COALESCE(SUM(costo_usd), 0), "
            "COALESCE(SUM(costo_local), 0) "
            "FROM MermasFilamento WHERE fecha >= ?1 AND fecha < date(?2, '+1 day');");
        st.bindText(1, desde).bindText(2, hasta);
        if (st.step()) {
            r.numMermas = st.columnInt(0);
            r.mermaGramos = Util::redondear(st.columnDouble(1), 1);
            r.perdidaMermaUsd = Util::redondear(st.columnDouble(2), 2);
            r.perdidaMermaLocal = Util::redondear(st.columnDouble(3), 2);
        }
    }
    r.costoTallerUsd = Util::redondear(costoOrdenes + gastosOperativos + r.perdidaMermaUsd);
    r.gananciaRealTallerUsd = Util::redondear(r.ingresosUsd - r.costoTallerUsd - r.diferencialCambiarioUsd);
    return r;
}

std::vector<std::string> CajaService::categoriasIngreso() {
    return {"Orden entregada", "Venta directa", "Otros ingresos"};
}

std::vector<std::string> CajaService::categoriasEgreso() {
    return {"Compra filamento", "Repuestos", "Electricidad", "Alquiler", "Herramientas", "Otros gastos"};
}
