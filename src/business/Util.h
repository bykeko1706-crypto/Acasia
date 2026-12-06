// =============================================================================
//  Pixel Studio - Util.h  (Fase 2 - Utilidades de la capa de negocio)
// =============================================================================
#pragma once

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <iomanip>
#include <locale>
#include <sstream>
#include <string>
#include <vector>

#include "DatabaseManager.h"
#include "Entidades.h"

namespace Util {

// Redondeo comercial (por defecto a centavos).
inline double redondear(double valor, int decimales = 2) {
    const double factor = std::pow(10.0, decimales);
    return std::round(valor * factor) / factor;
}

inline std::string recortar(const std::string& s) {
    const char* blancos = " \t\r\n";
    size_t ini = s.find_first_not_of(blancos);
    if (ini == std::string::npos) return std::string();
    size_t fin = s.find_last_not_of(blancos);
    return s.substr(ini, fin - ini + 1);
}

inline bool vacio(const std::string& s) { return recortar(s).empty(); }

// true si el monto es menor a medio centavo (se considera cero).
inline bool casiCero(double valor) { return std::fabs(valor) < 0.005; }

// Numero -> texto sin depender de la configuracion regional de Windows.
inline std::string numeroATexto(double valor) {
    std::ostringstream os;
    os.imbue(std::locale::classic());
    os << std::setprecision(10) << valor;
    return os.str();
}

inline std::string formato(double valor, int decimales = 2) {
    char buffer[64];
    std::snprintf(buffer, sizeof(buffer), "%.*f", decimales, valor);
    return buffer;
}

// Escapa un campo para exportacion CSV separada por punto y coma.
inline std::string celdaCsv(const std::string& texto) {
    bool necesitaComillas = false;
    for (char c : texto) {
        if (c == ';' || c == '"' || c == '\n' || c == '\r') {
            necesitaComillas = true;
            break;
        }
    }
    if (!necesitaComillas) return texto;
    std::string out = "\"";
    for (char c : texto) {
        if (c == '"') out += "\"\"";
        else out += c;
    }
    out += "\"";
    return out;
}

// Escapa caracteres especiales de HTML.
inline std::string escaparHtml(const std::string& texto) {
    std::string res;
    res.reserve(texto.size() + 16);
    for (char c : texto) {
        switch (c) {
            case '&': res += "&amp;"; break;
            case '<': res += "&lt;"; break;
            case '>': res += "&gt;"; break;
            case '"': res += "&quot;"; break;
            default: res += c; break;
        }
    }
    return res;
}

inline std::string claveMaterialNormalizada(const std::string& texto) {
    std::string limpio = recortar(texto);
    for (char& c : limpio) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return limpio;
}

// Convierte un texto de busqueda en patron LIKE seguro: %texto% (usar con ESCAPE '\').
inline std::string patronLike(const std::string& filtro) {
    std::string out = "%";
    for (char c : recortar(filtro)) {
        if (c == '%' || c == '_' || c == '\\') out += '\\';
        out += c;
    }
    out += "%";
    return out;
}

// Ids opcionales: 0 se guarda como NULL.
inline void bindId(Statement& st, int indice, Id id) {
    if (id > 0) st.bindInt64(indice, id);
    else st.bindNull(indice);
}

// Valida con SQLite que el texto sea una fecha (AAAA-MM-DD o AAAA-MM-DD HH:MM:SS).
inline bool fechaValida(DatabaseManager& db, const std::string& fecha) {
    Statement st = db.prepare("SELECT datetime(?1);");
    st.bindText(1, fecha);
    return st.step() && !st.columnIsNull(0);
}

// Lectura de numeros escritos por el usuario (soporta punto o coma decimal).
inline bool leerNumero(const std::string& crudo, double& valor) {
    std::string t = recortar(crudo);
    if (t.empty()) return false;

    for (char c : t) {
        if (!((c >= '0' && c <= '9') || c == '.' || c == ',' || c == '-' || c == '+')) return false;
    }
    const bool hayPunto = t.find('.') != std::string::npos;
    const bool hayComa = t.find(',') != std::string::npos;
    if (hayPunto && hayComa) {
        t.erase(std::remove(t.begin(), t.end(), ','), t.end());
    } else if (hayComa) {
        std::replace(t.begin(), t.end(), ',', '.');
    }

    char* fin = nullptr;
    const double v = std::strtod(t.c_str(), &fin);
    if (fin == t.c_str() || *fin != '\0' || !std::isfinite(v)) return false;
    valor = v;
    return true;
}

// Conversor inteligente de tiempo a horas decimales.
// Soporta:
//  - Numeros directos: "2.5", "4", "0,75"
//  - Formato reloj: "3:45" (3h 45m), "03:45:00", ":45"
//  - Sufijos naturales: "3h 45m", "1d 2h 30m", "45min", "2.5h", "90s"
inline bool leerTiempoHoras(const std::string& crudo, double& horas) {
    std::string s = recortar(crudo);
    if (s.empty()) return false;
    if (s.find('-') != std::string::npos) return false;

    // Convertir a minusculas para homogeneizar unidades
    for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));

    // Caso 1: Formato reloj con dos puntos (ej. "3:45", "03:45:00", ":45")
    if (s.find(':') != std::string::npos) {
        std::vector<std::string> partes;
        std::stringstream ss(s);
        std::string parte;
        while (std::getline(ss, parte, ':')) {
            partes.push_back(recortar(parte));
        }
        if (partes.size() == 2) {
            double h = 0.0, m = 0.0;
            if (partes[0].empty()) h = 0.0;
            else if (!leerNumero(partes[0], h)) return false;

            if (partes[1].empty()) m = 0.0;
            else if (!leerNumero(partes[1], m)) return false;

            if (h < 0.0 || m < 0.0) return false;
            horas = redondear(h + (m / 60.0), 4);
            return true;
        } else if (partes.size() == 3) {
            double h = 0.0, m = 0.0, seg = 0.0;
            if (!partes[0].empty() && !leerNumero(partes[0], h)) return false;
            if (!partes[1].empty() && !leerNumero(partes[1], m)) return false;
            if (!partes[2].empty() && !leerNumero(partes[2], seg)) return false;
            if (h < 0.0 || m < 0.0 || seg < 0.0) return false;
            horas = redondear(h + (m / 60.0) + (seg / 3600.0), 4);
            return true;
        }
        return false;
    }

    // Caso 2: Numero directo (ej. "3.5", "4", "0,75")
    double numDirecto = 0.0;
    if (leerNumero(s, numDirecto)) {
        if (numDirecto < 0.0) return false;
        horas = redondear(numDirecto, 4);
        return true;
    }

    // Caso 3: Formato con letras/sufijos: "3h 45m", "1d 2h 30min", "45m", "2.5h"
    double acumHoras = 0.0;
    bool encontroUnidad = false;

    size_t i = 0;
    while (i < s.size()) {
        while (i < s.size() && (s[i] == ' ' || s[i] == '\t' || s[i] == '+' || s[i] == ';')) {
            ++i;
        }
        if (i >= s.size()) break;

        size_t inicioNum = i;
        bool tienePuntoOComa = false;
        while (i < s.size()) {
            char c = s[i];
            if (c >= '0' && c <= '9') {
                ++i;
            } else if ((c == '.' || c == ',') && !tienePuntoOComa && (i + 1 < s.size()) && (s[i + 1] >= '0' && s[i + 1] <= '9')) {
                tienePuntoOComa = true;
                ++i;
            } else {
                break;
            }
        }

        if (inicioNum == i) {
            if (s[i] == ',' || s[i] == '&') {
                ++i;
                continue;
            }
            if (s.compare(i, 2, "y ") == 0) {
                i += 2;
                continue;
            }
            return false;
        }

        std::string strNum = s.substr(inicioNum, i - inicioNum);
        double val = 0.0;
        if (!leerNumero(strNum, val) || val < 0.0) return false;

        while (i < s.size() && (s[i] == ' ' || s[i] == '\t')) ++i;

        size_t inicioUni = i;
        while (i < s.size() && (std::isalpha(static_cast<unsigned char>(s[i])) || 
                                s[i] == static_cast<char>(0xC3) || s[i] == static_cast<char>(0xAD) || 
                                s[i] == static_cast<char>(0xA1) || s[i] == static_cast<char>(0xAD))) {
            ++i;
        }
        std::string uni = s.substr(inicioUni, i - inicioUni);

        if (uni.empty()) {
            acumHoras += val;
            encontroUnidad = true;
        } else {
            if (uni == "d" || uni == "dia" || uni == "dias" || uni == "day" || uni == "days") {
                acumHoras += val * 24.0;
                encontroUnidad = true;
            } else if (uni == "h" || uni == "hr" || uni == "hrs" || uni == "hora" || uni == "horas" || uni == "hour" || uni == "hours") {
                acumHoras += val;
                encontroUnidad = true;
            } else if (uni == "m" || uni == "min" || uni == "mins" || uni == "minuto" || uni == "minutos" || uni == "minute" || uni == "minutes") {
                acumHoras += val / 60.0;
                encontroUnidad = true;
            } else if (uni == "s" || uni == "sec" || uni == "secs" || uni == "seg" || uni == "segs" || uni == "segundo" || uni == "segundos" || uni == "second" || uni == "seconds") {
                acumHoras += val / 3600.0;
                encontroUnidad = true;
            } else {
                return false;
            }
        }
    }

    if (!encontroUnidad) return false;
    horas = redondear(acumHoras, 4);
    return true;
}

}  // namespace Util
