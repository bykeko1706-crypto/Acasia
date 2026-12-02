@echo off
setlocal
cd /d "%~dp0"

set "EXE_PATH=%~dp0Acasia.exe"
if not exist "%EXE_PATH%" set "EXE_PATH=%~dp0build\Acasia.exe"

if not exist "%EXE_PATH%" (
    echo No se encontro Acasia.exe. Ejecuta primero compile.bat
    pause
    exit /b 1
)

powershell -NoProfile -Command "$exe = $env:EXE_PATH; $ws = New-Object -ComObject WScript.Shell; $desk = [Environment]::GetFolderPath('Desktop'); foreach ($n in @('Pixel Studio 3D.lnk','Axis3D Pro.lnk','KRONOS.lnk',('Se' + [char]0x00F1 + 'orita P.lnk'),'Acasia.lnk')) { $old = Join-Path $desk $n; if (Test-Path $old) { Remove-Item $old -Force } }; $lnk = $ws.CreateShortcut((Join-Path $desk 'Acasia.lnk')); $lnk.TargetPath = $exe; $lnk.WorkingDirectory = Split-Path $exe; $lnk.IconLocation = ($exe + ',0'); $lnk.Description = 'Acasia - Gestion Operativa y Contable 3D'; $lnk.Save(); $q = [char]34; Add-Type -TypeDefinition ('using System; using System.Runtime.InteropServices; public static class ShIcon { [DllImport(' + $q + 'shell32.dll' + $q + ')] public static extern void SHChangeNotify(int e, uint f, IntPtr d1, IntPtr d2); }'); [ShIcon]::SHChangeNotify(0x08000000, 0, [IntPtr]::Zero, [IntPtr]::Zero)"

if exist "%SystemRoot%\System32\ie4uinit.exe" "%SystemRoot%\System32\ie4uinit.exe" -show >nul 2>nul

echo.
echo Acceso directo "Acasia" creado en tu Escritorio con su nuevo emblema.
echo Si tenias un icono anterior anclado en la barra de tareas, desanclalo primero.
echo Tambien puedes anclarlo a la barra de tareas: clic derecho sobre Acasia y elige "Anclar a la barra de tareas".
timeout /t 4
