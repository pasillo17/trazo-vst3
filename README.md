# TRAZO V4 — plugin VST3 para Windows

Pintá efectos de voz sobre la onda, sin automatizar y **sin arrastrar
clips**. TRAZO es el toque final creativo sobre una voz ya mezclada:
reverse reverb que crece hasta el ataque (SWELL), delays creativos con
ducking, capa de octava, stutters al tempo y 11 efectos más — 15 en
total — con calidad de estudio, cada efecto con su propio mix y
parámetros recordados, zoom de precisión y monitor **DELTA** para
escuchar solo lo que el plugin agrega.

## Qué cambió en la V4

- **SWELL reescrito, prolijo**: la fuente es solo la primera
  palabra/sílaba de la zona pintada, de-essed, invertida y reverberada
  100% wet; se toma solo la cola de reverb invertida, así el pico
  termina justo antes del ataque con un **Gap** ajustable (0–80 ms,
  30 ms por defecto) que deja la consonante limpia. Largo musical
  exacto (1 tiempo, 2 tiempos, 1 o 2 compases), HPF 250 Hz, low-pass
  que abre al crecer (oscuro al nacer, brilla al llegar), nivel por
  debajo de la palabra seca y ducking si hay voz sonando en el
  pre-roll. En la V3 el pico quedaba una palabra antes del ataque y
  después decaía, normalizado al pico de la voz: por eso sonaba tosco.
- **Zoom de precisión**: rueda del mouse sobre la onda (centrado en el
  cursor, hasta ver 0,25 s), botones − / + / Fit, arrastrar la regla
  para pan, doble clic en la regla para Fit, Shift+rueda para pan,
  scrollbar inferior y teclas + / − / 0. La regla se adapta
  (compases → tiempos → 16avos) y el **snap** al pintar/borrar se
  elige con el botón Snap (off / compás / tiempo / 1/16).
- **Monitor MIX / DELTA / ORIGINAL** en la barra superior (teclas
  M / D / O): DELTA reproduce solo lo que los efectos agregan
  (render − dry exacto, incluido el crecimiento del swell antes de la
  palabra y las colas). Cambia en vivo sin clicks y no afecta la
  exportación.
- **OCTAVA** nueva: capa paralela −12 st (peso), +12 st (aire) o
  ambas, con tono y ancho. La voz seca queda intacta.
- **Presets TRAZO**: Entrada de cristal, Entrada profunda, Respiro
  corto, Throw de coro, Eco que florece, Reverb que florece, Sombra,
  Peso, Brillo, Teléfono roto, Stutter de transición, Doble de coro.
  El menú Preset ajusta el efecto (y la zona seleccionada si es de
  ese efecto).
- **Sonido casi final**: defaults musicales (pintar sin tocar knobs ya
  suena a disco), retornos de eco filtrados 300 Hz–5 kHz con ducking,
  reverb con filtros de retorno, saturación paralela en PHONE/CRUSH.
- **Estética**: la onda es la firma — barras con gradiente de energía
  (lila → rosa → blanco según amplitud) y resplandor, zonas de cristal
  luminoso, medidores IN / OUT / DELTA, playhead que respira.

## Cómo se usa en el DAW

### Cargar la voz: dos caminos

- **Arrastrá el archivo**: soltá un WAV, AIFF, FLAC o MP3 sobre la
  ventana de TRAZO (o botón **Cargar audio**). Se carga al instante,
  resampleado al proyecto, ubicado en el compás actual del playhead.
  Con **- compás / - tiempo / + tiempo / + compás** lo alineás fino.
- **Capturar con play**: dale play a la pista y TRAZO captura la
  pasada (hasta 5 minutos) con la posición exacta y el BPM.

Nota honesta: un VST3 no puede leer el clip de la pista en Ableton
(eso sería ARA y Ableton no lo soporta). Arrastrar el clip desde la
pista de Ableton hasta el plugin puede no entregar el archivo; la vía
segura es arrastrar el WAV desde el explorador de Windows o el
browser de Ableton, o usar **Cargar audio** (en Ableton: clic derecho
en el clip → mostrar en explorador, y de ahí lo arrastrás).

### Pintar, despintar, escuchar

1. Elegí una tarjeta de efecto (o un **Preset**) y **arrastrá sobre la
   onda** para pintar. Para el SWELL, pintá sobre la palabra de
   entrada: el crecimiento suena antes de ella. Cada efecto recuerda
   su MIX y sus 3 parámetros; clic en una zona la selecciona y los
   knobs la editan.
2. **Zoom** con la rueda para pintar preciso; el snap (1/16 por
   defecto) acomoda los bordes a la rejilla.
3. **Goma**: botón Goma, tecla **E**, o clic derecho arrastrando.
   Despinta solo lo que toca y parte zonas. **Ctrl+Z** deshace,
   Ctrl+Shift+Z rehace, **B** vuelve al pincel, Supr borra la zona
   seleccionada.
4. **Dale play desde el mismo compás**: suena la voz con los efectos
   puestos, sincronizados sample a sample. Con **DELTA** (tecla D)
   escuchás solo lo agregado para juzgar el detalle; **ORIGINAL**
   (O) es A/B contra la voz seca; **MIX** (M) es el resultado.
5. Opcional: **Exportar clip**, **Exportar solo FX** (wet only, para
   pista de FX paralela) o **Guardar WAV** (24 bits).

Notas honestas del mecanismo:

- Si capturás con play, la primera pasada suena original: es la
  captura. Con archivo cargado no hace falta esa pasada.
- Si reproducís desde otro compás o movés el clip, esa parte suena
  original y la píldora avisa "Fuera de la zona capturada". En DELTA,
  fuera del rango suena silencio: ahí no se agrega nada.
- Las zonas, los ajustes por efecto y el modo de monitor se guardan
  en el proyecto del DAW (los proyectos V2/V3 cargan sin perder
  zonas), pero el audio capturado/cargado no: al reabrir hay que
  capturar o cargar de nuevo.
- Sin zonas pintadas, TRAZO deja pasar el audio intacto en MIX, sin
  latencia agregada.

## Los 15 efectos (MIX + 3 parámetros cada uno)

| Efecto | Parámetros | Qué hace |
|---|---|---|
| SWELL | Largo (1 tiempo–2 compases), Tono, Gap | Reverb invertida de la primera palabra que crece y desemboca antes del ataque |
| REVERSE | Largo, Tono, Trémolo | Frase invertida + reverb FDN, trémolo al tempo |
| THROW | División, Feedback, Tono | Eco que "sale" de la frase, dry agachado, ducking |
| DELAY | División, Feedback, Ping-pong | Delay creativo estéreo con ducking, no tapa la voz |
| STUTTER | Rate (1/8–1/64), Gate, Build | Repeticiones al tempo que crecen y se abren |
| GATE | Rate, Apertura, Patrón | Trance gate al tempo (recto, contratiempo, 3-3-2) |
| FILTER | Corte, Resonancia, Modo | Barrido LP que cierra, BP que barre o HP que abre |
| OCTAVA | Octava (−12/+12/ambas), Tono, Ancho | Capa paralela de peso o aire, voz seca intacta |
| TAPE | Frenada, Wow, Saturación | Tape-stop con wow/flutter y oscurecimiento |
| DEMON | Semitonos, Formante, Saturación | Pitch down estéreo-linkeado con formantes |
| DOUBLER | Ancho, Detune, Modulación | Doble voz modulada, abre el estéreo |
| PHONE | Suciedad, Resonancia, Ancho banda | Teléfono con resonancias y saturación paralela |
| PAN | Velocidad, Ancho, Forma | Auto-pan al tempo, igual potencia |
| CRUSH | Bits, Downsample, Tono | Bitcrush con dither, anti-alias y paralelo |
| REVERB | Tamaño, Tono, Predelay | Reverb FDN plate→hall modulada, retorno filtrado |

DSP: render offline con interpolación cúbica, reverb FDN de 8 líneas
con matriz de Hadamard y modulación, ecos ping-pong con filtro
300 Hz–5 kHz, saturación y ducking en el loop, crossfades de 10 ms
en todos los bordes de zona (cero clicks) y limitador suave de techo
que no toca la voz por debajo de 0.95. El delta es exacto: el
limitador va antes de restar el dry.

## Cómo obtener el .vst3 compilado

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
   Incluye la prueba automática de los 15 efectos, el swell y el delta.
3. Cuando termine en verde, abrí la corrida y descargá el artefacto
   **TRAZO-VST3-Windows**. Adentro está la carpeta `TRAZO.vst3`.
4. Cerrá Ableton y copiá `TRAZO.vst3` a
   `%LOCALAPPDATA%\Programs\Common\VST3\` reemplazando la carpeta de
   la V3.
5. Abrí Ableton, reescaneá plugins si hace falta y buscá **TRAZO**.
   Los proyectos con la V2/V3 cargan la V4 sin perder las zonas.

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

- `Source/TrazoDSP.h` — motor de los 15 efectos, sin dependencias:
  FDN, ecos con ducking, swell V4 (primera palabra, de-ess, gap,
  low-pass que abre), octava paralela, presets, goma (`eraseRange`),
  ajustes por efecto, delta/export solo-FX exacto.
- `Source/PluginProcessor.*` — captura sincronizada o carga directa
  de archivo con alineación por compás, render en hilo de fondo con
  debounce (incluido el pre-roll del swell), reproducción en el lugar
  con monitor MIX/DELTA/ORIGINAL y crossfades, medidores, ajustes por
  efecto y persistencia compatible con V2/V3.
- `Source/PluginEditor.*` — interfaz negra premium: onda firma con
  gradiente de energía y zoom de precisión con snap, 15 tarjetas con
  glow y un color por efecto, 4 knobs luminosos, pincel/goma con
  deshacer, presets, medidores IN/OUT/DELTA, arrastrar audio para
  cargar y export clip / solo FX.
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
