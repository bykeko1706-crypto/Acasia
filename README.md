# Acasia — Gestión Operativa y Contable 3D

Aplicación de escritorio nativa para Windows (C++17 + Win32 + GDI/GDI+ + SQLite3 embebido) diseñada para talleres de impresión 3D.

**Versión actual:** `v1.2.1` (ver [CHANGELOG.md](CHANGELOG.md) para el historial completo de novedades y mejoras).

---

## Novedades recientes (`v1.2` – `v1.2.1`)

- **Modelo completo por material (`(material, marca, color)`)**:
  - **Selector unificado en Órdenes y Cotizador**: agrupa todas las bobinas activas del mismo material con su stock total combinado (ej. `PLA Negro (Kingroon) — 2,400.0 g (3 bobinas)`).
  - **Descuento multi-bobina en cascada (FIFO / menor restante primero)**: al entregar una orden, consume primero las bobinas empezadas con menor peso restante y luego por antigüedad (`fecha_compra ASC, id ASC`), registrando la trazabilidad por bobina en `ConsumoFilamentoOrden` con atomicidad transaccional y reversión exacta.
  - **Alertas críticas por material completo**: agotar una bobina individual (`0 g`) no dispara alertas ni falsos avisos críticos mientras quede stock suficiente del mismo material; el Panel, Inventario y el Informe Ejecutivo HTML evalúan el stock combinado por material.
  - **Eliminación libre de bobinas vacías o usadas**: `DetalleOrden` y `ConsumoFilamentoOrden` conservan `material_nombre` con `ON DELETE SET NULL` (migración automática desde bases `v1.2` existentes). Si eliminas una bobina asignada a una cotización pendiente y existe otro rollo activo del mismo material, se reasigna automáticamente; las órdenes entregadas mantienen intacto su historial y montos.
- **Logos personalizables en cotizaciones, facturas e informes PDF/HTML**:
  - **Logo del taller** en **Configuración** con vista previa en vivo vía GDI+ (PNG/JPG hasta 5 MB, guardado en `assets/logos/`).
  - **Logo opcional por cliente** en **Clientes (CRM)** e incrustación automática en Base64 dentro de las plantillas HTML/PDF (cotizaciones, facturas e Informe Ejecutivo) con proporción preservada.

---

## Módulos principales

1. **Panel y Caja (`Ctrl+1`)**: KPIs mensuales e históricos, libro de caja en **USD / Bs**, registro de compra de divisas (**USDT Binance / USD físico**), cálculo de diferencial cambiario, coste de reposición, pérdida por mermas, alertas críticas por material, exportación **CSV** e **Informe Ejecutivo HTML/PDF** con logos personalizables.
2. **Órdenes y Cotizador (`Ctrl+2`)**: flujo `Cotizado -> Entregado`, selector unificado por material con stock combinado, descuento multi-bobina en cascada, líneas de filamento y servicios, precio unitario o total manual, **conversor inteligente de tiempo de laminador** (`3h 45m`, `4:20`, `1d 2h`), facturas/cotizaciones HTML/PDF con logos y resumen listo para WhatsApp.
3. **Máquinas 3D (`Ctrl+3`)**: parque de impresoras con tarifa por hora independiente, métricas de uso, ingresos por máquina, rendimiento `$/h` y carga en cola.
4. **Inventario 3D (`Ctrl+4`)**: registro de bobinas, cálculo automático de `$/g`, alertas de stock crítico agrupadas por material, descuento rápido de merma, eliminación libre de bobinas agotadas/usadas (con reasignación de cotizaciones) y exportación **CSV**.
5. **Mermas / Fallos (`Ctrl+5`)**: registro detallado de impresiones fallidas o desperdicios por bobina y máquina, vista previa en vivo del costo perdido (`USD` y `Bs`), descuento atómico de inventario, reversión y reporte **CSV**.
6. **Clientes (`Ctrl+6`)**: directorio CRM, logotipo opcional por cliente e historial de compras.
7. **Configuración (`Ctrl+7`)**: datos fiscales y logo del taller, tasa BCV vigente, margen por defecto, umbral crítico y respaldos `.db`.

---

## Compilación y pruebas (MinGW-w64)

```bat
compile.bat            :: Compila build\Acasia.exe (v1.2.1)
compile.bat portable   :: Limpia dist\ previo y genera dist\Acasia_v1.2.1_Portable.zip
compile.bat test       :: Ejecuta pruebas de base de datos y migracion SQLite (38/38)
compile.bat negocio    :: Ejecuta pruebas unitarias de logica de negocio (117/117)
compile.bat clean      :: Elimina la carpeta build\
```

---

## Privacidad y datos locales

La base de datos real del taller (`data\pixelstudio.db`), los logos locales (`assets\logos\`), los reportes generados (`exports\`) y los paquetes compilados (`build\`, `dist\`) están excluidos mediante `.gitignore` para no exponer información operativa ni contable en el repositorio.

---

## Extras incluidos

- `kit_arbol_acasia/`: módulo C++17 / Win32 100% autocontenido (`AcasiaSplash`) para reutilizar la pantalla de bienvenida animada del árbol en cualquier otro proyecto.
