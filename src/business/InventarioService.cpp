// =============================================================================
//  Pixel Studio - InventarioService.cpp  (Solo Bobinas de Filamento)
// =============================================================================
#include "InventarioService.h"

#include <algorithm>
#include <map>
#include <set>

#include "Util.h"

namespace {

const char* const kColumnasFilamento =
    "id, material, marca, color, peso_inicial_g, peso_actual_g, costo_por_gramo, precio_venta_gramo, "
    "umbral_critico_g, fecha_compra, notas, activo";

}  // namespace

Filamento InventarioService::leerFilamento(Statement& st) {
    Filamento f;
    f.id = st.columnInt64(0);
    f.material = st.columnText(1);
    f.marca = st.columnText(2);
    f.color = st.columnText(3);
    f.pesoInicialG = st.columnDouble(4);
    f.pesoActualG = st.columnDouble(5);
    f.costoPorGramo = st.columnDouble(6);
    f.precioVentaGramo = st.columnDouble(7);
    f.umbralCriticoG = st.columnDouble(8);
    f.fechaCompra = st.columnText(9);
    f.notas = st.columnText(10);
    f.activo = st.columnInt(11) != 0;
    return f;
}

void InventarioService::validarFilamento(Filamento& f) {
    f.material = Util::recortar(f.material);
    f.marca = Util::recortar(f.marca);
    f.color = Util::recortar(f.color);
    if (f.material.empty()) throw NegocioException("Indica el material de la bobina (PLA, PETG, TPU...).");
    if (f.pesoInicialG <= 0) throw NegocioException("El peso inicial debe ser mayor que cero.");
    if (f.pesoActualG < 0) f.pesoActualG = f.pesoInicialG;
    if (f.pesoActualG > f.pesoInicialG * 1.05) {
        throw NegocioException("El peso actual no puede superar el peso inicial de la bobina.");
    }
    if (f.costoPorGramo < 0) throw NegocioException("El costo de compra por gramo no puede ser negativo.");
    if (f.precioVentaGramo < 0) {
        f.precioVentaGramo = Util::redondear(f.costoPorGramo * 1.60, 4);  // +60% por defecto
    }
    if (f.umbralCriticoG < 0) f.umbralCriticoG = cfg_.cargar().umbralCriticoG;
}

Id InventarioService::crearFilamento(Filamento& f, bool registrarCompraEnCaja) {
    validarFilamento(f);
    Transaction tx(db_);
    {
        Statement st = db_.prepare(
            "INSERT INTO InventarioFilamentos (material, marca, color, peso_inicial_g, peso_actual_g, "
            "costo_por_gramo, precio_venta_gramo, umbral_critico_g, fecha_compra, notas, activo) "
            "VALUES (?1, ?2, ?3, ?4, ?5, ?6, ?7, ?8, COALESCE(NULLIF(?9,''), date('now','localtime')), ?10, ?11);");
        st.bindText(1, f.material).bindText(2, f.marca).bindText(3, f.color);
        st.bindDouble(4, f.pesoInicialG).bindDouble(5, f.pesoActualG);
        st.bindDouble(6, f.costoPorGramo).bindDouble(7, f.precioVentaGramo);
        st.bindDouble(8, f.umbralCriticoG).bindText(9, f.fechaCompra).bindText(10, f.notas);
        st.bindInt(11, f.activo ? 1 : 0);
        st.execute();
    }
    f.id = db_.lastInsertId();

    double costoCompra = Util::redondear(f.pesoInicialG * f.costoPorGramo);
    if (registrarCompraEnCaja && costoCompra > 0) {
        MovimientoCaja m;
        m.tipo = TipoMovimiento::Egreso;
        m.categoria = "Compra filamento";
        m.concepto = "Bobina " + f.nombreCompleto() + " (" + Util::formato(f.pesoInicialG, 0) + " g)";
        m.montoUsd = costoCompra;
        m.filamentoId = f.id;
        m.fecha = f.fechaCompra;
        caja_.registrar(m);
    }
    tx.commit();
    return f.id;
}

void InventarioService::actualizarFilamento(const Filamento& datos) {
    Filamento f = datos;
    validarFilamento(f);
    Statement st = db_.prepare(
        "UPDATE InventarioFilamentos SET material = ?1, marca = ?2, color = ?3, peso_inicial_g = ?4, "
        "peso_actual_g = ?5, costo_por_gramo = ?6, precio_venta_gramo = ?7, umbral_critico_g = ?8, "
        "fecha_compra = COALESCE(NULLIF(?9,''), fecha_compra), notas = ?10, activo = ?11 WHERE id = ?12;");
    st.bindText(1, f.material).bindText(2, f.marca).bindText(3, f.color);
    st.bindDouble(4, f.pesoInicialG).bindDouble(5, f.pesoActualG);
    st.bindDouble(6, f.costoPorGramo).bindDouble(7, f.precioVentaGramo);
    st.bindDouble(8, f.umbralCriticoG).bindText(9, f.fechaCompra).bindText(10, f.notas);
    st.bindInt(11, f.activo ? 1 : 0).bindInt64(12, f.id);
    st.execute();
    if (db_.changes() == 0) throw NegocioException("La bobina no existe.");
}

std::optional<Filamento> InventarioService::obtenerFilamento(Id id) {
    Statement st = db_.prepare(std::string("SELECT ") + kColumnasFilamento +
                               " FROM InventarioFilamentos WHERE id = ?1;");
    st.bindInt64(1, id);
    if (!st.step()) return std::nullopt;
    return leerFilamento(st);
}

std::vector<Filamento> InventarioService::listarFilamentos(const std::string& filtro, bool soloActivos,
                                                           bool soloCriticos) {
    Statement st = db_.prepare(
        std::string("SELECT ") + kColumnasFilamento + " FROM InventarioFilamentos "
        "WHERE (?1 = 0 OR activo = 1) "
        "AND (?2 = '' OR material LIKE ?3 ESCAPE '\\' OR marca LIKE ?3 ESCAPE '\\' OR color LIKE ?3 ESCAPE '\\') "
        "ORDER BY material COLLATE NOCASE, marca COLLATE NOCASE, color COLLATE NOCASE, id;");
    st.bindInt(1, soloActivos ? 1 : 0);
    st.bindText(2, Util::recortar(filtro)).bindText(3, Util::patronLike(filtro));
    std::vector<Filamento> lista;
    while (st.step()) lista.push_back(leerFilamento(st));

    if (!soloCriticos) return lista;

    const std::vector<Filamento> matCriticos = listarCriticos();
    std::set<std::string> clavesCriticas;
    for (const Filamento& m : matCriticos) {
        clavesCriticas.insert(Util::claveMaterialNormalizada(m.material) + "\n" +
                              Util::claveMaterialNormalizada(m.marca) + "\n" +
                              Util::claveMaterialNormalizada(m.color));
    }
    std::vector<Filamento> filtradas;
    for (const Filamento& f : lista) {
        if (!f.activo) continue;
        const std::string k = Util::claveMaterialNormalizada(f.material) + "\n" +
                              Util::claveMaterialNormalizada(f.marca) + "\n" +
                              Util::claveMaterialNormalizada(f.color);
        if (clavesCriticas.count(k) > 0) filtradas.push_back(f);
    }
    return filtradas;
}

std::vector<Filamento> InventarioService::listarCriticos() {
    const std::vector<Filamento> activas = listarFilamentos("", true, false);
    std::map<std::string, Filamento> grupos;
    std::vector<std::string> ordenClaves;

    for (const Filamento& f : activas) {
        const std::string clave = Util::claveMaterialNormalizada(f.material) + "\n" +
                                  Util::claveMaterialNormalizada(f.marca) + "\n" +
                                  Util::claveMaterialNormalizada(f.color);
        auto it = grupos.find(clave);
        if (it == grupos.end()) {
            grupos.emplace(clave, f);
            ordenClaves.push_back(clave);
        } else {
            it->second.pesoActualG += f.pesoActualG;
            it->second.pesoInicialG += f.pesoInicialG;
            it->second.umbralCriticoG = std::max(it->second.umbralCriticoG, f.umbralCriticoG);
        }
    }

    std::vector<Filamento> criticos;
    for (const std::string& clave : ordenClaves) {
        Filamento& grupo = grupos[clave];
        grupo.pesoActualG = Util::redondear(grupo.pesoActualG, 4);
        grupo.pesoInicialG = Util::redondear(grupo.pesoInicialG, 4);
        if (grupo.pesoActualG < grupo.umbralCriticoG) {
            criticos.push_back(grupo);
        }
    }
    return criticos;
}

std::vector<Filamento> InventarioService::listarCoincidentes(const std::string& material, const std::string& marca,
                                                               const std::string& color, bool soloActivos,
                                                               bool ordenarPorMenorRestante) {
    std::string sql = std::string("SELECT ") + kColumnasFilamento +
                      " FROM InventarioFilamentos "
                      "WHERE (?1 = 0 OR activo = 1) "
                      "AND LOWER(TRIM(material)) = LOWER(TRIM(?2)) "
                      "AND LOWER(TRIM(marca)) = LOWER(TRIM(?3)) "
                      "AND LOWER(TRIM(color)) = LOWER(TRIM(?4)) ";
    if (ordenarPorMenorRestante) {
        sql += "ORDER BY CASE WHEN peso_actual_g > 0 THEN 0 ELSE 1 END, "
               "peso_actual_g ASC, fecha_compra ASC, id ASC;";
    } else {
        sql += "ORDER BY id ASC;";
    }
    Statement st = db_.prepare(sql);
    st.bindInt(1, soloActivos ? 1 : 0)
        .bindText(2, material)
        .bindText(3, marca)
        .bindText(4, color);
    std::vector<Filamento> lista;
    while (st.step()) lista.push_back(leerFilamento(st));
    return lista;
}

double InventarioService::stockTotalCoincidente(const std::string& material, const std::string& marca,
                                                const std::string& color) {
    Statement st = db_.prepare(
        "SELECT COALESCE(SUM(peso_actual_g), 0) FROM InventarioFilamentos "
        "WHERE activo = 1 AND peso_actual_g > 0 "
        "AND LOWER(TRIM(material)) = LOWER(TRIM(?1)) "
        "AND LOWER(TRIM(marca)) = LOWER(TRIM(?2)) "
        "AND LOWER(TRIM(color)) = LOWER(TRIM(?3));");
    st.bindText(1, material).bindText(2, marca).bindText(3, color);
    return st.step() ? Util::redondear(st.columnDouble(0), 4) : 0.0;
}

double InventarioService::stockTotalCoincidente(Id filamentoId) {
    auto f = obtenerFilamento(filamentoId);
    if (!f) return 0.0;
    return stockTotalCoincidente(f->material, f->marca, f->color);
}

int InventarioService::contarCriticos() {
    return static_cast<int>(listarCriticos().size());
}

void InventarioService::ajustarPesoFilamento(Id id, double nuevoPesoG) {
    auto f = obtenerFilamento(id);
    if (!f) throw NegocioException("La bobina no existe.");
    if (nuevoPesoG < 0) throw NegocioException("El peso no puede ser negativo.");
    if (nuevoPesoG > f->pesoInicialG * 1.05) {
        throw NegocioException("El peso no puede superar el peso inicial de la bobina (" +
                               Util::formato(f->pesoInicialG, 0) + " g).");
    }
    Statement st = db_.prepare("UPDATE InventarioFilamentos SET peso_actual_g = ?1 WHERE id = ?2;");
    st.bindDouble(1, Util::redondear(nuevoPesoG, 4)).bindInt64(2, id);
    st.execute();
}

double InventarioService::consumirFilamento(Id id, double gramos) {
    if (gramos <= 0) throw NegocioException("Los gramos a descontar deben ser mayores que cero.");
    Transaction tx(db_);
    auto f = obtenerFilamento(id);
    if (!f) throw NegocioException("La bobina no existe.");
    if (f->pesoActualG + 1e-9 < gramos) {
        throw NegocioException("Filamento insuficiente en " + f->nombreCompleto() + ": hay " +
                               Util::formato(f->pesoActualG, 1) + " g y se necesitan " +
                               Util::formato(gramos, 1) + " g.");
    }
    {
        Statement st = db_.prepare(
            "UPDATE InventarioFilamentos SET peso_actual_g = MAX(0, ROUND(peso_actual_g - ?1, 4)) WHERE id = ?2;");
        st.bindDouble(1, gramos).bindInt64(2, id);
        st.execute();
    }
    auto despues = obtenerFilamento(id);
    tx.commit();
    return despues ? despues->pesoActualG : 0.0;
}

std::vector<ConsumoBobina> InventarioService::consumirEnCascada(Id filamentoReferenciaId, double gramos,
                                                                 const std::string& descripcion) {
    if (gramos <= 0.0) throw NegocioException("Los gramos a descontar deben ser mayores que cero.");
    Transaction tx(db_);

    auto ref = obtenerFilamento(filamentoReferenciaId);
    if (!ref) throw NegocioException("La bobina seleccionada ya no existe.");

    const std::vector<Filamento> candidatas =
        listarCoincidentes(ref->material, ref->marca, ref->color, true, true);

    double totalDisponible = 0.0;
    int bobinasConStock = 0;
    for (const Filamento& b : candidatas) {
        if (b.pesoActualG > 1e-9) {
            totalDisponible += b.pesoActualG;
            ++bobinasConStock;
        }
    }
    if (totalDisponible + 1e-9 < gramos) {
        const std::string extra = descripcion.empty() ? std::string() : (" (" + descripcion + ")");
        throw NegocioException("Stock insuficiente de " + ref->nombreCompleto() + extra + ": disponible combinado " +
                               Util::formato(totalDisponible, 1) + " g en " + std::to_string(bobinasConStock) +
                               " bobina(s) activa(s) y se necesitan " + Util::formato(gramos, 1) + " g.");
    }

    std::vector<ConsumoBobina> consumos;
    double pendiente = gramos;
    for (const Filamento& b : candidatas) {
        if (pendiente <= 1e-9) break;
        if (b.pesoActualG <= 1e-9) continue;

        double tomar = (pendiente >= b.pesoActualG - 1e-9) ? b.pesoActualG : Util::redondear(pendiente, 4);
        if (tomar > b.pesoActualG) tomar = b.pesoActualG;
        if (tomar <= 0.0) continue;

        Statement st = db_.prepare(
            "UPDATE InventarioFilamentos "
            "SET peso_actual_g = CASE WHEN peso_actual_g - ?1 <= 1e-6 THEN 0 ELSE ROUND(peso_actual_g - ?1, 4) END "
            "WHERE id = ?2;");
        st.bindDouble(1, tomar).bindInt64(2, b.id);
        st.execute();

        ConsumoBobina c;
        c.filamentoId = b.id;
        c.gramosUsados = Util::redondear(tomar, 4);
        c.costoTotalUsd = Util::redondear(tomar * b.costoPorGramo, 4);
        c.nombreBobina = b.nombreCompleto();
        consumos.push_back(c);

        pendiente = Util::redondear(pendiente - tomar, 4);
        if (pendiente < 0.0) pendiente = 0.0;
    }

    if (pendiente > 1e-6) {
        throw NegocioException("No se pudo completar el descuento en cascada para " + ref->nombreCompleto() + ".");
    }

    tx.commit();
    return consumos;
}

void InventarioService::cambiarActivoFilamento(Id id, bool activo) {
    Statement st = db_.prepare("UPDATE InventarioFilamentos SET activo = ?1 WHERE id = ?2;");
    st.bindInt(1, activo ? 1 : 0).bindInt64(2, id);
    st.execute();
    if (db_.changes() == 0) throw NegocioException("La bobina no existe.");
}

void InventarioService::eliminarFilamento(Id id) {
    Transaction tx(db_);
    auto f = obtenerFilamento(id);
    if (!f) throw NegocioException("La bobina no existe.");

    Id reemplazoId = 0;
    {
        Statement stRep = db_.prepare(
            "SELECT id FROM InventarioFilamentos "
            "WHERE activo = 1 AND id <> ?1 "
            "AND LOWER(TRIM(material)) = LOWER(TRIM(?2)) "
            "AND LOWER(TRIM(marca)) = LOWER(TRIM(?3)) "
            "AND LOWER(TRIM(color)) = LOWER(TRIM(?4)) "
            "ORDER BY peso_actual_g DESC, id ASC LIMIT 1;");
        stRep.bindInt64(1, id).bindText(2, f->material).bindText(3, f->marca).bindText(4, f->color);
        if (stRep.step()) reemplazoId = stRep.columnInt64(0);
    }

    int cotizadasPendientes = 0;
    {
        Statement stPend = db_.prepare(
            "SELECT COUNT(*) FROM DetalleOrden d "
            "JOIN Ordenes o ON o.id = d.orden_id "
            "WHERE d.filamento_id = ?1 AND o.estado = 'Cotizado';");
        stPend.bindInt64(1, id);
        if (stPend.step()) cotizadasPendientes = stPend.columnInt(0);
    }
    if (cotizadasPendientes > 0) {
        if (reemplazoId > 0) {
            Statement stReasig = db_.prepare(
                "UPDATE DetalleOrden "
                "SET filamento_id = ?1, "
                "    material_nombre = CASE WHEN TRIM(COALESCE(material_nombre,'')) = '' THEN ?2 ELSE material_nombre END "
                "WHERE filamento_id = ?3 "
                "AND orden_id IN (SELECT id FROM Ordenes WHERE estado = 'Cotizado');");
            stReasig.bindInt64(1, reemplazoId).bindText(2, f->nombreCompleto()).bindInt64(3, id);
            stReasig.execute();
        } else {
            throw NegocioException(
                "Esta bobina está asignada a cotizaciones pendientes y no tienes otra bobina activa del mismo "
                "material. Reasigna o completa esas cotizaciones primero, o desactívala.");
        }
    }

    const std::string nombreMat = f->nombreCompleto();
    {
        Statement stSnapDet = db_.prepare(
            "UPDATE DetalleOrden SET material_nombre = ?1 "
            "WHERE filamento_id = ?2 AND TRIM(COALESCE(material_nombre,'')) = '';");
        stSnapDet.bindText(1, nombreMat).bindInt64(2, id);
        stSnapDet.execute();
    }
    {
        Statement stSnapCons = db_.prepare(
            "UPDATE ConsumoFilamentoOrden SET material_nombre = ?1 "
            "WHERE filamento_id = ?2 AND TRIM(COALESCE(material_nombre,'')) = '';");
        stSnapCons.bindText(1, nombreMat).bindInt64(2, id);
        stSnapCons.execute();
    }

    Statement st = db_.prepare("DELETE FROM InventarioFilamentos WHERE id = ?1;");
    st.bindInt64(1, id);
    st.execute();
    if (db_.changes() == 0) throw NegocioException("La bobina no existe.");
    tx.commit();
}

// =============================================================================
//  Mermas y fallos de impresion
// =============================================================================
MermaFilamento InventarioService::leerMerma(Statement& st) {
    MermaFilamento m;
    m.id = st.columnInt64(0);
    m.fecha = st.columnText(1);
    m.filamentoId = st.columnIsNull(2) ? 0 : st.columnInt64(2);
    m.materialNombre = st.columnText(3);
    m.maquinaId = st.columnIsNull(4) ? 0 : st.columnInt64(4);
    m.maquinaNombre = st.columnText(5);
    m.gramos = st.columnDouble(6);
    m.costoPorGramo = st.columnDouble(7);
    m.costoUsd = st.columnDouble(8);
    m.tasaCambio = st.columnDouble(9);
    m.costoLocal = st.columnDouble(10);
    m.motivo = st.columnText(11);
    m.notas = st.columnText(12);
    return m;
}

Id InventarioService::registrarMerma(MermaFilamento& merma) {
    if (merma.filamentoId <= 0) {
        throw NegocioException("Selecciona la bobina de filamento afectada por la merma.");
    }
    merma.gramos = Util::redondear(merma.gramos, 4);
    if (merma.gramos <= 0.0) {
        throw NegocioException("Los gramos perdidos deben ser mayores que cero.");
    }
    merma.fecha = Util::recortar(merma.fecha);
    if (!merma.fecha.empty() && !Util::fechaValida(db_, merma.fecha)) {
        throw NegocioException("La fecha '" + merma.fecha + "' no es válida (usa AAAA-MM-DD).");
    }

    if (merma.maquinaId > 0) {
        Statement stM = db_.prepare("SELECT nombre FROM Maquinas WHERE id = ?1;");
        stM.bindInt64(1, merma.maquinaId);
        if (!stM.step()) throw NegocioException("La máquina seleccionada no existe.");
        merma.maquinaNombre = stM.columnText(0);
    } else {
        merma.maquinaNombre.clear();
    }

    Transaction tx(db_);
    auto f = obtenerFilamento(merma.filamentoId);
    if (!f) throw NegocioException("La bobina seleccionada no existe.");
    if (f->pesoActualG + 1e-9 < merma.gramos) {
        throw NegocioException("Filamento insuficiente en " + f->nombreCompleto() + ": hay " +
                               Util::formato(f->pesoActualG, 1) + " g disponibles y se intentan descontar " +
                               Util::formato(merma.gramos, 1) + " g.");
    }

    {
        Statement st = db_.prepare(
            "UPDATE InventarioFilamentos "
            "SET peso_actual_g = MAX(0, ROUND(peso_actual_g - ?1, 4)) WHERE id = ?2;");
        st.bindDouble(1, merma.gramos).bindInt64(2, merma.filamentoId);
        st.execute();
    }

    merma.materialNombre = f->nombreCompleto();
    merma.costoPorGramo = f->costoPorGramo;
    merma.costoUsd = Util::redondear(merma.gramos * f->costoPorGramo, 4);
    merma.tasaCambio = (merma.tasaCambio > 0.0) ? merma.tasaCambio : cfg_.tasaCambio();
    if (merma.tasaCambio <= 0.0) merma.tasaCambio = 1.0;
    merma.costoLocal = Util::redondear(merma.costoUsd * merma.tasaCambio, 2);
    merma.motivo = Util::recortar(merma.motivo);
    if (merma.motivo.empty()) merma.motivo = "Fallo de impresión";
    merma.notas = Util::recortar(merma.notas);

    {
        Statement st = db_.prepare(
            "INSERT INTO MermasFilamento "
            "(fecha, filamento_id, material_nombre, maquina_id, gramos, costo_por_gramo, costo_usd, "
            "tasa_cambio, costo_local, motivo, notas) "
            "VALUES (COALESCE(NULLIF(?1,''), datetime('now','localtime')), ?2, ?3, ?4, ?5, ?6, ?7, ?8, ?9, ?10, ?11);");
        st.bindText(1, merma.fecha);
        Util::bindId(st, 2, merma.filamentoId);
        st.bindText(3, merma.materialNombre);
        Util::bindId(st, 4, merma.maquinaId);
        st.bindDouble(5, merma.gramos)
            .bindDouble(6, merma.costoPorGramo)
            .bindDouble(7, merma.costoUsd)
            .bindDouble(8, merma.tasaCambio)
            .bindDouble(9, merma.costoLocal)
            .bindText(10, merma.motivo)
            .bindText(11, merma.notas);
        st.execute();
    }

    merma.id = db_.lastInsertId();
    if (merma.fecha.empty()) {
        auto guardada = obtenerMerma(merma.id);
        if (guardada) merma.fecha = guardada->fecha;
    }
    tx.commit();
    return merma.id;
}

std::optional<MermaFilamento> InventarioService::obtenerMerma(Id id) {
    Statement st = db_.prepare(
        "SELECT mf.id, mf.fecha, mf.filamento_id, mf.material_nombre, mf.maquina_id, COALESCE(m.nombre, ''), "
        "mf.gramos, mf.costo_por_gramo, mf.costo_usd, mf.tasa_cambio, mf.costo_local, mf.motivo, mf.notas "
        "FROM MermasFilamento mf "
        "LEFT JOIN Maquinas m ON m.id = mf.maquina_id "
        "WHERE mf.id = ?1;");
    st.bindInt64(1, id);
    if (!st.step()) return std::nullopt;
    return leerMerma(st);
}

std::vector<MermaFilamento> InventarioService::listarMermas(const std::string& desde, const std::string& hasta,
                                                            const std::string& filtro, Id filamentoId) {
    const std::string d = Util::recortar(desde);
    const std::string h = Util::recortar(hasta);
    const std::string f = Util::recortar(filtro);
    Statement st = db_.prepare(
        "SELECT mf.id, mf.fecha, mf.filamento_id, mf.material_nombre, mf.maquina_id, COALESCE(m.nombre, ''), "
        "mf.gramos, mf.costo_por_gramo, mf.costo_usd, mf.tasa_cambio, mf.costo_local, mf.motivo, mf.notas "
        "FROM MermasFilamento mf "
        "LEFT JOIN Maquinas m ON m.id = mf.maquina_id "
        "WHERE (?1 = '' OR mf.fecha >= ?1) "
        "AND (?2 = '' OR mf.fecha < date(?2, '+1 day')) "
        "AND (?3 = '' OR mf.material_nombre LIKE ?4 ESCAPE '\\' OR mf.motivo LIKE ?4 ESCAPE '\\' "
        "     OR mf.notas LIKE ?4 ESCAPE '\\' OR COALESCE(m.nombre, '') LIKE ?4 ESCAPE '\\') "
        "AND (?5 = 0 OR mf.filamento_id = ?5) "
        "ORDER BY mf.fecha DESC, mf.id DESC;");
    st.bindText(1, d)
        .bindText(2, h)
        .bindText(3, f)
        .bindText(4, Util::patronLike(f))
        .bindInt64(5, filamentoId);
    std::vector<MermaFilamento> lista;
    while (st.step()) lista.push_back(leerMerma(st));
    return lista;
}

ResumenMermas InventarioService::resumenMermas(const std::string& desde, const std::string& hasta) {
    ResumenMermas r;
    r.desde = Util::recortar(desde);
    r.hasta = Util::recortar(hasta);
    if (!r.desde.empty() && !Util::fechaValida(db_, r.desde)) {
        throw NegocioException("La fecha inicial '" + r.desde + "' no es válida (usa AAAA-MM-DD).");
    }
    if (!r.hasta.empty() && !Util::fechaValida(db_, r.hasta)) {
        throw NegocioException("La fecha final '" + r.hasta + "' no es válida (usa AAAA-MM-DD).");
    }

    {
        Statement st = db_.prepare(
            "SELECT COUNT(*), COALESCE(SUM(gramos), 0), COALESCE(SUM(costo_usd), 0), "
            "COALESCE(SUM(costo_local), 0) "
            "FROM MermasFilamento "
            "WHERE (?1 = '' OR fecha >= ?1) AND (?2 = '' OR fecha < date(?2, '+1 day'));");
        st.bindText(1, r.desde).bindText(2, r.hasta);
        if (st.step()) {
            r.cantidad = st.columnInt(0);
            r.gramosTotales = Util::redondear(st.columnDouble(1), 1);
            r.costoTotalUsd = Util::redondear(st.columnDouble(2), 2);
            r.costoTotalLocal = Util::redondear(st.columnDouble(3), 2);
        }
    }
    {
        Statement st = db_.prepare(
            "SELECT material_nombre, COALESCE(SUM(gramos), 0), COALESCE(SUM(costo_usd), 0) "
            "FROM MermasFilamento "
            "WHERE (?1 = '' OR fecha >= ?1) AND (?2 = '' OR fecha < date(?2, '+1 day')) "
            "GROUP BY material_nombre "
            "ORDER BY SUM(costo_usd) DESC, SUM(gramos) DESC "
            "LIMIT 1;");
        st.bindText(1, r.desde).bindText(2, r.hasta);
        if (st.step()) {
            r.materialMasAfectado = st.columnText(0);
            r.gramosMasAfectado = Util::redondear(st.columnDouble(1), 1);
            r.costoMasAfectadoUsd = Util::redondear(st.columnDouble(2), 2);
        }
    }
    return r;
}

void InventarioService::eliminarMerma(Id id, bool restaurarInventario) {
    Transaction tx(db_);
    auto m = obtenerMerma(id);
    if (!m) throw NegocioException("El registro de merma no existe.");
    {
        Statement st = db_.prepare("DELETE FROM MermasFilamento WHERE id = ?1;");
        st.bindInt64(1, id);
        st.execute();
    }
    if (restaurarInventario && m->filamentoId > 0) {
        Statement st = db_.prepare(
            "UPDATE InventarioFilamentos "
            "SET peso_actual_g = MIN(peso_inicial_g * 1.05, ROUND(peso_actual_g + ?1, 4)) "
            "WHERE id = ?2;");
        st.bindDouble(1, m->gramos).bindInt64(2, m->filamentoId);
        st.execute();
    }
    tx.commit();
}

std::vector<std::string> InventarioService::motivosMerma() {
    return {
        "Fallo de impresión / Despegue",
        "Atasco / Obstrucción de boquilla",
        "Spaghetti / Desplazamiento de capas",
        "Corte de luz",
        "Prueba / Calibración",
        "Soportes / Purga extra",
        "Filamento húmedo / Roto",
        "Error de diseño / Laminado",
        "Otro",
    };
}
