# Historial de Lanzamientos — Acasia

Control oficial de versiones de **Acasia — Gestión Operativa y Contable 3D**.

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
