# Historial de Lanzamientos — Acasia

Control oficial de versiones de **Acasia — Gestión Operativa y Contable 3D**.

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
