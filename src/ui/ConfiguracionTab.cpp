// =============================================================================
//  Pixel Studio - ConfiguracionTab.cpp  (Configuración del Taller y Respaldos)
// =============================================================================
#include "ConfiguracionTab.h"

#include <commdlg.h>
#include <shellapi.h>

#include <algorithm>
#include <ctime>
#include <string>

#include "UiUtil.h"
#include "Util.h"

namespace {

enum : int {
    ID_CFG_NOMBRE = 6001,
    ID_CFG_RIF,
    ID_CFG_TELEFONO,
    ID_CFG_DIRECCION,
    ID_CFG_MONEDA,
    ID_CFG_TASA,
    ID_CFG_TARIFA,
    ID_CFG_MARGEN,
    ID_CFG_UMBRAL,
    ID_CFG_GUARDAR,
    ID_CFG_RESTAURAR,
    ID_CFG_RUTA_BD,
    ID_CFG_RESPALDO,
    ID_CFG_RESTAURAR_BD,
    ID_CFG_ABRIR_CARPETA,
    ID_CFG_REINICIAR_BD
};

}  // namespace

void ConfiguracionTab::alCrear() {
    lblNombre_ = Ui::etiqueta(hwnd_, "Nombre comercial de la empresa / taller:");
    edNombre_ = Ui::campoTexto(hwnd_, ID_CFG_NOMBRE);
    Ui::pista(edNombre_, "Ej. Acasia");

    lblRif_ = Ui::etiqueta(hwnd_, "RIF / NIT / Documento fiscal:");
    edRif_ = Ui::campoTexto(hwnd_, ID_CFG_RIF);
    Ui::pista(edRif_, "Ej. J-12345678-9");

    lblTelefono_ = Ui::etiqueta(hwnd_, "Teléfono / WhatsApp:");
    edTelefono_ = Ui::campoTexto(hwnd_, ID_CFG_TELEFONO);
    Ui::pista(edTelefono_, "Ej. +58 412-0000000");

    lblDireccion_ = Ui::etiqueta(hwnd_, "Dirección / Ciudad:");
    edDireccion_ = Ui::campoTexto(hwnd_, ID_CFG_DIRECCION);
    Ui::pista(edDireccion_, "Ej. Av. Principal, Local 4, Caracas");

    lblMonedaLocal_ = Ui::etiqueta(hwnd_, "Símbolo de moneda local:");
    cbMonedaLocal_ = Ui::combo(hwnd_, ID_CFG_MONEDA, true);
    for (const char* m : {"Bs", "COP", "MXN", "ARS", "PEN", "CLP", "EUR", "USD"}) {
        Ui::comboAgregar(cbMonedaLocal_, m);
    }

    lblTasa_ = Ui::etiqueta(hwnd_, "Tasa de cambio (Local por 1 USD):");
    edTasa_ = Ui::campoTexto(hwnd_, ID_CFG_TASA);

    lblTarifaHora_ = Ui::etiqueta(hwnd_, "Tarifa máquina / hora (USD):");
    edTarifaHora_ = Ui::campoTexto(hwnd_, ID_CFG_TARIFA);

    lblMargen_ = Ui::etiqueta(hwnd_, "Margen de ganancia base (%):");
    edMargen_ = Ui::campoTexto(hwnd_, ID_CFG_MARGEN);

    lblUmbral_ = Ui::etiqueta(hwnd_, "Alerta de bobina crítica (g):");
    edUmbral_ = Ui::campoTexto(hwnd_, ID_CFG_UMBRAL);

    btnGuardar_ = Ui::botonPrimario(hwnd_, ID_CFG_GUARDAR, L"Guardar configuración del taller");
    btnRestaurar_ = Ui::boton(hwnd_, ID_CFG_RESTAURAR, L"Descartar cambios");

    lblInfoBd_ = Ui::etiqueta(hwnd_, "Archivo activo de base de datos (SQLite):");
    edRutaBd_ = Ui::crearControl(L"EDIT", rutaBd_.c_str(),
                                 WS_CHILD | WS_VISIBLE | WS_BORDER | ES_AUTOHSCROLL | ES_READONLY,
                                 0, hwnd_, ID_CFG_RUTA_BD);
    lblNotaRespaldo_ = Ui::etiqueta(
        hwnd_,
        "Tus datos están protegidos localmente en la carpeta 'data' del proyecto. Puedes crear copias de "
        "seguridad, restaurar un archivo .db previo o vaciar los registros de prueba para empezar de cero.");

    btnRespaldo_ = Ui::botonExito(hwnd_, ID_CFG_RESPALDO, L"Crear copia de seguridad (.db)");
    btnRestaurarBd_ = Ui::botonPrimario(hwnd_, ID_CFG_RESTAURAR_BD, L"Restaurar respaldo (.db)");
    btnAbrirCarpeta_ = Ui::boton(hwnd_, ID_CFG_ABRIR_CARPETA, L"Abrir carpeta de respaldos");
    btnReiniciarBd_ = Ui::botonPeligro(hwnd_, ID_CFG_REINICIAR_BD, L"Vaciar base de datos");
}

void ConfiguracionTab::alRedimensionar(int ancho, int alto) {
    (void)alto;
    const int m = Ui::px(18);
    const int gap = Ui::px(16);
    const int yTop = m;
    const int altoSuperior = Ui::px(290);
    const int anchoCol = (ancho - 2 * m - gap) / 2;

    cardTaller_ = {m, yTop, m + anchoCol, yTop + altoSuperior};
    cardCalculo_ = {m + anchoCol + gap, yTop, ancho - m, yTop + altoSuperior};

    const int pad = Ui::px(16);
    const int etqW = Ui::px(195);
    const int paso = Ui::px(38);

    auto colocarPar = [&](const RECT& card, int fila, HWND lbl, HWND ctl, bool esCombo = false) {
        const int x = card.left + pad;
        const int y = card.top + Ui::px(50) + fila * paso;
        const int wTotal = (card.right - card.left) - 2 * pad;
        Ui::mover(lbl, x, y + Ui::px(4), etqW, Ui::px(20));
        const int xc = x + etqW + Ui::px(8);
        const int wc = std::max(Ui::px(80), wTotal - etqW - Ui::px(8));
        if (esCombo) Ui::moverCombo(ctl, xc, y, wc);
        else Ui::mover(ctl, xc, y, wc, Ui::px(26));
    };

    colocarPar(cardTaller_, 0, lblNombre_, edNombre_);
    colocarPar(cardTaller_, 1, lblRif_, edRif_);
    colocarPar(cardTaller_, 2, lblTelefono_, edTelefono_);
    colocarPar(cardTaller_, 3, lblDireccion_, edDireccion_);

    colocarPar(cardCalculo_, 0, lblMonedaLocal_, cbMonedaLocal_, true);
    colocarPar(cardCalculo_, 1, lblTasa_, edTasa_);
    colocarPar(cardCalculo_, 2, lblTarifaHora_, edTarifaHora_);
    colocarPar(cardCalculo_, 3, lblMargen_, edMargen_);
    colocarPar(cardCalculo_, 4, lblUmbral_, edUmbral_);

    const int yBotonesCfg = cardTaller_.bottom - pad - Ui::px(34);
    Ui::mover(btnGuardar_, cardTaller_.left + pad, yBotonesCfg, Ui::px(230), Ui::px(32));
    Ui::mover(btnRestaurar_, cardTaller_.left + pad + Ui::px(240), yBotonesCfg, Ui::px(140), Ui::px(32));

    const int yRespaldo = cardTaller_.bottom + gap;
    cardRespaldo_ = {m, yRespaldo, ancho - m, yRespaldo + Ui::px(185)};

    const int xR = cardRespaldo_.left + pad;
    const int wR = (cardRespaldo_.right - cardRespaldo_.left) - 2 * pad;
    Ui::mover(lblInfoBd_, xR, cardRespaldo_.top + Ui::px(48), Ui::px(260), Ui::px(20));
    Ui::mover(edRutaBd_, xR + Ui::px(265), cardRespaldo_.top + Ui::px(45), wR - Ui::px(265), Ui::px(26));
    Ui::mover(lblNotaRespaldo_, xR, cardRespaldo_.top + Ui::px(82), wR, Ui::px(38));

    const int yBtnBd = cardRespaldo_.top + Ui::px(130);
    Ui::mover(btnRespaldo_, xR, yBtnBd, Ui::px(210), Ui::px(34));
    Ui::mover(btnRestaurarBd_, xR + Ui::px(220), yBtnBd, Ui::px(195), Ui::px(34));
    Ui::mover(btnAbrirCarpeta_, xR + Ui::px(425), yBtnBd, Ui::px(195), Ui::px(34));
    Ui::mover(btnReiniciarBd_, xR + wR - Ui::px(195), yBtnBd, Ui::px(195), Ui::px(34));

    InvalidateRect(hwnd_, nullptr, FALSE);
}

void ConfiguracionTab::alPintar(HDC dc, const RECT& area) {
    (void)area;
    Ui::dibujarTarjeta(dc, cardTaller_, L"Datos Comerciales del Taller (Recibos y Cotizaciones)",
                       Ui::Color::Superficie, Ui::Color::BordeTarjeta, Ui::Color::Primario);
    Ui::dibujarTarjeta(dc, cardCalculo_, L"Moneda, Costos de Impresión y Alertas por Defecto",
                       Ui::Color::Superficie, Ui::Color::BordeTarjeta, Ui::Color::Primario);
    Ui::dibujarTarjeta(dc, cardRespaldo_, L"Respaldo, Exportaciones y Mantenimiento de Base de Datos",
                       Ui::Color::Superficie, Ui::Color::BordeTarjeta, Ui::Color::Exito);
}

void ConfiguracionTab::actualizar() {
    const Configuracion cfg = srv_.config.cargar();
    Ui::ponerTexto(edNombre_, cfg.nombreTaller);
    Ui::ponerTexto(edRif_, cfg.rifTaller);
    Ui::ponerTexto(edTelefono_, cfg.telefonoTaller);
    Ui::ponerTexto(edDireccion_, cfg.direccionTaller);
    Ui::ponerTexto(cbMonedaLocal_, cfg.monedaLocal);
    Ui::ponerTexto(edTasa_, Ui::numeroCorto(cfg.tasaCambio, 2));
    Ui::ponerTexto(edTarifaHora_, Ui::numeroCorto(cfg.tarifaHoraMaquinaUsd, 4));
    Ui::ponerTexto(edMargen_, Ui::numeroCorto(cfg.margenDefectoPct, 2));
    Ui::ponerTexto(edUmbral_, Ui::numeroCorto(cfg.umbralCriticoG, 1));
}

void ConfiguracionTab::alComando(int id, int codigo, HWND origen) {
    (void)origen;
    if (codigo != BN_CLICKED) return;
    switch (id) {
        case ID_CFG_GUARDAR:
            guardarConfiguracion();
            break;
        case ID_CFG_RESTAURAR:
            Ui::ejecutarSeguro(hwnd_, [this] { actualizar(); });
            break;
        case ID_CFG_RESPALDO:
            crearRespaldo();
            break;
        case ID_CFG_RESTAURAR_BD:
            restaurarRespaldo();
            break;
        case ID_CFG_ABRIR_CARPETA:
            abrirCarpetaExportaciones();
            break;
        case ID_CFG_REINICIAR_BD:
            reiniciarBaseDatos();
            break;
    }
}

void ConfiguracionTab::guardarConfiguracion() {
    Ui::ejecutarSeguro(hwnd_, [this] {
        Configuracion cfg = srv_.config.cargar();
        cfg.nombreTaller = Util::recortar(Ui::textoDe(edNombre_));
        if (cfg.nombreTaller.empty()) throw NegocioException("El nombre del taller no puede estar vacío.");
        cfg.rifTaller = Util::recortar(Ui::textoDe(edRif_));
        cfg.telefonoTaller = Util::recortar(Ui::textoDe(edTelefono_));
        cfg.direccionTaller = Util::recortar(Ui::textoDe(edDireccion_));
        cfg.monedaLocal = Util::recortar(Ui::textoDe(cbMonedaLocal_));
        if (cfg.monedaLocal.empty()) cfg.monedaLocal = "Bs";

        cfg.tasaCambio = Ui::numeroNoNegativo(edTasa_, "Tasa de cambio", 1.0);
        if (cfg.tasaCambio <= 0) throw NegocioException("La tasa de cambio debe ser mayor que cero.");
        cfg.tarifaHoraMaquinaUsd = Ui::numeroNoNegativo(edTarifaHora_, "Tarifa máquina / hora", 0.35);
        cfg.margenDefectoPct = Ui::numeroNoNegativo(edMargen_, "Margen de ganancia base", 40.0);
        cfg.umbralCriticoG = Ui::numeroNoNegativo(edUmbral_, "Alerta de bobina crítica", 150.0);

        srv_.config.guardar(cfg);
        actualizar();
        if (alGuardarCallback_) alGuardarCallback_();
        Ui::info(hwnd_, "Configuración del taller guardada correctamente.");
    });
}

void ConfiguracionTab::crearRespaldo() {
    Ui::ejecutarSeguro(hwnd_, [this] {
        try {
            srv_.db.execute("PRAGMA wal_checkpoint(FULL);");
        } catch (...) {}

        const std::wstring dir = Ui::carpetaExportaciones();
        std::time_t ahora = std::time(nullptr);
        std::tm tmLocal = {};
        localtime_s(&tmLocal, &ahora);
        wchar_t sello[64] = L"";
        std::wcsftime(sello, 64, L"%Y%m%d_%H%M%S", &tmLocal);

        const std::wstring destino = dir + L"\\Respaldo_Acasia_" + sello + L".db";
        if (!CopyFileW(rutaBd_.c_str(), destino.c_str(), FALSE)) {
            throw NegocioException("No se pudo copiar el archivo de base de datos al destino.");
        }
        Ui::info(hwnd_, "Copia de seguridad creada con éxito en:\n" + Texto::aUtf8(destino));
    });
}

void ConfiguracionTab::restaurarRespaldo() {
    wchar_t archivo[MAX_PATH] = L"";
    const std::wstring dirInicial = Ui::carpetaExportaciones();

    OPENFILENAMEW ofn = {};
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = hwnd_;
    ofn.lpstrFilter = L"Respaldos SQLite (*.db)\0*.db\0Todos los archivos (*.*)\0*.*\0";
    ofn.lpstrFile = archivo;
    ofn.nMaxFile = MAX_PATH;
    ofn.lpstrInitialDir = dirInicial.c_str();
    ofn.lpstrTitle = L"Seleccionar copia de seguridad (.db) para restaurar";
    ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR;

    if (!GetOpenFileNameW(&ofn)) return;

    const std::wstring origen(archivo);
    if (_wcsicmp(origen.c_str(), rutaBd_.c_str()) == 0) {
        Ui::aviso(hwnd_, "El archivo seleccionado ya es la base de datos activa.");
        return;
    }

    if (!Ui::confirmar(hwnd_,
                       "¿Deseas restaurar la base de datos desde:\n" + Texto::aUtf8(origen) +
                           "?\n\nSe reemplazará la base de datos actual por los datos del respaldo.")) {
        return;
    }

    Ui::ejecutarSeguro(hwnd_, [this, &origen] {
        srv_.db.close();
        const std::wstring wal = rutaBd_ + L"-wal";
        const std::wstring shm = rutaBd_ + L"-shm";
        DeleteFileW(wal.c_str());
        DeleteFileW(shm.c_str());

        if (!CopyFileW(origen.c_str(), rutaBd_.c_str(), FALSE)) {
            srv_.db.open(Texto::aUtf8(rutaBd_));
            throw NegocioException("No se pudo copiar el archivo de respaldo sobre la base de datos activa.");
        }

        srv_.db.open(Texto::aUtf8(rutaBd_));
        try {
            srv_.db.execute("UPDATE InventarioFilamentos SET precio_venta_gramo = costo_por_gramo "
                            "WHERE ABS(precio_venta_gramo - costo_por_gramo) > 0.00001;");
        } catch (...) {}

        actualizar();
        if (alGuardarCallback_) alGuardarCallback_();
        Ui::info(hwnd_, "Copia de seguridad restaurada exitosamente.");
    });
}

void ConfiguracionTab::abrirCarpetaExportaciones() {
    const std::wstring dir = Ui::carpetaExportaciones();
    ShellExecuteW(hwnd_, L"open", dir.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
}

void ConfiguracionTab::reiniciarBaseDatos() {
    if (!Ui::confirmar(hwnd_,
                       "¿Estás seguro de que deseas vaciar TODA la base de datos?\n\n"
                       "Se eliminarán todas las órdenes, movimientos de caja, bobinas y clientes "
                       "(y sus contadores volverán a N° 1). Se conservarán únicamente los datos de tu taller.")) {
        return;
    }
    Ui::ejecutarSeguro(hwnd_, [this] {
        Transaction tx(srv_.db);
        srv_.db.execute("DELETE FROM MovimientosCaja;");
        srv_.db.execute("DELETE FROM DetalleOrden;");
        srv_.db.execute("DELETE FROM Ordenes;");
        srv_.db.execute("DELETE FROM InventarioFilamentos;");
        srv_.db.execute("DELETE FROM Clientes;");
        srv_.db.execute("DELETE FROM Maquinas WHERE id > 1;");
        srv_.db.execute("DELETE FROM sqlite_sequence;");
        tx.commit();
        try {
            srv_.db.execute("VACUUM;");
        } catch (...) {}
        if (alGuardarCallback_) alGuardarCallback_();
        Ui::info(hwnd_, "La base de datos ha sido reiniciada desde cero (contadores en N° 1).");
    });
}
