// =============================================================================
//  Acasia - UiUtil.h  (Utilidades y Sistema Visual Moderno Win32)
//
//  Funciones de ayuda para crear controles, llenar tablas (ListView), convertir
//  texto UTF-8 <-> UTF-16, mostrar mensajes, dar formato a montos y dibujar
//  tarjetas y botones con acabado profesional.
// =============================================================================
#pragma once

#include <windows.h>
#include <commctrl.h>

#include <functional>
#include <string>
#include <vector>

namespace Ui {

enum class Fuente { Normal, Negrita, Subtitulo, Titulo, Cifra };

enum class EstiloBoton { Secundario, Primario, Exito, Peligro };

namespace Color {
    constexpr COLORREF FondoPagina     = RGB(15, 16, 22);    // Deep Obsidian (#0F1016)
    constexpr COLORREF Superficie      = RGB(24, 26, 36);    // Velvet Card Surface (#181A24)
    constexpr COLORREF FondoCampo      = RGB(18, 20, 28);    // Dark Slate Input (#12141C)
    constexpr COLORREF BordeTarjeta    = RGB(46, 50, 68);    // Subtle Slate Border (#2E3244)
    constexpr COLORREF SidebarFondo    = RGB(11, 12, 17);    // Obsidian Sidebar (#0B0C11)
    constexpr COLORREF SidebarHover    = RGB(31, 34, 48);    // Subtle Indigo Hover (#1F2230)
    constexpr COLORREF SidebarActivo   = RGB(236, 154, 136); // Champagne Rose-Gold (#EC9A88)
    constexpr COLORREF TextoPrincipal  = RGB(246, 244, 248); // Ivory Pearl (#F6F4F8)
    constexpr COLORREF TextoSecundario = RGB(156, 162, 184); // Cool Lavender Gray (#9CA2B8)
    constexpr COLORREF Primario        = RGB(224, 122, 104); // Rose-Gold Coral (#E07A68)
    constexpr COLORREF PrimarioHover   = RGB(204, 102, 86);  // Deep Rose Coral (#CC6656)
    constexpr COLORREF Exito           = RGB(52, 211, 153);  // Modern Emerald (#34D399)
    constexpr COLORREF ExitoHover      = RGB(110, 231, 183); // Soft Mint (#6EE7B7)
    constexpr COLORREF ExitoFondo      = RGB(18, 42, 36);    // Deep Emerald Surface (#122A24)
    constexpr COLORREF Alerta          = RGB(251, 191, 36);  // Warm Gold (#FBBF24)
    constexpr COLORREF AlertaFondo     = RGB(46, 36, 16);    // Deep Amber Surface (#2E2410)
    constexpr COLORREF Peligro         = RGB(244, 114, 130); // Modern Crimson Rose (#F47282)
    constexpr COLORREF PeligroHover    = RGB(251, 156, 168); // Soft Blossom Rose (#FB9CA8)
    constexpr COLORREF PeligroFondo    = RGB(48, 22, 30);    // Deep Rose Surface (#30161E)
    constexpr COLORREF FilaAlterna     = RGB(22, 24, 34);    // Subtle Zebra Row (#161822)
}

// ---- Pantalla ------------------------------------------------------------------
void inicializar();                          // lee el DPI del sistema (llamar al inicio)
void finalizar();                            // libera fuentes, brochas, caches y GDI+
void aplicarTemaOscuroVentana(HWND hwnd);    // activa barra de titulo oscura en Windows 10/11
std::string etiquetaTasaRef(const std::string& simbolo);
std::wstring carpetaBaseProyecto();
std::wstring carpetaExportaciones();         // devuelve (y crea) la carpeta exports del proyecto
std::wstring carpetaLogos();                 // devuelve (y crea) la carpeta assets\logos del proyecto
std::wstring resolverRutaRelativa(const std::string& rutaRelativa);

// ---- Logos e imagenes (PNG / JPG) ----------------------------------------------
bool seleccionarArchivoLogo(HWND padre, std::wstring& rutaOut);
std::string copiarLogoAlProyecto(const std::wstring& rutaOrigen, const std::string& prefijo,
                                 const std::string& rutaAnterior = "");
void eliminarArchivoLogo(const std::string& rutaRelativa);
std::string archivoImagenADataUri(const std::string& rutaRelativa);
void dibujarImagenAjustada(HDC dc, const RECT& r, const std::string& rutaRelativa,
                           COLORREF fondo = Color::FondoCampo);
int px(int valor);                           // escala un valor de 96 DPI al DPI actual
HFONT fuente(Fuente tipo = Fuente::Normal);  // fuentes Segoe UI compartidas
HBRUSH brochaFondoPagina();
HBRUSH brochaSuperficie();
HBRUSH brochaCampo();

// ---- Dibujo de tarjetas modernas -----------------------------------------------
void dibujarTarjeta(HDC dc, const RECT& r, const wchar_t* titulo = nullptr, COLORREF colorFondo = Color::Superficie,
                    COLORREF colorBorde = Color::BordeTarjeta, COLORREF acentoSuperior = CLR_INVALID);

// ---- Texto ---------------------------------------------------------------------
std::wstring w(const std::string& utf8);
std::string textoDe(HWND control);
void ponerTexto(HWND control, const std::string& utf8);
std::string multilineaDe(HWND control);   // convierte \r\n en \n
void ponerMultilinea(HWND control, const std::string& utf8);

// ---- Controles -----------------------------------------------------------------
HWND crearControl(const wchar_t* clase, const wchar_t* texto, DWORD estilo, DWORD estiloEx, HWND padre, int id);
HWND etiqueta(HWND padre, const std::string& texto, Fuente tipo = Fuente::Normal, bool enTarjeta = true);
HWND campoTexto(HWND padre, int id, bool multilinea = false);
HWND boton(HWND padre, int id, const wchar_t* texto, EstiloBoton estilo = EstiloBoton::Secundario,
           bool enTarjeta = true);
HWND botonPrimario(HWND padre, int id, const wchar_t* texto, bool enTarjeta = true);
HWND botonExito(HWND padre, int id, const wchar_t* texto, bool enTarjeta = true);
HWND botonPeligro(HWND padre, int id, const wchar_t* texto, bool enTarjeta = true);
HWND casilla(HWND padre, int id, const wchar_t* texto, bool enTarjeta = true);
void mover(HWND control, int x, int y, int ancho, int alto);
bool esEtiquetaEnTarjeta(HWND control);

// ---- Tablas (ListView en modo reporte) -----------------------------------------
HWND crearLista(HWND padre, int id);
void listaColumna(HWND lista, int indice, const wchar_t* titulo, int anchoPx96, bool derecha = false);
void listaLimpiar(HWND lista);
int listaAgregar(HWND lista, const std::vector<std::string>& celdas, LPARAM dato = 0);
int listaSeleccion(HWND lista);  // indice de la fila elegida o -1
void listaSeleccionar(HWND lista, int indice);
void listaDeseleccionar(HWND lista);
void listaAjustarColumna(HWND lista, int indice);

// ---- Listas desplegables (ComboBox) --------------------------------------------
HWND combo(HWND padre, int id, bool editable = false);
void moverCombo(HWND combo, int x, int y, int ancho);
void comboLimpiar(HWND combo);
int comboAgregar(HWND combo, const std::string& texto, LPARAM dato = 0);
int comboCantidad(HWND combo);
int comboSeleccion(HWND combo);
void comboSeleccionar(HWND combo, int indice);
LPARAM comboDato(HWND combo, int indice);
int comboBuscarDato(HWND combo, LPARAM dato);

// ---- Numeros escritos por el usuario -------------------------------------------
bool leerNumero(const std::string& texto, double& valor);
bool leerTiempoHoras(const std::string& texto, double& horas);
double numeroDe(HWND campo, const std::string& nombre, double siVacio);
double numeroNoNegativo(HWND campo, const std::string& nombre, double siVacio);
double horasDe(HWND campo, const std::string& nombre, double siVacio = 0.0);
int enteroDe(HWND campo, const std::string& nombre, int siVacio);
std::string numeroCorto(double valor, int maxDecimales = 4);
void pista(HWND campo, const std::string& texto);

// ---- Mensajes ------------------------------------------------------------------
void info(HWND padre, const std::string& mensaje);
void aviso(HWND padre, const std::string& mensaje);
void error(HWND padre, const std::string& mensaje);
bool confirmar(HWND padre, const std::string& pregunta);
bool ejecutarSeguro(HWND padre, const std::function<void()>& accion);

// ---- Formato de montos ---------------------------------------------------------
std::string usd(double monto);
std::string local(double monto, const std::string& simbolo);
std::string gramos(double g);
std::string soloFecha(const std::string& fechaHora);

}  // namespace Ui
