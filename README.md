# FACÓN — GAUCHO PLUGINS · plugin VST3 para Windows

Pintá efectos de voz sobre la onda, sin automatizar. El toque final
creativo sobre una voz ya mezclada: SWELL (reverb invertida que
crece hasta el ataque), throws y delays con ducking, reverb,
reverse, stutter, tape, doubler, octava y teléfono. **10 efectos,
los necesarios**, cada uno con su MIX y 3 parámetros recordados,
zoom de precisión con snap y monitor **MIX / DELTA / ORIGINAL**
para escuchar solo lo que el plugin agrega.

El binario es `FACON.vst3` (sin acento, por Windows/CMake); en la
interfaz se lee **FACÓN**, marca **GAUCHO PLUGINS**.

## Qué cambió en la V7 (solo visual)

Rediseño desde las referencias de Alejo, sin tocar DSP ni
rendimiento: layout FACÓN/Voxgaucho (header con logo grande,
preset con flechas, BPM/compás reales del DAW, onda dorada
gigante con zonas doradas y chip, barra de acciones
Capturar/Nueva toma/MIX-DELTA-ORIGINAL/Arrastrar al DAW/
Arrastrar solo FX, y 3 paneles PINCELES-EFECTOS / parámetros /
SALIDA con medidores finos), sobriedad El Pampero (grafito
cálido, cobre apagado, crema) y de El Pampa solo la guarda
pampas fina, el cuero marrón muy sutil y la plata en los knobs.
Secciones de 4 compases con rombito guarda al inicio de cada
bloque y playhead rojo poncho. Nada falso: sin Key, stems ni
efectos que no existen. La marca sigue **GAUCHO PLUGINS**.

## Qué cambió en la V6

- **Identidad GAUCHO PLUGINS**: guarda pampas geométrica (rombos
  escalonados tejidos, dibujada en código y cacheada) como franja
  firma arriba y abajo del panel, paleta poncho (bordó, negro
  cálido, crema/hueso, tierra), monograma rombo GP y tipografía
  con jerarquía. Identidad en la guarda, la paleta y la letra,
  sin disfraz folclórico.
- **Panel claro premium + escenario oscuro**: el panel crema
  contrasta en el DAW oscuro y la onda colorida (tierra → rojo
  poncho → crema según energía) es la heroína visual.
- **Íconos por efecto**: tarjetas con ícono vectorial propio que
  cuenta el gesto (curva del swell, rebotes del throw, ecos del
  delay, carrete del tape...). Activa = llena de su color;
  inactiva = neutra con ícono de color.
- **Secciones de 4 compases**: el fondo del escenario alterna de
  tono cada 4 compases según la numeración real del DAW
  (1–4, 5–8, **9–12, 13–16**...), con etiqueta del bloque en la
  regla, divisoria marcada y la sección donde está el playhead
  resaltada con borde superior. Nunca más perderse en la canción.
  Va en la imagen cacheada: cero costo por frame, cualquier zoom.
- **Arrastrar FX a la playlist** (vuelve, protagonista): botón
  grande bordó **Arrastrar FX** con solo lo agregado (silencio
  donde no hay efecto, pre-roll del swell y colas incluidos) y
  secundario **Arrastrar clip completo**. El botón y el nombre del
  archivo dicen dónde soltarlo para que caiga en tiempo, p. ej.
  `FACON-fx-desde-compas-9.wav` → soltalo en el compás 9.
  Se prepara en fondo desde el render ya calculado: arrastrar es
  instantáneo; si está calculando dice «Preparando...».
- **Ayuda contextual** de una línea abajo: qué hace el efecto o el
  knob que estás tocando.
- **Nombre nuevo, recall intacto**: el UID VST3 sale del
  manufacturer code (`Trzo`) y el plugin code (`Trz1`), que no
  cambiaron, y el tag del estado guardado tampoco. Los proyectos
  de Ableton con TRAZO abren FACÓN con zonas y ajustes. Solo hay
  que borrar el `TRAZO.vst3` viejo para no verlo duplicado.

Rendimiento y estabilidad de la V5 intactos: pirámide de picos,
onda en imagen cacheada, timer liviano, crossfades al publicar
renders, hilos seguros. El SWELL no se tocó.

## Cómo se usa

- **Cargar la voz**: arrastrá un WAV/AIFF/FLAC/MP3 sobre la ventana
  (o **Cargar audio**); queda ubicado en el compás actual y se
  alinea con −/+ compás/tiempo. O dale play y FACÓN captura la
  pasada. (Un VST3 no puede leer el clip de la pista en Ableton:
  eso sería ARA. La vía segura es el archivo desde el
  explorador/browser.)
- **Pintar**: elegí un efecto y arrastrá sobre la onda. Para el
  SWELL, pintá sobre la palabra de entrada: crece antes de ella.
  Clic en una zona la selecciona y los knobs la editan.
- **Ubicarse**: cada cambio de fondo es una sección de 4 compases;
  la etiqueta de la regla dice cuál (9–12, 13–16...) y el borde
  superior marca dónde está el playhead.
- **Zoom**: rueda sobre la onda, −/+/Fit, arrastrar la regla para
  pan, doble clic en la regla para Fit, Shift+rueda pan. Snap
  off/compás/tiempo/1/16 con el botón Snap.
- **Goma**: botón, tecla **E** o clic derecho arrastrando; despinta
  solo lo que toca y parte zonas. Ctrl+Z deshace, **B** pincel,
  Supr borra la zona seleccionada.
- **Escuchar**: play desde el mismo compás y suena con efecto
  puesto. **DELTA** (D) = solo lo agregado, **ORIGINAL** (O) =
  A/B seco, **MIX** (M) = resultado. Fuera de la zona capturada
  suena original (en DELTA, silencio: ahí no se agrega nada).
- **Arrastrar a la playlist**: agarrá **Arrastrar FX** y soltalo
  en una pista en el compás que indica el botón; queda una pista
  de solo efectos alineada en tiempo. **Arrastrar clip completo**
  hace lo mismo con voz + efectos. **Guardar WAV** (24 bits) sigue
  como opción discreta.

Sin zonas, FACÓN deja pasar el audio intacto, sin latencia agregada.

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

1. En tu repo privado: **Add file → Upload files**, arrastrá el
   contenido de esta carpeta reemplazando, **Commit changes**.
   Ojo: esta vez también cambió `.github/workflows/build-windows.yml`
   (target y artefacto nuevos); si la subida no lo reemplaza,
   editalo a mano: target `FACON_VST3`, artefacto
   `FACON-VST3-Windows`, ruta
   `build/FACON_artefacts/Release/VST3/FACON.vst3`.
2. La compilación arranca sola (o Actions → Run workflow). Incluye
   la prueba automática de los 10 efectos, el swell, el delta y
   los bloques de 4 compases.
3. Verde → descargá el artefacto **FACON-VST3-Windows**,
   descomprimilo, cerrá Ableton y copiá la carpeta `FACON.vst3` a
   `%LOCALAPPDATA%\Programs\Common\VST3\`.
4. **Borrá el `TRAZO.vst3` viejo** de esa misma carpeta (si no,
   Ableton muestra los dos; es el mismo plugin renombrado).
5. Abrí Ableton, reescaneá plugins y buscá **FACON** en efectos.
   Los proyectos viejos con TRAZO abren igual, con todo guardado.

### Local

Visual Studio 2022 Community (C++) + CMake en PATH, doble clic en
`build-windows.bat` y después `install-windows.bat` (instala
`FACON.vst3`; borrá `TRAZO.vst3` viejo a mano).

## Qué hay en el proyecto

- `Source/TrazoDSP.h` — motor de los 10 efectos sin dependencias:
  FDN, ecos con ducking, swell, octava, presets, goma, delta
  exacto, bloques de 4 compases y marca/nombre en un solo lugar
  (`kBrandName` / `kProductName`).
- `Source/PluginProcessor.*` — captura/carga, render en fondo con
  debounce y cancelación, reproducción en el lugar con crossfade,
  monitor MIX/DELTA/ORIGINAL, persistencia compatible V1–V5.
  El hilo de audio nunca bloquea ni libera memoria.
- `Source/PluginEditor.*` — interfaz V7: grafito cálido/cuero,
  guarda pampas fina, onda dorada con secciones de 4 compases,
  píldoras con ícono, 3 paneles, ayuda contextual y arrastre.
- `Tests/dsp_test.cpp` — prueba automática (también corre en CI).
- `CMakeLists.txt` — JUCE 8.0.12, VST3 + Standalone, versión 0.7.0,
  producto FACON, compañía GAUCHO PLUGINS.

Nombre, códigos (`Trzo`/`Trz1`) e identidad son propios. Si algún
día se vende: licencia JUCE y acuerdo VST3 de Steinberg. Pro Tools
(AAX) fuera de alcance a propósito.
