// =============================================================================
//  Acasia - Util.h  (Utilidades de la capa de negocio y exportacion)
// =============================================================================
#pragma once

#include <algorithm>
#include <cctype>
#include <cmath>
#include <iomanip>
#include <locale>
#include <sstream>
#include <string>
#include <vector>

#include "DatabaseManager.h"
#include "Entidades.h"

namespace Util {

inline bool esFinito(double valor) { return std::isfinite(valor); }

// Redondeo comercial (por defecto a centavos), normalizando -0.0 a 0.0.
inline double redondear(double valor, int decimales = 2) {
    if (!std::isfinite(valor)) return 0.0;
    const double factor = std::pow(10.0, decimales);
    const double r = std::round(valor * factor) / factor;
    return (r == 0.0) ? 0.0 : r;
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
    if (!std::isfinite(valor) || valor == 0.0) valor = 0.0;
    std::ostringstream os;
    os.imbue(std::locale::classic());
    os << std::setprecision(10) << valor;
    return os.str();
}

// Formato numerico decimal fijo independiente de locale y sin buffer fijo.
inline std::string formato(double valor, int decimales = 2) {
    if (!std::isfinite(valor)) valor = 0.0;
    double v = redondear(valor, decimales);
    if (v == 0.0) v = 0.0;
    std::ostringstream os;
    os.imbue(std::locale::classic());
    os << std::fixed << std::setprecision(decimales) << v;
    std::string out = os.str();
    // Evitar "-0.00" por residuos de redondeo
    if (!out.empty() && out[0] == '-') {
        bool todoCero = true;
        for (size_t i = 1; i < out.size(); ++i) {
            if (out[i] != '0' && out[i] != '.') {
                todoCero = false;
                break;
            }
        }
        if (todoCero) out.erase(0, 1);
    }
    return out;
}

// Formato numerico para CSV en espanol (sep=;, coma decimal).
inline std::string formatoCsv(double valor, int decimales = 2) {
    std::string s = formato(valor, decimales);
    std::replace(s.begin(), s.end(), '.', ',');
    return s;
}

// Escapa un campo de texto para exportacion CSV separada por punto y coma
// y neutraliza formulas peligrosas (=, +, -, @, tab, CR) en Excel.
inline std::string celdaCsv(const std::string& texto) {
    std::string seguro = texto;
    if (!seguro.empty()) {
        const char p = seguro[0];
        if (p == '=' || p == '+' || p == '-' || p == '@' || p == '\t' || p == '\r') {
            seguro.insert(seguro.begin(), '\'');
        }
    }
    bool necesitaComillas = false;
    for (char c : seguro) {
        if (c == ';' || c == '"' || c == '\n' || c == '\r') {
            necesitaComillas = true;
            break;
        }
    }
    if (!necesitaComillas) return seguro;
    std::string out = "\"";
    for (char c : seguro) {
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
            case '&':  res += "&amp;"; break;
            case '<':  res += "&lt;"; break;
            case '>':  res += "&gt;"; break;
            case '"':  res += "&quot;"; break;
            case '\'': res += "&#39;"; break;
            default:   res += c; break;
        }
    }
    return res;
}

// Normaliza claves de material/color/marca recortando espacios y plegando
// mayusculas ASCII y letras UTF-8 acentuadas/Ñ comunes del espanol.
inline std::string claveMaterialNormalizada(const std::string& texto) {
    std::string limpio = recortar(texto);
    std::string out;
    out.reserve(limpio.size());
    for (size_t i = 0; i < limpio.size(); ++i) {
        const unsigned char c = static_cast<unsigned char>(limpio[i]);
        if (c == 0xC3 && i + 1 < limpio.size()) {
            const unsigned char c2 = static_cast<unsigned char>(limpio[i + 1]);
            // UTF-8 Latin-1 Supplement uppercase (U+00C0..U+00DE excepto U+00D7)
            if (c2 >= 0x80 && c2 <= 0x9E && c2 != 0x97) {
                out.push_back(static_cast<char>(0xC3));
                out.push_back(static_cast<char>(c2 + 0x20));
                ++i;
                continue;
            }
        }
        out.push_back(static_cast<char>(std::tolower(c)));
    }
    return out;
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

// Valida formato estricto ISO (AAAA-MM-DD, AAAA-MM-DD HH:MM o AAAA-MM-DD HH:MM:SS)
// y confirma fecha de calendario real con SQLite.
inline bool fechaValida(DatabaseManager& db, const std::string& fecha) {
    const auto esDig = [](char c) { return c >= '0' && c <= '9'; };
    const size_t n = fecha.size();
    bool ok = false;
    if (n == 10 || n == 16 || n == 19) {
        ok = esDig(fecha[0]) && esDig(fecha[1]) && esDig(fecha[2]) && esDig(fecha[3]) &&
             fecha[4] == '-' &&
             esDig(fecha[5]) && esDig(fecha[6]) &&
             fecha[7] == '-' &&
             esDig(fecha[8]) && esDig(fecha[9]);
        if (ok && n >= 16) {
            ok = fecha[10] == ' ' &&
                 esDig(fecha[11]) && esDig(fecha[12]) &&
                 fecha[13] == ':' &&
                 esDig(fecha[14]) && esDig(fecha[15]);
        }
        if (ok && n == 19) {
            ok = fecha[16] == ':' && esDig(fecha[17]) && esDig(fecha[18]);
        }
    }
    if (!ok) return false;

    // Verificar mes/dia real de calendario con SQLite (evita 2026-02-31 o 2026-13-01,
    // que SQLite normaliza a marzo si solo se comprueba IS NOT NULL).
    Statement st = db.prepare("SELECT date(?1) = substr(?1, 1, 10) AND datetime(?1) IS NOT NULL;");
    st.bindText(1, fecha);
    return st.step() && st.columnInt(0) == 1;
}

inline bool validarGruposMiles(const std::string& enteroCrudo, char sep) {
    // Valida formato N{1,3}(sep N{3})+ en la parte entera (sin separador decimal).
    size_t ini = 0;
    if (!enteroCrudo.empty() && (enteroCrudo[0] == '+' || enteroCrudo[0] == '-')) ini = 1;
    const std::string entero = enteroCrudo.substr(ini);
    if (entero.empty()) return false;
    size_t pos = 0;
    bool primero = true;
    while (pos <= entero.size()) {
        const size_t next = entero.find(sep, pos);
        const std::string grupo = (next == std::string::npos) ? entero.substr(pos) : entero.substr(pos, next - pos);
        if (grupo.empty()) return false;
        for (char c : grupo) {
            if (c < '0' || c > '9') return false;
        }
        if (primero) {
            if (grupo.size() > 3) return false;
            primero = false;
        } else {
            if (grupo.size() != 3) return false;
        }
        if (next == std::string::npos) break;
        pos = next + 1;
    }
    return true;
}

// Lectura de numeros escritos por el usuario.
// Soporta formato US (1,234.56) y LatAm/VE (1.234,56 / 1.000.000,50).
inline bool leerNumero(const std::string& crudo, double& valor) {
    std::string t = recortar(crudo);
    if (t.empty()) return false;

    for (size_t i = 0; i < t.size(); ++i) {
        const char c = t[i];
        if (!((c >= '0' && c <= '9') || c == '.' || c == ',' || c == '-' || c == '+')) return false;
        if ((c == '-' || c == '+') && i != 0) return false;
    }

    const size_t ultPunto = t.rfind('.');
    const size_t ultComa = t.rfind(',');
    const bool hayPunto = ultPunto != std::string::npos;
    const bool hayComa = ultComa != std::string::npos;

    if (hayPunto && hayComa) {
        if (ultComa > ultPunto) {
            // Formato LatAm: 1.234,56 -> '.' miles, ',' decimal
            if (t.find(',') != ultComa) return false;
            if (!validarGruposMiles(t.substr(0, ultComa), '.')) return false;
            t.erase(std::remove(t.begin(), t.end(), '.'), t.end());
            std::replace(t.begin(), t.end(), ',', '.');
        } else {
            // Formato US: 1,234.56 -> ',' miles, '.' decimal
            if (t.find('.') != ultPunto) return false;
            if (!validarGruposMiles(t.substr(0, ultPunto), ',')) return false;
            t.erase(std::remove(t.begin(), t.end(), ','), t.end());
        }
    } else if (hayComa) {
        if (t.find(',') != ultComa) {
            if (!validarGruposMiles(t, ',')) return false;
            t.erase(std::remove(t.begin(), t.end(), ','), t.end());
        } else {
            std::replace(t.begin(), t.end(), ',', '.');
        }
    } else if (hayPunto) {
        if (t.find('.') != ultPunto) {
            // Si hay multiples puntos (ej. 1.000.000), todos deben formar grupos de miles.
            if (!validarGruposMiles(t, '.')) return false;
            t.erase(std::remove(t.begin(), t.end(), '.'), t.end());
        }
    }

    if (t.empty() || t == "+" || t == "-" || t == "." || t == "+." || t == "-.") return false;

    std::istringstream is(t);
    is.imbue(std::locale::classic());
    double v = 0.0;
    if (!(is >> v) || !is.eof() || !std::isfinite(v)) return false;
    valor = (v == 0.0) ? 0.0 : v;
    return true;
}

// Conversor inteligente de tiempo a horas decimales.
// Soporta:
//  - Numeros directos: "2.5", "4", "0,75"
//  - Formato reloj: "3:45" (3h 45m), "03:45:00", ":45"
//  - Sufijos naturales: "3h 45m", "1d 2h 30m", "2 días 3 horas", "45min", "2.5h", "90s"
inline bool leerTiempoHoras(const std::string& crudo, double& horas) {
    std::string s = recortar(crudo);
    if (s.empty()) return false;
    if (s.find('-') != std::string::npos) return false;

    // Convertir a minusculas (ASCII + UTF-8 español)
    s = claveMaterialNormalizada(s);

    // Caso 1: Formato reloj con dos puntos (ej. "3:45", "03:45:00", ":45")
    if (s.find(':') != std::string::npos) {
        std::vector<std::string> partes;
        std::stringstream ss(s);
        std::string parte;
        while (std::getline(ss, parte, ':')) {
            partes.push_back(recortar(parte));
        }
        // getline omite un segmento vacio final si termina en ':'
        if (!s.empty() && s.back() == ':') partes.push_back("");

        bool algunNumero = false;
        if (partes.size() == 2) {
            double h = 0.0, m = 0.0;
            if (!partes[0].empty()) {
                if (!leerNumero(partes[0], h)) return false;
                algunNumero = true;
            }
            if (!partes[1].empty()) {
                if (!leerNumero(partes[1], m)) return false;
                algunNumero = true;
            }
            if (!algunNumero || h < 0.0 || m < 0.0) return false;
            const double res = redondear(h + (m / 60.0), 4);
            if (!std::isfinite(res)) return false;
            horas = res;
            return true;
        } else if (partes.size() == 3) {
            double h = 0.0, m = 0.0, seg = 0.0;
            if (!partes[0].empty()) {
                if (!leerNumero(partes[0], h)) return false;
                algunNumero = true;
            }
            if (!partes[1].empty()) {
                if (!leerNumero(partes[1], m)) return false;
                algunNumero = true;
            }
            if (!partes[2].empty()) {
                if (!leerNumero(partes[2], seg)) return false;
                algunNumero = true;
            }
            if (!algunNumero || h < 0.0 || m < 0.0 || seg < 0.0) return false;
            const double res = redondear(h + (m / 60.0) + (seg / 3600.0), 4);
            if (!std::isfinite(res)) return false;
            horas = res;
            return true;
        }
        return false;
    }

    // Caso 2: Numero directo (ej. "3.5", "4", "0,75")
    double numDirecto = 0.0;
    if (leerNumero(s, numDirecto)) {
        if (numDirecto < 0.0 || !std::isfinite(numDirecto)) return false;
        horas = redondear(numDirecto, 4);
        return true;
    }

    // Caso 3: Formato con letras/sufijos: "3h 45m", "1d 2h 30min", "1 día", "45m", "2.5h"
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
            } else if ((c == '.' || c == ',') && !tienePuntoOComa &&
                       (i + 1 < s.size()) && (s[i + 1] >= '0' && s[i + 1] <= '9')) {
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
        while (i < s.size()) {
            const unsigned char u = static_cast<unsigned char>(s[i]);
            if (std::isalpha(u)) {
                ++i;
            } else if (u == 0xC3 && i + 1 < s.size()) {
                i += 2;
            } else {
                break;
            }
        }
        std::string uni = s.substr(inicioUni, i - inicioUni);

        if (uni.empty()) {
            // Rechazar numeros sueltos sin unidad (ej. "3h 30" ambiguo)
            if (encontroUnidad) return false;
            return false;
        }

        if (uni == "d" || uni == "dia" || uni == "dias" || uni == "d\xC3\xAD" "a" || uni == "d\xC3\xAD" "as" ||
            uni == "day" || uni == "days") {
            acumHoras += val * 24.0;
            encontroUnidad = true;
        } else if (uni == "h" || uni == "hr" || uni == "hrs" || uni == "hora" || uni == "horas" ||
                   uni == "hour" || uni == "hours") {
            acumHoras += val;
            encontroUnidad = true;
        } else if (uni == "m" || uni == "min" || uni == "mins" || uni == "minuto" || uni == "minutos" ||
                   uni == "minute" || uni == "minutes") {
            acumHoras += val / 60.0;
            encontroUnidad = true;
        } else if (uni == "s" || uni == "sec" || uni == "secs" || uni == "seg" || uni == "segs" ||
                   uni == "segundo" || uni == "segundos" || uni == "second" || uni == "seconds") {
            acumHoras += val / 3600.0;
            encontroUnidad = true;
        } else {
            return false;
        }
    }

    if (!encontroUnidad || !std::isfinite(acumHoras)) return false;
    horas = redondear(acumHoras, 4);
    return true;
}

}  // namespace Util
