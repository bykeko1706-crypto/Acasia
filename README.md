# Acasia — Gestión Operativa y Contable 3D

Aplicación de escritorio nativa para Windows (C++17 + Win32 + GDI + SQLite3 embebido) diseñada para talleres de impresión 3D.

**Versión actual:** `v1.1` (ver [CHANGELOG.md](CHANGELOG.md) para el detalle de novedades y mejoras).

---

## Módulos principales

1. **Panel y Caja (`Ctrl+1`)**: KPIs mensuales e históricos, libro de caja en **USD / Bs**, registro de compra de divisas (**USDT Binance / USD físico**), cálculo de diferencial cambiario, coste de reposición, pérdida por mermas, exportación **CSV** e **Informe Ejecutivo HTML/PDF**.
2. **Órdenes y Cotizador (`Ctrl+2`)**: flujo `Cotizado -> Entregado`, líneas de filamento y servicios, precio unitario o total manual, **conversor inteligente de tiempo de laminador** (`3h 45m`, `4:20`, `1d 2h`), facturas HTML/PDF y resumen listo para WhatsApp.
3. **Máquinas 3D (`Ctrl+3`)**: parque de impresoras con tarifa por hora independiente, métricas de uso, ingresos por máquina, rendimiento `$/h` y carga en cola.
4. **Inventario 3D (`Ctrl+4`)**: registro de bobinas, cálculo automático de `$/g`, alertas de stock crítico, descuento rápido de merma y exportación **CSV**.
5. **Mermas / Fallos (`Ctrl+5`)**: registro detallado de impresiones fallidas o desperdicios por bobina y máquina, vista previa en vivo del costo perdido (`USD` y `Bs`), descuento atómico de inventario, reversión y reporte **CSV**.
6. **Clientes (`Ctrl+6`)**: directorio CRM e historial de compras por cliente.
7. **Configuración (`Ctrl+7`)**: datos fiscales del taller, tasa BCV vigente, margen por defecto, umbral crítico y respaldos `.db`.

---

## Compilación y pruebas (MinGW-w64)

```bat
compile.bat            :: Compila build\Acasia.exe (v1.1)
compile.bat portable   :: Limpia dist\ previo y genera dist\Acasia_v1.1_Portable.zip
compile.bat test       :: Ejecuta pruebas de base de datos y migracion SQLite
compile.bat negocio    :: Ejecuta pruebas unitarias de logica de negocio
compile.bat clean      :: Elimina la carpeta build\
```

---

## Privacidad y datos locales

La base de datos real del taller (`data\pixelstudio.db`), los reportes generados (`exports\`) y los paquetes compilados (`build\`, `dist\`) están excluidos mediante `.gitignore` para no exponer información operativa ni contable en el repositorio.

---

## Extras incluidos

- `kit_arbol_acasia/`: módulo C++17 / Win32 100% autocontenido (`AcasiaSplash`) para reutilizar la pantalla de bienvenida animada del árbol en cualquier otro proyecto.
