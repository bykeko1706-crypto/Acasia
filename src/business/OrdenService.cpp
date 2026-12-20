// =============================================================================
//  Acasia - OrdenService.cpp  (Cotizado y Entregado con cobro directo)
// =============================================================================
#include "OrdenService.h"

#include <algorithm>
#include <cmath>
#include <map>

#include "Util.h"

namespace {

const char* const kSelectOrden =
    "SELECT o.id, o.cliente_id, c.nombre, o.descripcion, o.estado, o.fecha_creacion, "
    "COALESCE(o.fecha_entrega_estimada, ''), COALESCE(o.fecha_completada, ''), o.horas_impresion, "
    "o.tarifa_hora_usd, o.margen_porcentaje, o.costo_material_usd, o.costo_maquina_usd, o.costo_extras_usd, "
    "o.costo_total_usd, o.precio_sugerido_usd, o.precio_final_usd, o.inventario_descontado, "
    "o.notas, COALESCE(o.notas_internas, ''), COALESCE(o.maquina_id, 0), COALESCE(mq.nombre, '') "
    "FROM Ordenes o JOIN Clientes c ON c.id = o.cliente_id "
    "LEFT JOIN Maquinas mq ON mq.id = o.maquina_id ";

const char* const kSelectDetalle =
    "SELECT id, orden_id, tipo_linea, descripcion, COALESCE(filamento_id, 0), "
    "COALESCE(material_nombre, ''), gramos_pieza, gramos_purga_soporte, cantidad, costo_unitario_usd, "
    "subtotal_usd, COALESCE(precio_manual_usd, 0) FROM DetalleOrden ";

// Firma canonica de demanda de filamento para decidir si una edicion requiere tocar inventario.
std::map<std::string, double> firmaDemanda(const std::vector<DetalleOrden>& detalles) {
    std::map<std::string, double> mapa;
    for (const DetalleOrden& d : detalles) {
        if (d.tipoLinea != TipoLinea::Filamento) continue;
        const double g = Util::redondear(d.gramosTotales(), 4);
        if (g <= 0.0) continue;
        const std::string clave = std::to_string(d.filamentoId) + "|" +
                                  Util::claveMaterialNormalizada(d.materialNombre);
        mapa[clave] = Util::redondear(mapa[clave] + g, 4);
    }
    return mapa;
}

bool mismaDemanda(const std::vector<DetalleOrden>& a, const std::vector<DetalleOrden>& b) {
    const auto fa = firmaDemanda(a);
    const auto fb = firmaDemanda(b);
    if (fa.size() != fb.size()) return false;
    auto ia = fa.begin();
    auto ib = fb.begin();
    for (; ia != fa.end(); ++ia, ++ib) {
        if (ia->first != ib->first) return false;
        if (std::fabs(ia->second - ib->second) > 1e-4) return false;
    }
    return true;
}

struct DemandaMaterial {
    Id filamentoRefId = 0;
    std::string nombre;
    std::string material;
    std::string marca;
    std::string color;
    double gramos = 0.0;
};

std::string claveDemanda(const Filamento& f) {
    return Util::claveMaterialNormalizada(f.material) + "\n" +
           Util::claveMaterialNormalizada(f.marca) + "\n" +
           Util::claveMaterialNormalizada(f.color);
}

}  // namespace

double OrdenService::calcularSubtotalVentaLinea(const DetalleOrden& d, double horas, double tarifa, double margen,
                                                const std::vector<DetalleOrden>& detalles) {
    if (d.precioManualUnitarioUsd > 0.0) {
        return Util::redondear(d.precioManualUnitarioUsd * d.cantidad);
    }
    const double factorMargen = 1.0 + margen / 100.0;
    if (d.tipoLinea != TipoLinea::Filamento) {
        return Util::redondear(d.subtotalUsd * factorMargen);
    }

    double matAuto = 0.0;
    double gramosAuto = 0.0;
    int cantAuto = 0;
    for (const DetalleOrden& item : detalles) {
        if (item.tipoLinea == TipoLinea::Filamento && item.precioManualUnitarioUsd <= 0.0) {
            matAuto += item.subtotalUsd;
            gramosAuto += item.gramosTotales();
            ++cantAuto;
        }
    }

    const double costoMaquina = Util::redondear(horas * tarifa);
    double maquinaShare = 0.0;
    if (cantAuto > 0) {
        if (matAuto > 0.0) {
            maquinaShare = costoMaquina * (d.subtotalUsd / matAuto);
        } else if (gramosAuto > 0.0) {
            maquinaShare = costoMaquina * (d.gramosTotales() / gramosAuto);
        } else {
            maquinaShare = costoMaquina / static_cast<double>(cantAuto);
        }
    }
    return Util::redondear((d.subtotalUsd + maquinaShare) * factorMargen);
}

Cotizacion OrdenService::calcularCotizacion(double horas, double tarifa, double margen,
                                            const std::vector<DetalleOrden>& detalles) {
    Cotizacion c;
    double material = 0.0;
    double extras = 0.0;
    bool hayPrecioManual = false;
    bool hayFilamento = false;
    for (const DetalleOrden& d : detalles) {
        if (d.precioManualUnitarioUsd > 0.0) hayPrecioManual = true;
        if (d.tipoLinea == TipoLinea::Filamento) {
            hayFilamento = true;
            c.gramosTotales += d.gramosTotales();
            material += d.subtotalUsd;
        } else {
            extras += d.subtotalUsd;
        }
    }
    c.gramosTotales = Util::redondear(c.gramosTotales, 3);
    c.costoMaterialUsd = Util::redondear(material);
    c.costoMaquinaUsd = Util::redondear(horas * tarifa);
    c.costoExtrasUsd = Util::redondear(extras);
    c.costoTotalUsd = Util::redondear(c.costoMaterialUsd + c.costoMaquinaUsd + c.costoExtrasUsd);
    c.margenPorcentaje = margen;
    if (!hayPrecioManual) {
        c.precioSugeridoUsd = Util::redondear(c.costoTotalUsd * (1.0 + margen / 100.0));
    } else {
        double sumaVenta = 0.0;
        for (const DetalleOrden& d : detalles) {
            sumaVenta += calcularSubtotalVentaLinea(d, horas, tarifa, margen, detalles);
        }
        if (!hayFilamento && c.costoMaquinaUsd > 0.0) {
            sumaVenta += Util::redondear(c.costoMaquinaUsd * (1.0 + margen / 100.0));
        }
        c.precioSugeridoUsd = Util::redondear(sumaVenta);
    }
    c.gananciaEstimadaUsd = Util::redondear(c.precioSugeridoUsd - c.costoTotalUsd);
    return c;
}

DetalleOrden OrdenService::crearLineaFilamento(Id filamentoId, const std::string& descripcion, double gramosPieza,
                                               double gramosPurgaSoporte, double cantidad,
                                               double precioManualUnitarioUsd) {
    auto f = inv_.obtenerFilamento(filamentoId);
    if (!f) throw NegocioException("La bobina seleccionada no existe.");
    DetalleOrden d;
    d.tipoLinea = TipoLinea::Filamento;
    d.descripcion = descripcion;
    d.filamentoId = filamentoId;
    d.materialNombre = f->nombreCompleto();
    d.gramosPieza = gramosPieza;
    d.gramosPurgaSoporte = gramosPurgaSoporte;
    d.cantidad = cantidad;
    d.costoUnitarioUsd = f->costoPorGramo;  // Costo real; el margen se aplica en la orden
    d.precioManualUnitarioUsd = precioManualUnitarioUsd;
    normalizarLinea(d, false);
    return d;
}

DetalleOrden OrdenService::crearLineaServicio(const std::string& descripcion, double costoUnitarioUsd,
                                              double cantidad, double precioManualUnitarioUsd) {
    DetalleOrden d;
    d.tipoLinea = TipoLinea::Servicio;
    d.descripcion = Util::recortar(descripcion);
    if (d.descripcion.empty()) throw NegocioException("Describe el servicio extra (ej. lijado y pintura).");
    if (!Util::esFinito(cantidad) || cantidad <= 0) {
        throw NegocioException("La cantidad de cada línea debe ser mayor que cero.");
    }
    if (!Util::esFinito(costoUnitarioUsd) || costoUnitarioUsd < 0) {
        throw NegocioException("El costo del servicio no puede ser negativo.");
    }
    if (!Util::esFinito(precioManualUnitarioUsd) || precioManualUnitarioUsd < 0) {
        throw NegocioException("El precio unitario no puede ser negativo.");
    }
    d.cantidad = cantidad;
    d.costoUnitarioUsd = costoUnitarioUsd;
    d.precioManualUnitarioUsd = Util::redondear(precioManualUnitarioUsd, 4);
    d.subtotalUsd = Util::redondear(cantidad * costoUnitarioUsd, 4);
    return d;
}

void OrdenService::normalizarLinea(DetalleOrden& d, bool verificarExistencia) {
    d.descripcion = Util::recortar(d.descripcion);
    if (!Util::esFinito(d.cantidad) || d.cantidad <= 0) {
        throw NegocioException("La cantidad de cada línea debe ser mayor que cero.");
    }
    if (!Util::esFinito(d.precioManualUnitarioUsd) || d.precioManualUnitarioUsd < 0) {
        throw NegocioException("El precio unitario no puede ser negativo.");
    }
    if (!Util::esFinito(d.costoUnitarioUsd)) {
        throw NegocioException("El costo unitario no es un número válido.");
    }
    d.precioManualUnitarioUsd = Util::redondear(d.precioManualUnitarioUsd, 4);

    if (d.tipoLinea == TipoLinea::Filamento) {
        if (!Util::esFinito(d.gramosPieza) || !Util::esFinito(d.gramosPurgaSoporte) ||
            d.gramosPieza < 0 || d.gramosPurgaSoporte < 0) {
            throw NegocioException("Los gramos no pueden ser negativos.");
        }
        if (d.gramosTotales() <= 0) throw NegocioException("Indica los gramos de la pieza.");
        if (d.filamentoId <= 0 && (verificarExistencia || Util::vacio(d.materialNombre))) {
            throw NegocioException("Selecciona la bobina de filamento de la línea.");
        }
        if (verificarExistencia || d.costoUnitarioUsd < 0 || Util::vacio(d.materialNombre)) {
            if (d.filamentoId <= 0) {
                throw NegocioException("Selecciona la bobina de filamento de la línea.");
            }
            auto f = inv_.obtenerFilamento(d.filamentoId);
            if (!f) throw NegocioException("La bobina seleccionada ya no existe.");
            if (d.costoUnitarioUsd < 0) d.costoUnitarioUsd = f->costoPorGramo;
            if (Util::vacio(d.materialNombre)) d.materialNombre = f->nombreCompleto();
        }
        d.subtotalUsd = Util::redondear(d.gramosTotales() * d.costoUnitarioUsd, 4);
    } else if (d.tipoLinea == TipoLinea::Servicio) {
        if (d.descripcion.empty()) throw NegocioException("Describe el servicio extra (ej. lijado y pintura).");
        if (d.costoUnitarioUsd < 0) throw NegocioException("Indica el costo del servicio.");
        d.filamentoId = 0;
        d.materialNombre.clear();
        d.gramosPieza = 0;
        d.gramosPurgaSoporte = 0;
        d.subtotalUsd = Util::redondear(d.cantidad * d.costoUnitarioUsd, 4);
    } else {
        throw NegocioException("Tipo de línea desconocido: " + d.tipoLinea);
    }
}

Orden OrdenService::leerOrden(Statement& st) {
    Orden o;
    o.id = st.columnInt64(0);
    o.clienteId = st.columnInt64(1);
    o.clienteNombre = st.columnText(2);
    o.descripcion = st.columnText(3);
    o.estado = st.columnText(4);
    o.fechaCreacion = st.columnText(5);
    o.fechaEntregaEstimada = st.columnText(6);
    o.fechaCompletada = st.columnText(7);
    o.horasImpresion = st.columnDouble(8);
    o.tarifaHoraUsd = st.columnDouble(9);
    o.margenPorcentaje = st.columnDouble(10);
    o.costoMaterialUsd = st.columnDouble(11);
    o.costoMaquinaUsd = st.columnDouble(12);
    o.costoExtrasUsd = st.columnDouble(13);
    o.costoTotalUsd = st.columnDouble(14);
    o.precioSugeridoUsd = st.columnDouble(15);
    o.precioFinalUsd = st.columnDouble(16);
    o.inventarioDescontado = st.columnInt(17) != 0;
    o.notas = st.columnText(18);
    o.notasInternas = st.columnText(19);
    o.maquinaId = st.columnInt64(20);
    o.maquinaNombre = st.columnText(21);
    return o;
}

DetalleOrden OrdenService::leerDetalle(Statement& st) {
    DetalleOrden d;
    d.id = st.columnInt64(0);
    d.ordenId = st.columnInt64(1);
    d.tipoLinea = st.columnText(2);
    d.descripcion = st.columnText(3);
    d.filamentoId = st.columnInt64(4);
    d.materialNombre = st.columnText(5);
    d.gramosPieza = st.columnDouble(6);
    d.gramosPurgaSoporte = st.columnDouble(7);
    d.cantidad = st.columnDouble(8);
    d.costoUnitarioUsd = st.columnDouble(9);
    d.subtotalUsd = st.columnDouble(10);
    d.precioManualUnitarioUsd = st.columnDouble(11);
    return d;
}

std::optional<Orden> OrdenService::obtener(Id id) {
    Statement st = db_.prepare(std::string(kSelectOrden) + "WHERE o.id = ?1;");
    st.bindInt64(1, id);
    if (!st.step()) return std::nullopt;
    return leerOrden(st);
}

std::optional<MovimientoCaja> OrdenService::obtenerCobroOrden(Id ordenId) {
    return caja_.obtenerPorOrden(ordenId);
}

std::vector<DetalleOrden> OrdenService::obtenerDetalles(Id ordenId) {
    Statement st = db_.prepare(std::string(kSelectDetalle) + "WHERE orden_id = ?1 ORDER BY id;");
    st.bindInt64(1, ordenId);
    std::vector<DetalleOrden> lista;
    while (st.step()) lista.push_back(leerDetalle(st));
    return lista;
}

std::vector<Orden> OrdenService::listar(const std::string& estado, Id clienteId,
                                        const std::string& filtro, Id maquinaId) {
    Statement st = db_.prepare(
        std::string(kSelectOrden) +
        "WHERE (?1 = '' OR o.estado = ?1) AND (?2 = 0 OR o.cliente_id = ?2) "
        "AND (?5 = 0 OR o.maquina_id = ?5) "
        "AND (?3 = '' OR o.descripcion LIKE ?4 ESCAPE '\\' OR c.nombre LIKE ?4 ESCAPE '\\') "
        "ORDER BY o.id DESC;");
    st.bindText(1, estado).bindInt64(2, clienteId);
    st.bindText(3, Util::recortar(filtro)).bindText(4, Util::patronLike(filtro));
    st.bindInt64(5, maquinaId);
    std::vector<Orden> lista;
    while (st.step()) lista.push_back(leerOrden(st));
    return lista;
}

void OrdenService::validarCabecera(Orden& o, Id maquinaInactivaPermitida, Id clienteInactivoPermitido) {
    o.descripcion = Util::recortar(o.descripcion);
    o.notas = Util::recortar(o.notas);
    o.notasInternas = Util::recortar(o.notasInternas);
    o.fechaEntregaEstimada = Util::recortar(o.fechaEntregaEstimada);
    if (o.descripcion.empty()) throw NegocioException("Describe el trabajo (ej. Soporte de monitor, 3 piezas).");
    if (!Util::esFinito(o.horasImpresion) || o.horasImpresion < 0) {
        throw NegocioException("Las horas de impresión no pueden ser negativas.");
    }
    if (!Util::esFinito(o.precioFinalUsd) || o.precioFinalUsd < 0) {
        throw NegocioException("El precio final no puede ser negativo.");
    }
    if (!Util::esFinito(o.tarifaHoraUsd) || !Util::esFinito(o.margenPorcentaje)) {
        throw NegocioException("La tarifa por hora y el margen deben ser números válidos.");
    }

    Statement st = db_.prepare("SELECT nombre, activo FROM Clientes WHERE id = ?1;");
    st.bindInt64(1, o.clienteId);
    if (!st.step()) throw NegocioException("Selecciona un cliente válido.");
    o.clienteNombre = st.columnText(0);
    if (st.columnInt(1) == 0 && o.clienteId != clienteInactivoPermitido) {
        throw NegocioException("El cliente está inactivo. Reactívalo para crearle órdenes.");
    }

    // Maquina (opcional). Una maquina desactivada solo se conserva en ordenes que ya la tenian.
    double tarifaMaquina = -1.0;
    if (o.maquinaId < 0) o.maquinaId = 0;
    o.maquinaNombre.clear();
    if (o.maquinaId > 0) {
        Statement sm = db_.prepare("SELECT nombre, activo, tarifa_hora_usd FROM Maquinas WHERE id = ?1;");
        sm.bindInt64(1, o.maquinaId);
        if (!sm.step()) throw NegocioException("La máquina seleccionada ya no existe. Elige otra máquina.");
        o.maquinaNombre = sm.columnText(0);
        if (sm.columnInt(1) == 0 && o.maquinaId != maquinaInactivaPermitida) {
            throw NegocioException("La máquina \"" + o.maquinaNombre + "\" está desactivada. Reactívala o elige otra.");
        }
        tarifaMaquina = sm.columnDouble(2);
    }

    Configuracion cfg = cfg_.cargar();
    if (o.tarifaHoraUsd < 0) o.tarifaHoraUsd = tarifaMaquina >= 0 ? tarifaMaquina : cfg.tarifaHoraMaquinaUsd;
    if (o.margenPorcentaje < 0) o.margenPorcentaje = cfg.margenDefectoPct;
    if (!o.fechaEntregaEstimada.empty() && !Util::fechaValida(db_, o.fechaEntregaEstimada)) {
        throw NegocioException("La fecha de entrega estimada no es válida (usa AAAA-MM-DD).");
    }
}

void OrdenService::insertarDetalles(Id ordenId, std::vector<DetalleOrden>& detalles) {
    Statement st = db_.prepare(
        "INSERT INTO DetalleOrden (orden_id, tipo_linea, descripcion, filamento_id, material_nombre, "
        "gramos_pieza, gramos_purga_soporte, cantidad, costo_unitario_usd, subtotal_usd, precio_manual_usd) "
        "VALUES (?1, ?2, ?3, ?4, ?5, ?6, ?7, ?8, ?9, ?10, ?11);");
    for (DetalleOrden& d : detalles) {
        st.bindInt64(1, ordenId).bindText(2, d.tipoLinea).bindText(3, d.descripcion);
        Util::bindId(st, 4, d.filamentoId);
        st.bindText(5, d.materialNombre)
            .bindDouble(6, d.gramosPieza).bindDouble(7, d.gramosPurgaSoporte).bindDouble(8, d.cantidad);
        st.bindDouble(9, d.costoUnitarioUsd).bindDouble(10, d.subtotalUsd).bindDouble(11, d.precioManualUnitarioUsd);
        st.execute();
        d.id = db_.lastInsertId();
        d.ordenId = ordenId;
        st.reset();
    }
}

void OrdenService::registrarIngresoOrden(const Orden& o) {
    const double cobro = Util::redondear(o.precioEfectivoUsd());
    if (cobro <= 0) {
        throw NegocioException("El monto a cobrar de la orden debe ser mayor que cero para marcarla como Entregada.");
    }
    MovimientoCaja m;
    m.tipo = TipoMovimiento::Ingreso;
    m.categoria = "Orden entregada";
    m.concepto = "Orden #" + std::to_string(o.id) + " - " + o.descripcion + " (" + o.clienteNombre + ")";
    m.montoUsd = cobro;
    m.ordenId = o.id;
    m.monedaPago = MonedaPago::Local;
    caja_.registrar(m);
}

std::vector<std::string> OrdenService::crearOrden(Orden& o, std::vector<DetalleOrden>& detalles) {
    std::vector<std::string> avisos;
    Transaction tx(db_);
    try {
        if (o.estado.empty()) o.estado = EstadoOrden::Cotizado;
        if (o.estado != EstadoOrden::Cotizado && o.estado != EstadoOrden::Entregado) {
            throw NegocioException("El estado de la orden debe ser Cotizado o Entregado.");
        }
        validarCabecera(o);
        for (DetalleOrden& d : detalles) normalizarLinea(d, true);
        Cotizacion c = calcularCotizacion(o.horasImpresion, o.tarifaHoraUsd, o.margenPorcentaje, detalles);

        o.costoMaterialUsd = c.costoMaterialUsd;
        o.costoMaquinaUsd = c.costoMaquinaUsd;
        o.costoExtrasUsd = c.costoExtrasUsd;
        o.costoTotalUsd = c.costoTotalUsd;
        o.precioSugeridoUsd = c.precioSugeridoUsd;
        o.precioFinalUsd = Util::redondear(o.precioFinalUsd);

        const bool entregarYa = (o.estado == EstadoOrden::Entregado);
        if (entregarYa) {
            std::vector<std::string> faltantes = calcularFaltantes(detalles);
            if (!faltantes.empty()) {
                std::string msg = "No hay filamento suficiente para entregar la orden:";
                for (const std::string& f : faltantes) msg += "\n- " + f;
                throw NegocioException(msg);
            }
        }

        {
            Statement st = db_.prepare(
                "INSERT INTO Ordenes (cliente_id, descripcion, estado, fecha_entrega_estimada, fecha_completada, "
                "horas_impresion, tarifa_hora_usd, margen_porcentaje, costo_material_usd, costo_maquina_usd, "
                "costo_extras_usd, costo_total_usd, precio_sugerido_usd, precio_final_usd, inventario_descontado, "
                "notas, notas_internas, maquina_id) "
                "VALUES (?1, ?2, ?3, NULLIF(?4, ''), CASE WHEN ?3 = 'Entregado' THEN datetime('now','localtime') ELSE NULL END, "
                "?5, ?6, ?7, ?8, ?9, ?10, ?11, ?12, ?13, ?14, ?15, ?16, ?17);");
            st.bindInt64(1, o.clienteId).bindText(2, o.descripcion).bindText(3, o.estado);
            st.bindText(4, o.fechaEntregaEstimada).bindDouble(5, o.horasImpresion);
            st.bindDouble(6, o.tarifaHoraUsd).bindDouble(7, o.margenPorcentaje);
            st.bindDouble(8, o.costoMaterialUsd).bindDouble(9, o.costoMaquinaUsd).bindDouble(10, o.costoExtrasUsd);
            st.bindDouble(11, o.costoTotalUsd).bindDouble(12, o.precioSugeridoUsd);
            st.bindDouble(13, o.precioFinalUsd).bindInt(14, entregarYa ? 1 : 0)
                .bindText(15, o.notas).bindText(16, o.notasInternas);
            Util::bindId(st, 17, o.maquinaId);
            st.execute();
        }
        o.id = db_.lastInsertId();
        insertarDetalles(o.id, detalles);

        if (entregarYa) {
            descontarInventario(o.id, detalles, avisos);
            registrarIngresoOrden(o);
            o.inventarioDescontado = true;
        } else {
            o.inventarioDescontado = false;
        }

        tx.commit();
        return avisos;
    } catch (...) {
        o.id = 0;
        o.inventarioDescontado = false;
        for (DetalleOrden& d : detalles) {
            d.id = 0;
            d.ordenId = 0;
        }
        throw;
    }
}

std::vector<std::string> OrdenService::actualizarOrden(Orden& o, std::vector<DetalleOrden>& detalles) {
    std::vector<std::string> avisos;
    Transaction tx(db_);
    auto actual = obtener(o.id);
    if (!actual) throw NegocioException("La orden no existe.");
    const std::vector<DetalleOrden> detallesActuales = obtenerDetalles(o.id);

    validarCabecera(o, actual->maquinaId, actual->clienteId);

    const bool cambioInventario = actual->inventarioDescontado && !mismaDemanda(detallesActuales, detalles);
    for (DetalleOrden& d : detalles) {
        // Si es una orden ya entregada y la linea conserva una bobina historica eliminada sin cambios de demanda,
        // permitir guardar notas/precio/maquina/cliente sin exigir que la bobina siga existiendo.
        const bool permitirHistoricaNull =
            actual->inventarioDescontado && !cambioInventario &&
            d.tipoLinea == TipoLinea::Filamento && d.filamentoId <= 0 && !Util::vacio(d.materialNombre);
        normalizarLinea(d, !permitirHistoricaNull);
    }
    Cotizacion c = calcularCotizacion(o.horasImpresion, o.tarifaHoraUsd, o.margenPorcentaje, detalles);

    if (cambioInventario) {
        devolverInventario(o.id);
        std::vector<std::string> faltantes = calcularFaltantes(detalles);
        if (!faltantes.empty()) {
            std::string msg = "No hay filamento suficiente para actualizar la orden entregada:";
            for (const std::string& f : faltantes) msg += "\n- " + f;
            throw NegocioException(msg);
        }
        descontarInventario(o.id, detalles, avisos);
    }
    {
        Statement st = db_.prepare(
            "UPDATE Ordenes SET cliente_id = ?1, descripcion = ?2, fecha_entrega_estimada = NULLIF(?3, ''), "
            "horas_impresion = ?4, tarifa_hora_usd = ?5, margen_porcentaje = ?6, costo_material_usd = ?7, "
            "costo_maquina_usd = ?8, costo_extras_usd = ?9, costo_total_usd = ?10, precio_sugerido_usd = ?11, "
            "precio_final_usd = ?12, notas = ?13, notas_internas = ?14, maquina_id = ?16 WHERE id = ?15;");
        st.bindInt64(1, o.clienteId).bindText(2, o.descripcion).bindText(3, o.fechaEntregaEstimada);
        st.bindDouble(4, o.horasImpresion).bindDouble(5, o.tarifaHoraUsd).bindDouble(6, o.margenPorcentaje);
        st.bindDouble(7, c.costoMaterialUsd).bindDouble(8, c.costoMaquinaUsd).bindDouble(9, c.costoExtrasUsd);
        st.bindDouble(10, c.costoTotalUsd).bindDouble(11, c.precioSugeridoUsd);
        st.bindDouble(12, Util::redondear(o.precioFinalUsd))
            .bindText(13, o.notas).bindText(14, o.notasInternas).bindInt64(15, o.id);
        Util::bindId(st, 16, o.maquinaId);
        st.execute();
    }
    {
        Statement st = db_.prepare("DELETE FROM DetalleOrden WHERE orden_id = ?1;");
        st.bindInt64(1, o.id);
        st.execute();
    }
    insertarDetalles(o.id, detalles);

    o.estado = actual->estado;
    o.inventarioDescontado = actual->inventarioDescontado;
    o.costoMaterialUsd = c.costoMaterialUsd;
    o.costoMaquinaUsd = c.costoMaquinaUsd;
    o.costoExtrasUsd = c.costoExtrasUsd;
    o.costoTotalUsd = c.costoTotalUsd;
    o.precioSugeridoUsd = c.precioSugeridoUsd;
    o.precioFinalUsd = Util::redondear(o.precioFinalUsd);

    if (actual->estado == EstadoOrden::Entregado) {
        const double cobro = Util::redondear(o.precioEfectivoUsd());
        if (cobro > 0.0) {
            const std::string concepto = "Orden #" + std::to_string(o.id) + " - " + o.descripcion + " (" + o.clienteNombre + ")";
            Statement stCaja = db_.prepare(
                "UPDATE MovimientosCaja SET concepto = ?1, monto_usd = ?2, monto_local = ROUND(?2 * tasa_cambio, 2) "
                "WHERE orden_id = ?3 AND tipo = 'Ingreso';");
            stCaja.bindText(1, concepto).bindDouble(2, cobro).bindInt64(3, o.id);
            stCaja.execute();
            if (db_.changes() == 0) {
                registrarIngresoOrden(o);
            }
        } else {
            Statement stDel = db_.prepare("DELETE FROM MovimientosCaja WHERE orden_id = ?1 AND tipo = 'Ingreso';");
            stDel.bindInt64(1, o.id);
            stDel.execute();
        }
    }

    tx.commit();
    return avisos;
}

void OrdenService::eliminar(Id ordenId) {
    Transaction tx(db_);
    auto o = obtener(ordenId);
    if (!o) throw NegocioException("La orden no existe.");
    if (o->inventarioDescontado) {
        devolverInventario(ordenId);
    }
    Statement st = db_.prepare("DELETE FROM Ordenes WHERE id = ?1;");
    st.bindInt64(1, ordenId);
    st.execute();
    tx.commit();
}

std::vector<ConsumoBobina> OrdenService::obtenerConsumos(Id ordenId) {
    Statement st = db_.prepare(
        "SELECT c.id, c.orden_id, COALESCE(c.filamento_id, 0), c.gramos_usados, c.costo_total_usd, c.fecha, "
        "CASE WHEN TRIM(COALESCE(c.material_nombre,'')) <> '' THEN c.material_nombre ELSE "
        "TRIM(COALESCE(f.material,'') || CASE WHEN COALESCE(f.color,'') <> '' THEN ' ' || f.color ELSE '' END "
        "|| CASE WHEN COALESCE(f.marca,'') <> '' THEN ' (' || f.marca || ')' ELSE '' END) END "
        "FROM ConsumoFilamentoOrden c "
        "LEFT JOIN InventarioFilamentos f ON f.id = c.filamento_id "
        "WHERE c.orden_id = ?1 ORDER BY c.id;");
    st.bindInt64(1, ordenId);
    std::vector<ConsumoBobina> lista;
    while (st.step()) {
        ConsumoBobina cb;
        cb.id = st.columnInt64(0);
        cb.ordenId = st.columnInt64(1);
        cb.filamentoId = st.columnInt64(2);
        cb.gramosUsados = st.columnDouble(3);
        cb.costoTotalUsd = st.columnDouble(4);
        cb.fecha = st.columnText(5);
        cb.nombreBobina = st.columnText(6);
        lista.push_back(cb);
    }
    return lista;
}

void OrdenService::devolverInventario(Id ordenId) {
    std::map<Id, double> gramos;
    bool desdeHistorial = false;
    {
        Statement stCnt = db_.prepare("SELECT COUNT(*) FROM ConsumoFilamentoOrden WHERE orden_id = ?1;");
        stCnt.bindInt64(1, ordenId);
        if (stCnt.step() && stCnt.columnInt(0) > 0) desdeHistorial = true;
    }
    if (desdeHistorial) {
        Statement st = db_.prepare(
            "SELECT filamento_id, SUM(gramos_usados) FROM ConsumoFilamentoOrden "
            "WHERE orden_id = ?1 AND filamento_id IS NOT NULL GROUP BY filamento_id;");
        st.bindInt64(1, ordenId);
        while (st.step()) {
            const Id fid = st.columnInt64(0);
            const double g = st.columnDouble(1);
            if (fid > 0 && g > 0.0) gramos[fid] += g;
        }
    } else {
        const std::vector<DetalleOrden> detalles = obtenerDetalles(ordenId);
        for (const DetalleOrden& d : detalles) {
            if (d.tipoLinea == TipoLinea::Filamento && d.filamentoId > 0 && d.gramosTotales() > 0.0) {
                gramos[d.filamentoId] += d.gramosTotales();
            }
        }
    }

    for (const auto& par : gramos) {
        Statement st = db_.prepare(
            "UPDATE InventarioFilamentos "
            "SET peso_actual_g = MIN(peso_inicial_g * 1.05, ROUND(peso_actual_g + ?1, 4)) "
            "WHERE id = ?2;");
        st.bindDouble(1, par.second).bindInt64(2, par.first);
        st.execute();
    }

    if (desdeHistorial) {
        Statement stDel = db_.prepare("DELETE FROM ConsumoFilamentoOrden WHERE orden_id = ?1;");
        stDel.bindInt64(1, ordenId);
        stDel.execute();
    }
}

std::vector<std::string> OrdenService::calcularFaltantes(const std::vector<DetalleOrden>& detalles) {
    std::vector<std::string> faltantes;
    std::map<std::string, DemandaMaterial> grupos;

    for (const DetalleOrden& d : detalles) {
        if (d.tipoLinea != TipoLinea::Filamento) continue;
        const double req = d.gramosTotales();
        if (req <= 0.0) continue;

        auto f = inv_.obtenerFilamento(d.filamentoId);
        if (!f) {
            const std::string etq = d.materialNombre.empty()
                                        ? ("La bobina #" + std::to_string(d.filamentoId) + " ya no existe.")
                                        : ("El material " + d.materialNombre + " no tiene bobinas activas en el inventario.");
            faltantes.push_back(etq);
            continue;
        }
        const std::string clave = claveDemanda(*f);
        auto it = grupos.find(clave);
        if (it == grupos.end()) {
            DemandaMaterial dm;
            dm.filamentoRefId = f->id;
            dm.nombre = f->nombreCompleto();
            dm.material = f->material;
            dm.marca = f->marca;
            dm.color = f->color;
            dm.gramos = req;
            grupos.emplace(clave, dm);
        } else {
            it->second.gramos += req;
        }
    }

    for (const auto& par : grupos) {
        const DemandaMaterial& dm = par.second;
        const double disponible = inv_.stockTotalCoincidente(dm.material, dm.marca, dm.color);
        if (disponible + 1e-9 < dm.gramos) {
            faltantes.push_back("Filamento " + dm.nombre + ": disponible combinado " + Util::formato(disponible, 1) +
                                " g, requerido " + Util::formato(dm.gramos, 1) + " g.");
        }
    }
    return faltantes;
}

std::vector<std::string> OrdenService::verificarDisponibilidad(Id ordenId) {
    auto o = obtener(ordenId);
    if (!o) throw NegocioException("La orden no existe.");
    if (o->inventarioDescontado) return {};
    return calcularFaltantes(obtenerDetalles(ordenId));
}

void OrdenService::descontarInventario(Id ordenId, const std::vector<DetalleOrden>& detalles,
                                       std::vector<std::string>& avisos) {
    const std::vector<std::string> faltantes = calcularFaltantes(detalles);
    if (!faltantes.empty()) {
        std::string msg = "No hay filamento suficiente en las bobinas coincidentes:";
        for (const std::string& f : faltantes) msg += "\n- " + f;
        throw NegocioException(msg);
    }

    std::map<std::string, DemandaMaterial> grupos;
    for (const DetalleOrden& d : detalles) {
        if (d.tipoLinea != TipoLinea::Filamento) continue;
        const double req = d.gramosTotales();
        if (req <= 0.0) continue;
        auto f = inv_.obtenerFilamento(d.filamentoId);
        if (!f) throw NegocioException("La bobina #" + std::to_string(d.filamentoId) + " ya no existe.");

        const std::string clave = claveDemanda(*f);
        auto it = grupos.find(clave);
        if (it == grupos.end()) {
            DemandaMaterial dm;
            dm.filamentoRefId = f->id;
            dm.nombre = f->nombreCompleto();
            dm.material = f->material;
            dm.marca = f->marca;
            dm.color = f->color;
            dm.gramos = req;
            grupos.emplace(clave, dm);
        } else {
            it->second.gramos += req;
        }
    }

    for (const auto& par : grupos) {
        const DemandaMaterial& dm = par.second;
        const std::vector<ConsumoBobina> usados = inv_.consumirEnCascada(dm.filamentoRefId, dm.gramos);
        for (const ConsumoBobina& c : usados) {
            Statement st = db_.prepare(
                "INSERT INTO ConsumoFilamentoOrden (orden_id, filamento_id, material_nombre, gramos_usados, costo_total_usd) "
                "VALUES (?1, ?2, ?3, ?4, ?5);");
            st.bindInt64(1, ordenId).bindInt64(2, c.filamentoId).bindText(3, c.nombreBobina)
                .bindDouble(4, c.gramosUsados).bindDouble(5, c.costoTotalUsd);
            st.execute();
        }

        const std::vector<Filamento> activasMat = inv_.listarCoincidentes(dm.material, dm.marca, dm.color, true, false);
        double restanteMat = 0.0;
        double umbralMat = activasMat.empty() ? cfg_.cargar().umbralCriticoG : 0.0;
        for (const Filamento& b : activasMat) {
            restanteMat += b.pesoActualG;
            umbralMat = std::max(umbralMat, b.umbralCriticoG);
        }

        if (umbralMat > 0.0) {
            if (restanteMat <= 1e-6) {
                avisos.push_back("El material " + dm.nombre + " se agotó por completo en el inventario.");
            } else if (restanteMat < umbralMat) {
                avisos.push_back("El material " + dm.nombre + " quedó en nivel crítico: " +
                                 Util::formato(restanteMat, 1) + " g totales (umbral " +
                                 Util::formato(umbralMat, 0) + " g).");
            }
        }
    }
}

std::vector<std::string> OrdenService::entregarOrden(Id ordenId) {
    std::vector<std::string> avisos;
    Transaction tx(db_);

    auto o = obtener(ordenId);
    if (!o) throw NegocioException("La orden no existe.");
    if (o->estado == EstadoOrden::Entregado || o->inventarioDescontado) {
        tx.commit();
        return avisos;
    }

    const std::vector<DetalleOrden> detalles = obtenerDetalles(ordenId);
    descontarInventario(ordenId, detalles, avisos);
    registrarIngresoOrden(*o);

    {
        Statement st = db_.prepare(
            "UPDATE Ordenes SET estado = 'Entregado', inventario_descontado = 1, "
            "fecha_completada = datetime('now','localtime') WHERE id = ?1;");
        st.bindInt64(1, ordenId);
        st.execute();
    }

    tx.commit();
    return avisos;
}

void OrdenService::revertirACotizado(Id ordenId) {
    Transaction tx(db_);
    auto o = obtener(ordenId);
    if (!o) throw NegocioException("La orden no existe.");
    if (o->estado != EstadoOrden::Entregado) {
        tx.commit();
        return;
    }

    if (o->inventarioDescontado) {
        devolverInventario(ordenId);
    }
    // Si alguna linea quedo con filamento_id NULL (bobina historica eliminada), intentar
    // re-enlazarla con una bobina activa equivalente por material_nombre para facilitar re-entrega.
    {
        const std::vector<DetalleOrden> dets = obtenerDetalles(ordenId);
        std::vector<Filamento> activas;
        bool cargadas = false;
        for (const DetalleOrden& d : dets) {
            if (d.tipoLinea != TipoLinea::Filamento || d.filamentoId > 0 || Util::vacio(d.materialNombre)) continue;
            if (!cargadas) {
                activas = inv_.listarFilamentos("", true, false);
                cargadas = true;
            }
            const std::string claveBuscada = Util::claveMaterialNormalizada(d.materialNombre);
            Id mejorId = 0;
            double mejorPeso = -1.0;
            for (const Filamento& f : activas) {
                if (Util::claveMaterialNormalizada(f.nombreCompleto()) == claveBuscada && f.pesoActualG > mejorPeso) {
                    mejorPeso = f.pesoActualG;
                    mejorId = f.id;
                }
            }
            if (mejorId > 0) {
                Statement stUp = db_.prepare("UPDATE DetalleOrden SET filamento_id = ?1 WHERE id = ?2;");
                stUp.bindInt64(1, mejorId).bindInt64(2, d.id);
                stUp.execute();
            }
        }
    }
    {
        Statement stCaja = db_.prepare("DELETE FROM MovimientosCaja WHERE orden_id = ?1 AND tipo = 'Ingreso';");
        stCaja.bindInt64(1, ordenId);
        stCaja.execute();
    }
    {
        Statement stOrd = db_.prepare(
            "UPDATE Ordenes SET estado = 'Cotizado', inventario_descontado = 0, fecha_completada = NULL "
            "WHERE id = ?1;");
        stOrd.bindInt64(1, ordenId);
        stOrd.execute();
    }
    tx.commit();
}
