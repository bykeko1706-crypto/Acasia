// =============================================================================
//  Acasia - ReporteExport.cpp  (Exportacion HTML/PDF, WhatsApp y CSV)
// =============================================================================
#include "ReporteExport.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <ctime>

#include "OrdenService.h"
#include "UiUtil.h"
#include "Util.h"

namespace ReporteExport {

namespace {

std::string fechaHoraActual() {
    std::time_t ahora = std::time(nullptr);
    std::tm tmLocal = {};
    localtime_s(&tmLocal, &ahora);
    char buf[32] = "";
    std::snprintf(buf, sizeof(buf), "%04d-%02d-%02d %02d:%02d",
                  tmLocal.tm_year + 1900, tmLocal.tm_mon + 1, tmLocal.tm_mday,
                  tmLocal.tm_hour, tmLocal.tm_min);
    return buf;
}

std::string montoNegativoHtml(double montoUsd) {
    const double r = Util::redondear(montoUsd);
    if (std::fabs(r) < 0.005) return Ui::usd(0.0);
    return Ui::usd(-r);
}

std::string montoCsvConSigno(double monto, int decimales = 2) {
    return Util::formatoCsv(monto, decimales);
}

}  // namespace

void calcularPreciosVentaLineas(const std::vector<DetalleOrden>& lineas,
                                double horasImpresion,
                                double tarifaHoraUsd,
                                double margenPorcentaje,
                                double precioFinalManualUsd,
                                std::vector<double>& unitariosOut,
                                std::vector<double>& subtotalesOut) {
    const size_t n = lineas.size();
    unitariosOut.assign(n, 0.0);
    subtotalesOut.assign(n, 0.0);
    if (n == 0) return;

    double sumaVenta = 0.0;
    for (size_t i = 0; i < n; ++i) {
        subtotalesOut[i] = OrdenService::calcularSubtotalVentaLinea(
            lineas[i], horasImpresion, tarifaHoraUsd, margenPorcentaje, lineas);
        sumaVenta += subtotalesOut[i];
    }

    const bool hayFinalManual = precioFinalManualUsd > 0.0;
    const double totalUsd = Util::redondear(precioFinalManualUsd);

    double acumulado = 0.0;
    for (size_t i = 0; i < n; ++i) {
        const DetalleOrden& d = lineas[i];
        const double cant = d.cantidad > 0.0 ? d.cantidad : 1.0;

        if (hayFinalManual && totalUsd > 0.0) {
            if (i + 1 == n) {
                subtotalesOut[i] = std::max(0.0, Util::redondear(totalUsd - acumulado));
            } else if (sumaVenta > 0.0) {
                subtotalesOut[i] = Util::redondear(totalUsd * (subtotalesOut[i] / sumaVenta));
                acumulado += subtotalesOut[i];
            } else {
                subtotalesOut[i] = Util::redondear(totalUsd / static_cast<double>(n));
                acumulado += subtotalesOut[i];
            }
            unitariosOut[i] = Util::redondear(subtotalesOut[i] / cant);
        } else {
            unitariosOut[i] = d.precioManualUnitarioUsd > 0.0
                                  ? Util::redondear(d.precioManualUnitarioUsd)
                                  : Util::redondear(subtotalesOut[i] / cant);
        }
    }
}

std::string generarCotizacionHtml(const Orden& orden,
                                  const std::vector<DetalleOrden>& lineas,
                                  const std::optional<Cliente>& cliente,
                                  const Configuracion& cfg,
                                  double tasaDocumento,
                                  double totalLocalDocumento,
                                  bool mostrarPeso,
                                  const std::string& logoTallerDataUri,
                                  const std::string& logoClienteDataUri) {
    const bool entregada = (orden.estado == EstadoOrden::Entregado);
    const double totalUsd = orden.precioEfectivoUsd();
    const double tasa = tasaDocumento > 0.0 ? tasaDocumento : (cfg.tasaCambio > 0.0 ? cfg.tasaCambio : 1.0);
    const double totalLocal = totalLocalDocumento > 0.0 ? Util::redondear(totalLocalDocumento)
                                                        : Util::redondear(totalUsd * tasa);
    const std::string sim = cfg.monedaLocal.empty() ? std::string("Bs") : cfg.monedaLocal;
    const std::string etqTasa = entregada ? (sim == "Bs" ? "Tasa aplicada (BCV):" : "Tasa aplicada:")
                                          : (sim == "Bs" ? "Tasa de referencia (BCV):" : "Tasa de referencia:");
    const std::string fechaDoc = entregada
                                     ? (orden.fechaCompletada.empty() ? Ui::soloFecha(orden.fechaCreacion)
                                                                      : Ui::soloFecha(orden.fechaCompletada))
                                     : Ui::soloFecha(orden.fechaCreacion);

    std::vector<double> unitarios;
    std::vector<double> subtotales;
    calcularPreciosVentaLineas(lineas, orden.horasImpresion, orden.tarifaHoraUsd,
                               orden.margenPorcentaje, orden.precioFinalUsd, unitarios, subtotales);

    std::string html = R"HTML(<!DOCTYPE html>
<html lang="es">
<head>
<meta charset="UTF-8">
<title>)HTML" + Util::escaparHtml(cfg.nombreTaller) + " - Orden #" + std::to_string(orden.id) + R"HTML(</title>
<style>
  body { font-family: 'Segoe UI', system-ui, sans-serif; background: #f1f5f9; color: #0f172a; margin: 0; padding: 32px; }
  .hoja { max-width: 820px; margin: 0 auto; background: #fff; border-radius: 12px; padding: 36px 42px; box-shadow: 0 4px 20px rgba(15,23,42,0.08); }
  .cabecera { display: flex; justify-content: space-between; align-items: flex-start; border-bottom: 2px solid #e2e8f0; padding-bottom: 20px; margin-bottom: 24px; gap: 16px; }
  .empresa-wrap { display: flex; align-items: center; gap: 16px; }
  .logo-taller { max-width: 150px; max-height: 76px; width: auto; height: auto; object-fit: contain; border-radius: 6px; }
  .empresa h1 { margin: 0 0 6px 0; font-size: 26px; color: #1e293b; }
  .empresa p { margin: 2px 0; color: #64748b; font-size: 13px; }
  .insignia { display: inline-block; padding: 6px 14px; border-radius: 999px; font-weight: 700; font-size: 12px; text-transform: uppercase; letter-spacing: 0.5px; }
  .cotizado { background: #dbeafe; color: #1d4ed8; }
  .entregado { background: #dcfce7; color: #15803d; }
  .bloques { display: grid; grid-template-columns: 1fr 1fr; gap: 20px; margin-bottom: 24px; }
  .bloque { background: #f8fafc; border: 1px solid #e2e8f0; border-radius: 8px; padding: 14px 18px; }
  .bloque-cliente-hdr { display: flex; justify-content: space-between; align-items: flex-start; gap: 12px; }
  .logo-cliente { max-width: 96px; max-height: 52px; width: auto; height: auto; object-fit: contain; border-radius: 4px; flex-shrink: 0; }
  .bloque h3 { margin: 0 0 8px 0; font-size: 12px; text-transform: uppercase; color: #64748b; letter-spacing: 0.5px; }
  .bloque p { margin: 4px 0; font-size: 14px; }
  table { width: 100%; border-collapse: collapse; margin-bottom: 24px; }
  th { background: #0f172a; color: #fff; text-align: left; padding: 10px 14px; font-size: 13px; }
  td { padding: 11px 14px; border-bottom: 1px solid #e2e8f0; font-size: 14px; }
  .der { text-align: right; }
  .totales { margin-left: auto; width: 350px; background: #f0fdf4; border: 1px solid #bbf7d0; border-radius: 10px; padding: 16px 20px; }
  .totales .fila { display: flex; justify-content: space-between; margin: 6px 0; font-size: 14px; }
  .totales .principal { font-size: 21px; font-weight: 700; color: #15803d; border-top: 1px solid #bbf7d0; padding-top: 8px; margin-top: 8px; }
  .acciones { text-align: center; margin-bottom: 20px; }
  .btn { background: #2563eb; color: #fff; border: none; padding: 10px 22px; border-radius: 8px; font-weight: 600; cursor: pointer; font-size: 14px; }
  @media print { body { background: #fff; padding: 0; } .hoja { box-shadow: none; padding: 10px; } .acciones { display: none; } }
</style>
</head>
<body>
<div class="acciones">
  <button class="btn" onclick="window.print()">Imprimir o Guardar como PDF</button>
</div>
<div class="hoja">
  <div class="cabecera">
    <div class="empresa-wrap">)HTML" +
                       (logoTallerDataUri.empty()
                            ? std::string()
                            : ("<img class=\"logo-taller\" src=\"" + logoTallerDataUri + "\" alt=\"Logo del taller\">")) +
                       R"HTML(
      <div class="empresa">
        <h1>)HTML" + Util::escaparHtml(cfg.nombreTaller) + R"HTML(</h1>
        <p>Servicio Profesional de Impresión 3D y Manufactura Aditiva</p>)HTML";

    if (!cfg.rifTaller.empty()) html += "<p>RIF / NIT: " + Util::escaparHtml(cfg.rifTaller) + "</p>";
    if (!cfg.telefonoTaller.empty()) html += "<p>Contacto: " + Util::escaparHtml(cfg.telefonoTaller) + "</p>";
    if (!cfg.direccionTaller.empty()) html += "<p>" + Util::escaparHtml(cfg.direccionTaller) + "</p>";

    html += R"HTML(
      </div>
    </div>
    <div style="text-align:right;">
      <span class="insignia )HTML" + std::string(entregada ? "entregado" : "cotizado") + R"HTML(">)HTML" +
            std::string(entregada ? "NOTA DE ENTREGA / PAGADO" : "COTIZACIÓN DE IMPRESIÓN 3D") + R"HTML(</span>
      <h2 style="margin:10px 0 4px 0;">Orden N° )HTML" + std::to_string(orden.id) + R"HTML(</h2>)HTML";
    if (!fechaDoc.empty()) {
        html += "<p style=\"margin:0;font-size:13px;color:#64748b;\">Fecha: " + Util::escaparHtml(fechaDoc) + "</p>";
    }
    html += R"HTML(
    </div>
  </div>
  <div class="bloques">
    <div class="bloque">
      <h3>Cliente</h3>
      <div class="bloque-cliente-hdr">
        <div>
          <p><strong>)HTML" + Util::escaparHtml(cliente ? cliente->nombre : orden.clienteNombre) + R"HTML(</strong></p>)HTML";
    if (cliente && !cliente->documento.empty()) {
        html += "<p>Cédula / RIF: " + Util::escaparHtml(cliente->documento) + "</p>";
    }
    if (cliente && !cliente->telefono.empty()) {
        html += "<p>Teléfono: " + Util::escaparHtml(cliente->telefono) + "</p>";
    }
    if (cliente && !cliente->correo.empty()) {
        html += "<p>Correo: " + Util::escaparHtml(cliente->correo) + "</p>";
    }

    html += R"HTML(
        </div>)HTML" +
            (logoClienteDataUri.empty()
                 ? std::string()
                 : ("<img class=\"logo-cliente\" src=\"" + logoClienteDataUri + "\" alt=\"Logo del cliente\">")) +
            R"HTML(
      </div>
    </div>
    <div class="bloque">
      <h3>Detalles del Proyecto 3D</h3>
      <p><strong>)HTML" + Util::escaparHtml(orden.descripcion) + R"HTML(</strong></p>)HTML";
    if (orden.horasImpresion > 0) {
        html += "<p>Tiempo de fabricación: " + Ui::numeroCorto(orden.horasImpresion, 2) + " horas</p>";
    }
    if (!orden.maquinaNombre.empty()) {
        html += "<p>Máquina: " + Util::escaparHtml(orden.maquinaNombre) + "</p>";
    }
    if (!orden.notas.empty()) {
        html += "<p>Notas: " + Util::escaparHtml(orden.notas) + "</p>";
    }

    html += R"HTML(
    </div>
  </div>
  <table>
    <thead>
      <tr>
        <th>Pieza / Descripción</th>)HTML";
    if (mostrarPeso) {
        html += "<th>Detalle de Peso</th>";
    }
    html += R"HTML(
        <th class="der">Cantidad</th>
        <th class="der">Precio Unitario</th>
        <th class="der">Subtotal</th>
      </tr>
    </thead>
    <tbody>)HTML";

    if (!lineas.empty()) {
        for (size_t i = 0; i < lineas.size(); ++i) {
            const DetalleOrden& d = lineas[i];
            const std::string nombrePieza = !d.descripcion.empty() ? d.descripcion : orden.descripcion;

            html += "<tr><td><strong>" + Util::escaparHtml(nombrePieza) + "</strong></td>";
            if (mostrarPeso) {
                const std::string detPeso =
                    d.tipoLinea == TipoLinea::Filamento
                        ? (Ui::numeroCorto(d.gramosPieza + d.gramosPurgaSoporte, 1) + " g/u (" +
                           Ui::numeroCorto(d.gramosTotales(), 1) + " g total)")
                        : "—";
                html += "<td>" + Util::escaparHtml(detPeso) + "</td>";
            }
            html += "<td class=\"der\">" + Ui::numeroCorto(d.cantidad, 2) + "</td>"
                    "<td class=\"der\">" + Util::escaparHtml(Ui::usd(unitarios[i])) + "</td>"
                    "<td class=\"der\"><strong>" + Util::escaparHtml(Ui::usd(subtotales[i])) + "</strong></td></tr>";
        }
    } else {
        html += "<tr><td><strong>" + Util::escaparHtml(orden.descripcion) + "</strong></td>";
        if (mostrarPeso) html += "<td>—</td>";
        html += "<td class=\"der\">1</td>"
                "<td class=\"der\">" + Util::escaparHtml(Ui::usd(totalUsd)) + "</td>"
                "<td class=\"der\"><strong>" + Util::escaparHtml(Ui::usd(totalUsd)) + "</strong></td></tr>";
    }

    html += R"HTML(
    </tbody>
  </table>
  <div class="totales">
    <div class="fila principal">
      <span>Total Referencia (USD):</span>
      <span>Ref. )HTML" + Util::escaparHtml(Ui::usd(totalUsd)) + R"HTML(</span>
    </div>
    <div class="fila">
      <span>Equivalente ()HTML" + Util::escaparHtml(sim) + R"HTML():</span>
      <span><strong>)HTML" + Util::escaparHtml(Ui::local(totalLocal, sim)) + R"HTML(</strong></span>
    </div>
    <div class="fila" style="color:#64748b;font-size:12px;">
      <span>)HTML" + Util::escaparHtml(etqTasa) + R"HTML(</span>
      <span>1 USD = )HTML" + Ui::numeroCorto(tasa, 2) + " " + Util::escaparHtml(sim) + R"HTML(</span>
    </div>
  </div>
</div>
</body>
</html>)HTML";
    return html;
}

std::string generarResumenWhatsApp(const Orden& orden,
                                   const std::vector<DetalleOrden>& lineas,
                                   const std::optional<Cliente>& cliente,
                                   const Configuracion& cfg,
                                   double tasaDocumento,
                                   double totalLocalDocumento,
                                   bool mostrarPeso) {
    const bool entregada = (orden.estado == EstadoOrden::Entregado);
    const double totalUsd = orden.precioEfectivoUsd();
    const double tasa = tasaDocumento > 0.0 ? tasaDocumento : (cfg.tasaCambio > 0.0 ? cfg.tasaCambio : 1.0);
    const double totalLocal = totalLocalDocumento > 0.0 ? Util::redondear(totalLocalDocumento)
                                                        : Util::redondear(totalUsd * tasa);
    const std::string sim = cfg.monedaLocal.empty() ? std::string("Bs") : cfg.monedaLocal;
    const std::string fechaDoc = entregada
                                     ? (orden.fechaCompletada.empty() ? Ui::soloFecha(orden.fechaCreacion)
                                                                      : Ui::soloFecha(orden.fechaCompletada))
                                     : Ui::soloFecha(orden.fechaCreacion);

    std::vector<double> unitarios;
    std::vector<double> subtotales;
    calcularPreciosVentaLineas(lineas, orden.horasImpresion, orden.tarifaHoraUsd,
                               orden.margenPorcentaje, orden.precioFinalUsd, unitarios, subtotales);

    std::string txt = "*" + cfg.nombreTaller + "*\r\n";
    txt += (entregada ? "*NOTA DE ENTREGA N° " : "*COTIZACIÓN 3D N° ") + std::to_string(orden.id) + "*\r\n";
    if (!fechaDoc.empty()) txt += "Fecha: " + fechaDoc + "\r\n";
    txt += "Cliente: " + (cliente ? cliente->nombre : orden.clienteNombre) + "\r\n";
    txt += "Proyecto: *" + orden.descripcion + "*\r\n";
    if (!orden.maquinaNombre.empty()) txt += "Máquina: " + orden.maquinaNombre + "\r\n";
    if (!orden.notas.empty()) txt += "Notas: " + orden.notas + "\r\n";
    txt += "\r\n*Desglose:*\r\n";

    if (!lineas.empty()) {
        for (size_t i = 0; i < lineas.size(); ++i) {
            const DetalleOrden& d = lineas[i];
            const std::string nombrePieza = !d.descripcion.empty() ? d.descripcion : orden.descripcion;
            txt += "• " + Ui::numeroCorto(d.cantidad, 2) + "x " + nombrePieza;
            if (mostrarPeso && d.tipoLinea == TipoLinea::Filamento) {
                txt += " (" + Ui::numeroCorto(d.gramosPieza + d.gramosPurgaSoporte, 1) + " g/u)";
            }
            txt += " — " + Ui::usd(unitarios[i]) + " c/u = *" + Ui::usd(subtotales[i]) + "*\r\n";
        }
    } else {
        txt += "• 1x " + orden.descripcion + " = *" + Ui::usd(totalUsd) + "*\r\n";
    }

    txt += "\r\n*TOTAL REF.: " + Ui::usd(totalUsd) + "*\r\n";
    txt += "Equivalente: *" + Ui::local(totalLocal, sim) + "* (Tasa" + (entregada ? " aplicada: " : ": ") +
           Ui::numeroCorto(tasa, 2) + " " + sim + "/USD)";
    return txt;
}

std::string generarInformeEjecutivoHtml(const ResumenCaja& r,
                                        const std::string& etiquetaPeriodo,
                                        const Configuracion& cfg,
                                        const std::vector<ResumenMaquina>& maqs,
                                        const std::vector<Filamento>& todasBobinas,
                                        const std::vector<Filamento>& criticas,
                                        const std::vector<MermaFilamento>& mermasPeriodo,
                                        const std::string& logoTallerDataUri) {
    const double costoProdGastos = std::max(0.0, Util::redondear(r.costoTallerUsd - r.perdidaMermaUsd));
    double valorInvUsd = 0.0;
    double kgTotales = 0.0;
    for (const Filamento& f : todasBobinas) {
        valorInvUsd += f.valorRestanteUsd();
        kgTotales += f.pesoActualG / 1000.0;
    }

    const double tasaRef = cfg.tasaCambio > 0.0 ? cfg.tasaCambio : 1.0;
    const std::string sim = cfg.monedaLocal.empty() ? std::string("Bs") : cfg.monedaLocal;
    const std::string etqTasa = Ui::etiquetaTasaRef(sim);
    const std::string nombreTaller = cfg.nombreTaller.empty() ? std::string("Acasia") : cfg.nombreTaller;
    const std::string fechaEmision = fechaHoraActual();

    std::string html = R"HTML(<!DOCTYPE html>
<html lang="es">
<head>
<meta charset="UTF-8">
<title>Informe Ejecutivo — )HTML" + Util::escaparHtml(nombreTaller) + R"HTML(</title>
<style>
  * { box-sizing: border-box; }
  body { font-family: 'Segoe UI', Arial, sans-serif; color: #1c1917; background: #f5f5f4; margin: 0; padding: 26px; }
  .acciones { text-align: center; margin-bottom: 18px; }
  .btn { background: #c45c4c; color: #fff; border: none; padding: 10px 22px; border-radius: 8px; font-weight: 600; cursor: pointer; font-size: 14px; }
  .hoja { max-width: 960px; margin: 0 auto; background: #fff; border-radius: 12px; padding: 34px 38px; box-shadow: 0 10px 30px rgba(0,0,0,0.08); }
  .cabecera { display: flex; justify-content: space-between; align-items: flex-start; border-bottom: 2px solid #e7e5e4; padding-bottom: 16px; margin-bottom: 22px; gap: 16px; }
  .cabecera-izq { display: flex; align-items: center; gap: 14px; }
  .logo-taller { max-width: 140px; max-height: 70px; width: auto; height: auto; object-fit: contain; border-radius: 6px; }
  h1 { margin: 0 0 4px 0; font-size: 24px; color: #181a24; }
  .sub { margin: 2px 0; color: #57534e; font-size: 13px; }
  .badge { display: inline-block; padding: 6px 12px; border-radius: 999px; font-size: 12px; font-weight: 700; background: #fef3c7; color: #92400e; }
  .grid4 { display: grid; grid-template-columns: repeat(4, 1fr); gap: 12px; margin-bottom: 20px; }
  .kpi { background: #fafaf9; border: 1px solid #e7e5e4; border-top: 3px solid #e07a68; border-radius: 8px; padding: 12px 14px; }
  .kpi.verde { border-top-color: #16a34a; }
  .kpi.rojo { border-top-color: #dc2626; }
  .kpi.azul { border-top-color: #2563eb; }
  .kpi .lbl { font-size: 11px; text-transform: uppercase; letter-spacing: .5px; color: #78716c; font-weight: 700; }
  .kpi .val { font-size: 20px; font-weight: 700; margin: 5px 0 3px 0; color: #1c1917; }
  .kpi .sec { font-size: 12px; color: #57534e; }
  h2 { font-size: 15px; margin: 22px 0 10px 0; color: #181a24; border-left: 4px solid #e07a68; padding-left: 10px; }
  .grid2 { display: grid; grid-template-columns: 1fr 1fr; gap: 16px; margin-bottom: 18px; }
  .caja-info { background: #fafaf9; border: 1px solid #e7e5e4; border-radius: 8px; padding: 14px 16px; }
  .fila { display: flex; justify-content: space-between; padding: 5px 0; font-size: 13px; border-bottom: 1px dashed #e7e5e4; }
  .fila:last-child { border-bottom: none; }
  .fila.total { font-weight: 700; font-size: 14px; color: #15803d; padding-top: 8px; }
  table { width: 100%; border-collapse: collapse; margin-top: 6px; font-size: 13px; }
  th { background: #f5f5f4; color: #44403c; text-align: left; padding: 8px 10px; border-bottom: 2px solid #d6d3d1; font-size: 11px; text-transform: uppercase; }
  td { padding: 8px 10px; border-bottom: 1px solid #e7e5e4; }
  .der { text-align: right; }
  .tag-ok { color: #15803d; font-weight: 600; }
  .tag-warn { color: #b45309; font-weight: 600; }
  .tag-crit { color: #dc2626; font-weight: 700; }
  .nota-pie { margin-top: 22px; font-size: 12px; color: #78716c; text-align: center; border-top: 1px solid #e7e5e4; padding-top: 12px; }
  @media print { body { background: #fff; padding: 0; } .hoja { box-shadow: none; padding: 12px; } .acciones { display: none; } }
</style>
</head>
<body>
<div class="acciones">
  <button class="btn" onclick="window.print()">Imprimir / Guardar Informe como PDF</button>
</div>
<div class="hoja">
  <div class="cabecera">
    <div class="cabecera-izq">)HTML" +
                       (logoTallerDataUri.empty()
                            ? std::string()
                            : ("<img class=\"logo-taller\" src=\"" + logoTallerDataUri + "\" alt=\"Logo del taller\">")) +
                       R"HTML(
      <div>
        <h1>)HTML" + Util::escaparHtml(nombreTaller) + R"HTML( — Informe Ejecutivo</h1>
        <p class="sub">Reporte Operativo, Financiero, Multimoneda y de Producción 3D</p>)HTML";
    if (!cfg.rifTaller.empty()) html += "<p class=\"sub\">RIF / NIT: " + Util::escaparHtml(cfg.rifTaller) + "</p>";
    html += R"HTML(
      </div>
    </div>
    <div style="text-align:right;">
      <span class="badge">PERIODO: )HTML" + Util::escaparHtml(etiquetaPeriodo) + R"HTML(</span>
      <p class="sub" style="margin-top:8px;">Emitido: )HTML" + Util::escaparHtml(fechaEmision) + R"HTML(</p>
      <p class="sub">)HTML" + Util::escaparHtml(etqTasa) + R"HTML( vigente: <strong>1 USD = )HTML" +
            Ui::numeroCorto(tasaRef, 2) + " " + Util::escaparHtml(sim) + R"HTML(</strong></p>
    </div>
  </div>

  <div class="grid4">
    <div class="kpi verde">
      <div class="lbl">Ingresos del Periodo</div>
      <div class="val">)HTML" + Util::escaparHtml(Ui::usd(r.ingresosUsd)) + R"HTML(</div>
      <div class="sec">)HTML" + Util::escaparHtml(Ui::local(r.ingresosLocal, sim)) + R"HTML( (Hist.)</div>
    </div>
    <div class="kpi rojo">
      <div class="lbl">Salidas / Gastos</div>
      <div class="val">)HTML" + Util::escaparHtml(Ui::usd(r.egresosUsd)) + R"HTML(</div>
      <div class="sec">)HTML" + Util::escaparHtml(Ui::local(r.egresosLocal, sim)) + R"HTML(</div>
    </div>
    <div class="kpi azul">
      <div class="lbl">Saldo Divisas (USD)</div>
      <div class="val">)HTML" + Util::escaparHtml(Ui::usd(r.divisasCompradasUsd)) + R"HTML(</div>
      <div class="sec">USDT: )HTML" + Util::escaparHtml(Ui::usd(r.usdtCompradosUsd)) + " | Físico: " +
            Util::escaparHtml(Ui::usd(r.fisicoCompradosUsd)) + R"HTML(</div>
    </div>
    <div class="kpi">
      <div class="lbl">Disponible ()HTML" + Util::escaparHtml(sim) + R"HTML()</div>
      <div class="val">)HTML" + Util::escaparHtml(Ui::local(r.bsDisponibles, sim)) + R"HTML(</div>
      <div class="sec">Convertidos: )HTML" + Util::escaparHtml(Ui::local(r.bsConvertidos, sim)) + R"HTML(</div>
    </div>
  </div>

  <div class="grid2">
    <div class="caja-info">
      <h2 style="margin-top:0;">Rentabilidad Real y Reposición</h2>
      <div class="fila"><span>Ingresos operativos del periodo</span><strong>)HTML" + Util::escaparHtml(Ui::usd(r.ingresosUsd)) + R"HTML(</strong></div>
      <div class="fila"><span>Salidas / compras registradas en caja</span><span>)HTML" + Util::escaparHtml(montoNegativoHtml(r.egresosUsd)) + R"HTML(</span></div>
      <div class="fila"><span>Costo producción y gastos (filamento + luz + desgaste)</span><span>)HTML" + Util::escaparHtml(montoNegativoHtml(costoProdGastos)) + R"HTML(</span></div>
      <div class="fila"><span>Pérdida por merma / fallos ()HTML" + Util::formato(r.mermaGramos, 1) + " g · " + std::to_string(r.numMermas) + R"HTML( reg.)</span><span>)HTML" + Util::escaparHtml(montoNegativoHtml(r.perdidaMermaUsd)) + R"HTML(</span></div>
      <div class="fila"><span>Diferencial por tasa en compra de divisas</span><span>)HTML" + Util::escaparHtml(montoNegativoHtml(r.diferencialCambiarioUsd)) + R"HTML(</span></div>
      <div class="fila total"><span>Ganancia neta que queda al taller</span><span>)HTML" + Util::escaparHtml(Ui::usd(r.gananciaRealTallerUsd)) +
            " (" + Util::escaparHtml(Ui::local(Util::redondear(r.gananciaRealTallerUsd * tasaRef), sim)) + R"HTML()</span></div>
    </div>
    <div class="caja-info">
      <h2 style="margin-top:0;">Patrimonio en Caja e Inventario</h2>
      <div class="fila"><span>Divisas resguardadas (USDT Binance + USD Físico)</span><strong>)HTML" + Util::escaparHtml(Ui::usd(r.divisasCompradasUsd)) + R"HTML(</strong></div>
      <div class="fila"><span>Saldo neto en )HTML" + Util::escaparHtml(sim) + R"HTML(</span><span>)HTML" + Util::escaparHtml(Ui::local(r.bsDisponibles, sim)) + R"HTML(</span></div>
      <div class="fila"><span>Valor real estimado en caja (USD)</span><strong>)HTML" + Util::escaparHtml(Ui::usd(r.valorRealCajaUsd)) + R"HTML(</strong></div>
      <div class="fila"><span>Filamento activo disponible</span><span>)HTML" + Util::formato(kgTotales, 2) + " kg (" + std::to_string(todasBobinas.size()) + R"HTML( bobinas)</span></div>
      <div class="fila total"><span>Capital invertido en stock 3D</span><span>)HTML" + Util::escaparHtml(Ui::usd(valorInvUsd)) + R"HTML(</span></div>
    </div>
  </div>

  <h2>Rendimiento del Parque de Máquinas 3D</h2>
  <table>
    <thead>
      <tr>
        <th>Máquina / Impresora</th>
        <th>Estado</th>
        <th class="der">Tarifa/h</th>
        <th class="der">Órdenes Entreg.</th>
        <th class="der">Horas Uso</th>
        <th class="der">Generado Mes</th>
        <th class="der">Histórico</th>
        <th class="der">Rend. $/h</th>
        <th class="der">Cola Pend.</th>
      </tr>
    </thead>
    <tbody>)HTML";

    if (maqs.empty()) {
        html += "<tr><td colspan=\"9\" style=\"text-align:center;color:#78716c;\">Sin máquinas registradas todavía.</td></tr>";
    } else {
        double totHoras = 0.0, totMes = 0.0, totHist = 0.0;
        int totEnt = 0, totCola = 0;
        for (const ResumenMaquina& rm : maqs) {
            totHoras += rm.horasUso;
            totMes += rm.generadoMesUsd;
            totHist += rm.generadoUsd;
            totEnt += rm.ordenesEntregadas;
            totCola += rm.ordenesEnCola;

            std::string nombreM = rm.maquina.nombre;
            if (!rm.maquina.modelo.empty()) nombreM += " (" + rm.maquina.modelo + ")";

            html += "<tr><td><strong>" + Util::escaparHtml(nombreM) + "</strong></td>";
            html += "<td>" + std::string(rm.maquina.activo ? "<span class=\"tag-ok\">Activa</span>"
                                                           : "<span class=\"tag-warn\">Inactiva</span>") + "</td>";
            html += "<td class=\"der\">" + Util::escaparHtml(Ui::usd(rm.maquina.tarifaHoraUsd)) + "</td>";
            html += "<td class=\"der\">" + std::to_string(rm.ordenesEntregadas) + "</td>";
            html += "<td class=\"der\">" + Ui::numeroCorto(rm.horasUso, 2) + " h</td>";
            html += "<td class=\"der\"><strong>" + Util::escaparHtml(Ui::usd(rm.generadoMesUsd)) + "</strong></td>";
            html += "<td class=\"der\">" + Util::escaparHtml(Ui::usd(rm.generadoUsd)) + "</td>";
            html += "<td class=\"der\">" + Util::escaparHtml(Ui::usd(rm.usdPorHora())) + "/h</td>";
            html += "<td class=\"der\">" + std::to_string(rm.ordenesEnCola) + " (" + Ui::numeroCorto(rm.horasEnCola, 1) + " h)</td></tr>";
        }
        html += "<tr style=\"background:#fafaf9;font-weight:700;\"><td>TOTAL PARQUE (" + std::to_string(maqs.size()) + ")</td>"
                "<td>—</td><td>—</td>"
                "<td class=\"der\">" + std::to_string(totEnt) + "</td>"
                "<td class=\"der\">" + Ui::numeroCorto(totHoras, 2) + " h</td>"
                "<td class=\"der\">" + Util::escaparHtml(Ui::usd(totMes)) + "</td>"
                "<td class=\"der\">" + Util::escaparHtml(Ui::usd(totHist)) + "</td>"
                "<td class=\"der\">" + Util::escaparHtml(Ui::usd(totHoras > 0 ? totHist / totHoras : 0.0)) + "/h</td>"
                "<td class=\"der\">" + std::to_string(totCola) + "</td></tr>";
    }

    html += R"HTML(
    </tbody>
  </table>

  <h2>Alertas de Inventario Crítico / Reposición (por Material)</h2>
  <table>
    <thead>
      <tr>
        <th>Material</th>
        <th class="der">Stock Inicial</th>
        <th class="der">Disponible Total</th>
        <th class="der">% Restante</th>
        <th class="der">Estado</th>
      </tr>
    </thead>
    <tbody>)HTML";

    if (criticas.empty()) {
        html += "<tr><td colspan=\"5\" style=\"text-align:center;color:#15803d;font-weight:600;\">"
                "Inventario saludable: ningún material por debajo del umbral crítico.</td></tr>";
    } else {
        for (const Filamento& f : criticas) {
            const std::string cls = f.estaAgotado() ? "tag-crit" : "tag-warn";
            html += "<tr><td><strong>" + Util::escaparHtml(f.nombreCompleto()) + "</strong></td>";
            html += "<td class=\"der\">" + Util::escaparHtml(Ui::gramos(f.pesoInicialG)) + "</td>";
            html += "<td class=\"der\">" + Util::escaparHtml(Ui::gramos(f.pesoActualG)) + "</td>";
            html += "<td class=\"der\">" + Util::formato(f.porcentajeRestante(), 0) + "%</td>";
            html += "<td class=\"der\"><span class=\"" + cls + "\">" + Util::escaparHtml(f.estadoStock()) + "</span></td></tr>";
        }
    }

    html += R"HTML(
    </tbody>
  </table>

  <h2>Registro de Mermas y Fallos del Periodo</h2>
  <table>
    <thead>
      <tr>
        <th>Fecha</th>
        <th>Bobina / Material</th>
        <th>Máquina</th>
        <th>Motivo</th>
        <th class="der">Gramos</th>
        <th class="der">Pérdida USD</th>
        <th class="der">Pérdida )HTML" + Util::escaparHtml(sim) + R"HTML(</th>
      </tr>
    </thead>
    <tbody>)HTML";

    if (mermasPeriodo.empty()) {
        html += "<tr><td colspan=\"7\" style=\"text-align:center;color:#15803d;font-weight:600;\">"
                "Sin mermas ni fallos de impresión registrados en este periodo.</td></tr>";
    } else {
        double totMG = 0.0, totMUsd = 0.0, totMLoc = 0.0;
        for (const MermaFilamento& m : mermasPeriodo) {
            totMG += m.gramos;
            totMUsd += m.costoUsd;
            totMLoc += m.costoLocal;
            html += "<tr><td>" + Util::escaparHtml(Ui::soloFecha(m.fecha)) + "</td>";
            html += "<td><strong>" + Util::escaparHtml(m.materialNombre) + "</strong></td>";
            html += "<td>" + Util::escaparHtml(m.maquinaNombre.empty() ? std::string("—") : m.maquinaNombre) + "</td>";
            html += "<td>" + Util::escaparHtml(m.motivo) + "</td>";
            html += "<td class=\"der\">" + Util::escaparHtml(Ui::gramos(m.gramos)) + "</td>";
            html += "<td class=\"der\"><span class=\"tag-crit\">" + Util::escaparHtml(montoNegativoHtml(m.costoUsd)) + "</span></td>";
            html += "<td class=\"der\">" + Util::escaparHtml(Ui::local(m.costoLocal > 0.005 ? -m.costoLocal : 0.0, sim)) + "</td></tr>";
        }
        html += "<tr style=\"background:#fafaf9;font-weight:700;\"><td colspan=\"4\">TOTAL MERMAS (" +
                std::to_string(mermasPeriodo.size()) + ")</td>"
                "<td class=\"der\">" + Util::escaparHtml(Ui::gramos(Util::redondear(totMG, 1))) + "</td>"
                "<td class=\"der\">" + Util::escaparHtml(montoNegativoHtml(totMUsd)) + "</td>"
                "<td class=\"der\">" + Util::escaparHtml(Ui::local(totMLoc > 0.005 ? -totMLoc : 0.0, sim)) + "</td></tr>";
    }

    html += R"HTML(
    </tbody>
  </table>

  <div class="nota-pie">
    Generado automáticamente por <strong>Acasia</strong> — Gestión Operativa y Contable 3D · )HTML" +
            std::to_string(r.numMovimientos) + R"HTML( movimientos registrados en el periodo.
  </div>
</div>
</body>
</html>)HTML";
    return html;
}

std::string generarCajaCsv(const std::vector<MovimientoCaja>& movimientos,
                           const ResumenCaja& resumen,
                           const std::string& simbolo,
                           double tasaRef,
                           bool hayFiltroActivo) {
    const std::string sim = simbolo.empty() ? std::string("Bs") : simbolo;
    std::string contenido = "sep=;\r\n";
    contenido += "ID;Fecha;Tipo;Categoría;Billetera;Concepto;Monto USD;Tasa Cambio;" +
                 Util::celdaCsv("Monto " + sim) + "\r\n";

    double sumaFiltroUsd = 0.0;
    double sumaFiltroLoc = 0.0;
    for (const MovimientoCaja& m : movimientos) {
        const bool esDivisa = CajaService::esCompraDivisa(m.categoria);
        const double signoUsd = (m.tipo == TipoMovimiento::Egreso) ? -1.0 : 1.0;
        const double signoLoc = (m.tipo == TipoMovimiento::Egreso || esDivisa) ? -1.0 : 1.0;
        const double usdVal = signoUsd * m.montoUsd;
        const double locVal = signoLoc * (m.montoLocal > 0 ? m.montoLocal : Util::redondear(m.montoUsd * tasaRef));
        sumaFiltroUsd += usdVal;
        sumaFiltroLoc += locVal;

        const std::string billetera = (m.monedaPago == MonedaPago::USDT) ? "USDT"
                                      : (m.monedaPago == MonedaPago::UsdFisico) ? "USD Físico"
                                      : sim;

        contenido += std::to_string(m.id) + ";" +
                     Util::celdaCsv(Ui::soloFecha(m.fecha)) + ";" +
                     Util::celdaCsv(esDivisa ? "Compra Divisa" : m.tipo) + ";" +
                     Util::celdaCsv(m.categoria) + ";" +
                     Util::celdaCsv(billetera) + ";" +
                     Util::celdaCsv(m.concepto) + ";" +
                     montoCsvConSigno(usdVal, 2) + ";" +
                     Util::formatoCsv(m.tasaCambio, 4) + ";" +
                     montoCsvConSigno(locVal, 2) + "\r\n";
    }

    contenido += "\r\n";
    if (hayFiltroActivo) {
        contenido += ";;;;;SUBTOTAL FILA(S) MOSTRADA(S) (" + std::to_string(movimientos.size()) + ");" +
                     montoCsvConSigno(sumaFiltroUsd, 2) + ";;" +
                     montoCsvConSigno(sumaFiltroLoc, 2) + "\r\n";
    }

    const double costoProdGastos = std::max(0.0, Util::redondear(resumen.costoTallerUsd - resumen.perdidaMermaUsd));
    contenido += ";;;;RESUMEN DEL PERIODO;Ingresos Totales;" + Util::formatoCsv(resumen.ingresosUsd, 2) + ";;" +
                 Util::formatoCsv(resumen.ingresosLocal, 2) + "\r\n";
    contenido += ";;;;RESUMEN DEL PERIODO;Salidas / Compras en Caja;" +
                 Util::formatoCsv(-std::fabs(resumen.egresosUsd), 2) + ";;" +
                 Util::formatoCsv(-std::fabs(resumen.egresosLocal), 2) + "\r\n";
    contenido += ";;;;RESUMEN DEL PERIODO;Saldo Divisas (USDT / USD Físico);" +
                 Util::formatoCsv(resumen.divisasCompradasUsd, 2) + ";;" +
                 Util::formatoCsv(-std::fabs(resumen.bsConvertidos), 2) + "\r\n";
    contenido += ";;;;RESUMEN DEL PERIODO;" + Util::celdaCsv("Disponible (" + sim + ")") + ";;;" +
                 Util::formatoCsv(resumen.bsDisponibles, 2) + "\r\n";
    contenido += ";;;;RESUMEN DEL PERIODO;Costo Producción y Gastos;" +
                 Util::formatoCsv(-costoProdGastos, 2) + ";;" +
                 Util::formatoCsv(-Util::redondear(costoProdGastos * tasaRef), 2) + "\r\n";
    contenido += ";;;;RESUMEN DEL PERIODO;Pérdida por Merma (" + Util::formatoCsv(resumen.mermaGramos, 1) + " g);" +
                 Util::formatoCsv(-std::fabs(resumen.perdidaMermaUsd), 2) + ";;" +
                 Util::formatoCsv(-std::fabs(resumen.perdidaMermaLocal), 2) + "\r\n";
    contenido += ";;;;RESUMEN DEL PERIODO;Diferencial Compra Divisas;" +
                 Util::formatoCsv(-resumen.diferencialCambiarioUsd, 2) + ";;\r\n";
    contenido += ";;;;RESUMEN DEL PERIODO;Ganancia Neta Real;" +
                 Util::formatoCsv(resumen.gananciaRealTallerUsd, 2) + ";;" +
                 Util::formatoCsv(Util::redondear(resumen.gananciaRealTallerUsd * tasaRef), 2) + "\r\n";
    contenido += ";;;;RESUMEN DEL PERIODO;Valor Real en Caja (USD);" +
                 Util::formatoCsv(resumen.valorRealCajaUsd, 2) + ";;" +
                 Util::formatoCsv(Util::redondear(resumen.valorRealCajaUsd * tasaRef), 2) + "\r\n";
    return contenido;
}

std::string generarMaquinasCsv(const std::vector<ResumenMaquina>& todos,
                               const std::vector<Orden>& ordenes,
                               const std::string& nombreTaller) {
    std::string contenido = "sep=;\r\n";
    contenido += Util::celdaCsv("REPORTE GENERAL DE MÁQUINAS Y RENDIMIENTO OPERATIVO - " + nombreTaller) + "\r\n";
    contenido += "Generado el:;" + Util::celdaCsv(fechaHoraActual()) + "\r\n\r\n";

    contenido += "ID;Máquina;Modelo;Tarifa USD/h;Horas Uso Entregadas;Órdenes Entregadas;"
                 "Total Generado USD;Generado Mes Actual USD;Ganancia Neta USD;Rendimiento USD/h;"
                 "Órdenes en Cola;Horas en Cola;Estado;Notas / Mantenimiento\r\n";

    double totalHoras = 0.0;
    int totalEntregadas = 0;
    double totalGenerado = 0.0;
    double totalMes = 0.0;
    double totalGanancia = 0.0;
    int totalCola = 0;
    double totalHorasCola = 0.0;

    for (const ResumenMaquina& r : todos) {
        totalHoras += r.horasUso;
        totalEntregadas += r.ordenesEntregadas;
        totalGenerado += r.generadoUsd;
        totalMes += r.generadoMesUsd;
        totalGanancia += r.gananciaUsd();
        totalCola += r.ordenesEnCola;
        totalHorasCola += r.horasEnCola;

        contenido += std::to_string(r.maquina.id) + ";" +
                     Util::celdaCsv(r.maquina.nombre) + ";" +
                     Util::celdaCsv(r.maquina.modelo.empty() ? "—" : r.maquina.modelo) + ";" +
                     Util::formatoCsv(r.maquina.tarifaHoraUsd, 4) + ";" +
                     Util::formatoCsv(r.horasUso, 2) + ";" +
                     std::to_string(r.ordenesEntregadas) + ";" +
                     Util::formatoCsv(r.generadoUsd, 2) + ";" +
                     Util::formatoCsv(r.generadoMesUsd, 2) + ";" +
                     Util::formatoCsv(r.gananciaUsd(), 2) + ";" +
                     Util::formatoCsv(r.usdPorHora(), 2) + ";" +
                     std::to_string(r.ordenesEnCola) + ";" +
                     Util::formatoCsv(r.horasEnCola, 2) + ";" +
                     Util::celdaCsv(r.maquina.activo ? "Activa" : "Inactiva") + ";" +
                     Util::celdaCsv(r.maquina.notas) + "\r\n";
    }

    const double rendPromedio = totalHoras > 0 ? (totalGenerado / totalHoras) : 0.0;
    contenido += "\r\n";
    // 4 separadores (col 0..3) para alinear totalHoras con col 4 "Horas Uso Entregadas"
    contenido += "TOTALES DEL TALLER;;;;" +
                 Util::formatoCsv(totalHoras, 2) + ";" +
                 std::to_string(totalEntregadas) + ";" +
                 Util::formatoCsv(totalGenerado, 2) + ";" +
                 Util::formatoCsv(totalMes, 2) + ";" +
                 Util::formatoCsv(totalGanancia, 2) + ";" +
                 Util::formatoCsv(rendPromedio, 2) + ";" +
                 std::to_string(totalCola) + ";" +
                 Util::formatoCsv(totalHorasCola, 2) + ";;\r\n";

    contenido += "\r\n\r\n";
    contenido += "HISTORIAL DETALLADO DE TRABAJOS POR MÁQUINA\r\n";
    contenido += "ID Máquina;Nombre Máquina;N° Orden;Fecha;Cliente;Proyecto;Horas Fabricación;Estado;Total USD\r\n";

    for (const Orden& o : ordenes) {
        std::string nombreMq = "(Sin asignar)";
        for (const ResumenMaquina& r : todos) {
            if (r.maquina.id == o.maquinaId) {
                nombreMq = r.maquina.nombre;
                break;
            }
        }
        contenido += std::to_string(o.maquinaId) + ";" +
                     Util::celdaCsv(nombreMq) + ";" +
                     std::to_string(o.id) + ";" +
                     Util::celdaCsv(Ui::soloFecha(o.fechaCreacion)) + ";" +
                     Util::celdaCsv(o.clienteNombre) + ";" +
                     Util::celdaCsv(o.descripcion) + ";" +
                     Util::formatoCsv(o.horasImpresion, 2) + ";" +
                     Util::celdaCsv(o.estado) + ";" +
                     Util::formatoCsv(o.precioEfectivoUsd(), 2) + "\r\n";
    }
    return contenido;
}

std::string generarInventarioCsv(const std::vector<Filamento>& todas) {
    std::string contenido = "sep=;\r\n";
    contenido += "ID;Material;Marca;Color;Peso Inicial (g);Peso Disponible (g);% Restante;Costo/g USD;Valor Stock USD;Estado;Notas\r\n";

    double totalDispActG = 0.0;
    double totalValorActUsd = 0.0;
    int bobinasActivas = 0;

    for (const Filamento& sp : todas) {
        const std::string estado = sp.activo ? sp.estadoStock() : std::string("Inactiva");
        if (sp.activo) {
            ++bobinasActivas;
            totalDispActG += sp.pesoActualG;
            totalValorActUsd += sp.valorRestanteUsd();
        }
        contenido += std::to_string(sp.id) + ";" +
                     Util::celdaCsv(sp.material) + ";" +
                     Util::celdaCsv(sp.marca) + ";" +
                     Util::celdaCsv(sp.color) + ";" +
                     Util::formatoCsv(sp.pesoInicialG, 1) + ";" +
                     Util::formatoCsv(sp.pesoActualG, 1) + ";" +
                     Util::formatoCsv(sp.porcentajeRestante(), 1) + "%;" +
                     Util::formatoCsv(sp.costoPorGramo, 4) + ";" +
                     Util::formatoCsv(sp.valorRestanteUsd(), 2) + ";" +
                     Util::celdaCsv(estado) + ";" +
                     Util::celdaCsv(sp.notas) + "\r\n";
    }

    contenido += "\r\n";
    contenido += ";TOTAL STOCK ACTIVO (" + std::to_string(bobinasActivas) + " bobinas);;;;" +
                 Util::formatoCsv(totalDispActG, 1) + ";;;" +
                 Util::formatoCsv(totalValorActUsd, 2) + ";USD;\r\n";
    return contenido;
}

std::string generarMermasCsv(const std::vector<MermaFilamento>& mermas,
                             const ResumenMermas& resumen,
                             const std::string& simbolo,
                             bool hayFiltroActivo) {
    const std::string sim = simbolo.empty() ? std::string("Bs") : simbolo;
    std::string contenido = "sep=;\r\n";
    contenido += "ID;Fecha;Bobina / Material;Máquina;Motivo;Gramos Perdidos;Costo/g USD;Pérdida USD;Tasa Cambio;" +
                 Util::celdaCsv("Pérdida " + sim) + ";Notas\r\n";

    double sumFiltroG = 0.0;
    double sumFiltroUsd = 0.0;
    double sumFiltroLoc = 0.0;
    for (const MermaFilamento& m : mermas) {
        sumFiltroG += m.gramos;
        sumFiltroUsd += m.costoUsd;
        sumFiltroLoc += m.costoLocal;
        contenido += std::to_string(m.id) + ";" +
                     Util::celdaCsv(Ui::soloFecha(m.fecha)) + ";" +
                     Util::celdaCsv(m.materialNombre) + ";" +
                     Util::celdaCsv(m.maquinaNombre.empty() ? std::string("Sin especificar") : m.maquinaNombre) + ";" +
                     Util::celdaCsv(m.motivo) + ";" +
                     Util::formatoCsv(m.gramos, 1) + ";" +
                     Util::formatoCsv(m.costoPorGramo, 4) + ";" +
                     Util::formatoCsv(m.costoUsd, 4) + ";" +
                     Util::formatoCsv(m.tasaCambio, 4) + ";" +
                     Util::formatoCsv(m.costoLocal, 2) + ";" +
                     Util::celdaCsv(m.notas) + "\r\n";
    }

    contenido += "\r\n";
    if (hayFiltroActivo) {
        contenido += ";SUBTOTAL FILTRADO (" + std::to_string(mermas.size()) + " mermas);;;;" +
                     Util::formatoCsv(sumFiltroG, 1) + ";;" +
                     Util::formatoCsv(sumFiltroUsd, 2) + ";;" +
                     Util::formatoCsv(sumFiltroLoc, 2) + ";\r\n";
    }
    contenido += ";TOTAL DEL PERIODO (" + std::to_string(resumen.cantidad) + " mermas);;;;" +
                 Util::formatoCsv(resumen.gramosTotales, 1) + ";;" +
                 Util::formatoCsv(resumen.costoTotalUsd, 2) + ";;" +
                 Util::formatoCsv(resumen.costoTotalLocal, 2) + ";\r\n";
    return contenido;
}

void escribirArchivoUtf8(const std::wstring& ruta, const std::string& contenido, bool conBom) {
    FILE* f = _wfopen(ruta.c_str(), L"wb");
    if (!f) {
        throw NegocioException("No se pudo crear el archivo en la carpeta exports.");
    }
    if (conBom) {
        const unsigned char bom[3] = {0xEF, 0xBB, 0xBF};
        if (std::fwrite(bom, 1, 3, f) != 3) {
            std::fclose(f);
            throw NegocioException("Error al escribir el encabezado UTF-8 del archivo.");
        }
    }
    if (!contenido.empty() && std::fwrite(contenido.data(), 1, contenido.size(), f) != contenido.size()) {
        std::fclose(f);
        throw NegocioException("Error al escribir los datos en el archivo exportado.");
    }
    std::fclose(f);
}

}  // namespace ReporteExport
