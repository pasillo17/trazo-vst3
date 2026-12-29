@echo off
REM Copia FACON.vst3 a la carpeta de plugins VST3 del usuario actual
REM (%LOCALAPPDATA%\Programs\Common\VST3). No necesita permisos de administrador.
REM FL Studio, Ableton, Cubase, Studio One, REAPER y Bitwig la escanean.
setlocal
cd /d %~dp0

set "SRC=build\FACON_artefacts\Release\VST3\FACON.vst3"
if not exist "%SRC%" (
  echo No encontre %SRC%.
  echo Primero compila con build-windows.bat, o descarga el artefacto de GitHub Actions
  echo y deja la carpeta FACON.vst3 en build\FACON_artefacts\Release\VST3\.
  pause
  exit /b 1
)

set "DST=%LOCALAPPDATA%\Programs\Common\VST3"
if not exist "%DST%" mkdir "%DST%"
xcopy /E /I /Y "%SRC%" "%DST%\FACON.vst3" >nul
if errorlevel 1 (
  echo La copia fallo. Cerra el DAW si esta abierto y proba de nuevo.
  pause
  exit /b 1
)

echo LISTO: FACON instalado en %DST%\FACON.vst3
echo Abri tu DAW, reescanea plugins y busca FACON en los efectos.
pause
