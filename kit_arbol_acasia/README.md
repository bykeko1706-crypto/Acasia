# Kit Reutilizable — Árbol Animado (`AcasiaSplash`)

Este paquete es **100% autocontenido**: puedes copiar esta carpeta dentro de cualquier otro proyecto C++ Win32 (MinGW-w64, Visual Studio / MSVC o CMake) y mostrar el árbol animado con caída de hojas al arrancar, sin depender de código interno de Acasia.

---

## Contenido del kit

| Archivo | Propósito |
| --- | --- |
| `AcasiaSplash.h` | API pública (`AcasiaSplash::Config` y `AcasiaSplash::mostrar`). |
| `AcasiaSplash.cpp` | Motor completo: aura radial, zoom suave, brisa sinusoidal en la copa, línea de suelo progresiva, sistema de 68 hojas cayendo con rotación 2.5D y tipografía opcional. |
| `acasia_splash.bmp` | Silueta limpia del árbol en BMP de 8 bits (sin las hojas estáticas congeladas). |
| `acasia_splash.rc` | Script de recursos Win32 que incrusta `acasia_splash.bmp` con el ID `102`. |
| `generar_arbol_bmp.ps1` | Utilidad PowerShell por si quieres convertir otra imagen B/N al formato `.bmp` del motor. |
| `ejemplo_main.cpp` | Ejemplo mínimo funcional de arranque con personalización. |
| `compilar_ejemplo.bat` | Script para probar el ejemplo con MinGW (`g++` + `windres`). |

---

## Integración en 3 pasos

### 1. Copia los archivos base a tu proyecto
Copia estos 4 archivos a tu carpeta de código fuente:
- `AcasiaSplash.h`
- `AcasiaSplash.cpp`
- `acasia_splash.bmp`
- `acasia_splash.rc` (o añade `102 BITMAP "acasia_splash.bmp"` dentro del `.rc` que ya tenga tu programa)

### 2. Llámalo al inicio de `wWinMain` (o `WinMain`)
```cpp
#include "AcasiaSplash.h"

int WINAPI wWinMain(HINSTANCE hInst, HINSTANCE, LPWSTR, int nCmdShow) {
    // Tip: crea tu ventana principal oculta primero (sin ShowWindow)
    // para que aparezca al instante en cuanto termine la animacion.

    AcasiaSplash::Config cfg;
    cfg.duracionMs = 3000;
    cfg.titulo = L"M I   A P P";
    cfg.subtitulo = L"Subtítulo de tu programa";
    AcasiaSplash::mostrar(hInst, cfg);

    // Ahora haz visible tu ventana principal:
    // ShowWindow(hwndMain, nCmdShow);
    // UpdateWindow(hwndMain);
    return 0;
}
```
Si solo quieres los valores por defecto durante 3 segundos:
```cpp
AcasiaSplash::mostrar(hInst, 3000);
```

### 3. Compila según tu entorno

- **MinGW-w64 / GCC**:
  ```bat
  windres acasia_splash.rc -O coff -o acasia_splash.o
  g++ -std=c++17 -O2 -Wall -Wextra -municode -DUNICODE -D_UNICODE -mwindows tu_main.cpp AcasiaSplash.cpp acasia_splash.o -o tu_app.exe -static -lgdi32 -luser32
  ```
- **Visual Studio (MSVC)**:
  1. Agrega `AcasiaSplash.h`, `AcasiaSplash.cpp` y `acasia_splash.rc` (con `acasia_splash.bmp` en la misma ruta) al proyecto.
  2. Asegúrate de tener activado C++17 (*Propiedades -> C/C++ -> Idioma -> Estándar C++17*). Las librerías `gdi32.lib` y `user32.lib` se enlazan automáticamente vía `#pragma comment(lib, ...)`.
- **CMake**:
  ```cmake
  add_executable(mi_app WIN32
      src/main.cpp
      src/AcasiaSplash.cpp
      src/acasia_splash.rc
  )
  target_compile_features(mi_app PRIVATE cxx_std_17)
  target_link_libraries(mi_app PRIVATE gdi32 user32)
  ```

---

## Modo sin archivo de recursos (`.rc`)

Si prefieres distribuir `acasia_splash.bmp` junto al `.exe` en lugar de incrustarlo como recurso:
```cpp
AcasiaSplash::Config cfg;
cfg.recursoBitmapId = 0;                     // omite carga por recurso
cfg.rutaBmpArchivo = L"acasia_splash.bmp";   // carga directa desde disco
AcasiaSplash::mostrar(hInst, cfg);
```

---

## Opciones de personalización (`AcasiaSplash::Config`)

- **Solo árbol animado (sin texto)**: deja `cfg.titulo = L""` y `cfg.subtitulo = L""`.
- **Colores propios**: cambia `colorFondo`, `colorArbol`, `colorAcento` (barra, línea y ~22% de las hojas), `colorSubtitulo` y `colorBorde`.
- **Cantidad de hojas y duración**: ajusta `cantidadHojas` (ej. `0` para desactivar hojas o `90` para más densidad) y `duracionMs`.
- **Bloquear salto anticipado**: cambia `cfg.permitirSaltar = false` si no quieres que un clic o `Esc`/`Enter`/`Espacio` cierre antes de tiempo.
- **Conflicto de ID de recurso**: si tu proyecto ya usa el ID `102`, cámbialo en `acasia_splash.rc` y asigna el mismo número a `cfg.recursoBitmapId`.

---

## Convertir otra imagen al formato `.bmp` del kit

Ejecuta en PowerShell:
```powershell
powershell -ExecutionPolicy Bypass -File .\generar_arbol_bmp.ps1 -ImagenOrigen "ruta\mi_arbol.png" -SalidaBmp ".\acasia_splash.bmp"
```
Por defecto retira las hojas sueltas estáticas mediante análisis de componentes conexos (BFS) para que las anime el motor en tiempo real. Si quieres conservarlas fijas en el bitmap, añade `-ConservarHojasEstaticas`.
