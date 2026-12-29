@echo off
REM Compila FACON VST3 en esta PC. Requiere Visual Studio 2022 (gratis, Community)
REM con la carga de trabajo "Desarrollo para el escritorio con C++" y CMake.
REM La primera vez baja JUCE de internet: puede tardar varios minutos.
setlocal
cd /d %~dp0

where cmake >nul 2>nul
if errorlevel 1 (
  echo No encontre CMake. Instalalo desde https://cmake.org/download/ marcando "Add CMake to PATH".
  pause
  exit /b 1
)

cmake -B build -A x64
if errorlevel 1 goto :error
cmake --build build --config Release --target FACON_VST3
if errorlevel 1 goto :error

echo.
echo LISTO: build\FACON_artefacts\Release\VST3\FACON.vst3
echo Ahora corre install-windows.bat para copiarlo a la carpeta de plugins.
pause
exit /b 0

:error
echo.
echo La compilacion fallo. Copia el error completo y pasaselo a Abi.
pause
exit /b 1
