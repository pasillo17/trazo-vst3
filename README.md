# TRAZO V3 — plugin VST3 para Windows

Pintá efectos de voz sobre la onda, sin automatizar y **sin arrastrar
clips**. TRAZO es el toque final creativo sobre una voz ya mezclada:
reverse reverb que crece hasta el ataque (SWELL), delays creativos con
ducking, stutters al tempo y 11 efectos más — 14 en total — con
calidad de estudio y cada efecto con su propio mix y parámetros
recordados.

## Cómo se usa en el DAW (flujo V3)

### Cargar la voz: dos caminos

- **Arrastrá el archivo**: soltá un WAV, AIFF, FLAC o MP3 sobre la
  ventana de TRAZO (o botón **Cargar audio**). Se carga al instante,
  resampleado al proyecto, ubicado en el compás actual del playhead.
  Con los botones **- compás / - tiempo / + tiempo / + compás** lo
  alineás fino; la etiqueta "Inicio" dice en qué compás empieza.
- **Capturar con play**: dale play a la pista y TRAZO captura la
  pasada (hasta 5 minutos) con la posición exacta y el BPM.

Nota honesta: un VST3 no puede leer el clip de la pista en Ableton
(eso sería ARA y Ableton no lo soporta). Arrastrar el clip desde la
pista de Ableton hasta el plugin puede no entregar el archivo; la vía
segura es arrastrar el WAV desde el explorador de Windows o el
browser de Ableton, o usar **Cargar audio** (en Ableton: clic derecho
en el clip → mostrar en explorador, y de ahí lo arrastrás).

### Pintar, despintar, escuchar

1. Elegí una tarjeta de efecto y **arrastrá sobre la onda** para
   pintar. Cada efecto recuerda su MIX y sus 3 parámetros: cambiás de
   efecto, volvés, y está como lo dejaste. Cada zona guarda su
   snapshot; clic en una zona la selecciona y los knobs la editan.
2. **Goma**: botón Goma, tecla **E**, o clic derecho arrastrando.
   Despinta solo lo que toca: una zona atravesada por el medio queda
   partida en dos, sin borrar el resto. **Ctrl+Z** deshace (pintar y
   borrar), Ctrl+Shift+Z rehace. Tecla **B** vuelve al pincel, Supr
   borra la zona seleccionada.
3. **Dale play desde el mismo compás**: suena la voz con los efectos
   puestos, sincronizados sample a sample, incluidas las colas y el
   crecimiento del SWELL antes de la palabra. La píldora de estado
   dice qué está sonando.
4. Opcional: **Exportar clip** (arrastrás el botón a una pista),
   **Exportar solo FX** (solo la contribución de los efectos, wet
   only, para una pista de FX paralela) o **Guardar WAV** (24 bits).

Notas honestas del mecanismo:

- Si capturás con play, la primera pasada suena original: es la
  captura. Con archivo cargado no hace falta esa pasada.
- Si reproducís desde otro compás o movés el clip, esa parte suena
  original y la píldora avisa "Fuera de la zona capturada": TRAZO
  solo reemplaza el audio dentro del rango capturado/cargado. Para
  otra frase: **Capturar de nuevo** o arrastrá otro archivo.
- Las zonas y los ajustes por efecto se guardan en el proyecto del
  DAW (los proyectos de la V2 cargan sin perder zonas), pero el audio
  capturado/cargado no: al reabrir hay que capturar o cargar de nuevo.
- Sin zonas pintadas, TRAZO deja pasar el audio intacto, sin
  latencia agregada.

## Los 14 efectos (MIX + 3 parámetros cada uno)

| Efecto | Parámetros | Qué hace |
|---|---|---|
| SWELL | Largo (1/4, 1/2, 1 compás), Tono, Crecimiento | Reverb invertida que crece y desemboca en el ataque, estilo Feid |
| REVERSE | Largo, Tono, Trémolo | Frase invertida + reverb FDN, trémolo al tempo |
| THROW | División, Feedback, Tono | Eco que "sale" de la frase, dry agachado, ducking |
| DELAY | División, Feedback, Ping-pong | Delay creativo estéreo con ducking, no tapa la voz |
| STUTTER | Rate (1/8–1/64), Gate, Build | Repeticiones al tempo que crecen y se abren |
| GATE | Rate, Apertura, Patrón | Trance gate al tempo (recto, contratiempo, 3-3-2) |
| FILTER | Corte, Resonancia, Modo | Barrido LP que cierra, BP que barre o HP que abre |
| TAPE | Frenada, Wow, Saturación | Tape-stop con wow/flutter y oscurecimiento |
| DEMON | Semitonos, Formante, Saturación | Pitch down estéreo-linkeado con formantes |
| DOUBLER | Ancho, Detune, Modulación | Doble voz modulada, abre el estéreo |
| PHONE | Suciedad, Resonancia, Ancho banda | Teléfono con resonancias y saturación |
| PAN | Velocidad, Ancho, Forma | Auto-pan al tempo, igual potencia |
| CRUSH | Bits, Downsample, Tono | Bitcrush con dither y anti-alias |
| REVERB | Tamaño, Tono, Predelay | Reverb FDN plate→hall modulada |

DSP: render offline con interpolación cúbica, reverb FDN de 8 líneas
con matriz de Hadamard y modulación, ecos ping-pong con filtro,
saturación y ducking en el loop, crossfades de 10 ms en todos los
bordes de zona (cero clicks) y limitador suave de techo que no toca
la voz por debajo de 0.95.

## Cómo obtener el .vst3 compilado

Hay dos caminos. El A no instala nada en tu PC; el B compila local.

### Camino A — GitHub Actions (sin instalar Visual Studio)

1. Reutilizá tu repo privado de TRAZO: subí los archivos cambiados
   (`Source/TrazoDSP.h`, `Source/PluginProcessor.h`,
   `Source/PluginProcessor.cpp`, `Source/PluginEditor.h`,
   `Source/PluginEditor.cpp`, `Tests/dsp_test.cpp`, `CMakeLists.txt`,
   `README.md`) reemplazando los anteriores con **Add file → Upload
   files**, o re-subí todo el contenido de esta carpeta. La carpeta
   `.github` ya está en el repo y no cambió.
2. Tocá **Commit changes**: la compilación arranca sola (o pestaña
   **Actions** → "Compilar TRAZO VST3 (Windows)" → **Run workflow**).
   Incluye la prueba automática de los 14 efectos.
3. Cuando termine en verde, abrí la corrida y descargá el artefacto
   **TRAZO-VST3-Windows**. Adentro está la carpeta `TRAZO.vst3`.
4. Cerrá Ableton y copiá `TRAZO.vst3` a
   `%LOCALAPPDATA%\Programs\Common\VST3\` reemplazando la carpeta de
   la V2.
5. Abrí Ableton, reescaneá plugins si hace falta y buscá **TRAZO**.
   Los proyectos con la V2 cargan la V3 sin perder las zonas.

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

- `Source/TrazoDSP.h` — motor de los 14 efectos, sin dependencias:
  FDN, ecos con ducking, swell invertido, goma (`eraseRange`),
  ajustes y parámetros por efecto, export solo-FX.
- `Source/PluginProcessor.*` — captura sincronizada con el transporte
  o carga directa de archivo con alineación por compás, render en
  hilo de fondo con debounce (incluido el pre-roll del swell),
  reproducción en el lugar con crossfade de bordes, ajustes por
  efecto y persistencia compatible con V2.
- `Source/PluginEditor.*` — interfaz negra premium analógica que
  brilla: 14 tarjetas con glow y un color por efecto, onda con
  resplandor, 4 knobs luminosos, pincel/goma con deshacer, arrastrar
  audio para cargar y export clip / solo FX.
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
