# Historial de Lanzamientos — Acasia

Control oficial de versiones de **Acasia — Gestión Operativa y Contable 3D**.

---

## v1.3.0 (2026-12-20)

### Fase 1 — Integridad de datos, esquema SQLite v3 y utilidades
- **Base de datos `data/acasia.db` y esquema `user_version = 3`**:
  - Nuevas columnas: `Ordenes.notas_internas`, `MovimientosCaja.moneda_pago`, `MovimientosCaja.es_compra_inventario`, `MovimientosCaja.tasa_bcv_ref`, y `MermasFilamento.maquina_nombre`.
  - Restricciones `CHECK (... >= 0)` en costos/precios y `monto_local`, eliminación de `CHECK` duplicado en `DetalleOrden` e índices nuevos (`idx_filamentos_grupo`, `idx_ordenes_completada`, `idx_detalle_filamento`, `idx_caja_filamento`, `idx_caja_categoria`).
  - Migraciones automáticas `v1 → v3` y `v2 → v3` con backfill de `fecha_completada`, `material_nombre`, `es_compra_inventario`, `maquina_nombre` y normalización de `precio_venta_gramo = costo_por_gramo`.
- **Respaldo y restauración seguros en caliente**:
  - `DatabaseManager::backupTo()` usando la SQLite Online Backup API (`sqlite3_backup_*`).
  - `DatabaseManager::validarArchivoRespaldo()` (lectura `PRAGMA quick_check` + verificación de tablas requeridas), copia previa `.pre_restore.bak` y reversión automática si falla la restauración.
- **Utilidades endurecidas (`Util.h`)**:
  - `leerNumero()` compatible con formato US (`1,234.56`) y LatAm (`1.234,56`) con validación estricta de grupos de miles.
  - `leerTiempoHoras()` con soporte para `día`/`días`, y rechazo de formatos ambiguos o inválidos (`3h 30`, `::`, `1:2:3:4`).
  - `fechaValida()` ISO estricto con verificación real de calendario en SQLite (`date(?1) = substr(?1, 1, 10)`).
  - `claveMaterialNormalizada()` con plegado UTF-8 de tildes y `Ñ/ñ`, `formatoCsv()` con coma decimal y `celdaCsv()` con protección contra inyección de fórmulas en Excel.

### Fase 2 — Contabilidad exacta y lógica de negocio
- **Costo real de filamento sin doble margen**: `precio_venta_gramo` se alinea con `costo_por_gramo` (eliminando el sobreprecio oculto `+60%`).
- **Billeteras multimoneda y diferencial cambiario exacto (`CajaService`)**:
  - Seguimiento independiente de `Local`, `USDT (Binance)` y `USD en Físico`.
  - Snapshot `tasa_bcv_ref` en cada compra de divisas para preservar el diferencial cambiario histórico al cambiar la tasa oficial.
  - Valoración de bolívares disponibles a la tasa vigente y protección contra edición/eliminación directa de cobros ligados a órdenes entregadas (`orden_id > 0`).
  - Bandera `es_compra_inventario` para evitar doble conteo en gastos operativos al eliminar bobinas compradas por caja.
- **Órdenes, inventario, mermas y máquinas**:
  - `OrdenService::actualizarOrden()` permite editar órdenes históricas entregadas (incluso si se eliminó su bobina o se desactivó el cliente) mientras no cambie la demanda de filamento, y soporta `notas_internas` separadas de las notas visibles al cliente.
  - `OrdenService::obtenerCobroOrden()` conserva y expone la tasa histórica del cobro para recibos y resúmenes.
  - `InventarioService` valida pesos no negativos al actualizar, agrupa materiales con tildes/eñes y evita errores `CHECK (gramos_usados > 0)` por redondeo en cascada.
  - `MaquinaService::eliminar()` bloquea eliminar impresoras que tengan mermas registradas (`contarMermas`).

### Fase 3 — Reportes desacoplados, identidad limpia y mejoras Win32 UI/UX
- **Capa de exportación dedicada (`src/reports/ReporteExport.{h,cpp}`)**:
  - Extracción centralizada de `calcularPreciosVentaLineas` (prorrateo exacto al centavo), `generarCotizacionHtml`, `generarResumenWhatsApp`, `generarInformeEjecutivoHtml` y los cuatro exportadores CSV (`Caja`, `Máquinas`, `Inventario`, `Mermas`) con `sep=;`, coma decimal y protección anti-fórmulas.
- **UI/UX Win32 refinada**:
  - Tamaño inicial (`1240×760`) y mínimo (`1024×640`) adaptativos al área de trabajo, atajos `Ctrl+1..7` en la barra lateral, corrección de `AltGr`, cursor de mano y rects de foco en botones/casillas modernos.
  - Caché de imágenes GDI+ (máx. 8 entradas por ruta y `FILETIME`) con liberación limpia en `Ui::finalizar()`.
  - `OrdenesTab`: campo de `Notas internas`, cancelación de edición de línea sin mutar el borrador en vivo, `duplicar()` completo, confirmación antes de entregar y tarjetas sin solapamiento.
  - `PanelTab`: selector de billetera de 4 opciones (`USD en Local`, `Local`, `USDT Binance`, `USD Físico`) y botón cancelar edición.
  - `InventarioTab`: coloreado y estados coherentes con alertas agrupadas por material (`Vacía (hay stock)` cuando existe otro rollo del mismo material).
  - `MaquinasTab`, `ClientesTab`, `MermasTab`, `ConfiguracionTab` y `SplashScreen`: corrección de validación segura al guardar, guardado atómico de logos, botón para abrir carpeta `exports/`, limpieza de recursos y manejo correcto de `WM_QUIT`.
- **Identidad y compilación**:
  - Manifiesto actualizado a `src/ui/acasia.manifest` (`PerMonitorV2`, v`1.3.0.0`), metadatos `recursos.rc` en español (`0C0A04B0`), limpieza de archivos heredados (`codigo_limpio.txt`, `pixelstudio.manifest`) y actualización de configuración de VS Code y `compile.bat`.

### Verificación y calidad
- **49/49** pruebas de base de datos, migraciones `v1→v3` / `v2→v3` y respaldo en caliente (`compile.bat test`).
- **135/135** pruebas de lógica de negocio, contabilidad y regresiones `v1.3.0` (`compile.bat negocio`).
- Compilación completa con `-Wall -Wextra` sin errores ni advertencias (`build\Acasia.exe` y `dist\Acasia_v1.3.0_Portable.zip`).

---

## v1.2.1 (2026-12-06)

### Mejoras y correcciones
- **Cotización, alertas y eliminación de bobinas orientadas por material completo**:
  - **Selector unificado por material en Órdenes y Cotizaciones**: las bobinas activas que comparten `(material, marca, color)` ahora aparecen agrupadas como un solo material con su stock total combinado (ej. `PLA Negro (Kingroon) — 2,400.0 g (3 bobinas)`).
  - **Notificaciones y alertas críticas por material**: agotar una bobina individual (`0 g`) ya no genera alertas ni falsos avisos críticos mientras exista stock suficiente del mismo material; `PanelTab`, `InventarioTab` y el Informe Ejecutivo HTML evalúan el stock combinado por material.
  - **Eliminación libre de bobinas vacías o ya utilizadas**: `DetalleOrden` y `ConsumoFilamentoOrden` guardan `material_nombre` y usan `ON DELETE SET NULL` (con migración automática de bases v1.2 existentes). Si eliminas una bobina asignada a una cotización pendiente y existe otro rollo activo del mismo material, el sistema la reasigna automáticamente; las órdenes entregadas conservan intacto su historial y montos.

---

## v1.2 (2026-12-06)

### Novedades principales
- **Validación y Descuento de Inventario Multi-Bobina en Cascada**:
  - **Agrupación inteligente por material**: las cotizaciones, validaciones de disponibilidad y entregas ahora agrupan el stock disponible sumando `peso_actual_g` de todas las bobinas activas coincidentes (`material`, `marca`, `color` sin distinción de mayúsculas/espacios).
  - **Descuento fraccionado en cascada (FIFO / menor restante primero)**: al entregar una orden, el consumo se toma primero de las bobinas empezadas con menor peso restante (`> 0`) y, en caso de empate, por fecha de compra más antigua (`fecha_compra ASC, id ASC`), dejando en `0 g` cada bobina agotada antes de descontar el remanente de la siguiente.
  - **Trazabilidad exacta y atomicidad**: nueva tabla `ConsumoFilamentoOrden` que registra exactamente cuántos gramos se descontaron de cada bobina por orden, garantizando atomicidad transaccional y reversión exacta a las mismas bobinas al revertir o editar órdenes entregadas.
  - El selector de filamento en **Órdenes y Cotizaciones** ahora muestra el stock combinado (`Total: ... g`) cuando hay varias bobinas activas coincidentes.
- **Logos Personalizables (Taller y Cliente) en Cotizaciones, Facturas e Informes PDF**:
  - **Apartado visual en Configuración**: nueva tarjeta con previsualización en vivo (vía GDI+) y botones para cargar, cambiar o quitar el logo del taller (PNG/JPG, hasta 5 MB), guardado localmente en `assets/logos/` y persistido en `Configuracion` (`logo_taller_ruta`).
  - **Logo opcional por cliente en CRM (`Clientes`)**: cada ficha de cliente ahora permite asociar, previsualizar y quitar el logotipo de la empresa cliente (`Clientes.logo_ruta`).
  - **Integración automática en HTML/PDF**: las plantillas imprimibles de cotizaciones/facturas (`OrdenesTab`) y el **Informe Ejecutivo** (`PanelTab`) incrustan los logos en Base64 manteniendo proporciones limpias (`object-fit: contain`) y degradan sin errores ni espacios rotos cuando no hay logo cargado.

---

## v1.1 (2026-12-01)

### Novedades principales
- **Módulo dedicado de Control de Mermas y Fallos (`Ctrl+5`)**:
  - Nueva pestaña **Mermas / Fallos** con registro completo de impresiones fallidas o desperdicios: bobina afectada, gramos perdidos, motivo habitual (despegue, obstrucción de boquilla, spaghetti, corte de luz, calibración, etc.), máquina opcional, fecha y notas.
  - **Vista previa en vivo de pérdidas**: calcula al instante la pérdida económica en **USD** y **Bs** (a tasa BCV) y el peso restante antes de guardar.
  - Descuento atómico del inventario en `InventarioFilamentos`, registro histórico en `MermasFilamento`, botón **Revertir / Eliminar** (devuelve los gramos a la bobina), buscador instantáneo, filtro mensual y exportación a Excel (**CSV** `Reporte_Mermas_<periodo>.csv`).
- **Descuento rápido integrado en Inventario 3D**:
  - El botón `- Descontar` de **Inventario 3D** ahora registra formalmente cada merma en `MermasFilamento` e informa los gramos descontados, el costo exacto perdido (`USD` y `Bs`) y el saldo restante.
- **Impacto contable exacto en Panel y Caja e Informes HTML**:
  - **Desglose de Ganancia y Reposición** ahora separa el **Coste producción y gastos** de la **Pérdida por merma (g / USD / Bs)** e impacta `gananciaRealTallerUsd` sin duplicar egresos de efectivo ni alterar los bolívares disponibles en caja.
  - Exportación CSV del libro de caja y el **Informe Ejecutivo HTML** actualizados con desglose de mermas y la nueva tabla **Registro de Mermas y Fallos del Periodo**.
- **Pantalla de bienvenida animada (3 s) + Kit reutilizable**:
  - Al abrir Acasia se despliega durante 3 segundos el árbol animado con zoom suave, línea de horizonte progresiva, brisa en la copa y 68 hojas cayendo en diagonal sobre estética Obsidian Velvet & Rose-Gold (`SplashScreen`).
  - Nuevo paquete autocontenido `kit_arbol_acasia/` para reutilizar el árbol animado en cualquier otro proyecto C++ Win32.
- **Identidad Acasia, icono estándar y control de versiones**:
  - Rebranding completo a **Acasia**, nuevo binario `Acasia.exe`, icono híbrido BMP+PNG de alta nitidez (`acasia.ico`), `Crear_Acceso_Directo.bat` corregido con refresco de caché de iconos de Windows, metadatos PE `VS_VERSION_INFO` (`1.1.0.0`) y flujo automatizado en `compile.bat` que reemplaza versiones portables anteriores por `dist\Acasia_v1.1_Portable.zip`.

### Verificación y calidad
- **32/32** pruebas de base de datos y migración (`compile.bat test`).
- **102/102** pruebas de lógica de negocio y contabilidad (`compile.bat negocio`).
- Compilación completa con `-Wall -Wextra` sin errores ni advertencias.

---

## v1.0 (Base inicial consolidada)

- **Panel y Caja Multimoneda**: tablero ejecutivo mensual e histórico, control de **Bs / USDT (Binance) / USD físico**, diferencial cambiario y valor real en caja.
- **Cotizador Inteligente 3D**: órdenes en flujo `Cotizado -> Entregado`, líneas de filamento y servicios, **conversor natural de tiempos de laminador** (`3h 45m`, `4:20`, `1d 2h`), factura HTML/PDF y resumen directo para WhatsApp.
- **Parque de Máquinas**: tarifa/h propia por impresora, horas de uso, ingresos generados, productividad `$/h` y carga en cola.
- **Inventario 3D y CRM**: gestión de bobinas, alertas de stock crítico, directorio de clientes e historial.
- **Interfaz moderna**: paleta **Obsidian Velvet & Rose-Gold**, tema oscuro nativo Win10/11, *double-buffering* GDI y soporte SQLite3 embebido.
