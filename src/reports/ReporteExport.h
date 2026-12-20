// =============================================================================
//  Acasia - ReporteExport.h  (Exportacion HTML/PDF, WhatsApp y CSV)
// =============================================================================
#pragma once

#include <optional>
#include <string>
#include <vector>

#include "Entidades.h"

namespace ReporteExport {

// Calcula el prorrateo exacto por linea cuando hay precioFinalUsd manual.
// Garantiza que la suma de subtotales coincida exactamente al centavo con totalUsd.
void calcularPreciosVentaLineas(const std::vector<DetalleOrden>& lineas,
                                double horasImpresion,
                                double tarifaHoraUsd,
                                double margenPorcentaje,
                                double precioFinalManualUsd,
                                std::vector<double>& unitariosOut,
                                std::vector<double>& subtotalesOut);

std::string generarCotizacionHtml(const Orden& orden,
                                  const std::vector<DetalleOrden>& lineas,
                                  const std::optional<Cliente>& cliente,
                                  const Configuracion& cfg,
                                  double tasaDocumento,
                                  double totalLocalDocumento,
                                  bool mostrarPeso,
                                  const std::string& logoTallerDataUri,
                                  const std::string& logoClienteDataUri);

std::string generarResumenWhatsApp(const Orden& orden,
                                   const std::vector<DetalleOrden>& lineas,
                                   const std::optional<Cliente>& cliente,
                                   const Configuracion& cfg,
                                   double tasaDocumento,
                                   double totalLocalDocumento,
                                   bool mostrarPeso);

std::string generarInformeEjecutivoHtml(const ResumenCaja& resumen,
                                        const std::string& etiquetaPeriodo,
                                        const Configuracion& cfg,
                                        const std::vector<ResumenMaquina>& maquinas,
                                        const std::vector<Filamento>& bobinasActivas,
                                        const std::vector<Filamento>& materialesCriticos,
                                        const std::vector<MermaFilamento>& mermasPeriodo,
                                        const std::string& logoTallerDataUri);

std::string generarCajaCsv(const std::vector<MovimientoCaja>& movimientos,
                           const ResumenCaja& resumen,
                           const std::string& simbolo,
                           double tasaRef,
                           bool hayFiltroActivo);

std::string generarMaquinasCsv(const std::vector<ResumenMaquina>& maquinas,
                               const std::vector<Orden>& ordenes,
                               const std::string& nombreTaller);

std::string generarInventarioCsv(const std::vector<Filamento>& bobinas);

std::string generarMermasCsv(const std::vector<MermaFilamento>& mermas,
                             const ResumenMermas& resumen,
                             const std::string& simbolo,
                             bool hayFiltroActivo);

void escribirArchivoUtf8(const std::wstring& ruta, const std::string& contenido, bool conBom = false);

}  // namespace ReporteExport
