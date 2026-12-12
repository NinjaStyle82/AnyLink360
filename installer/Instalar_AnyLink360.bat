@echo off
REM Lanzador del instalador de AnyLink 360 v3.0
REM Ejecuta el script PowerShell con la politica de ejecucion en Bypass,
REM para que funcione con doble clic sin problemas.
title AnyLink 360 - Instalador v3.0
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0AnyLink360_Installer.ps1"
echo.
echo Presiona una tecla para cerrar...
pause >nul
