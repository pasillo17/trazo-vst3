@echo off
REM Copia TRAZO.vst3 a la carpeta de plugins VST3 del usuario actual
REM (%LOCALAPPDATA%\Programs\Common\VST3). No necesita permisos de administrador.
REM FL Studio, Ableton, Cubase, Studio One, REAPER y Bitwig la escanean.
setlocal
cd /d %~dp0

set "SRC=build\TRAZO_artefacts\Release\VST3\TRAZO.vst3"
if not exist "%SRC%" (
  echo No encontre %SRC%.
  echo Primero compila con build-windows.bat, o descarga el artefacto de GitHub Actions
  echo y deja la carpeta TRAZO.vst3 en build\TRAZO_artefacts\Release\VST3\.
  pause
  exit /b 1
)

set "DST=%LOCALAPPDATA%\Programs\Common\VST3"
if not exist "%DST%" mkdir "%DST%"
xcopy /E /I /Y "%SRC%" "%DST%\TRAZO.vst3" >nul
if errorlevel 1 (
  echo La copia fallo. Cerra el DAW si esta abierto y proba de nuevo.
  pause
  exit /b 1
)

echo LISTO: TRAZO instalado en %DST%\TRAZO.vst3
echo Abri tu DAW, reescanea plugins y busca TRAZO en los efectos.
pause
