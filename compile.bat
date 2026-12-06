@echo off
setlocal EnableDelayedExpansion
cd /d "%~dp0"

REM ============================================================================
REM  Acasia - script de compilacion (MinGW-w64, C++17)
REM  Uso:   compile.bat          -> compila la aplicacion (build\Acasia.exe)
REM         compile.bat portable -> genera paquete portable de la version actual y limpia los anteriores
REM         compile.bat test     -> compila y ejecuta la prueba de base de datos
REM         compile.bat negocio  -> compila y ejecuta la prueba de logica de negocio (Fase 2)
REM         compile.bat clean    -> borra la carpeta build
REM ============================================================================

set "APP_VER=1.2.1"
if exist VERSION for /f "usebackq tokens=1" %%v in ("VERSION") do set "APP_VER=%%v"

if /i "%~1"=="clean" (
    if exist build rmdir /s /q build
    echo Carpeta build eliminada.
    exit /b 0
)

if not exist build        mkdir build
if not exist data         mkdir data
if not exist exports      mkdir exports
if not exist assets\logos mkdir assets\logos

set "SQLITE_DIR=src\third_party\sqlite3"
set "INC=-Isrc -Isrc\data -Isrc\models -Isrc\business -Isrc\ui -Isrc\reports -I%SQLITE_DIR%"

if not exist "%SQLITE_DIR%\sqlite3.c" (
    echo ERROR: no se encuentra %SQLITE_DIR%\sqlite3.c
    echo Copia sqlite3.c y sqlite3.h ^(amalgamacion^) en esa carpeta.
    exit /b 1
)

REM --- 1) SQLite como C puro con gcc (solo se compila la primera vez) ----------
if not exist build\sqlite3.o (
    echo [1/2] Compilando SQLite con gcc ^(solo la primera vez^)...
    gcc -O2 -DWINVER=0x0A00 -D_WIN32_WINNT=0x0A00 -DSQLITE_THREADSAFE=1 -DSQLITE_OMIT_LOAD_EXTENSION -c "%SQLITE_DIR%\sqlite3.c" -o build\sqlite3.o
    if errorlevel 1 goto :error
)

REM --- Modo prueba de base de datos ---------------------------------------------
if /i "%~1"=="test" (
    echo [2/2] Compilando prueba de base de datos...
    g++ -std=c++17 -O2 -Wall -Wextra -DWINVER=0x0A00 -D_WIN32_WINNT=0x0A00 %INC% tests\test_database.cpp src\data\DatabaseManager.cpp build\sqlite3.o -o build\test_database.exe
    if errorlevel 1 goto :error
    echo.
    build\test_database.exe
    exit /b !errorlevel!
)

REM --- Modo prueba de logica de negocio (Fase 2) ----------------------------------
if /i "%~1"=="negocio" (
    chcp 65001 >nul
    echo [2/2] Compilando prueba de logica de negocio...
    set "BIZ="
    for %%f in (src\business\*.cpp) do set BIZ=!BIZ! "%%f"
    g++ -std=c++17 -O2 -Wall -Wextra -DWINVER=0x0A00 -D_WIN32_WINNT=0x0A00 %INC% tests\test_negocio.cpp src\data\DatabaseManager.cpp !BIZ! build\sqlite3.o -o build\test_negocio.exe
    if errorlevel 1 goto :error
    echo.
    build\test_negocio.exe
    exit /b !errorlevel!
)

REM --- 2) Aplicacion completa (todos los .cpp dentro de src\) -----------------------
set "SRC="
for /r src %%f in (*.cpp) do set SRC=!SRC! "%%f"
if "!SRC!"=="" (
    echo No hay archivos .cpp en src\. Usa "compile.bat test" para verificar la base de datos.
    exit /b 1
)

set "RES="
if exist src\ui\recursos.rc (
    windres -I src -I src\ui src\ui\recursos.rc -O coff -o build\recursos.o
    if errorlevel 1 goto :error
    set "RES=build\recursos.o"
)

echo [2/2] Compilando aplicacion Acasia v!APP_VER!...
if exist build\PixelStudio.exe del /f /q build\PixelStudio.exe >nul 2>nul
if exist build\PixelStudio_old.exe del /f /q build\PixelStudio_old.exe >nul 2>nul
if exist build\Acasia_old.exe del /f /q build\Acasia_old.exe >nul 2>nul
if exist build\Acasia.exe (
    del /f /q build\Acasia.exe >nul 2>nul
    if exist build\Acasia.exe move /y build\Acasia.exe build\Acasia_old.exe >nul 2>nul
)
g++ -std=c++17 -O2 -Wall -Wextra -municode -DUNICODE -D_UNICODE -DWINVER=0x0A00 -D_WIN32_WINNT=0x0A00 -mwindows %INC% !SRC! build\sqlite3.o !RES! -o build\Acasia.exe -static -static-libgcc -static-libstdc++ -lgdi32 -lcomctl32 -lshell32 -lcomdlg32 -luser32 -lole32
if errorlevel 1 goto :error

echo.
echo Compilacion exitosa: build\Acasia.exe ^(v!APP_VER!^)

if /i "%~1"=="portable" (
    echo.
    echo [3/3] Empaquetando version portable v!APP_VER! y limpiando versiones anteriores...
    if exist dist rmdir /s /q dist
    mkdir "dist\Acasia_v!APP_VER!_Portable\data"
    mkdir "dist\Acasia_v!APP_VER!_Portable\exports"
    mkdir "dist\Acasia_v!APP_VER!_Portable\assets\logos"
    copy /y "build\Acasia.exe" "dist\Acasia_v!APP_VER!_Portable\Acasia.exe" >nul
    if exist "Crear_Acceso_Directo.bat" copy /y "Crear_Acceso_Directo.bat" "dist\Acasia_v!APP_VER!_Portable\Crear_Acceso_Directo.bat" >nul
    if exist "CHANGELOG.md" copy /y "CHANGELOG.md" "dist\Acasia_v!APP_VER!_Portable\CHANGELOG.md" >nul
    powershell -NoProfile -Command "$ProgressPreference = 'SilentlyContinue'; Compress-Archive -Path 'dist\Acasia_v!APP_VER!_Portable\*' -DestinationPath 'dist\Acasia_v!APP_VER!_Portable.zip' -Force"
    echo Paquete portable listo en: dist\Acasia_v!APP_VER!_Portable.zip
)
exit /b 0

:error
echo.
echo *** LA COMPILACION FALLO ***
exit /b 1
