@echo off
chcp 65001 >nul
title Instalar Raizer (bvrco.flp)
net session >nul 2>&1
if %errorlevel% neq 0 (
  echo Pulsa clic derecho sobre este archivo y elige "Ejecutar como administrador".
  pause
  exit /b 1
)
set "DEST=%CommonProgramFiles%\VST3"
if not exist "%~dp0Raizer.vst3" (
  echo No encuentro la carpeta Raizer.vst3 junto a este archivo.
  pause
  exit /b 1
)
if not exist "%DEST%" mkdir "%DEST%"
xcopy /E /I /Y "%~dp0Raizer.vst3" "%DEST%\Raizer.vst3" >nul
if %errorlevel% neq 0 ( echo Error al copiar. & pause & exit /b 1 )
echo.
echo Listo. Raizer se instalo en:
echo   %DEST%\Raizer.vst3
echo.
echo Ahora abre FL Studio: Options ^> Manage plugins ^> Find plugins (Start scan).
pause
