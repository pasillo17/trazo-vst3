# TRAZO V2 — plugin VST3 para Windows

Pintá efectos de voz sobre la onda, sin automatizar y **sin arrastrar
clips**. TRAZO captura tu voz en una primera pasada, pintás zonas con
9 efectos (THROW, REVERSE, STUTTER, TAPE, DEMON, DOUBLER, PHONE, DELAY,
REVERB) y en la siguiente pasada el efecto **ya suena puesto en la
pista**, sincronizado con la posición del DAW. Exportar el clip como
WAV queda como opción secundaria.

## Cómo se usa en el DAW (flujo V2)

1. Poné TRAZO como efecto en la pista de voz.
2. **Primera pasada:** dale play desde donde empieza la frase. TRAZO
   captura hasta 5 minutos con la posición exacta del proyecto y el
   BPM (se detecta solo). La píldora de estado dice "Capturando...".
   Si saltás a otro compás o entra el loop durante esta pasada, la
   captura arranca de nuevo desde ahí.
3. Pará el transporte (o pintá directamente: pintar bloquea la
   captura tal como está).
4. Elegí una tarjeta de efecto y **arrastrá sobre la onda** para
   pintar la zona. Clic en una zona la selecciona; los knobs MIX y el
   parámetro del efecto la ajustan en vivo (cada cambio re-renderiza
   en segundo plano, sin botón de render). Tecla Supr borra la zona.
5. **Dale play desde el mismo compás:** suena la voz con los efectos
   puestos, incluidas las colas de delay/reverb más allá de la zona
   pintada. La píldora dice "Efecto activo en la pista" y el playhead
   de la onda sigue al DAW.
6. Si reproducís desde otro compás o movés el clip, esa parte suena
   original y la píldora avisa "Fuera de la zona capturada": TRAZO
   solo reemplaza el audio dentro del rango que capturó. Para otra
   frase, botón **Capturar de nuevo** y repetí desde el paso 2.
7. Opcional: **Exportar clip** (arrastrás el botón a una pista) o
   **Guardar WAV** si querés el resultado como archivo.

Notas honestas del mecanismo:

- La primera pasada siempre suena original: es la captura. El efecto
  se escucha desde la segunda pasada (o en la misma si pintás durante
  un loop, apenas termina el render).
- Las zonas se guardan en el proyecto del DAW, pero la captura no:
  al reabrir el proyecto hay que hacer una pasada de captura para que
  el efecto vuelva a sonar.
- Sin zonas pintadas, TRAZO deja pasar el audio intacto, sin
  latencia agregada.

## Cómo obtener el .vst3 compilado

Hay dos caminos. El A no instala nada en tu PC; el B compila local.

### Camino A — GitHub Actions (sin instalar Visual Studio)

1. Creá un repositorio **privado** en GitHub (ej. `trazo-vst3`).
   Si ya tenés el repo de la V1, reutilizalo: subí los archivos
   cambiados (`Source/PluginProcessor.h`, `Source/PluginProcessor.cpp`,
   `Source/PluginEditor.h`, `Source/PluginEditor.cpp`,
   `CMakeLists.txt`, `README.md`) reemplazando los anteriores, o
   re-subí todo el contenido de esta carpeta.
2. Subí el contenido de esta carpeta al repo (la carpeta `.github`
   incluida; si subís por la web de GitHub, ojo que a veces no sube
   carpetas que empiezan con punto: en ese caso creá el archivo
   `.github/workflows/build-windows.yml` a mano pegando su contenido).
3. En el repo, pestaña **Actions** → "Compilar TRAZO VST3 (Windows)" →
   **Run workflow** (o se dispara solo con la subida). Tarda unos
   minutos (baja JUCE y compila).
4. Cuando termine en verde, abrí la corrida y descargá el artefacto
   **TRAZO-VST3-Windows**. Adentro está la carpeta `TRAZO.vst3`.
5. Copiá `TRAZO.vst3` a `%LOCALAPPDATA%\Programs\Common\VST3\`
   reemplazando la carpeta de la V1 (pegá esa ruta en el explorador
   de Windows; si la carpeta no existe, creala). Cerrá el DAW antes
   de reemplazar.
6. Abrí tu DAW, reescaneá plugins si hace falta y buscá **TRAZO**
   entre los efectos. Los proyectos con la V1 cargan la V2 sin
   perder las zonas pintadas.

### Camino B — Compilar en tu PC

1. Instalá **Visual Studio 2022 Community** (gratis) con la carga de
   trabajo "Desarrollo para el escritorio con C++".
2. Instalá **CMake** desde cmake.org marcando "Add CMake to PATH".
3. Doble clic en `build-windows.bat`. La primera vez baja JUCE de
   internet y puede tardar varios minutos.
4. Doble clic en `install-windows.bat` para copiar el plugin a la
   carpeta VST3.
5. Abrí tu DAW, reescaneá plugins y buscá **TRAZO**.

Si algo falla en cualquiera de los dos caminos, copiá el error completo
(texto o captura) y pasáselo a Abi: se corrige y se recompila.

## Qué hay en el proyecto

- `Source/TrazoDSP.h` — motor de los 9 efectos, sin dependencias.
  Es el porteo exacto del prototipo web, con los mismos niveles.
- `Source/PluginProcessor.*` — captura sincronizada con el transporte
  del DAW (posición en samples/PPQ, BPM, saltos y loop), render en
  hilo de fondo con debounce, reproducción en el lugar dentro del
  rango capturado con crossfade de bordes, y persistencia de zonas.
- `Source/PluginEditor.*` — interfaz negra premium analógica dibujada
  con `juce::Graphics`: tarjetas con un color por efecto, onda suave
  rellena con regla de compases y playhead, knobs rotativos, píldora
  de estado y export opcional del clip.
- `Tests/dsp_test.cpp` — prueba automática del motor (la corre también el CI).
- `CMakeLists.txt` — baja JUCE 8.0.12 y compila VST3 + Standalone.

## Notas

- Nombre, códigos de plugin (`Trzo`/`Trz1`) e identidad visual son
  propios; no se usa marca ni interfaz de ningún producto existente.
- Si algún día se vende: registrar licencia JUCE (nivel Personal
  gratis bajo USD 50K/año de ingresos) y aceptar el acuerdo VST3 de
  Steinberg. Detalle en el blueprint que acompaña al prototipo.
- Pro Tools no carga VST3: haría falta AAX firmado por PACE/Avid.
  Fuera de esta versión a propósito.
