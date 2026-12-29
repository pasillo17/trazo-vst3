# TRAZO — plugin VST3 para Windows

Pintá efectos de voz sobre la onda, sin automatizar. TRAZO escucha tu pista
mientras el DAW reproduce, captura la voz, pintás zonas con 9 efectos
(THROW, REVERSE, STUTTER, TAPE, DEMON, DOUBLER, PHONE, DELAY, REVERB),
renderizás y arrastrás el clip resultante a una pista nueva. La pista
original no se toca.

## Cómo obtener el .vst3 compilado

Hay dos caminos. El A no instala nada en tu PC; el B compila local.

### Camino A — GitHub Actions (sin instalar Visual Studio)

1. Creá un repositorio **privado** en GitHub (ej. `trazo-vst3`).
2. Subí el contenido de esta carpeta al repo (la carpeta `.github` incluida;
   si subís por la web de GitHub, ojo que a veces no sube carpetas que
   empiezan con punto: en ese caso creá el archivo
   `.github/workflows/build-windows.yml` a mano pegando su contenido).
3. En el repo, pestaña **Actions** → "Compilar TRAZO VST3 (Windows)" →
   **Run workflow**. Tarda unos minutos (baja JUCE y compila).
4. Cuando termine en verde, abrí la corrida y descargá el artefacto
   **TRAZO-VST3-Windows**. Adentro está la carpeta `TRAZO.vst3`.
5. Copiá `TRAZO.vst3` a `%LOCALAPPDATA%\Programs\Common\VST3\`
   (pegá esa ruta en el explorador de Windows; si la carpeta no existe, creala).
6. Abrí tu DAW, reescaneá plugins y buscá **TRAZO** entre los efectos.

### Camino B — Compilar en tu PC

1. Instalá **Visual Studio 2022 Community** (gratis) con la carga de trabajo
   "Desarrollo para el escritorio con C++".
2. Instalá **CMake** desde cmake.org marcando "Add CMake to PATH".
3. Doble clic en `build-windows.bat`. La primera vez baja JUCE de internet
   y puede tardar varios minutos.
4. Doble clic en `install-windows.bat` para copiar el plugin a la carpeta VST3.
5. Abrí tu DAW, reescaneá plugins y buscá **TRAZO**.

Si algo falla en cualquiera de los dos caminos, copiá el error completo
(texto o captura) y pasáselo a Abi: se corrige y se recompila.

## Cómo se usa en el DAW

1. Poné TRAZO como efecto en la pista de voz.
2. Dale play desde donde empieza la frase que querés procesar. TRAZO captura
   hasta 5 minutos; si saltás a otro compás o entra el loop, la captura
   arranca de nuevo desde ahí. El BPM se detecta solo.
3. Pará el transporte. La onda capturada queda en el plugin.
4. Elegí un efecto y **arrastrá sobre la onda** para pintar la zona.
   Clic en una zona la selecciona (ajustás mix y parámetro con los sliders);
   tecla Supr la borra.
5. **Renderizar** y después **arrastrá el botón amarillo** a una pista nueva,
   soltándolo en el compás donde empezaste la captura para que quede alineado.
   Si tu DAW no acepta el arrastre, usá **Guardar WAV** e importalo.
6. Muteá o dejá la voz original según el efecto: el clip ya trae la voz con
   los efectos aplicados (las zonas sin pintar suenan igual que el original).

## Qué hay en el proyecto

- `Source/TrazoDSP.h` — motor de los 9 efectos, sin dependencias.
  Es el porteo exacto del prototipo web, con los mismos niveles.
- `Source/PluginProcessor.*` — captura sincronizada con el transporte del DAW
  (posición, BPM, saltos y loop) y persistencia de zonas en el proyecto.
- `Source/PluginEditor.*` — onda pintable, paleta de efectos, sliders,
  render a WAV y drag-and-drop externo al DAW.
- `Tests/dsp_test.cpp` — prueba automática del motor (la corre también el CI).
- `CMakeLists.txt` — baja JUCE 8.0.12 y compila VST3 + Standalone.

## Notas

- Nombre, códigos de plugin (`Trzo`/`Trz1`) e identidad visual son propios;
  no se usa marca ni interfaz de ningún producto existente.
- Si algún día se vende: registrar licencia JUCE (nivel Personal gratis bajo
  USD 50K/año de ingresos) y aceptar el acuerdo VST3 de Steinberg. Detalle
  en el blueprint que acompaña al prototipo.
- Pro Tools no carga VST3: haría falta AAX firmado por PACE/Avid. Fuera de
  esta primera versión a propósito.
