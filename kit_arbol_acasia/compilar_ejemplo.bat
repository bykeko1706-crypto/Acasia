@echo off
setlocal
cd /d "%~dp0"

echo [1/2] Compilando recurso acasia_splash.rc...
windres acasia_splash.rc -O coff -o acasia_splash.o
if errorlevel 1 goto :error

echo [2/2] Compilando ejemplo_splash.exe...
g++ -std=c++17 -O2 -Wall -Wextra -municode -DUNICODE -D_UNICODE -DWINVER=0x0A00 -D_WIN32_WINNT=0x0A00 -mwindows ejemplo_main.cpp AcasiaSplash.cpp acasia_splash.o -o ejemplo_splash.exe -static -static-libgcc -static-libstdc++ -lgdi32 -luser32
if errorlevel 1 goto :error

echo.
echo Listo: ejemplo_splash.exe compilado sin errores ni advertencias.
exit /b 0

:error
echo.
echo ERROR al compilar el ejemplo.
exit /b 1
