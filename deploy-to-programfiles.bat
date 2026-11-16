@echo off
echo ============================================================
echo   DESPLIEGUE OBS LIVE DAW WORKSPACE A PROGRAM FILES
echo ============================================================
echo Copiando obs-daw-workspace.dll a C:\Program Files\obs-studio\obs-plugins\64bit\ ...

copy /Y "%~dp0build\Release\obs-daw-workspace.dll" "C:\Program Files\obs-studio\obs-plugins\64bit\obs-daw-workspace.dll"

if %ERRORLEVEL% EQU 0 (
    echo.
    echo [EXITO] Plugin desplegado correctamente en C:\Program Files\obs-studio\obs-plugins\64bit\
) else (
    echo.
    echo [AVISO] Se requieren permisos de Administrador para escribir en Program Files.
    echo Haz clic derecho en este archivo y selecciona "Ejecutar como administrador".
)
pause
