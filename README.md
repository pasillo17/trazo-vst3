# TRAZO V5 — plugin VST3 para Windows

Pintá efectos de voz sobre la onda, sin automatizar y **sin arrastrar
clips**. El toque final creativo sobre una voz ya mezclada: SWELL
(reverb invertida que crece hasta el ataque), throws y delays con
ducking, reverb, reverse, stutter, tape, doubler, octava y teléfono.
**10 efectos, los necesarios.** Cada uno con su MIX y 3 parámetros
recordados, zoom de precisión con snap y monitor **MIX / DELTA /
ORIGINAL** para escuchar solo lo que el plugin agrega.

## Qué cambió en la V5 (estabilidad y velocidad primero)

La V4 andaba trabada, el zoom lento, el DELTA con crujidos y llegó a
colgar el DAW. Auditoría hecha y causas corregidas:

- **La traba principal**: el editor copiaba la captura entera y
  recalculaba todos los picos cada 33 ms mientras capturaba. Ahora
  los picos son una **pirámide precalculada** que se extiende de a
  pedazos (solo lo nuevo) y la onda se dibuja una vez en una imagen
  cacheada: pintar y zoomear es O(píxeles en pantalla), siempre.
- **Timer liviano**: parado no repinta nada; reproduciendo solo
  repinta la franja del playhead y los medidores. Chau glow pulsante,
  grano, tornillos y gradientes por frame.
- **Crujidos del DELTA**: cada re-render cambiaba el buffer de golpe
  mientras sonaba. Ahora el swap entre render viejo y nuevo tiene
  **crossfade de ~12 ms** en el hilo de audio, la rampa del monitor
  es de 10 ms y los buffers viejos se liberan en el hilo de fondo,
  nunca en el de audio.
- **Congelamientos**: exportar ya no re-renderiza todo el DSP en el
  hilo de mensajes (los WAV se preparan en fondo desde el clip ya
  renderizado; arrastrar es instantáneo); el hilo de carga de archivo
  ya no captura `this` crudo despegado (cerrar el editor cargando era
  un use-after-free); cargar un archivo reproduciendo ya no es una
  carrera de datos contra la captura; knobs y goma ya no disparan
  sincronización/render en cada movimiento del mouse.
- **Interfaz nueva**: grafito mate, un solo acento, mucho aire.
  Barra fina arriba (logo, estado en palabras claras, monitor
  MIX/DELTA/ORIGINAL, preset), onda gigante en el centro, fila única
  de 10 efectos abajo con los 4 knobs del activo a la derecha y
  utilidades discretas. Se entiende sin manual.
- **Menos efectos**: salieron DEMON, GATE, FILTER, PAN y CRUSH (se
  hacen con plugins del DAW; la sombra de DEMON la cubre OCTAVA
  abajo). El SWELL de la V4 no se tocó: andaba bien.

### Compatibilidad con proyectos V1–V4

Los índices guardados no cambian. Al cargar un proyecto viejo:
las zonas **DEMON se convierten a OCTAVA** (sombra abajo) y las de
GATE/FILTER/PAN/CRUSH se descartan sin crashear. El resto carga igual.
Zonas, ajustes y monitor se guardan en el proyecto; el audio
capturado/cargado no: al reabrir hay que capturar o cargar de nuevo.

## Cómo se usa

- **Cargar la voz**: arrastrá un WAV/AIFF/FLAC/MP3 sobre la ventana
  (o **Cargar audio**); queda ubicado en el compás actual y se alinea
  con −/+ compás/tiempo. O dale play y TRAZO captura la pasada.
  (Un VST3 no puede leer el clip de la pista en Ableton: eso sería
  ARA. La vía segura es el archivo desde el explorador/browser.)
- **Pintar**: elegí un efecto y arrastrá sobre la onda. Para el
  SWELL, pintá sobre la palabra de entrada: crece antes de ella.
  Clic en una zona la selecciona y los knobs la editan.
- **Zoom**: rueda sobre la onda, −/+/Fit, arrastrar la regla para
  pan, doble clic en la regla para Fit, Shift+rueda pan. Snap
  off/compás/tiempo/1/16 con el botón Snap.
- **Goma**: botón, tecla **E** o clic derecho arrastrando; despinta
  solo lo que toca y parte zonas. Ctrl+Z deshace, **B** pincel,
  Supr borra la zona seleccionada.
- **Escuchar**: play desde el mismo compás y suena con efecto puesto.
  **DELTA** (D) = solo lo agregado, **ORIGINAL** (O) = A/B seco,
  **MIX** (M) = resultado. Fuera de la zona capturada suena original
  (en DELTA, silencio: ahí no se agrega nada).
- **Exportar**: arrastrá **Exportar clip** o **Solo FX** a una pista,
  o **Guardar WAV** (24 bits). Los archivos se preparan solos en
  fondo apenas el render está listo.

Sin zonas, TRAZO deja pasar el audio intacto, sin latencia agregada.

## Los 10 efectos (MIX + 3 parámetros)

| Efecto | Parámetros | Qué hace |
|---|---|---|
| SWELL | Largo, Tono, Gap | Reverb invertida de la primera palabra que crece y desemboca antes del ataque |
| THROW | División, Feedback, Tono | Eco que sale de la frase, ducking, dry agachado |
| DELAY | División, Feedback, Ping-pong | Delay creativo estéreo que no tapa la voz |
| REVERB | Tamaño, Tono, Predelay | FDN plate→hall modulada, retorno filtrado |
| REVERSE | Largo, Tono, Trémolo | Frase invertida + reverb, trémolo al tempo |
| STUTTER | Rate, Gate, Build | Repeticiones al tempo que crecen y se abren |
| TAPE | Frenada, Wow, Saturación | Tape-stop con wow/flutter |
| DOUBLER | Ancho, Detune, Modulación | Doble voz modulada, abre el estéreo |
| OCTAVA | Octava (−12/+12/ambas), Tono, Ancho | Capa paralela de peso o aire |
| PHONE | Suciedad, Resonancia, Ancho banda | Teléfono con saturación paralela |

Presets: Entrada de cristal, Entrada profunda, Respiro corto, Throw
de coro, Eco que florece, Reverb que florece, Sombra, Peso, Brillo,
Teléfono roto, Stutter de transición, Doble de coro.

## Compilar el .vst3

### GitHub Actions (sin Visual Studio)

1. En tu repo privado de TRAZO: **Add file → Upload files**, arrastrá
   el contenido de esta carpeta reemplazando, **Commit changes**.
   La carpeta `.github` ya existe y no cambió.
2. La compilación arranca sola (o Actions → Run workflow). Incluye la
   prueba automática de los 10 efectos, el swell y el delta.
3. Verde → descargá el artefacto **TRAZO-VST3-Windows**, cerrá
   Ableton, copiá `TRAZO.vst3` a
   `%LOCALAPPDATA%\Programs\Common\VST3\` reemplazando la V4.
4. Abrí Ableton y buscá **TRAZO**.

### Local

Visual Studio 2022 Community (C++) + CMake en PATH, doble clic en
`build-windows.bat` y después `install-windows.bat`.

## Qué hay en el proyecto

- `Source/TrazoDSP.h` — motor de los 10 efectos sin dependencias:
  FDN, ecos con ducking, swell, octava, presets, goma, delta exacto.
- `Source/PluginProcessor.*` — captura/carga, render en fondo con
  debounce y cancelación, reproducción en el lugar con crossfade al
  publicar renders, monitor MIX/DELTA/ORIGINAL, persistencia
  compatible V1–V4. El hilo de audio nunca bloquea ni libera memoria.
- `Source/PluginEditor.*` — interfaz V5: onda cacheada con pirámide
  de picos, zoom/snap, 10 píldoras + 4 knobs, export en fondo.
- `Tests/dsp_test.cpp` — prueba automática (también corre en CI).
- `CMakeLists.txt` — JUCE 8.0.12, VST3 + Standalone, versión 0.5.0.

Nombre, códigos (`Trzo`/`Trz1`) e identidad son propios. Si algún
día se vende: licencia JUCE y acuerdo VST3 de Steinberg. Pro Tools
(AAX) fuera de alcance a propósito.
