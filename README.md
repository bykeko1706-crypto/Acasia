# Acasia — Gestión Operativa y Contable 3D

Aplicación de escritorio nativa para Windows (C++17 + Win32 + GDI/GDI+ + SQLite3 embebido) diseñada para talleres de impresión 3D.

**Versión actual:** `v1.3.0` (ver [CHANGELOG.md](CHANGELOG.md) para el historial completo de novedades y mejoras).

---

## Novedades recientes (`v1.3.0`)

- **Contabilidad exacta y billeteras multimoneda (`Local` / `USDT Binance` / `USD Físico`)**:
  - Costo real de filamento (`precio_venta_gramo = costo_por_gramo`, sin sobreprecio oculto ni doble margen).
  - Snapshot histórico `tasa_bcv_ref` en cada compra de divisas para preservar el diferencial cambiario exacto al cambiar la tasa oficial.
  - Protección de cobros ligados a órdenes entregadas (`orden_id > 0`) y bandera `es_compra_inventario` para evitar doble conteo al eliminar bobinas.
- **Esquema SQLite `v3` (`data\acasia.db`) y respaldos seguros en caliente**:
  - Migraciones automáticas `v1 → v3` y `v2 → v3`, restricciones `CHECK (... >= 0)` e índices nuevos.
  - Respaldo mediante SQLite Online Backup API (`backupTo`) y restauración validada con copia de seguridad previa (`.pre_restore.bak`) y reversión automática ante errores.
- **Capa dedicada de reportes (`src/reports/ReporteExport.{h,cpp}`)**:
  - Cotizaciones HTML/PDF (con notas públicas separadas de `notas_internas` y tasa histórica), resumen para WhatsApp, Informe Ejecutivo HTML y exportaciones CSV (`sep=;`, coma decimal y protección contra fórmulas de Excel).
- **Refinamiento de UI/UX Win32 y validación endurecida**:
  - Soporte numérico US (`1,234.56`) y LatAm (`1.234,56`), tiempos acentuados (`día`/`días`), fechas ISO estrictas, normalización UTF-8 de materiales con tildes/eñes, caché GDI+ acotada, tamaño adaptativo (`1240×760` / mín. `1024×640`), corrección de `AltGr`, alertas coherentes por material y edición de órdenes entregadas históricas.
- **Modelo por material y logos personalizables (`v1.2` – `v1.2.1`)**:
  - Selector unificado por `(material, marca, color)` con descuento multi-bobina en cascada (`FIFO` / menor restante), eliminación libre de bobinas vacías/usadas con reasignación de cotizaciones pendientes, y logos PNG/JPG del taller y de clientes incrustados en Base64 dentro de los HTML/PDF.

---

## Módulos principales

1. **Panel y Caja (`Ctrl+1`)**: KPIs mensuales e históricos, libro de caja en **USD / Bs**, billeteras separadas (**Local / USDT Binance / USD físico**), diferencial cambiario exacto (`tasa_bcv_ref`), pérdida por mermas, alertas críticas por material, exportación **CSV** e **Informe Ejecutivo HTML/PDF**.
2. **Órdenes y Cotizador (`Ctrl+2`)**: flujo `Cotizado -> Entregado`, notas públicas e internas, selector unificado por material con stock combinado, descuento multi-bobina en cascada, **conversor inteligente de tiempo de laminador** (`3h 45m`, `4:20`, `1d 2h`, `1 día`), cotizaciones HTML/PDF y resumen para WhatsApp.
3. **Máquinas 3D (`Ctrl+3`)**: parque de impresoras con tarifa por hora independiente, métricas de uso, ingresos, rendimiento `$/h`, carga en cola y protección contra borrado con órdenes o mermas asociadas.
4. **Inventario 3D (`Ctrl+4`)**: registro de bobinas, alertas de stock crítico agrupadas por material, descuento rápido de merma, eliminación libre de bobinas agotadas/usadas (con reasignación de cotizaciones) y exportación **CSV**.
5. **Mermas / Fallos (`Ctrl+5`)**: registro detallado por bobina y máquina (`maquina_nombre`), vista previa en vivo del costo perdido (`USD` y `Bs`), descuento atómico, reversión y reporte **CSV**.
6. **Clientes (`Ctrl+6`)**: directorio CRM, logotipo opcional por cliente e historial de compras.
7. **Configuración (`Ctrl+7`)**: datos fiscales y logo del taller, tasa vigente, margen por defecto, umbral de material crítico, acceso rápido a `exports\` y respaldos `.db` en caliente.

---

## Compilación y pruebas (MinGW-w64)

```bat
compile.bat            :: Compila build\Acasia.exe (v1.3.0)
compile.bat portable   :: Limpia dist\ previo y genera dist\Acasia_v1.3.0_Portable.zip
compile.bat test       :: Ejecuta pruebas de base de datos y migracion SQLite (49/49)
compile.bat negocio    :: Ejecuta pruebas unitarias de logica de negocio (135/135)
compile.bat clean      :: Elimina la carpeta build\
```

---

## Privacidad y datos locales

La base de datos real del taller (`data\acasia.db`), los logos locales (`assets\logos\`), los reportes generados (`exports\`) y los paquetes compilados (`build\`, `dist\`) están excluidos mediante `.gitignore` para no exponer información operativa ni contable en el repositorio.

---

## Extras incluidos

- `kit_arbol_acasia/`: módulo C++17 / Win32 100% autocontenido (`AcasiaSplash`) para reutilizar la pantalla de bienvenida animada del árbol en cualquier otro proyecto.
