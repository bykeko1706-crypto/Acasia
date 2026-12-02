// =============================================================================
//  AcasiaSplash.cpp - Motor autocontenido del arbol animado con caida de hojas
// =============================================================================
#ifndef NOMINMAX
#define NOMINMAX
#endif

#include "AcasiaSplash.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <random>
#include <vector>

#ifdef _MSC_VER
#pragma comment(lib, "gdi32.lib")
#pragma comment(lib, "user32.lib")
#endif

namespace {

constexpr double kPasoFisica = 1.0 / 60.0;
constexpr double kPi = 3.14159265358979323846;
const wchar_t* const kClaseSplash = L"AcasiaSplashScreen";

struct Hoja {
    double x = 0.0;
    double y = 0.0;
    double vx = 0.0;
    double vy = 0.0;
    double largo = 6.0;
    double ancho = 2.5;
    double angulo = 0.0;
    double velAng = 0.0;
    double faseFlote = 0.0;
    double faseGiro = 0.0;
    double opacidad = 1.0;
    double edadVida = 0.0;
    double edadSuelo = 0.0;
    bool enSuelo = false;
    bool tonoAcento = false;
};

double clamp01(double v) {
    if (v < 0.0) return 0.0;
    if (v > 1.0) return 1.0;
    return v;
}

double smoothstep(double edge0, double edge1, double x) {
    if (std::abs(edge1 - edge0) < 1e-9) return 1.0;
    const double t = clamp01((x - edge0) / (edge1 - edge0));
    return t * t * (3.0 - 2.0 * t);
}

double easeOutCubic(double t) {
    const double u = 1.0 - clamp01(t);
    return 1.0 - u * u * u;
}

int leerDpiSistema() {
    int dpi = 96;
    HDC dc = GetDC(nullptr);
    if (dc) {
        dpi = GetDeviceCaps(dc, LOGPIXELSX);
        ReleaseDC(nullptr, dc);
    }
    return (dpi < 96) ? 96 : dpi;
}

int escalarDpi(int valor, int dpi) { return MulDiv(valor, dpi, 96); }

COLORREF lerpColor(COLORREF a, COLORREF b, double t) {
    const double u = clamp01(t);
    const int r = static_cast<int>(std::lround(GetRValue(a) + (GetRValue(b) - GetRValue(a)) * u));
    const int g = static_cast<int>(std::lround(GetGValue(a) + (GetGValue(b) - GetGValue(a)) * u));
    const int bl = static_cast<int>(std::lround(GetBValue(a) + (GetBValue(b) - GetBValue(a)) * u));
    return RGB(r, g, bl);
}

uint32_t empaquetarBGRA(uint8_t r, uint8_t g, uint8_t b, uint8_t a = 255) {
    return (static_cast<uint32_t>(a) << 24) | (static_cast<uint32_t>(r) << 16) |
           (static_cast<uint32_t>(g) << 8) | static_cast<uint32_t>(b);
}

void mezclarPixel(uint32_t& dst, uint8_t srcR, uint8_t srcG, uint8_t srcB, double alpha) {
    if (alpha <= 0.002) return;
    if (alpha >= 0.998) {
        dst = empaquetarBGRA(srcR, srcG, srcB);
        return;
    }
    const uint8_t dR = static_cast<uint8_t>((dst >> 16) & 0xFF);
    const uint8_t dG = static_cast<uint8_t>((dst >> 8) & 0xFF);
    const uint8_t dB = static_cast<uint8_t>(dst & 0xFF);
    const uint8_t r = static_cast<uint8_t>(std::lround(dR + (srcR - dR) * alpha));
    const uint8_t g = static_cast<uint8_t>(std::lround(dG + (srcG - dG) * alpha));
    const uint8_t b = static_cast<uint8_t>(std::lround(dB + (srcB - dB) * alpha));
    dst = empaquetarBGRA(r, g, b);
}

bool aplicarEsquinasRedondeadas(HWND hwnd, int w, int h, int dpi) {
    bool dwmOk = false;
    HMODULE dwm = GetModuleHandleW(L"dwmapi.dll");
    if (!dwm) dwm = LoadLibraryW(L"dwmapi.dll");
    if (dwm) {
        using FnDwmSetAttr = HRESULT(WINAPI*)(HWND, DWORD, LPCVOID, DWORD);
        auto fn = reinterpret_cast<FnDwmSetAttr>(
            reinterpret_cast<void*>(GetProcAddress(dwm, "DwmSetWindowAttribute")));
        if (fn) {
            const DWORD pref = 2;  // DWMWCP_ROUND (Windows 11)
            if (SUCCEEDED(fn(hwnd, 33, &pref, sizeof(pref)))) {
                dwmOk = true;
            }
        }
    }
    if (!dwmOk) {
        const int r = (std::max)(8, escalarDpi(14, dpi));
        HRGN rgn = CreateRoundRectRgn(0, 0, w + 1, h + 1, r * 2, r * 2);
        if (rgn) {
            if (!SetWindowRgn(hwnd, rgn, TRUE)) {
                DeleteObject(rgn);
            }
        }
    }
    return dwmOk;
}

struct MotorSplash {
    AcasiaSplash::Config cfg;
    int dpi = 96;
    int w = 0;
    int h = 0;
    double escala = 1.0;

    int srcW = 0;
    int srcH = 0;
    double groundYNorm = 0.8287;
    std::vector<uint8_t> mascaraArbol;

    std::mt19937 rng{20261122u};
    std::vector<Hoja> hojas;
    double tiempoFisica = 0.0;

    HDC dcMem = nullptr;
    HBITMAP dib = nullptr;
    HGDIOBJ oldDib = nullptr;
    uint32_t* bits = nullptr;

    HFONT fntTitulo = nullptr;
    HFONT fntSub = nullptr;
    bool bordeRedondeadoWin10 = false;

    ~MotorSplash() { liberarGdi(); }

    void liberarGdi() {
        if (fntTitulo) {
            DeleteObject(fntTitulo);
            fntTitulo = nullptr;
        }
        if (fntSub) {
            DeleteObject(fntSub);
            fntSub = nullptr;
        }
        if (dcMem) {
            if (oldDib) {
                SelectObject(dcMem, oldDib);
                oldDib = nullptr;
            }
            if (dib) {
                DeleteObject(dib);
                dib = nullptr;
                bits = nullptr;
            }
            DeleteDC(dcMem);
            dcMem = nullptr;
        }
    }

    bool cargarMascara(HINSTANCE inst) {
        HBITMAP hBmp = nullptr;
        if (cfg.recursoBitmapId != 0) {
            HMODULE mod = inst ? inst : GetModuleHandleW(nullptr);
            hBmp = static_cast<HBITMAP>(
                LoadImageW(mod, MAKEINTRESOURCEW(cfg.recursoBitmapId), IMAGE_BITMAP, 0, 0, LR_CREATEDIBSECTION));
        }
        if (!hBmp && !cfg.rutaBmpArchivo.empty()) {
            hBmp = static_cast<HBITMAP>(LoadImageW(nullptr, cfg.rutaBmpArchivo.c_str(), IMAGE_BITMAP, 0, 0,
                                                   LR_LOADFROMFILE | LR_CREATEDIBSECTION));
        }
        if (!hBmp) return false;

        BITMAP bm = {};
        if (GetObjectW(hBmp, sizeof(bm), &bm) == 0 || bm.bmWidth <= 0 || bm.bmHeight <= 0) {
            DeleteObject(hBmp);
            return false;
        }
        srcW = bm.bmWidth;
        srcH = bm.bmHeight;

        std::vector<uint8_t> rgba(static_cast<size_t>(srcW) * srcH * 4, 0);
        BITMAPINFO bi = {};
        bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
        bi.bmiHeader.biWidth = srcW;
        bi.bmiHeader.biHeight = -srcH;  // top-down
        bi.bmiHeader.biPlanes = 1;
        bi.bmiHeader.biBitCount = 32;
        bi.bmiHeader.biCompression = BI_RGB;

        HDC dcScr = GetDC(nullptr);
        const int rows = GetDIBits(dcScr, hBmp, 0, static_cast<UINT>(srcH), rgba.data(), &bi, DIB_RGB_COLORS);
        if (dcScr) ReleaseDC(nullptr, dcScr);
        DeleteObject(hBmp);
        if (rows == 0) return false;

        mascaraArbol.resize(static_cast<size_t>(srcW) * srcH);
        for (int i = 0; i < srcW * srcH; ++i) {
            const size_t base = static_cast<size_t>(i) * 4;
            const int b = rgba[base];
            const int g = rgba[base + 1];
            const int r = rgba[base + 2];
            mascaraArbol[static_cast<size_t>(i)] = static_cast<uint8_t>((r + g + b) / 3);
        }

        // Localizar la fila exacta de la linea horizontal del suelo
        int mejorY = static_cast<int>(srcH * 0.83);
        long long mejorSuma = -1;
        const int yIni = static_cast<int>(srcH * 0.75);
        const int yFin = (std::min)(srcH - 1, static_cast<int>(srcH * 0.92));
        for (int y = yIni; y <= yFin; ++y) {
            long long suma = 0;
            const size_t base = static_cast<size_t>(y) * srcW;
            for (int x = 0; x < srcW; ++x) {
                suma += mascaraArbol[base + static_cast<size_t>(x)];
            }
            if (suma > mejorSuma) {
                mejorSuma = suma;
                mejorY = y;
            }
        }
        groundYNorm = (static_cast<double>(mejorY) + 0.5) / static_cast<double>(srcH);
        return true;
    }

    bool inicializarSuperficie(int ancho, int alto) {
        w = ancho;
        h = alto;
        const int refW = (cfg.anchoBase > 0) ? cfg.anchoBase : 820;
        escala = static_cast<double>(w) / static_cast<double>(refW);

        HDC dcScr = GetDC(nullptr);
        dcMem = CreateCompatibleDC(dcScr);
        if (dcScr) ReleaseDC(nullptr, dcScr);
        if (!dcMem) return false;

        BITMAPINFO bi = {};
        bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
        bi.bmiHeader.biWidth = w;
        bi.bmiHeader.biHeight = -h;  // top-down
        bi.bmiHeader.biPlanes = 1;
        bi.bmiHeader.biBitCount = 32;
        bi.bmiHeader.biCompression = BI_RGB;

        void* ptr = nullptr;
        dib = CreateDIBSection(dcMem, &bi, DIB_RGB_COLORS, &ptr, nullptr, 0);
        if (!dib || !ptr) {
            liberarGdi();
            return false;
        }
        bits = static_cast<uint32_t*>(ptr);
        oldDib = SelectObject(dcMem, dib);

        const int altTit = -(std::max)(20, static_cast<int>(std::lround(30.0 * escala)));
        const int altSub = -(std::max)(11, static_cast<int>(std::lround(12.5 * escala)));
        fntTitulo = CreateFontW(altTit, 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                                OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                                DEFAULT_PITCH | FF_SWISS, L"Segoe UI");
        fntSub = CreateFontW(altSub, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                             OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                             DEFAULT_PITCH | FF_SWISS, L"Segoe UI");

        inicializarHojas();
        return true;
    }

    double randRange(double lo, double hi) {
        std::uniform_real_distribution<double> dist(lo, hi);
        return dist(rng);
    }

    void configurarHojaCopa(Hoja& lf, bool izquierda, bool enVueloInicial) {
        if (enVueloInicial) {
            const double s = randRange(0.04, 0.90);
            lf.y = (0.28 + s * (groundYNorm - 0.30)) * h;
            lf.x = (0.24 + s * 0.27 + randRange(-0.02, 0.14)) * w;
            lf.vx = randRange(24.0, 52.0) * escala;
            lf.edadVida = randRange(0.35, 1.4);
        } else {
            if (izquierda) {
                lf.x = randRange(0.12, 0.22) * w;
                lf.y = randRange(0.28, 0.38) * h;
                lf.vx = randRange(12.0, 28.0) * escala;
            } else {
                lf.x = randRange(0.20, 0.49) * w;
                lf.y = randRange(0.22, 0.39) * h;
                lf.vx = randRange(24.0, 52.0) * escala;
            }
            lf.edadVida = 0.0;
        }
        lf.vy = randRange(34.0, 72.0) * escala;
        lf.largo = randRange(4.8, 9.6) * escala;
        lf.ancho = randRange(1.9, 3.8) * escala;
        lf.angulo = randRange(-kPi, kPi);
        lf.velAng = randRange(-2.8, 2.8);
        lf.faseFlote = randRange(0.0, 2.0 * kPi);
        lf.faseGiro = randRange(0.0, 2.0 * kPi);
        lf.opacidad = randRange(0.68, 0.98);
        lf.edadSuelo = 0.0;
        lf.enSuelo = false;
        lf.tonoAcento = (randRange(0.0, 1.0) < 0.22);
    }

    void inicializarHojas() {
        hojas.clear();
        const size_t total = static_cast<size_t>((std::max)(0, cfg.cantidadHojas));
        hojas.resize(total);
        const size_t inicialesEnVuelo = (total * 53) / 100;
        for (size_t i = 0; i < hojas.size(); ++i) {
            if (i < inicialesEnVuelo) {
                configurarHojaCopa(hojas[i], false, true);
            } else {
                const bool izq = (i % 7 == 0);
                configurarHojaCopa(hojas[i], izq, false);
                hojas[i].y -= randRange(0.0, 18.0) * escala;
            }
        }
        tiempoFisica = 0.0;
    }

    void avanzarHojas(double dt) {
        if (hojas.empty()) {
            tiempoFisica += dt;
            return;
        }
        const double groundY = groundYNorm * h;
        const double maxX = w * 0.74;
        tiempoFisica += dt;

        for (size_t i = 0; i < hojas.size(); ++i) {
            Hoja& lf = hojas[i];
            lf.edadVida += dt;
            if (lf.enSuelo) {
                lf.edadSuelo += dt;
                if (lf.edadSuelo >= 0.45) {
                    const bool izq = (i % 7 == 0);
                    configurarHojaCopa(lf, izq, false);
                }
                continue;
            }

            const double rafagaX = 10.0 * std::sin(tiempoFisica * 2.1 + lf.faseFlote) +
                                   6.0 * std::cos(tiempoFisica * 3.4 + lf.faseGiro);
            const double factorVertical = 0.82 + 0.18 * std::sin(lf.faseGiro);
            lf.x += (lf.vx + rafagaX * escala) * dt;
            lf.y += (lf.vy * factorVertical) * dt;
            lf.angulo += (lf.velAng + 1.2 * std::sin(tiempoFisica * 3.0 + lf.faseFlote)) * dt;
            lf.faseGiro += 3.8 * dt;

            if (lf.y >= groundY - 2.0 * escala || lf.x > maxX) {
                lf.y = (std::min)(lf.y, groundY - 1.5 * escala);
                lf.vx = 0.0;
                lf.vy = 0.0;
                lf.enSuelo = true;
                lf.edadSuelo = 0.0;
            }
        }
    }

    void sincronizarFisicaHasta(double tObjetivo) {
        if (tObjetivo <= tiempoFisica) return;
        double restante = tObjetivo - tiempoFisica;
        while (restante > 1e-6) {
            const double paso = (std::min)(restante, kPasoFisica);
            avanzarHojas(paso);
            restante -= paso;
        }
    }

    void dibujarHoja(const Hoja& lf, COLORREF colorHojaAcento) {
        double alpha = lf.opacidad;
        if (lf.edadVida < 0.22) {
            alpha *= clamp01(lf.edadVida / 0.22);
        }
        if (lf.enSuelo) {
            alpha *= clamp01(1.0 - lf.edadSuelo / 0.45);
        }
        if (alpha <= 0.02) return;

        const double rx = 0.5 * lf.largo;
        const double ryBase = 0.5 * lf.ancho;
        const double ry = (std::max)(0.72 * escala, ryBase * (0.35 + 0.65 * std::abs(std::cos(lf.faseGiro))));
        const int rad = static_cast<int>(std::ceil((std::max)(rx, ry))) + 2;

        const int x0 = (std::max)(0, static_cast<int>(std::floor(lf.x)) - rad);
        const int x1 = (std::min)(w - 1, static_cast<int>(std::ceil(lf.x)) + rad);
        const int y0 = (std::max)(0, static_cast<int>(std::floor(lf.y)) - rad);
        const int y1 = (std::min)(h - 1, static_cast<int>(std::ceil(lf.y)) + rad);

        const double ca = std::cos(lf.angulo);
        const double sa = std::sin(lf.angulo);
        const double escalaPx = (std::min)(rx, ry);

        const COLORREF c = lf.tonoAcento ? colorHojaAcento : cfg.colorArbol;
        const uint8_t cr = GetRValue(c);
        const uint8_t cg = GetGValue(c);
        const uint8_t cb = GetBValue(c);

        for (int py = y0; py <= y1; ++py) {
            const double dy = (py + 0.5) - lf.y;
            uint32_t* fila = bits + static_cast<size_t>(py) * w;
            for (int px = x0; px <= x1; ++px) {
                const double dx = (px + 0.5) - lf.x;
                const double u = dx * ca + dy * sa;
                const double v = -dx * sa + dy * ca;

                const double tU = (std::min)(0.99, std::abs(u) / rx);
                const double ryLocal = ry * (1.0 - 0.38 * tU * tU);
                const double d = std::hypot(u / rx, v / ryLocal);
                if (d >= 1.25) continue;

                const double distPx = (1.0 - d) * escalaPx;
                const double cov = clamp01(distPx + 0.5);
                if (cov > 0.01) {
                    mezclarPixel(fila[px], cr, cg, cb, cov * alpha);
                }
            }
        }
    }

    void renderizar(double tSeg, double duracionSeg) {
        if (!bits || mascaraArbol.empty()) return;
        sincronizarFisicaHasta(tSeg);

        const uint8_t bgBaseR = GetRValue(cfg.colorFondo);
        const uint8_t bgBaseG = GetGValue(cfg.colorFondo);
        const uint8_t bgBaseB = GetBValue(cfg.colorFondo);
        const uint8_t treeR = GetRValue(cfg.colorArbol);
        const uint8_t treeG = GetGValue(cfg.colorArbol);
        const uint8_t treeB = GetBValue(cfg.colorArbol);
        const COLORREF colorGlow = lerpColor(cfg.colorFondo, cfg.colorAcento, 0.085);
        const int glowDeltaR = static_cast<int>(GetRValue(colorGlow)) - static_cast<int>(bgBaseR);
        const int glowDeltaG = static_cast<int>(GetGValue(colorGlow)) - static_cast<int>(bgBaseG);
        const int glowDeltaB = static_cast<int>(GetBValue(colorGlow)) - static_cast<int>(bgBaseB);

        const double glowCx = 0.30 * w;
        const double glowCy = 0.41 * h;
        const double invGlowRx = 1.0 / (0.29 * w);
        const double invGlowRy = 1.0 / (0.31 * h);
        const double pulso = 0.85 + 0.15 * std::sin(tSeg * 1.8);
        const double groundY = groundYNorm * h;
        const double anchorX = 0.285 * w;

        const double uZoom = easeOutCubic(clamp01(tSeg / 1.05));
        const double zoom = 0.955 + 0.045 * uZoom;
        const double invZoom = 1.0 / zoom;
        const double revHoriz = easeOutCubic(clamp01(tSeg / 0.55));
        const double limitIzq = anchorX * (1.0 - revHoriz);
        const double limitDer = anchorX + (w - anchorX) * revHoriz;
        const double zonaRaiz = 0.105 * w;
        const double tolSuelo = (std::max)(2.6, 3.2 * escala);
        const double suaveBorde = (std::max)(12.0, 26.0 * escala);
        const double altoCopaRef = (std::max)(1.0, groundY - 0.14 * h);
        const double ampBrisa = 4.2 * escala;

        for (int dy = 0; dy < h; ++dy) {
            const double dyNorm = (dy - glowCy) * invGlowRy;
            const double dySq = dyNorm * dyNorm;
            const double baseY = groundY + (dy - groundY) * invZoom;

            double swayX = 0.0;
            if (baseY < groundY) {
                const double hNorm = clamp01((groundY - baseY) / altoCopaRef);
                swayX = (0.65 * std::sin(tSeg * 2.3 - hNorm * 1.6) +
                         0.35 * std::sin(tSeg * 4.1 - hNorm * 3.1) + 0.35) *
                        hNorm * hNorm * ampBrisa;
            }
            const bool enBandaSuelo =
                (std::abs(baseY - groundY) <= tolSuelo) && (dy >= static_cast<int>(groundY - tolSuelo * 1.5));

            const double sv = (baseY / static_cast<double>(h)) * (srcH - 1);
            const int iy0 = static_cast<int>(std::floor(sv));
            const double fy = sv - iy0;
            const bool vValido = (iy0 >= 0 && iy0 < srcH - 1);

            uint32_t* fila = bits + static_cast<size_t>(dy) * w;
            const size_t rowBase0 = vValido ? static_cast<size_t>(iy0) * srcW : 0;
            const size_t rowBase1 = vValido ? static_cast<size_t>(iy0 + 1) * srcW : 0;

            for (int dx = 0; dx < w; ++dx) {
                const double dxNorm = (dx - glowCx) * invGlowRx;
                const double r2 = dxNorm * dxNorm + dySq;
                uint8_t bgR = bgBaseR;
                uint8_t bgG = bgBaseG;
                uint8_t bgB = bgBaseB;
                if (r2 < 1.0) {
                    const double g = (1.0 - r2);
                    const double wGlow = g * g * pulso;
                    bgR = static_cast<uint8_t>((std::min)(255, (std::max)(0, static_cast<int>(bgBaseR) + static_cast<int>(glowDeltaR * wGlow))));
                    bgG = static_cast<uint8_t>((std::min)(255, (std::max)(0, static_cast<int>(bgBaseG) + static_cast<int>(glowDeltaG * wGlow))));
                    bgB = static_cast<uint8_t>((std::min)(255, (std::max)(0, static_cast<int>(bgBaseB) + static_cast<int>(glowDeltaB * wGlow))));
                }
                uint32_t pxColor = empaquetarBGRA(bgR, bgG, bgB);

                if (vValido) {
                    const double sxDest = anchorX + (dx - anchorX - swayX) * invZoom;
                    const double su = (sxDest / static_cast<double>(w)) * (srcW - 1);
                    const int ix0 = static_cast<int>(std::floor(su));
                    if (ix0 >= 0 && ix0 < srcW - 1) {
                        const double fx = su - ix0;
                        const double v00 = mascaraArbol[rowBase0 + static_cast<size_t>(ix0)];
                        const double v10 = mascaraArbol[rowBase0 + static_cast<size_t>(ix0 + 1)];
                        const double v01 = mascaraArbol[rowBase1 + static_cast<size_t>(ix0)];
                        const double v11 = mascaraArbol[rowBase1 + static_cast<size_t>(ix0 + 1)];
                        double muestra = (v00 * (1.0 - fx) + v10 * fx) * (1.0 - fy) +
                                         (v01 * (1.0 - fx) + v11 * fx) * fy;

                        if (enBandaSuelo && std::abs(dx - anchorX) > zonaRaiz && revHoriz < 0.999) {
                            double vis = 1.0;
                            if (dx < anchorX) {
                                if (dx < limitIzq - suaveBorde) vis = 0.0;
                                else if (dx < limitIzq) vis = clamp01(1.0 - (limitIzq - dx) / suaveBorde);
                            } else {
                                if (dx > limitDer + suaveBorde) vis = 0.0;
                                else if (dx > limitDer) vis = clamp01(1.0 - (dx - limitDer) / suaveBorde);
                            }
                            muestra *= vis;
                        }

                        if (muestra > 1.5) {
                            mezclarPixel(pxColor, treeR, treeG, treeB, clamp01(muestra / 255.0));
                        }
                    }
                }
                fila[dx] = pxColor;
            }
        }

        // Hojas cayendo
        const COLORREF colorHojaAcento = lerpColor(cfg.colorAcento, cfg.colorArbol, 0.45);
        for (const Hoja& lf : hojas) {
            dibujarHoja(lf, colorHojaAcento);
        }

        // Barra de progreso inferior opcional
        if (cfg.mostrarBarraProgreso) {
            const int barAlt = (std::max)(2, static_cast<int>(std::lround(2.5 * escala)));
            const int barY0 = (std::max)(0, h - barAlt - 1);
            const int barY1 = (std::min)(h, h - 1);
            const double p = clamp01(tSeg / duracionSeg);
            const int fillX = static_cast<int>(std::lround(p * w));
            const double tipLen = (std::max)(14.0, 28.0 * escala);
            const COLORREF trackCol = lerpColor(cfg.colorFondo, cfg.colorSubtitulo, 0.10);
            const uint32_t trackBg = empaquetarBGRA(GetRValue(trackCol), GetGValue(trackCol), GetBValue(trackCol));
            const COLORREF tipCol = lerpColor(cfg.colorAcento, cfg.colorArbol, 0.80);

            for (int y = barY0; y < barY1; ++y) {
                uint32_t* fila = bits + static_cast<size_t>(y) * w;
                for (int x = 0; x < w; ++x) {
                    if (x < fillX) {
                        const double distTip = static_cast<double>(fillX - x);
                        const double shine = (distTip < tipLen) ? clamp01(1.0 - distTip / tipLen) : 0.0;
                        const COLORREF c = lerpColor(cfg.colorAcento, tipCol, shine);
                        fila[x] = empaquetarBGRA(GetRValue(c), GetGValue(c), GetBValue(c));
                    } else {
                        fila[x] = trackBg;
                    }
                }
            }
        }

        // Marco exterior sutil
        const uint32_t brdPx =
            empaquetarBGRA(GetRValue(cfg.colorBorde), GetGValue(cfg.colorBorde), GetBValue(cfg.colorBorde));
        for (int x = 0; x < w; ++x) {
            bits[x] = brdPx;
            bits[static_cast<size_t>(h - 1) * w + x] = brdPx;
        }
        for (int y = 0; y < h; ++y) {
            bits[static_cast<size_t>(y) * w] = brdPx;
            bits[static_cast<size_t>(y) * w + (w - 1)] = brdPx;
        }

        GdiFlush();

        // Bloque editorial derecho (solo si hay titulo o subtitulo)
        if (!cfg.titulo.empty() || !cfg.subtitulo.empty()) {
            const double uTxt = easeOutCubic(clamp01((tSeg - 0.35) / 0.60));
            if (uTxt > 0.01) {
                const int xBloque = static_cast<int>(std::lround(0.61 * w));
                const int wBloque = static_cast<int>(std::lround(0.33 * w));
                const int slideY = static_cast<int>(std::lround((1.0 - uTxt) * (std::max)(6.0, 10.0 * escala)));
                const int yTitulo = static_cast<int>(std::lround(0.38 * h)) + slideY;

                SetBkMode(dcMem, TRANSPARENT);
                HGDIOBJ oldFn = SelectObject(dcMem, fntTitulo);

                if (!cfg.titulo.empty()) {
                    SetTextColor(dcMem, lerpColor(cfg.colorFondo, cfg.colorArbol, uTxt));
                    RECT rcTit = {xBloque, yTitulo, xBloque + wBloque,
                                  yTitulo + static_cast<int>(std::lround(44.0 * escala))};
                    DrawTextW(dcMem, cfg.titulo.c_str(), -1, &rcTit,
                              DT_SINGLELINE | DT_LEFT | DT_VCENTER | DT_NOPREFIX);
                }

                const double uLine = easeOutCubic(clamp01((tSeg - 0.45) / 0.60));
                if (uLine > 0.01) {
                    const int yLinea = yTitulo + static_cast<int>(std::lround(46.0 * escala));
                    const int altLinea = (std::max)(1, static_cast<int>(std::lround(2.0 * escala)));
                    const int largoMax = static_cast<int>(std::lround(wBloque * 0.64));
                    const int largoAct = (std::max)(1, static_cast<int>(std::lround(largoMax * uLine)));
                    HBRUSH brLinea = CreateSolidBrush(lerpColor(cfg.colorFondo, cfg.colorAcento, uTxt));
                    RECT rcLin = {xBloque, yLinea, xBloque + largoAct, yLinea + altLinea};
                    FillRect(dcMem, &rcLin, brLinea);
                    DeleteObject(brLinea);
                }

                if (!cfg.subtitulo.empty()) {
                    SelectObject(dcMem, fntSub);
                    SetTextColor(dcMem, lerpColor(cfg.colorFondo, cfg.colorSubtitulo, uTxt));
                    const int ySub = yTitulo + static_cast<int>(std::lround(56.0 * escala));
                    RECT rcSub = {xBloque, ySub, xBloque + wBloque,
                                  ySub + static_cast<int>(std::lround(24.0 * escala))};
                    DrawTextW(dcMem, cfg.subtitulo.c_str(), -1, &rcSub,
                              DT_SINGLELINE | DT_LEFT | DT_VCENTER | DT_NOPREFIX);
                }

                SelectObject(dcMem, oldFn);
            }
        }

        if (bordeRedondeadoWin10) {
            const int rad = (std::max)(8, escalarDpi(14, dpi));
            HPEN pen = CreatePen(PS_SOLID, 1, cfg.colorBorde);
            HGDIOBJ op = SelectObject(dcMem, pen);
            HGDIOBJ ob = SelectObject(dcMem, GetStockObject(NULL_BRUSH));
            RoundRect(dcMem, 0, 0, w, h, rad * 2, rad * 2);
            SelectObject(dcMem, ob);
            SelectObject(dcMem, op);
            DeleteObject(pen);
        }
    }
};

struct EstadoVentanaSplash {
    MotorSplash* motor = nullptr;
    HWND hwnd = nullptr;
    double duracionSeg = 3.0;
    bool permitirSaltar = true;
    LARGE_INTEGER freq = {};
    LARGE_INTEGER inicio = {};
    uint8_t ultimaOpacidad = 0;
    bool cerrado = false;

    double tiempoActual() const {
        LARGE_INTEGER ahora = {};
        QueryPerformanceCounter(&ahora);
        return static_cast<double>(ahora.QuadPart - inicio.QuadPart) / static_cast<double>(freq.QuadPart);
    }
};

LRESULT CALLBACK procSplash(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
    EstadoVentanaSplash* st = reinterpret_cast<EstadoVentanaSplash*>(GetWindowLongPtrW(h, GWLP_USERDATA));
    switch (msg) {
        case WM_NCCREATE: {
            CREATESTRUCTW* cs = reinterpret_cast<CREATESTRUCTW*>(lp);
            st = static_cast<EstadoVentanaSplash*>(cs->lpCreateParams);
            SetWindowLongPtrW(h, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(st));
            if (st) st->hwnd = h;
            return TRUE;
        }
        case WM_ERASEBKGND:
            return 1;

        case WM_PAINT: {
            PAINTSTRUCT ps;
            HDC dcScr = BeginPaint(h, &ps);
            if (st && st->motor && st->motor->dcMem) {
                BitBlt(dcScr, 0, 0, st->motor->w, st->motor->h, st->motor->dcMem, 0, 0, SRCCOPY);
            }
            EndPaint(h, &ps);
            return 0;
        }

        case WM_TIMER: {
            if (!st || st->cerrado) return 0;
            const double t = st->tiempoActual();
            if (t >= st->duracionSeg) {
                st->cerrado = true;
                KillTimer(h, 1);
                DestroyWindow(h);
                return 0;
            }
            double alphaF = 1.0;
            if (t < 0.42) {
                alphaF = smoothstep(0.0, 0.42, t);
            } else if (t > (std::max)(0.45, st->duracionSeg - 0.45)) {
                alphaF = smoothstep(st->duracionSeg, st->duracionSeg - 0.45, t);
            }
            const uint8_t opacidad = static_cast<uint8_t>(std::lround(255.0 * alphaF));
            if (opacidad != st->ultimaOpacidad) {
                st->ultimaOpacidad = opacidad;
                SetLayeredWindowAttributes(h, 0, opacidad, LWA_ALPHA);
            }

            st->motor->renderizar(t, st->duracionSeg);
            InvalidateRect(h, nullptr, FALSE);
            UpdateWindow(h);
            return 0;
        }

        case WM_LBUTTONDOWN:
            if (st && st->permitirSaltar) {
                st->cerrado = true;
                KillTimer(h, 1);
                DestroyWindow(h);
            }
            return 0;

        case WM_KEYDOWN:
            if (st && st->permitirSaltar && (wp == VK_ESCAPE || wp == VK_RETURN || wp == VK_SPACE)) {
                st->cerrado = true;
                KillTimer(h, 1);
                DestroyWindow(h);
                return 0;
            }
            break;

        case WM_CLOSE:
            if (st) st->cerrado = true;
            KillTimer(h, 1);
            DestroyWindow(h);
            return 0;

        case WM_DESTROY:
            if (st) st->cerrado = true;
            return 0;
    }
    return DefWindowProcW(h, msg, wp, lp);
}

void calcularDimensiones(const AcasiaSplash::Config& cfg, int dpi, int& ancho, int& alto, int& posX, int& posY) {
    RECT wa = {0, 0, 1280, 720};
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &wa, 0);
    const int waW = (std::max)(480L, wa.right - wa.left);
    const int waH = (std::max)(320L, wa.bottom - wa.top);

    const int baseW = (cfg.anchoBase > 0) ? cfg.anchoBase : 820;
    const int baseH = (cfg.altoBase > 0) ? cfg.altoBase : 458;
    ancho = escalarDpi(baseW, dpi);
    alto = escalarDpi(baseH, dpi);
    const int maxW = waW * 78 / 100;
    const int maxH = waH * 78 / 100;
    if (ancho > maxW || alto > maxH) {
        const double factor = (std::min)(static_cast<double>(maxW) / ancho, static_cast<double>(maxH) / alto);
        ancho = (std::max)(480, static_cast<int>(std::lround(ancho * factor)));
        alto = (std::max)(268, static_cast<int>(std::lround(alto * factor)));
    }
    posX = wa.left + (waW - ancho) / 2;
    posY = wa.top + (waH - alto) / 2;
}

}  // namespace

namespace AcasiaSplash {

void mostrar(HINSTANCE instancia, const Config& cfg) {
    if (cfg.duracionMs <= 0) return;

    HINSTANCE mod = instancia ? instancia : GetModuleHandleW(nullptr);
    const int dpi = leerDpiSistema();

    MotorSplash motor;
    motor.cfg = cfg;
    motor.dpi = dpi;
    if (!motor.cargarMascara(mod)) return;

    int w = 0, h = 0, x = 0, y = 0;
    calcularDimensiones(cfg, dpi, w, h, x, y);
    if (!motor.inicializarSuperficie(w, h)) return;

    WNDCLASSEXW wc = {};
    wc.cbSize = sizeof(wc);
    wc.style = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc = &procSplash;
    wc.hInstance = mod;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hbrBackground = nullptr;
    wc.lpszClassName = kClaseSplash;
    if (!RegisterClassExW(&wc) && GetLastError() != ERROR_CLASS_ALREADY_EXISTS) return;

    EstadoVentanaSplash estado;
    estado.motor = &motor;
    estado.duracionSeg = static_cast<double>(cfg.duracionMs) / 1000.0;
    estado.permitirSaltar = cfg.permitirSaltar;
    QueryPerformanceFrequency(&estado.freq);
    QueryPerformanceCounter(&estado.inicio);

    const wchar_t* tituloVentana = cfg.titulo.empty() ? L"Acasia" : cfg.titulo.c_str();
    HWND hwnd = CreateWindowExW(WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_LAYERED, kClaseSplash, tituloVentana,
                                WS_POPUP, x, y, w, h, nullptr, nullptr, mod, &estado);
    if (!hwnd) {
        UnregisterClassW(kClaseSplash, mod);
        return;
    }

    const bool dwmRedondo = aplicarEsquinasRedondeadas(hwnd, w, h, dpi);
    motor.bordeRedondeadoWin10 = !dwmRedondo;

    SetLayeredWindowAttributes(hwnd, 0, 0, LWA_ALPHA);
    motor.renderizar(0.0, estado.duracionSeg);
    ShowWindow(hwnd, SW_SHOW);
    UpdateWindow(hwnd);
    SetTimer(hwnd, 1, 16, nullptr);

    MSG msg;
    while (!estado.cerrado && GetMessageW(&msg, nullptr, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }

    UnregisterClassW(kClaseSplash, mod);
}

void mostrar(HINSTANCE instancia, int duracionMs) {
    Config cfg;
    cfg.duracionMs = duracionMs;
    mostrar(instancia, cfg);
}

}  // namespace AcasiaSplash
