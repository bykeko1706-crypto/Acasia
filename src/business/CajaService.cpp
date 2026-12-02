// =============================================================================
//  Pixel Studio - CajaService.cpp  (Flujo de caja)
// =============================================================================
#include "CajaService.h"

#include <algorithm>
#include <cctype>

#include "Util.h"

namespace {

const char* const kColumnas =
    "id, fecha, tipo, categoria, concepto, monto_usd, tasa_cambio, monto_local, "
    "orden_id, filamento_id, notas";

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
    m.notas = st.columnText(10);
    return m;
}

Id CajaService::registrar(MovimientoCaja& m) {
    if (m.tipo != TipoMovimiento::Ingreso && m.tipo != TipoMovimiento::Egreso) {
        throw NegocioException("El tipo de movimiento debe ser Ingreso o Egreso.");
    }
    m.montoUsd = Util::redondear(m.montoUsd);
    if (m.montoUsd <= 0) throw NegocioException("El monto del movimiento debe ser mayor que cero.");
    m.categoria = Util::recortar(m.categoria);
    if (m.categoria.empty()) m.categoria = "General";
    m.concepto = Util::recortar(m.concepto);
    m.fecha = Util::recortar(m.fecha);
    if (!m.fecha.empty() && !Util::fechaValida(db_, m.fecha)) {
        throw NegocioException("La fecha '" + m.fecha + "' no es valida (usa AAAA-MM-DD).");
    }
    if (m.tasaCambio <= 0) m.tasaCambio = cfg_.tasaCambio();
    if (m.montoLocal <= 0) m.montoLocal = Util::redondear(m.montoUsd * m.tasaCambio);

    Statement st = db_.prepare(
        "INSERT INTO MovimientosCaja (fecha, tipo, categoria, concepto, monto_usd, tasa_cambio, monto_local, "
        "orden_id, filamento_id, notas) "
        "VALUES (COALESCE(NULLIF(?1,''), datetime('now','localtime')), ?2, ?3, ?4, ?5, ?6, ?7, "
        "?8, ?9, ?10);");
    st.bindText(1, m.fecha).bindText(2, m.tipo).bindText(3, m.categoria).bindText(4, m.concepto);
    st.bindDouble(5, m.montoUsd).bindDouble(6, m.tasaCambio).bindDouble(7, m.montoLocal);
    Util::bindId(st, 8, m.ordenId);
    Util::bindId(st, 9, m.filamentoId);
    st.bindText(10, m.notas);
    st.execute();
    m.id = db_.lastInsertId();
    return m.id;
}

Id CajaService::registrarSimple(const char* tipo, const std::string& categoria, const std::string& concepto,
                                double monto, Moneda moneda, const std::string& notas,
                                const std::string& fecha) {
    if (monto <= 0) throw NegocioException("El monto debe ser mayor que cero.");
    MovimientoCaja m;
    m.tipo = tipo;
    m.categoria = categoria;
    m.concepto = concepto;
    m.notas = notas;
    m.fecha = fecha;
    m.tasaCambio = cfg_.tasaCambio();
    if (moneda == Moneda::Local) {
        m.montoLocal = Util::redondear(monto);
        m.montoUsd = Util::redondear(monto / m.tasaCambio);
    } else {
        m.montoUsd = monto;
    }
    return registrar(m);
}

Id CajaService::registrarIngreso(const std::string& categoria, const std::string& concepto, double monto,
                                 Moneda moneda, const std::string& notas, const std::string& fecha) {
    return registrarSimple(TipoMovimiento::Ingreso, categoria, concepto, monto, moneda, notas, fecha);
}

Id CajaService::registrarEgreso(const std::string& categoria, const std::string& concepto, double monto,
                                Moneda moneda, const std::string& notas, const std::string& fecha) {
    return registrarSimple(TipoMovimiento::Egreso, categoria, concepto, monto, moneda, notas, fecha);
}

bool CajaService::esCompraDivisa(const std::string& categoria) {
    return categoria == "Compra USDT (Binance)" || categoria == "Compra USD Físico";
}

Id CajaService::registrarCompraDivisa(const std::string& destino, double montoUsdComprado, double tasaCompra,
                                      const std::string& notas, const std::string& fecha) {
    if (montoUsdComprado <= 0.0) {
        throw NegocioException("La cantidad de dólares comprados debe ser mayor que cero.");
    }
    if (tasaCompra <= 0.0) {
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
    m.tasaCambio = Util::redondear(tasaCompra);
    m.montoLocal = Util::redondear(m.montoUsd * m.tasaCambio);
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

std::vector<MovimientoCaja> CajaService::listar(const std::string& desde, const std::string& hasta,
                                                const std::string& tipo, const std::string& categoria) {
    Statement st = db_.prepare(
        std::string("SELECT ") + kColumnas + " FROM MovimientosCaja "
        "WHERE (?1 = '' OR fecha >= ?1) "
        "AND (?2 = '' OR fecha < date(?2, '+1 day')) "
        "AND (?3 = '' OR tipo = ?3) "
        "AND (?4 = '' OR categoria = ?4) "
        "ORDER BY fecha DESC, id DESC;");
    st.bindText(1, Util::recortar(desde)).bindText(2, Util::recortar(hasta));
    st.bindText(3, tipo).bindText(4, categoria);
    std::vector<MovimientoCaja> lista;
    while (st.step()) lista.push_back(leer(st));
    return lista;
}

void CajaService::actualizar(const MovimientoCaja& nuevo) {
    auto actual = obtener(nuevo.id);
    if (!actual) throw NegocioException("El movimiento no existe.");
    if (nuevo.tipo != TipoMovimiento::Ingreso && nuevo.tipo != TipoMovimiento::Egreso) {
        throw NegocioException("El tipo de movimiento debe ser Ingreso o Egreso.");
    }
    double usd = Util::redondear(nuevo.montoUsd);
    if (usd <= 0) throw NegocioException("El monto del movimiento debe ser mayor que cero.");
    std::string fecha = Util::recortar(nuevo.fecha);
    if (fecha.empty()) fecha = actual->fecha;
    else if (!Util::fechaValida(db_, fecha)) throw NegocioException("La fecha '" + fecha + "' no es valida.");
    double tasa = nuevo.tasaCambio > 0 ? nuevo.tasaCambio : cfg_.tasaCambio();
    double local = nuevo.montoLocal > 0 ? nuevo.montoLocal : Util::redondear(usd * tasa);
    std::string categoria = Util::recortar(nuevo.categoria);
    if (categoria.empty()) categoria = "General";
    if (actual->ordenId > 0 && esCompraDivisa(categoria)) {
        throw NegocioException("Este movimiento es el cobro de una orden entregada y no puede convertirse en compra de divisas.");
    }
    if (actual->ordenId == 0 && esCompraDivisa(actual->categoria) && !esCompraDivisa(categoria)) {
        throw NegocioException("Una compra de divisas no puede cambiarse a otro tipo de movimiento. Elimínala y regístrala de nuevo.");
    }

    Statement st = db_.prepare(
        "UPDATE MovimientosCaja SET fecha = ?1, tipo = ?2, categoria = ?3, concepto = ?4, monto_usd = ?5, "
        "tasa_cambio = ?6, monto_local = ?7, notas = ?8 WHERE id = ?9;");
    st.bindText(1, fecha).bindText(2, nuevo.tipo).bindText(3, categoria).bindText(4, Util::recortar(nuevo.concepto));
    st.bindDouble(5, usd).bindDouble(6, tasa).bindDouble(7, local).bindText(8, nuevo.notas).bindInt64(9, nuevo.id);
    st.execute();
}

void CajaService::eliminar(Id id) {
    auto actual = obtener(id);
    if (!actual) throw NegocioException("El movimiento no existe.");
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
        throw NegocioException("El rango de fechas no es valido (usa AAAA-MM-DD).");
    }
    ResumenCaja r;
    r.periodo = "rango";
    r.desde = desde;
    r.hasta = hasta;
    r.tasaActual = cfg_.tasaCambio();

    // ---- Flujo del periodo: ingresos y gastos operativos (siempre en Bs + referencia BCV) ----
    // Las compras de divisas NUNCA se suman a los ingresos: son un cambio de Bs a dolares
    // dentro de la caja, no una venta.
    {
        Statement st = db_.prepare(
            "SELECT tipo, categoria, COALESCE(SUM(monto_usd), 0), COALESCE(SUM(monto_local), 0), COUNT(*) "
            "FROM MovimientosCaja WHERE fecha >= ?1 AND fecha < date(?2, '+1 day') GROUP BY tipo, categoria;");
        st.bindText(1, desde).bindText(2, hasta);
        while (st.step()) {
            const std::string tipo = st.columnText(0);
            const std::string cat = st.columnText(1);
            const double usd = st.columnDouble(2);
            const double loc = st.columnDouble(3);
            r.numMovimientos += st.columnInt(4);

            if (esCompraDivisa(cat)) {
                r.divisasPeriodoUsd += usd;
                r.bsConvertidosPeriodo += loc;
            } else if (tipo == TipoMovimiento::Ingreso) {
                r.ingresosUsd += usd;
                r.ingresosLocal += loc;
            } else {
                r.egresosUsd += usd;
                r.egresosLocal += loc;
            }
        }
        r.ingresosUsd = Util::redondear(r.ingresosUsd);
        r.ingresosLocal = Util::redondear(r.ingresosLocal);
        r.egresosUsd = Util::redondear(r.egresosUsd);
        r.egresosLocal = Util::redondear(r.egresosLocal);
        r.divisasPeriodoUsd = Util::redondear(r.divisasPeriodoUsd);
        r.bsConvertidosPeriodo = Util::redondear(r.bsConvertidosPeriodo);
    }
    {
        Statement st = db_.prepare(
            "SELECT tipo, categoria, SUM(monto_usd) FROM MovimientosCaja "
            "WHERE fecha >= ?1 AND fecha < date(?2, '+1 day') "
            "GROUP BY tipo, categoria ORDER BY SUM(monto_usd) DESC;");
        st.bindText(1, desde).bindText(2, hasta);
        while (st.step()) {
            if (esCompraDivisa(st.columnText(1))) continue;
            auto par = std::make_pair(st.columnText(1), Util::redondear(st.columnDouble(2)));
            if (st.columnText(0) == TipoMovimiento::Ingreso) r.ingresosPorCategoria.push_back(par);
            else r.egresosPorCategoria.push_back(par);
        }
    }

    // ---- Saldos acumulados (existencias en caja) hasta el fin del periodo ----
    // Los Bs por convertir y las divisas compradas son un SALDO, no un flujo del mes.
    double acumIngLocal = 0.0, acumIngUsd = 0.0, acumEgLocal = 0.0;
    {
        Statement st = db_.prepare(
            "SELECT tipo, categoria, COALESCE(SUM(monto_usd), 0), COALESCE(SUM(monto_local), 0) "
            "FROM MovimientosCaja WHERE fecha < date(?1, '+1 day') GROUP BY tipo, categoria;");
        st.bindText(1, hasta);
        while (st.step()) {
            const std::string tipo = st.columnText(0);
            const std::string cat = st.columnText(1);
            const double usd = st.columnDouble(2);
            const double loc = st.columnDouble(3);
            if (esCompraDivisa(cat)) {
                if (cat == "Compra USDT (Binance)") r.usdtCompradosUsd += usd;
                else r.fisicoCompradosUsd += usd;
                r.bsConvertidos += loc;
            } else if (tipo == TipoMovimiento::Ingreso) {
                acumIngUsd += usd;
                acumIngLocal += loc;
            } else {
                acumEgLocal += loc;
            }
        }
    }
    r.usdtCompradosUsd = Util::redondear(r.usdtCompradosUsd);
    r.fisicoCompradosUsd = Util::redondear(r.fisicoCompradosUsd);
    r.divisasCompradasUsd = Util::redondear(r.usdtCompradosUsd + r.fisicoCompradosUsd);
    r.bsConvertidos = Util::redondear(r.bsConvertidos);

    const double tasaRef = (acumIngUsd > 0.0 && acumIngLocal > 0.0)
                               ? (acumIngLocal / acumIngUsd)
                               : (r.tasaActual > 0.0 ? r.tasaActual : 1.0);

    const double bsNetosAcum = acumIngLocal - acumEgLocal;
    r.bsDisponibles = Util::redondear(std::max(0.0, bsNetosAcum - r.bsConvertidos));
    r.valorRealCajaUsd = Util::redondear(r.divisasCompradasUsd + (tasaRef > 0.0 ? r.bsDisponibles / tasaRef : 0.0));

    // Diferencial cambiario del periodo: lo que valian en USD (a tasa BCV) los Bs que se
    // convirtieron menos los dolares reales que se obtuvieron. Solo cuentan los Bs que
    // realmente estaban en caja; si se convirtieron Bs externos, no hay perdida que medir.
    if (r.bsConvertidosPeriodo > 0.0 && tasaRef > 0.0) {
        const double bsAntesDelPeriodo = std::max(0.0, bsNetosAcum - (r.bsConvertidos - r.bsConvertidosPeriodo));
        const double bsDeCaja = std::min(r.bsConvertidosPeriodo, bsAntesDelPeriodo);
        const double proporcion = bsDeCaja / r.bsConvertidosPeriodo;
        r.diferencialCambiarioUsd =
            Util::redondear(bsDeCaja / tasaRef - r.divisasPeriodoUsd * proporcion);
    }

    r.gananciaNetaLocal = Util::redondear(r.ingresosLocal - r.egresosLocal);
    r.gananciaNetaUsd = Util::redondear(r.ingresosUsd - r.egresosUsd);

    double costoOrdenes = 0.0;
    {
        Statement st = db_.prepare(
            "SELECT COALESCE(SUM(o.costo_total_usd), 0) FROM Ordenes o "
            "WHERE o.id IN (SELECT DISTINCT orden_id FROM MovimientosCaja "
            "               WHERE tipo = 'Ingreso' AND orden_id IS NOT NULL "
            "                 AND fecha >= ?1 AND fecha < date(?2, '+1 day'));");
        st.bindText(1, desde).bindText(2, hasta);
        if (st.step()) costoOrdenes = Util::redondear(st.columnDouble(0));
    }
    double gastosOperativos = 0.0;
    {
        Statement st = db_.prepare(
            "SELECT COALESCE(SUM(monto_usd), 0) FROM MovimientosCaja "
            "WHERE tipo = 'Egreso' AND filamento_id IS NULL "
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
