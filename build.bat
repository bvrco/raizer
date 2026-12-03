@echo off
rem Compilar Raizer en tu PC (necesitas Visual Studio 2022 con "Desarrollo para el escritorio con C++" y CMake).
cmake -B build -G "Visual Studio 17 2022" -A x64 || goto :err
cmake --build build --config Release --parallel --target Raizer_VST3 Raizer_Standalone || goto :err
echo.
echo Listo: build\Raizer_artefacts\Release\VST3\Raizer.vst3
pause
exit /b 0
:err
echo Algo fallo al compilar.
pause
exit /b 1
