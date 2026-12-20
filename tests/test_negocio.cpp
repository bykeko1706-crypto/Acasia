// =============================================================================
//  Acasia - tests/test_negocio.cpp
//  Pruebas de la logica de negocio (modelo Cotizado/Entregado, contabilidad exacta v1.3.0).
//  Compilar y ejecutar con:  compile.bat negocio
// =============================================================================
#include <cmath>
#include <iostream>
#include <string>

#include "CajaService.h"
#include "ClienteService.h"
#include "ConfiguracionService.h"
#include "InventarioService.h"
#include "MaquinaService.h"
#include "OrdenService.h"
#include "Util.h"

static int fallos = 0;

static void verificar(bool ok, const std::string& d) {
    std::cout << (ok ? "[OK]    " : "[FALLO] ") << d << "\n";
    if (!ok) ++fallos;
}
static bool casi(double a, double b, double tol = 0.005) { return std::fabs(a - b) <= tol; }

template <typename F>
static bool lanzaNegocio(F f) {
    try { f(); } catch (const NegocioException&) { return true; }
    return false;
}

int main() {
    try {
        DatabaseManager& db = DatabaseManager::instance();
        db.open(":memory:");
        ConfiguracionService cfg(db);
        ClienteService clientes(db);
        InventarioService inv(db);
        OrdenService ordenes(db);
        CajaService caja(db);

        Configuracion c = cfg.cargar();
        c.tasaCambio = 40.0;
        c.tarifaHoraMaquinaUsd = 0.50;
        c.margenDefectoPct = 50.0;
        cfg.guardar(c);
        verificar(casi(cfg.aLocal(10.0), 400.0), "Configuracion: conversion USD -> local");

        // ---- Clientes ----
        Cliente cli;
        cli.nombre = "José Pérez";
        cli.documento = "V-12345678";
        clientes.crear(cli);
        verificar(cli.id > 0, "Cliente creado");
        Cliente dup; dup.nombre = "Otro"; dup.documento = "v-12345678";
        verificar(lanzaNegocio([&] { clientes.crear(dup); }), "Cliente: rechaza Cedula/RIF duplicada");
        verificar(clientes.listar("pérez").size() == 1, "Cliente: busqueda por nombre");
        verificar(lanzaNegocio([&] { Cliente x; x.nombre = " "; clientes.crear(x); }), "Cliente: rechaza nombre vacio");

        // ---- Inventario (solo bobinas) ----
        Filamento pla;
        pla.material = "PLA"; pla.marca = "eSun"; pla.color = "Negro";
        pla.pesoInicialG = 1000; pla.pesoActualG = 1000; pla.costoPorGramo = 0.02;
        pla.precioVentaGramo = -1;  // automatico
        inv.crearFilamento(pla, true);
        verificar(pla.id > 0 && casi(pla.precioVentaGramo, 0.02, 0.00005), "Bobina creada con precio_venta_gramo = costo_por_gramo (sin sobreprecio oculto)");
        verificar(casi(caja.resumenMes("").egresosUsd, 20.0), "Comprar la bobina registra un egreso de 20 USD en caja");
        Filamento petg;
        petg.material = "PETG"; petg.color = "Azul"; petg.pesoInicialG = 1000; petg.pesoActualG = 1000;
        petg.costoPorGramo = 0.03; petg.precioVentaGramo = -1;
        inv.crearFilamento(petg, false);
        verificar(casi(caja.resumenMes("").egresosUsd, 20.0), "Bobina sin marcar 'registrar compra' no genera egreso");
        verificar(lanzaNegocio([&] { Filamento m; m.material = ""; m.pesoInicialG = 100; inv.crearFilamento(m, false); }),
                  "Bobina: rechaza material vacio");

        // ---- Cotizacion ----
        std::vector<DetalleOrden> det;
        det.push_back(ordenes.crearLineaFilamento(pla.id, "Soporte", 100, 10));
        det.push_back(OrdenService::crearLineaServicio("Pintura", 5.0, 1));
        Cotizacion q = OrdenService::calcularCotizacion(2.0, 0.50, 50.0, det);
        // material 110 g * 0.02 = 2.20 ; maquina 1.00 ; extras 5.00 ; total 8.20 ; precio 12.30
        verificar(casi(q.costoMaterialUsd, 2.20) && casi(q.costoMaquinaUsd, 1.0) && casi(q.costoExtrasUsd, 5.0),
                  "Cotizacion: material, maquina y extras");
        verificar(casi(q.costoTotalUsd, 8.20) && casi(q.precioSugeridoUsd, 12.30), "Cotizacion: total y precio con margen 50%");

        // ---- Precio por unidad manual en linea de filamento ----
        std::vector<DetalleOrden> detManual;
        detManual.push_back(ordenes.crearLineaFilamento(pla.id, "Base Skadis", 7.0, 0.0, 12.0, 1.0));
        Cotizacion qManual = OrdenService::calcularCotizacion(1.0, 0.50, 40.0, detManual);
        verificar(casi(qManual.gramosTotales, 84.0) && casi(qManual.precioSugeridoUsd, 12.0),
                  "Cotizacion con precio unitario manual ($1.00 x 12 = $12.00 independiente de la formula)");

        // ---- Servicio manual con horas de maquina no debe perder costo de maquina ----
        std::vector<DetalleOrden> detServSolo;
        detServSolo.push_back(OrdenService::crearLineaServicio("Post-procesado", 5.0, 1.0, 5.0));
        Cotizacion qServSolo = OrdenService::calcularCotizacion(2.0, 0.50, 50.0, detServSolo);
        verificar(casi(qServSolo.costoMaquinaUsd, 1.0) && casi(qServSolo.precioSugeridoUsd, 6.50),
                  "Cotizacion de solo servicio conserva costo de maquina con margen (5.00 + 1.50 = 6.50)");

        // ---- Orden Cotizada: NO descuenta inventario ----
        Orden o;
        o.clienteId = cli.id; o.descripcion = "Soporte para monitor"; o.horasImpresion = 2.0;
        o.tarifaHoraUsd = 0.50; o.margenPorcentaje = 50.0;
        ordenes.crearOrden(o, det);
        verificar(o.id > 0 && o.estado == EstadoOrden::Cotizado, "Orden creada en estado Cotizado");
        verificar(casi(inv.obtenerFilamento(pla.id)->pesoActualG, 1000.0), "Cotizar NO descuenta filamento");
        verificar(casi(caja.resumenMes("").ingresosUsd, 0.0), "Cotizar NO genera ingreso en caja");

        // ---- Entregar: descuenta y cobra ----
        ordenes.entregarOrden(o.id);
        auto o2 = ordenes.obtener(o.id);
        verificar(o2 && o2->estado == EstadoOrden::Entregado && o2->inventarioDescontado, "Orden pasa a Entregado");
        verificar(casi(inv.obtenerFilamento(pla.id)->pesoActualG, 890.0), "Entregar descuenta 110 g de la bobina");
        verificar(casi(caja.resumenMes("").ingresosUsd, 12.30), "Entregar registra el ingreso (12.30) en caja");
        ordenes.entregarOrden(o.id);  // segunda vez: no hace nada
        verificar(casi(inv.obtenerFilamento(pla.id)->pesoActualG, 890.0), "Entregar dos veces no duplica el descuento (sigue en 890 g)");
        {
            Orden pruebaEnt;
            pruebaEnt.clienteId = cli.id;
            pruebaEnt.descripcion = "Orden de prueba entregada";
            pruebaEnt.estado = EstadoOrden::Entregado;
            std::vector<DetalleOrden> detPrueba;
            detPrueba.push_back(ordenes.crearLineaFilamento(petg.id, "Pieza test", 30.0));
            ordenes.crearOrden(pruebaEnt, detPrueba);
            verificar(casi(inv.obtenerFilamento(petg.id)->pesoActualG, 970.0), "Orden entregada de prueba descuenta 30 g");
            detPrueba[0].gramosPieza = 40.0;
            ordenes.actualizarOrden(pruebaEnt, detPrueba);
            verificar(casi(inv.obtenerFilamento(petg.id)->pesoActualG, 960.0), "Editar orden entregada ajusta inventario a 960 g");
            ordenes.revertirACotizado(pruebaEnt.id);
            auto rev = ordenes.obtener(pruebaEnt.id);
            verificar(rev && rev->estado == EstadoOrden::Cotizado && !rev->inventarioDescontado,
                      "Revertir a Cotizado cambia estado y desmarca inventarioDescontado");
            verificar(casi(inv.obtenerFilamento(petg.id)->pesoActualG, 1000.0),
                      "Revertir a Cotizado devuelve el filamento (1000 g)");
            ordenes.eliminar(pruebaEnt.id);
            verificar(casi(inv.obtenerFilamento(petg.id)->pesoActualG, 1000.0), "Eliminar orden revertida conserva el filamento (1000 g)");
        }

        // ---- Precio final manual ----
        std::vector<DetalleOrden> det2;
        det2.push_back(ordenes.crearLineaFilamento(pla.id, "Llavero", 50));
        Orden p;
        p.clienteId = cli.id; p.descripcion = "Llavero"; p.horasImpresion = 1; p.precioFinalUsd = 20.0;
        p.estado = EstadoOrden::Entregado;
        ordenes.crearOrden(p, det2);
        verificar(casi(inv.obtenerFilamento(pla.id)->pesoActualG, 840.0), "Crear directamente como Entregado descuenta 50 g");
        verificar(casi(caja.resumenMes("").ingresosUsd, 32.30), "Se cobra el precio final manual (20) en caja");

        // ---- Stock insuficiente ----
        std::vector<DetalleOrden> det3;
        det3.push_back(ordenes.crearLineaFilamento(petg.id, "Pieza grande", 5000));
        Orden g;
        g.clienteId = cli.id; g.descripcion = "Grande"; g.estado = EstadoOrden::Entregado;
        verificar(lanzaNegocio([&] { ordenes.crearOrden(g, det3); }), "Entregar sin filamento suficiente se rechaza");
        verificar(casi(inv.obtenerFilamento(petg.id)->pesoActualG, 1000.0), "Rechazo no toca el inventario (transaccion)");

        // ---- Cotizada se puede editar y eliminar ----
        Orden e;
        e.clienteId = cli.id; e.descripcion = "Borrador";
        std::vector<DetalleOrden> det4;
        det4.push_back(ordenes.crearLineaFilamento(petg.id, "x", 10));
        ordenes.crearOrden(e, det4);
        e.descripcion = "Borrador editado";
        ordenes.actualizarOrden(e, det4);
        verificar(ordenes.obtener(e.id)->descripcion == "Borrador editado", "Orden cotizada se puede editar");
        ordenes.eliminar(e.id);
        verificar(!ordenes.obtener(e.id).has_value(), "Orden cotizada se puede eliminar");

        // ---- Cliente / bobina con historial ----
        verificar(lanzaNegocio([&] { clientes.eliminar(cli.id); }), "No se elimina un cliente con ordenes");
        {
            Orden cotProt;
            cotProt.clienteId = cli.id;
            cotProt.descripcion = "Cotizacion pendiente unica bobina";
            std::vector<DetalleOrden> detProt;
            detProt.push_back(ordenes.crearLineaFilamento(pla.id, "Soporte", 15));
            ordenes.crearOrden(cotProt, detProt);
            verificar(lanzaNegocio([&] { inv.eliminarFilamento(pla.id); }),
                      "No se elimina la unica bobina activa asignada a una cotizacion pendiente");
            ordenes.eliminar(cotProt.id);
        }
        ResumenCliente rc = clientes.resumen(cli.id);
        verificar(rc.numOrdenes == 2 && rc.numEntregadas == 2 && casi(rc.totalCompradoUsd, 32.30),
                  "Resumen del cliente: 2 ordenes, 32.30 USD comprados");

        // ---- Criticos ----
        inv.ajustarPesoFilamento(petg.id, 100);
        verificar(inv.contarCriticos() == 1, "Bobina bajo 150 g cuenta como critica");

        // ---- Caja manual ----
        caja.registrarEgreso("Electricidad", "Recibo", 12.5, Moneda::USD);
        caja.registrarIngreso("Venta directa", "Mostrador", 400.0, Moneda::Local);
        ResumenCaja r = caja.resumenMes("");
        verificar(casi(r.egresosUsd, 32.5) && casi(r.ingresosUsd, 42.30), "Caja: ingresos 42.30 y egresos 32.50 (400 Bs = 10 USD)");
        verificar(casi(r.gananciaNetaUsd, 9.80), "Caja: ganancia neta 9.80");
        verificar(lanzaNegocio([&] { caja.registrarEgreso("x", "y", 0, Moneda::USD); }), "Caja: rechaza monto 0");
        auto movs = caja.listar("", "", "", "");
        long idOrden = 0;
        for (const auto& m : movs) if (m.ordenId > 0) idOrden = m.id;
        verificar(idOrden > 0, "Caja: movimiento de orden registrado");
        verificar(lanzaNegocio([&] { caja.eliminar(idOrden); }) && caja.obtener(idOrden).has_value(),
                  "Caja: bloquea eliminar movimientos ligados a ordenes entregadas");

        // ---- Compra de divisas (USDT Binance y USD Fisico) ----
        caja.registrarIngreso("Venta directa", "Bs para convertir", 4000.0, Moneda::Local);  // 4000 Bs = 100 USD a tasa 40
        ResumenCaja antes = caja.resumenMes("");
        const double bsAntes = antes.ingresosLocal - antes.egresosLocal;
        verificar(casi(antes.bsDisponibles, bsAntes) && antes.divisasCompradasUsd == 0.0,
                  "Divisas: sin compras, los Bs disponibles = ingresos - egresos en Bs");

        // Compra 8 USDT a 50 Bs/$ (400 Bs) y 2 USD fisicos a 48 Bs/$ (96 Bs)
        Id idUsdt = caja.registrarCompraDivisa("USDT (Binance)", 8.0, 50.0);
        Id idFis = caja.registrarCompraDivisa("USD en Físico", 2.0, 48.0);
        verificar(idUsdt > 0 && idFis > 0, "Caja: registra compra de USDT (Binance) y USD en Fisico");
        ResumenCaja rDiv = caja.resumenMes("");
        verificar(casi(rDiv.usdtCompradosUsd, 8.0) && casi(rDiv.fisicoCompradosUsd, 2.0) &&
                      casi(rDiv.divisasCompradasUsd, 10.0),
                  "Caja: suma divisas compradas (8 USDT + 2 Fisico = 10 USD)");
        verificar(casi(rDiv.bsConvertidos, 496.0), "Caja: suma Bs convertidos (400 + 96 = 496 Bs)");
        verificar(casi(rDiv.bsDisponibles, bsAntes - 496.0), "Caja: los Bs disponibles bajan exactamente lo convertido");
        verificar(casi(rDiv.ingresosUsd, antes.ingresosUsd) && casi(rDiv.ingresosLocal, antes.ingresosLocal),
                  "Caja: la compra de divisas NO altera el ingreso mensual (USD BCV ni Bs)");
        verificar(casi(rDiv.egresosUsd, antes.egresosUsd) && casi(rDiv.egresosLocal, antes.egresosLocal),
                  "Caja: la compra de divisas NO altera las salidas");
        verificar(casi(rDiv.gananciaNetaUsd, antes.gananciaNetaUsd), "Caja: la ganancia (referencia BCV) no cambia por convertir");
        // tasa BCV media = 40; 496 Bs valen 12.40 USD a BCV pero se obtuvieron 10 -> diferencial 2.40
        verificar(casi(rDiv.diferencialCambiarioUsd, 2.4), "Caja: diferencial cambiario = 12.40 - 10.00 = 2.40");
        // valor real = 10 USD reales + (Bs restantes / 40)
        verificar(casi(rDiv.valorRealCajaUsd, 10.0 + (bsAntes - 496.0) / 40.0), "Caja: valor real en caja = divisas + Bs restantes a BCV");
        verificar(casi(rDiv.valorRealCajaUsd, antes.valorRealCajaUsd - 2.4), "Caja: el valor real baja solo por el diferencial (2.40)");

        // Movimientos de orden no se pueden convertir en compra de divisas (bug de sobrescritura)
        Orden oDiv;
        oDiv.clienteId = cli.id; oDiv.descripcion = "Cobro protegido"; oDiv.precioFinalUsd = 5.0;
        oDiv.estado = EstadoOrden::Entregado;
        std::vector<DetalleOrden> detDiv;
        detDiv.push_back(ordenes.crearLineaFilamento(pla.id, "x", 1));
        ordenes.crearOrden(oDiv, detDiv);
        Id idMovOrden = 0;
        for (const auto& m : caja.listar("", "", "", "")) if (m.ordenId == oDiv.id) idMovOrden = m.id;
        verificar(idMovOrden > 0, "Divisas: existe el cobro de la orden protegida");
        MovimientoCaja malo = *caja.obtener(idMovOrden);
        malo.categoria = "Compra USDT (Binance)";
        verificar(lanzaNegocio([&] { caja.actualizar(malo); }), "Divisas: no se puede sobrescribir el cobro de una orden con una compra de divisas");
        verificar(caja.obtener(idMovOrden)->categoria == "Orden entregada", "Divisas: el cobro de la orden queda intacto");

        // Eliminar la compra devuelve los Bs a la caja
        caja.eliminar(idUsdt);
        caja.eliminar(idFis);
        ResumenCaja rSin = caja.resumenMes("");
        verificar(casi(rSin.bsConvertidos, 0.0) && casi(rSin.divisasCompradasUsd, 0.0) && casi(rSin.diferencialCambiarioUsd, 0.0),
                  "Divisas: eliminar las compras deja el resumen sin divisas ni diferencial");

        // ---- Maquinas ----
        MaquinaService maquinas(db);
        auto iniciales = maquinas.listar(false);
        verificar(iniciales.size() == 1 && iniciales[0].nombre == "Máquina principal",
                  "Maquinas: la base nueva trae una 'Máquina principal' por defecto");

        Maquina p1s; p1s.nombre = "Bambu P1S #1"; p1s.modelo = "P1S"; p1s.tarifaHoraUsd = 0.80;
        maquinas.crear(p1s);
        verificar(p1s.id > 0, "Maquinas: crear maquina con tarifa propia");
        verificar(lanzaNegocio([&] { Maquina d; d.nombre = "bambu p1s #1"; maquinas.crear(d); }),
                  "Maquinas: rechaza nombre duplicado (sin importar mayusculas)");
        verificar(lanzaNegocio([&] { Maquina d; d.nombre = "  "; maquinas.crear(d); }), "Maquinas: rechaza nombre vacio");
        verificar(lanzaNegocio([&] { Maquina d; d.nombre = "X"; d.tarifaHoraUsd = -1; maquinas.crear(d); }),
                  "Maquinas: rechaza tarifa negativa");

        Filamento abs;
        abs.material = "ABS"; abs.color = "Gris"; abs.pesoInicialG = 1000; abs.pesoActualG = 1000;
        abs.costoPorGramo = 0.02; abs.precioVentaGramo = -1;
        inv.crearFilamento(abs, false);

        // Orden con maquina y tarifa "automatica" (-1): debe tomar la tarifa de la maquina
        Orden om;
        om.clienteId = cli.id; om.descripcion = "Pieza en P1S"; om.horasImpresion = 2.0;
        om.maquinaId = p1s.id; om.precioFinalUsd = 10.0;
        std::vector<DetalleOrden> detM;
        detM.push_back(ordenes.crearLineaFilamento(abs.id, "Pieza", 20));
        ordenes.crearOrden(om, detM);
        auto omLeida = ordenes.obtener(om.id);
        verificar(omLeida && omLeida->maquinaId == p1s.id && omLeida->maquinaNombre == "Bambu P1S #1",
                  "Maquinas: la orden guarda y devuelve su maquina");
        verificar(omLeida && casi(omLeida->tarifaHoraUsd, 0.80) && casi(omLeida->costoMaquinaUsd, 1.60),
                  "Maquinas: la orden usa la tarifa de su maquina (2 h x 0.80 = 1.60)");

        ResumenMaquina rq = maquinas.resumen(p1s.id);
        verificar(rq.ordenesEnCola == 1 && casi(rq.horasEnCola, 2.0) && rq.ordenesEntregadas == 0 && casi(rq.generadoUsd, 0.0),
                  "Maquinas: una cotizacion cuenta como cola, no como horas ni dinero generado");

        ordenes.entregarOrden(om.id);
        ResumenMaquina re = maquinas.resumen(p1s.id);
        verificar(re.ordenesEntregadas == 1 && casi(re.horasUso, 2.0), "Maquinas: al entregar suma 2 horas de uso");
        verificar(casi(re.generadoUsd, 10.0) && casi(re.generadoMesUsd, 10.0), "Maquinas: al entregar suma 10 USD generados (total y mes)");
        verificar(casi(re.usdPorHora(), 5.0), "Maquinas: rendimiento 5 USD por hora");
        verificar(re.ordenesEnCola == 0, "Maquinas: la orden sale de la cola al entregarse");

        // Cambiar la orden de maquina mueve sus horas
        Maquina mk3; mk3.nombre = "Prusa MK3"; mk3.tarifaHoraUsd = 0.40;
        maquinas.crear(mk3);
        Orden omEd = *ordenes.obtener(om.id);
        std::vector<DetalleOrden> detEd = ordenes.obtenerDetalles(om.id);
        omEd.maquinaId = mk3.id;
        ordenes.actualizarOrden(omEd, detEd);
        verificar(casi(maquinas.resumen(mk3.id).horasUso, 2.0) && casi(maquinas.resumen(p1s.id).horasUso, 0.0),
                  "Maquinas: reasignar la orden mueve las horas a la otra maquina");

        // Desactivar / eliminar
        verificar(lanzaNegocio([&] { maquinas.eliminar(mk3.id); }), "Maquinas: no se elimina una maquina con ordenes");
        maquinas.cambiarActivo(mk3.id, false);
        verificar(!maquinas.obtener(mk3.id)->activo, "Maquinas: se puede desactivar");
        Orden omEd2 = *ordenes.obtener(om.id);
        omEd2.notas = "edicion con maquina inactiva";
        ordenes.actualizarOrden(omEd2, detEd);
        verificar(ordenes.obtener(om.id)->notas == "edicion con maquina inactiva",
                  "Maquinas: una orden vieja se puede editar aunque su maquina este desactivada");
        Orden nueva; nueva.clienteId = cli.id; nueva.descripcion = "No permitida"; nueva.maquinaId = mk3.id;
        std::vector<DetalleOrden> detN;
        detN.push_back(ordenes.crearLineaFilamento(abs.id, "x", 5));
        verificar(lanzaNegocio([&] { ordenes.crearOrden(nueva, detN); }),
                  "Maquinas: no se puede crear una orden nueva en una maquina desactivada");
        verificar(maquinas.listar(true).size() == 2 && maquinas.resumenes(false).size() == 2,
                  "Maquinas: la lista de activas oculta las desactivadas");
        verificar(maquinas.resumenes(true).size() == 3, "Maquinas: el resumen completo incluye las desactivadas");
        maquinas.eliminar(p1s.id);
        verificar(!maquinas.obtener(p1s.id).has_value(), "Maquinas: una maquina sin ordenes se elimina");
        verificar(lanzaNegocio([&] { Orden x = nueva; x.maquinaId = p1s.id; ordenes.crearOrden(x, detN); }),
                  "Maquinas: una orden no puede apuntar a una maquina eliminada");

        // Conversor inteligente de tiempo
        double th = 0.0;
        verificar(Util::leerTiempoHoras("2.5", th) && casi(th, 2.5), "Tiempo: decimal directo (2.5)");
        verificar(Util::leerTiempoHoras("2,5", th) && casi(th, 2.5), "Tiempo: coma decimal (2,5)");
        verificar(Util::leerTiempoHoras("3h 45m", th) && casi(th, 3.75), "Tiempo: horas y minutos (3h 45m)");
        verificar(Util::leerTiempoHoras("3h45m", th) && casi(th, 3.75), "Tiempo: compacto sin espacio (3h45m)");
        verificar(Util::leerTiempoHoras("45m", th) && casi(th, 0.75), "Tiempo: solo minutos (45m)");
        verificar(Util::leerTiempoHoras("1d 2h 30m", th) && casi(th, 26.5), "Tiempo: dias, horas y minutos (1d 2h 30m)");
        verificar(Util::leerTiempoHoras("4:20", th) && casi(th, 4.3333), "Tiempo: formato reloj HH:MM (4:20)");
        verificar(Util::leerTiempoHoras("0:30", th) && casi(th, 0.5), "Tiempo: formato reloj 0:30");
        verificar(Util::leerTiempoHoras("1:30:00", th) && casi(th, 1.5), "Tiempo: formato reloj HH:MM:SS (1:30:00)");
        verificar(Util::leerTiempoHoras("45 min", th) && casi(th, 0.75), "Tiempo: palabra min (45 min)");
        verificar(Util::leerTiempoHoras("3 horas 15 minutos", th) && casi(th, 3.25), "Tiempo: palabras completas (3 horas 15 minutos)");
        verificar(Util::leerTiempoHoras("90s", th) && casi(th, 0.025), "Tiempo: segundos (90s)");
        verificar(!Util::leerTiempoHoras("invalido", th) && !Util::leerTiempoHoras("-2h", th), "Tiempo: rechaza formato invalido o negativo");

        // ---- Mermas y fallos de impresion ----
        const ResumenCaja antesMermas = caja.resumenMes("");
        const double absAntesG = inv.obtenerFilamento(abs.id)->pesoActualG;
        const double petgAntesG = inv.obtenerFilamento(petg.id)->pesoActualG;

        verificar(lanzaNegocio([&] {
                      MermaFilamento bad;
                      bad.filamentoId = abs.id;
                      bad.gramos = 0.0;
                      inv.registrarMerma(bad);
                  }),
                  "Merma: rechaza gramos menores o iguales a cero");
        verificar(lanzaNegocio([&] {
                      MermaFilamento bad;
                      bad.filamentoId = abs.id;
                      bad.gramos = absAntesG + 50.0;
                      inv.registrarMerma(bad);
                  }),
                  "Merma: rechaza gramos superiores al stock disponible");
        verificar(casi(inv.obtenerFilamento(abs.id)->pesoActualG, absAntesG),
                  "Merma: rechazo mantiene intacto el inventario");

        MermaFilamento m1;
        m1.filamentoId = abs.id;
        m1.maquinaId = iniciales[0].id;
        m1.gramos = 50.0;
        m1.motivo = "Spaghetti / Desplazamiento de capas";
        m1.notas = "Pieza 1 fallida";
        inv.registrarMerma(m1);
        verificar(m1.id > 0 && casi(m1.costoUsd, 1.00) && casi(m1.costoLocal, 40.0),
                  "Merma: calcula costo USD (1.00) y local (40.00 Bs) correctamente");
        verificar(casi(inv.obtenerFilamento(abs.id)->pesoActualG, absAntesG - 50.0),
                  "Merma: descuenta 50 g del inventario de ABS");

        MermaFilamento m2;
        m2.filamentoId = petg.id;
        m2.gramos = 20.0;
        m2.motivo = "Corte de luz";
        inv.registrarMerma(m2);
        verificar(m2.id > 0 && casi(m2.costoUsd, 0.60) && casi(m2.costoLocal, 24.0),
                  "Merma: segunda merma calcula 0.60 USD y 24.00 Bs");
        verificar(casi(inv.obtenerFilamento(petg.id)->pesoActualG, petgAntesG - 20.0),
                  "Merma: descuenta 20 g del inventario de PETG");

        const ResumenCaja rMermasCaja = caja.resumenMes("");
        verificar(rMermasCaja.numMermas == 2 && casi(rMermasCaja.mermaGramos, 70.0) &&
                      casi(rMermasCaja.perdidaMermaUsd, 1.60) && casi(rMermasCaja.perdidaMermaLocal, 64.0),
                  "Merma: ResumenCaja registra 70 g y $1.60 (64.00 Bs) de perdida");
        verificar(casi(rMermasCaja.costoTallerUsd, antesMermas.costoTallerUsd + 1.60) &&
                      casi(rMermasCaja.gananciaRealTallerUsd, antesMermas.gananciaRealTallerUsd - 1.60),
                  "Merma: aumenta coste taller y reduce ganancia real sin perder precision");
        verificar(casi(rMermasCaja.egresosUsd, antesMermas.egresosUsd) &&
                      casi(rMermasCaja.bsDisponibles, antesMermas.bsDisponibles),
                  "Merma: no altera egresos de efectivo ni Bs disponibles en caja");

        const ResumenMermas resM = inv.resumenMermas("", "");
        verificar(resM.cantidad == 2 && casi(resM.gramosTotales, 70.0) && casi(resM.costoTotalUsd, 1.60) &&
                      casi(resM.costoTotalLocal, 64.0) && resM.materialMasAfectado == abs.nombreCompleto(),
                  "Merma: resumenMermas identifica totales y material mas afectado");
        verificar(inv.listarMermas("", "", "Spaghetti", 0).size() == 1 &&
                      inv.listarMermas("", "", "", petg.id).size() == 1,
                  "Merma: listarMermas filtra por texto y por bobina");

        inv.eliminarMerma(m1.id, true);
        inv.eliminarMerma(m2.id, true);
        verificar(casi(inv.obtenerFilamento(abs.id)->pesoActualG, absAntesG) &&
                      casi(inv.obtenerFilamento(petg.id)->pesoActualG, petgAntesG),
                  "Merma: eliminar con restauracion devuelve los gramos al inventario");
        const ResumenCaja rSinMermas = caja.resumenMes("");
        verificar(rSinMermas.numMermas == 0 && casi(rSinMermas.perdidaMermaUsd, 0.0) &&
                      casi(rSinMermas.gananciaRealTallerUsd, antesMermas.gananciaRealTallerUsd),
                  "Merma: eliminar mermas restaura la ganancia real en caja");

        // ---- Inventario multi-bobina y descuento en cascada (FIFO / menor restante) ----
        Filamento b1;
        b1.material = "PLA"; b1.marca = "Kingroon"; b1.color = "Negro";
        b1.pesoInicialG = 1000.0; b1.pesoActualG = 400.0; b1.costoPorGramo = 0.02;
        b1.fechaCompra = "2025-01-10";
        inv.crearFilamento(b1);

        Filamento b2;
        b2.material = "  pla "; b2.marca = "KINGROON"; b2.color = "negro";
        b2.pesoInicialG = 1000.0; b2.pesoActualG = 1000.0; b2.costoPorGramo = 0.02;
        b2.fechaCompra = "2025-01-05";
        inv.crearFilamento(b2);

        Filamento b3;
        b3.material = "PLA"; b3.marca = "Kingroon"; b3.color = "Negro";
        b3.pesoInicialG = 1000.0; b3.pesoActualG = 1000.0; b3.costoPorGramo = 0.02;
        b3.fechaCompra = "2025-02-01";
        inv.crearFilamento(b3);

        verificar(casi(inv.stockTotalCoincidente("PLA", "Kingroon", "Negro"), 2400.0),
                  "Multi-bobina: agrupa stock total (400 + 1000 + 1000 = 2400 g) sin importar mayusculas/espacios");

        Orden oMulti;
        oMulti.clienteId = cli.id;
        oMulti.descripcion = "Pedido grande multi-bobina";
        std::vector<DetalleOrden> detMulti;
        detMulti.push_back(ordenes.crearLineaFilamento(b2.id, "Carcasa grande", 1100.0));
        ordenes.crearOrden(oMulti, detMulti);
        verificar(ordenes.verificarDisponibilidad(oMulti.id).empty(),
                  "Multi-bobina: valida pedido de 1100 g aunque ninguna bobina individual tenga 1100 g");

        const std::vector<std::string> avisosMulti = ordenes.entregarOrden(oMulti.id);
        verificar(casi(inv.obtenerFilamento(b1.id)->pesoActualG, 0.0) &&
                      casi(inv.obtenerFilamento(b2.id)->pesoActualG, 300.0) &&
                      casi(inv.obtenerFilamento(b3.id)->pesoActualG, 1000.0),
                  "Multi-bobina: descuenta en cascada primero menor restante (400 g -> 0) y luego mas antigua (1000 -> 300 g)");
        verificar(avisosMulti.empty() && inv.contarCriticos() == 1,
                  "Material completo: vaciar b1 (0 g) NO genera alerta si quedan 1300 g de PLA Negro (solo petg critico)");

        const std::vector<ConsumoBobina> consumos = ordenes.obtenerConsumos(oMulti.id);
        verificar(consumos.size() == 2 && casi(consumos[0].gramosUsados, 400.0) &&
                      casi(consumos[1].gramosUsados, 700.0),
                  "Multi-bobina: guarda historial exacto por bobina en ConsumoFilamentoOrden");

        Orden oExceso;
        oExceso.clienteId = cli.id;
        oExceso.descripcion = "Pedido imposible";
        oExceso.estado = EstadoOrden::Entregado;
        std::vector<DetalleOrden> detExceso;
        detExceso.push_back(ordenes.crearLineaFilamento(b3.id, "Pieza enorme", 1500.0));
        verificar(lanzaNegocio([&] { ordenes.crearOrden(oExceso, detExceso); }),
                  "Multi-bobina: bloquea entrega cuando el stock combinado (1300 g) no alcanza para 1500 g");
        verificar(casi(inv.obtenerFilamento(b2.id)->pesoActualG, 300.0) &&
                      casi(inv.obtenerFilamento(b3.id)->pesoActualG, 1000.0),
                  "Multi-bobina: rechazo mantiene todas las bobinas intactas (atomicidad)");

        // Consumir hasta dejar todo el material bajo el umbral critico (< 150 g) si debe alertar por material
        Orden oBajoUmbral;
        oBajoUmbral.clienteId = cli.id;
        oBajoUmbral.descripcion = "Consumo hasta nivel critico del material";
        oBajoUmbral.estado = EstadoOrden::Entregado;
        std::vector<DetalleOrden> detBajo;
        detBajo.push_back(ordenes.crearLineaFilamento(b3.id, "Pieza grande", 1200.0));
        const std::vector<std::string> avisosMaterial = ordenes.crearOrden(oBajoUmbral, detBajo);
        verificar(avisosMaterial.size() == 1 && inv.contarCriticos() == 2 &&
                      avisosMaterial[0].find("material") != std::string::npos,
                  "Material completo: al bajar el stock combinado a 100 g emite 1 aviso por material y cuenta como 1 critico");
        ordenes.revertirACotizado(oBajoUmbral.id);
        ordenes.eliminar(oBajoUmbral.id);

        // Eliminar bobina agotada ya usada en orden entregada conserva historial y no bloquea
        inv.eliminarFilamento(b1.id);
        const auto consumosPostB1 = ordenes.obtenerConsumos(oMulti.id);
        verificar(!inv.obtenerFilamento(b1.id).has_value() &&
                      ordenes.obtenerDetalles(oMulti.id)[0].materialNombre == b2.nombreCompleto() &&
                      !consumosPostB1.empty() && consumosPostB1[0].filamentoId == 0 &&
                      consumosPostB1[0].nombreBobina == "PLA Negro (Kingroon)",
                  "Eliminar bobina usada en orden entregada funciona y conserva materialNombre en detalles/consumos");

        // Reasignacion automatica al eliminar bobina usada en cotizacion cuando existe otro rollo del mismo material
        Orden oReasig;
        oReasig.clienteId = cli.id;
        oReasig.descripcion = "Cotizacion con reemplazo";
        std::vector<DetalleOrden> detReasig;
        detReasig.push_back(ordenes.crearLineaFilamento(b2.id, "Soporte", 100.0));
        ordenes.crearOrden(oReasig, detReasig);
        inv.eliminarFilamento(b2.id);
        const std::vector<DetalleOrden> detDespues = ordenes.obtenerDetalles(oReasig.id);
        const std::vector<DetalleOrden> detMultiPostB2 = ordenes.obtenerDetalles(oMulti.id);
        verificar(!inv.obtenerFilamento(b2.id).has_value() && detDespues.size() == 1 &&
                      detDespues[0].filamentoId == b3.id && detMultiPostB2.size() == 1 &&
                      detMultiPostB2[0].filamentoId == 0 &&
                      detMultiPostB2[0].materialNombre == b2.nombreCompleto(),
                  "Eliminar bobina de cotizacion pendiente la reasigna automaticamente a otra bobina activa del mismo material");
        verificar(lanzaNegocio([&] { inv.eliminarFilamento(b3.id); }),
                  "Protege eliminacion cuando es la unica bobina activa restante de una cotizacion pendiente");
        ordenes.eliminar(oReasig.id);

        ordenes.revertirACotizado(oMulti.id);
        verificar(casi(inv.obtenerFilamento(b3.id)->pesoActualG, 1000.0) &&
                      ordenes.obtenerConsumos(oMulti.id).empty(),
                  "Multi-bobina: revertir tolera bobinas historicas eliminadas y limpia ConsumoFilamentoOrden");
        ordenes.eliminar(oMulti.id);

        // ---- Persistencia de logos en configuracion y cliente ----
        Configuracion cfgLogo = cfg.cargar();
        cfgLogo.logoTallerRuta = "assets/logos/taller_test.png";
        cfg.guardar(cfgLogo);
        verificar(cfg.cargar().logoTallerRuta == "assets/logos/taller_test.png",
                  "Logos: Configuracion persiste logoTallerRuta");

        Cliente cliLogo;
        cliLogo.nombre = "Empresa Logo SA";
        cliLogo.logoRuta = "assets/logos/cliente_test.jpg";
        clientes.crear(cliLogo);
        auto cliLeido = clientes.obtener(cliLogo.id);
        verificar(cliLeido && cliLeido->logoRuta == "assets/logos/cliente_test.jpg",
                  "Logos: Cliente persiste logoRuta");

        // =====================================================================
        // ---- Regresiones v1.3.0 ----
        // =====================================================================

        // 1) Util::leerNumero (LatAm + US + invalidos)
        double num = 0.0;
        verificar(Util::leerNumero("1.234,56", num) && casi(num, 1234.56, 0.001), "Util: leerNumero LatAm 1.234,56");
        verificar(Util::leerNumero("1,234.56", num) && casi(num, 1234.56, 0.001), "Util: leerNumero US 1,234.56");
        verificar(!Util::leerNumero("1,2,3", num) && !Util::leerNumero("1.23,45", num),
                  "Util: leerNumero rechaza separadores mal agrupados (1,2,3 / 1.23,45)");

        // 2) Util::leerTiempoHoras (acentuado y formatos invalidos)
        double tReg = 0.0;
        verificar(Util::leerTiempoHoras("1 día 2 horas", tReg) && casi(tReg, 26.0),
                  "Util: leerTiempoHoras soporta '1 día 2 horas' = 26 h");
        verificar(!Util::leerTiempoHoras("3h 30", tReg) && !Util::leerTiempoHoras("::", tReg) &&
                      !Util::leerTiempoHoras("1:2:3:4", tReg),
                  "Util: leerTiempoHoras rechaza '3h 30', '::' y '1:2:3:4'");

        // 3) Util::fechaValida estricto
        verificar(Util::fechaValida(db, "2026-02-28") &&
                      !Util::fechaValida(db, "2026-02-31") &&
                      !Util::fechaValida(db, "2026-1-5"),
                  "Util: fechaValida acepta 2026-02-28 y rechaza 2026-02-31 / 2026-1-5");

        // 4) Util::claveMaterialNormalizada con tildes y eñe
        verificar(Util::claveMaterialNormalizada("Árbol Ñoño") == Util::claveMaterialNormalizada("árbol ñoño"),
                  "Util: claveMaterialNormalizada pliega mayusculas UTF-8 con tildes y Ñ");

        // 5) Util::formatoCsv y Util::celdaCsv (anti-formula injection)
        verificar(Util::formatoCsv(12.5, 2) == "12,50", "Util: formatoCsv usa coma decimal (12,50)");
        verificar(Util::celdaCsv("=SUM(A1)") == "'=SUM(A1)" &&
                      Util::celdaCsv("+1") == "'+1" &&
                      Util::celdaCsv("-1") == "'-1" &&
                      Util::celdaCsv("@cmd") == "'@cmd" &&
                      Util::celdaCsv("a;\"b\"") == "\"a;\"\"b\"\"\"",
                  "Util: celdaCsv neutraliza formulas y escapa punto y coma/comillas");

        // 6) InventarioService::actualizarFilamento rechaza pesos negativos
        {
            Filamento fNeg = *inv.obtenerFilamento(abs.id);
            fNeg.pesoActualG = -5.0;
            verificar(lanzaNegocio([&] { inv.actualizarFilamento(fNeg); }),
                      "Inventario: actualizarFilamento rechaza pesoActualG negativo");
            fNeg = *inv.obtenerFilamento(abs.id);
            fNeg.pesoInicialG = -10.0;
            verificar(lanzaNegocio([&] { inv.actualizarFilamento(fNeg); }),
                      "Inventario: actualizarFilamento rechaza pesoInicialG negativo");
        }

        // 7) Eliminar bobina comprada en caja NO duplica el gasto en costoTallerUsd
        {
            Filamento tmp;
            tmp.material = "TPU"; tmp.marca = "Sunlu"; tmp.color = "Rojo";
            tmp.pesoInicialG = 500.0; tmp.pesoActualG = 500.0; tmp.costoPorGramo = 0.04;
            inv.crearFilamento(tmp, true); // egreso de $20 con es_compra_inventario = 1
            const ResumenCaja antesDel = caja.resumenMes("");
            inv.eliminarFilamento(tmp.id);
            const ResumenCaja despuesDel = caja.resumenMes("");
            verificar(casi(despuesDel.costoTallerUsd, antesDel.costoTallerUsd) &&
                          casi(despuesDel.egresosUsd, antesDel.egresosUsd),
                      "Contabilidad: eliminar bobina comprada no duplica gasto en costoTallerUsd");
        }

        // 8) Billeteras de divisas (USDT / USD Fisico) y snapshot tasaBcvRef
        {
            Configuracion cFx = cfg.cargar();
            cFx.tasaCambio = 40.0;
            cfg.guardar(cFx);
            caja.registrarIngreso("Venta directa", "Fondo Bs FX", 4000.0, Moneda::Local);
            Id idCu = caja.registrarCompraDivisa("USDT (Binance)", 10.0, 50.0);    // 500 Bs -> 12.50 BCV vs 10 = diff 2.50
            Id idCf = caja.registrarCompraDivisa("USD en Físico", 5.0, 48.0);     // 240 Bs -> 6.00 BCV vs 5 = diff 1.00
            const ResumenCaja rFx1 = caja.resumenMes("");
            const double bsAntesGastoUsdt = rFx1.bsDisponibles;
            const double usdtAntes = rFx1.usdtCompradosUsd;
            const double fisAntes = rFx1.fisicoCompradosUsd;

            Id idEgUsdt = caja.registrarEgreso("Repuestos", "Boquilla Binance", 4.0, Moneda::USD, "", "", MonedaPago::USDT);
            Id idEgFis = caja.registrarEgreso("Herramientas", "Pinzas efectivo", 2.0, Moneda::USD, "", "", MonedaPago::UsdFisico);
            const ResumenCaja rFx2 = caja.resumenMes("");
            verificar(casi(rFx2.usdtCompradosUsd, usdtAntes - 4.0) &&
                          casi(rFx2.fisicoCompradosUsd, fisAntes - 2.0) &&
                          casi(rFx2.bsDisponibles, bsAntesGastoUsdt),
                      "Billeteras FX: egresos en USDT/USD Fisico descuentan de su billetera sin tocar Bs");

            // Cambiar tasa BCV despues de la compra NO debe alterar el diferencial historico
            const double diffAntes = rFx2.diferencialCambiarioUsd;
            cFx.tasaCambio = 80.0;
            cfg.guardar(cFx);
            const ResumenCaja rFx3 = caja.resumenMes("");
            verificar(casi(rFx3.diferencialCambiarioUsd, diffAntes),
                      "Billeteras FX: cambiar tasa BCV preserva diferencial cambiario via tasa_bcv_ref");

            caja.eliminar(idEgUsdt);
            caja.eliminar(idEgFis);
            caja.eliminar(idCu);
            caja.eliminar(idCf);
            cFx.tasaCambio = 40.0;
            cfg.guardar(cFx);
        }

        // 9) Editar orden entregada tras eliminar su bobina y desactivar su cliente (sin cambiar demanda de filamento)
        //    + obtenerCobroOrden devuelve tasa historica
        {
            Cliente cliHist;
            cliHist.nombre = "Cliente Temporal Hist";
            clientes.crear(cliHist);

            Filamento fHist;
            fHist.material = "ASA"; fHist.marca = "Poly"; fHist.color = "Blanco";
            fHist.pesoInicialG = 100.0; fHist.pesoActualG = 100.0; fHist.costoPorGramo = 0.05;
            inv.crearFilamento(fHist, false);

            Configuracion cH = cfg.cargar();
            cH.tasaCambio = 42.5;
            cfg.guardar(cH);

            Orden oH;
            oH.clienteId = cliHist.id;
            oH.descripcion = "Orden Historica";
            oH.estado = EstadoOrden::Entregado;
            oH.precioFinalUsd = 15.0;
            oH.notasInternas = "nota privada inicial";
            std::vector<DetalleOrden> detH;
            detH.push_back(ordenes.crearLineaFilamento(fHist.id, "Soporte ASA", 25.0));
            ordenes.crearOrden(oH, detH);

            auto cobroH = ordenes.obtenerCobroOrden(oH.id);
            verificar(cobroH.has_value() && casi(cobroH->tasaCambio, 42.5, 0.001),
                      "Ordenes: obtenerCobroOrden devuelve la tasa historica al entregar (42.5)");

            // Cambiar tasa, eliminar bobina y desactivar cliente
            cH.tasaCambio = 55.0;
            cfg.guardar(cH);
            inv.eliminarFilamento(fHist.id);
            clientes.cambiarActivo(cliHist.id, false);

            Orden oHEd = *ordenes.obtener(oH.id);
            std::vector<DetalleOrden> detHEd = ordenes.obtenerDetalles(oH.id);
            oHEd.notasInternas = "nota privada editada";
            ordenes.actualizarOrden(oHEd, detHEd);

            auto oHPost = ordenes.obtener(oH.id);
            verificar(oHPost.has_value() && oHPost->inventarioDescontado &&
                          oHPost->notasInternas == "nota privada editada",
                      "Ordenes: editar orden entregada con bobina borrada y cliente inactivo conserva inventario y actualiza notasInternas");
        }

        // 10) MaquinaService::eliminar se bloquea si tiene mermas registradas
        {
            Maquina mqMerma;
            mqMerma.nombre = "Ender Merma Test";
            mqMerma.tarifaHoraUsd = 0.30;
            maquinas.crear(mqMerma);

            MermaFilamento mMq;
            mMq.filamentoId = abs.id;
            mMq.maquinaId = mqMerma.id;
            mMq.gramos = 5.0;
            mMq.motivo = "Prueba bloqueo maquina";
            inv.registrarMerma(mMq);

            verificar(lanzaNegocio([&] { maquinas.eliminar(mqMerma.id); }),
                      "Maquinas: no se elimina una maquina con mermas registradas");
            inv.eliminarMerma(mMq.id, true);
            maquinas.eliminar(mqMerma.id);
            verificar(!maquinas.obtener(mqMerma.id).has_value(),
                      "Maquinas: una vez eliminada la merma, si se permite eliminar la maquina");
        }
    } catch (const std::exception& e) {
        std::cout << "[FALLO] Excepcion: " << e.what() << "\n";
        ++fallos;
    }
    std::cout << "\n" << (fallos == 0 ? "TODAS LAS PRUEBAS PASARON" : "HAY PRUEBAS FALLIDAS") << "\n";
    return fallos == 0 ? 0 : 1;
}
