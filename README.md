# FACON — GAUCHO PLUGINS · plugin VST3 para Windows

Pintá efectos de voz sobre la onda, sin automatizar. El toque final
creativo sobre una voz ya mezclada: SWELL (reverb invertida que
crece hasta el ataque), throws y delays con ducking, reverb,
reverse, stutter, tape, doubler, octava, teléfono y **SCRATCH**
(varispeed pintable: la bandeja mueve la palabra adelante y atrás
al tempo). **12 efectos** (con **DELAY 2**, segunda capa de eco
independiente), cada uno con su color propio, cada uno con su MIX
y parámetros recordados (DELAY/THROW, SWELL, SCRATCH y STUTTER
con panel expandido propio),
zoom de precisión con snap y monitor **MIX / DELTA / ORIGINAL**
para escuchar solo lo que el plugin agrega.

Se lee **FACON** sin acento en todas partes (el acento se veía
corrupto en Ableton), marca **GAUCHO PLUGINS**, y en el header y al
pie dice **HECHO EN ARGENTINA**.

## Que cambio en la V23

**Boutique Hardware Premium / Ultra-Dark Luxury, puramente
visual.** Version 0.23.0. DSP, captura/memoria, hilos,
persistencia, drag & drop, IDs `Trzo`/`Trz1` y estado guardado
intactos (verificado por checksum: solo UI/LookAndFeel/paint).

- Obsidiana: chasis `#0A0A0D`, paneles `#111115` a `#0E0E12`,
  visor/medidores `#060609`, display `#050508`. Ruido procedural
  cacheado al 2% (aluminio anodizado), biseles de luz cenital.
- Quebracho `#2C1810` a `#180D08` con sombra de contacto y 2
  tornillos hexagonales de laton vectoriales por lateral.
  Guarda pampa en relieve de bronce (`#966B38` a `#C59B58`) en
  el borde superior e inferior de la ventana.
- 12 pads matriz de hardware con marco metalico: paleta nueva
  (DELAY esmeralda, DELAY 2 cian, REVERB violeta, REVERSE azul
  electrico, DOUBLER magenta, OCTAVA indigo, PHONE acero,
  SCRATCH lima), inactivo tintado 12% con borde 1.2px al 40%,
  activo con gradiente radial, borde al 100%, glow de 4px y
  badge de zonas en cobre brillante. Iconos 1.5px rounded.
- Knobs bronce/titanio: cuerpo `#332B25` a `#141210` con luz
  arriba-izquierda, anillo biselado en bronce, indicador
  retroiluminado en el color del efecto, arco con estela
  luminosa y 11 ticks en bronce.
- Display de cristal: onda blanca luminosa con micro-filamento
  y resplandor sutil, silueta gaucha en linea bronce tenue
  centrada detras de la onda, zonas translucidas 20-25% con
  gradiente, borde luminoso y manija superior de 3px. La
  grilla sigue escasa y jerarquica (V21/V22): no vuelve la
  saturacion de lineas ni los compases negativos inventados;
  la regla muestra el rango real capturado sin solapar.
- VU vintage retroiluminado: bezel hundido, esfera radial
  `#FFF2D8` a `#D9B172`, reflejo de vidrio, aguja ultrafina
  con sombra y escala completa -20 a +3 dB sin tocar el
  borde. IN/OUT/DELTA en LED segmentados verde-ambar-rojo
  con marcas de dB.
- Segmentados en capsula (Pincel|Goma, MIX|DELTA|ORIGINAL con
  backlight ambar en el activo real), CAPTURAR ambar con
  reborde de bronce, drag con texto completo y compas destino
  real sin truncar. Serif solo logo/titulo de efecto, sans
  tabular en el resto, tildes UTF-8 seguras.

## Que cambio en la V22

**Obsidiana + pads retroiluminados + knobs con volumen,
puramente visual** (0.22.0): chasis `#121214`, textura
procedural, paleta viva por efecto, VU lampara vintage,
segmentados y tildes. DSP/memoria/drag intactos.

## Que cambio en la V21

**Bug de compases negativos y vista vacia (captura real) + grilla
escasa.** Version 0.21.0. IDs `Trzo`/`Trz1`, tag `TRAZO`, estado
guardado (version 16), DSP de efectos, stutter V20 y anti-click
V19 intactos.

- Causa: el rebase sumaba 30 s de headroom vacio cada vez y un
  origen negativo se leia como "sin origen", reseteandose y
  desalineando audio, zonas y regla (compases -23 inventados,
  onda casi vacia, etiquetas solapadas).
- Rebase nuevo: solo el extra para caer en inicio de compas
  (menos de un compas). Origen negativo legitimo (count-in)
  se respeta; ppq/sample negativos son posicion valida.
- Al cargar un proyecto viejo se normaliza: se recorta el vacio
  inicial del lienzo, las zonas corren lo mismo y cada tramo
  sigue en su compas real; si el ppq quedo desfasado del origen
  en samples por mas de 8 compases, manda el sample del DAW.
- Fit y vista inicial encuadran el contenido capturado + zonas
  con margen, no el vacio. Scrollbar refleja vista/contenido.
- Regla adaptativa: etiquetas cada 1/2/4/8/16 compases segun
  zoom, formato compas.tiempo correcto tambien antes del 1,
  estado con rangos reales ("Memoria: 5-8 capturados").
- Grilla escasa con jerarquia: compas suave, tiempo apenas,
  subdivisiones solo con zoom cercano; bandas de 4 compases
  sutiles; guarda y regla no compiten con onda/zonas.
- Zonas angostas con ancho minimo visual 8 px, borde/glow y
  chip sin solapar; subtitulos de drag cortos sin truncar;
  division de 1 compas como "1C" con tooltip completo.

## Que cambio en la V20

**STUTTER pulido a fondo + pasada visual con mas vida.**
Version 0.20.0. IDs `Trzo`/`Trz1`, tag `TRAZO`, estado guardado
(version 16), memoria, persistencia y anti-click de exportacion
V19 intactos. Zonas viejas abren igual; el gesto suena mejor
(consonante, humano, build acotado), no identico sample a sample.

STUTTER:

- **Slice fuente en la consonante:** si la zona cayo en silencio
  o vocal suave, busca el ataque cercano (energia + agudos,
  ventana acotada) y repite eso. La salida no se mueve. Rombo
  claro en la onda marca la consonante elegida. Zona precisa no
  se mueve.
- **Humano determinista:** micro pitch (centesimas), microtiming/
  swing y acento de nivel por repeticion, segun BUILD. Misma zona
  = mismo gesto en cada render; ninguna repeticion es un clon.
- **Gate punch:** ataque corto que no come la consonante y tail
  exponencial. Gate casi cerrado es chop legible con cuerpo.
- **Build musical:** nivel exponencial, aceleracion acotada a las
  repeticiones que hay (ANTES x2 con build al maximo ya no salta
  de 632 a 79 ms), pan que converge al centro al desembocar,
  filtro con barrido y resonancia suave, compensacion formante
  al pitchear y compensacion de nivel mas suave (no aplasta).
- Defaults nuevos solo para zonas nuevas y presets: Consonante
  al frente, Roll de pulperia y Antes con filo, ademas de los
  de siempre retocados. Panel igual: 6 knobs.

Visual (captura real vs referencia oficial, "mas vida"):

- Paleta mas encendida sin neon: ambar/naranja vivo, colores FX
  mas saturados, onda crema luminosa y densa, zonas cristal con
  glow propio y borde luminoso, quebracho mas ancho (32 px) con
  guarda vertical marcada, guarda diamante grande visible en el
  header, knobs metalicos grandes e iguales con arco naranja
  grueso y valores naranja grandes, VU papel calido luminoso con
  medidores mas anchos, paneles inferiores mas altos.
- Transporte: el play circular ambar central quedaba tapado por
  el boton Loop (bug de layout); ahora se ve y funciona como
  preview interno. Subtitulos de drag cortos, sin truncar.
- Sin bandera, sin LA PLATA, drag clip/FX separados, chips,
  divisiones, modos ANTES y medidores reales preservados.

## Que cambio en la V19

**Arreglo del chasquido al exportar.** Version 0.19.0. IDs,
estado guardado (version 16), memoria y sonido musical intactos.

Causa medida con voz continua que arranca y termina a mitad de
onda: adentro del DAW el render suena continuo porque fuera del
rango capturado sigue la voz original, pero el WAV arrastrado o
guardado es un archivo solo y exponia los cortes: primer sample
en 0.683 (salto desde silencio), ultimo en 0.689 y, peor, un
escalon interno de 0.689 a 0.851 entre samples donde terminaba
la captura y seguia solo la cola del efecto. Simetrico al
empezar tras el pre-roll del swell y en los bordes de huecos de
la memoria de secciones. Ademas DOUBLER cortaba su wet de golpe
al final de la zona (escalon 0.168) y REVERSE apagaba el wet en
el borde y la cola entraba de golpe (0.117).

Arreglo:

- La copia exportada (clip completo y solo-FX, misma envolvente
  para que sigan sumando) lleva fade-in coseno de 4 ms, fade-out
  coseno de 8 ms y un micro-crossfade coseno de 8 ms centrado en
  cada borde de captura donde el escalon medido supera 0.015.
  Si la voz ya estaba en silencio en ese borde, no se toca nada.
  Sin mover timing ni agregar latencia.
- Efectos aditivos (DOUBLER, delays, reverb, octava): fade-out
  coseno de 10 ms al final del wet.
- REVERSE: el wet sigue continuo hacia su cola; lo que cruza
  suave en el borde de la zona es la voz seca.
- Tests V19 en `Tests/dsp_test.cpp`: 12 efectos, zona al medio y
  al final, clip y solo-FX, combo con hueco de memoria: primer
  y ultimo sample en 0, escalon en bordes de captura < 0.001,
  cola final en silencio practico y DC despreciable.

## Que cambio en la V18

**Hardware analogico argentino** (referencia visual oficial),
solo visual/UX/layout sobre la V17: sin tocar DSP, memoria,
persistencia, IDs ni funciones. Estado guardado sigue en
version 16; codigos `Trzo`/`Trz1` y tag `TRAZO` intactos.
Version 0.18.0.

- **Header editorial**: FACON en serif Playfair Display embebida
  (SIL OFL 1.1, licencia en `Assets/PlayfairDisplay-OFL.txt`,
  solo logo y titulos), by GAUCHO PLUGINS, MOTOR VOCAL CRIOLLO /
  PARA EL TOQUE FINAL, guarda diamante grande de fondo tras el
  preset placa central, HECHO EN ARGENTINA + BPM + compas +
  undo/redo como iconos a la derecha. Sin bandera literal.
- **Laterales de quebracho anchos** (24 px, 18 en ventana
  minima) con veta vectorial, guarda vertical grabada y filo
  cobre.
- **Toolbar**: Pincel/Goma, Snap, zoom, estado de memoria,
  monitor MIX/DELTA/ORIGINAL segmentado con activo ambar y
  alineacion completa -/+ compas y tiempo.
- **Display**: onda crema clara hueso calido (de ningun color
  de FX), zonas cristal de radio grande con chip, fantasmas
  SWELL/STUTTER ANTES, cobertura, bloques de 4 compases,
  playhead con triangulo y punto.
- **Transporte central**: play/pausa circular ambar del preview
  interno (no controla Ableton; sin anterior/siguiente), Loop
  4 compases al lado y leyenda dinamica de efectos con zonas.
- **Memoria/acciones**: CAPTURAR primario ambar, Nueva toma,
  Olvidar, Cargar audio, Arrastrar al DAW y Arrastrar solo FX
  separados con subtitulo de compas destino.
- **Efectos lista 3x4**: icono, nombre y conteo solo si hay
  zonas; activa en color pleno. Borrar zonas en el panel.
- **Parametros**: titulo serif grande en color del efecto con
  barra de color y pildora de zonas, filas de divisiones/modos
  completas (delay 12, stutter 7 con ANTES/ANTES REV, scratch,
  swell), knobs metalicos grandes con arco ambar, etiqueta y
  valor naranja separados, guarda fina inferior.
- **Salida**: VU de papel protagonista con marco de instrumento,
  medidores IN/OUT/DELTA reales y Guardar WAV grande.
- **Footer institucional**: ayuda contextual, diamante guarda
  central, GAUCHO PLUGINS - HECHO EN ARGENTINA - FACON V18.

## Qué cambió en la V17

**Glow up estético final**, solo visual/UX sobre la V16: sin tocar
DSP, memoria, persistencia ni funciones. Estado guardado sigue en
versión 16 (compatibilidad total con proyectos V16 y anteriores);
códigos `Trzo`/`Trz1` y tag `TRAZO` intactos.

- **Display protagonista**: marco con sombra interna y luz
  superior, viñeta cálida sutil, banda de regla con filo, grilla
  musical jerárquica (compás > tiempo > subdivisión), bandas de
  4 compases apenas perceptibles con etiqueta en placa inset y
  rombito guarda con glow si el bloque está capturado. La onda
  sigue **blanca/hueso neutra** con halo neutro apenas y picos
  con headroom: ningún tinte de efecto.
- **Zonas como cristal de color**: gradiente vertical
  translúcido, brillo superior, sombra de asiento, borde firme,
  chip con gradiente y punto de color; la seleccionada suma glow
  propio. Fantasmas de SWELL y STUTTER ANTES con contorno y
  presencia elegante; ticks/curvas/zigzag nítidos sobre blanco.
- **Header de marca**: FACON con degradado hueso y filo cobre,
  MOTOR VOCAL CRIOLLO + GAUCHO PLUGINS ◆ HECHO EN ARGENTINA
  alineados, preset como placa central inset con flechas pegadas
  (ya no se estira a todo el ancho), BPM/COMPÁS mono en pozos
  discretos, Deshacer/Rehacer discretos.
- **Toolbar y acciones agrupadas**: separadores finos por función,
  monitor MIX/DELTA/ORIGINAL en pozo segmentado, un solo primario
  ámbar (**CAPTURAR**), Arrastrar solo FX en hueso firme destacado
  sin competir, iconos de arrastre claros, estados hover/activo
  con luz y filo. En ventana mínima el estado conserva aire.
- **Paneles inferiores**: superficie con sombra, gradiente y luz
  superior, títulos con rombito guarda y regla tenue, píldoras de
  efecto con cristal/sombra/badge con anillo, activa llena de su
  color con glow propio; divisiones/modos en el color del efecto;
  knobs con pozo mecanizado, pista de arco, ticks, tapa hueso con
  brillo cenital e indicador en color; MIX hero.
- **SALIDA**: VU de papel cálido con marco de instrumento y
  sombra interna, escala y aguja legibles; medidores
  IN/OUT/DELTA en pozo inset con ticks y glow ámbar; Guardar WAV
  discreto.
- **Identidad**: guarda pampa escalonada fina, filigrana mínima
  en esquinas, quebracho lateral con veta y filo de luz, silueta
  del gaucho casi invisible. Nada de cuero fotográfico, placas
  grandes ni adornos sin función.
- Todo vectorial/cacheado: cero costo por frame nuevo, zoom
  O(píxeles), repaint parcial como antes.

## Qué cambió en la V16

**STUTTER ANTES** (pre-stutter, como el swell pero tartamudeando):
pintás sobre la sílaba/palabra y las repeticiones suenan **antes**
de su ataque, desembocando en ella: *t-t-t-tonight*. La sílaba
original aterriza entera e intacta, sin reemplazarse; el gesto se
suma sobre lo que haya antes (silencio o frase anterior, con
ducking suave si pisa voz). Mecanismo de las referencias,
identidad FACON: ticks rojo poncho sobre la onda blanca.

- **Modos nuevos**: **ANTES** y **ANTES REV** (cada repetición al
  revés), junto a CLASICO/BUILD/PALINDROMO/AZAR/GATE. Se eligió
  modo y no interruptor: una píldora clara por gesto, sin
  combinaciones escondidas.
- **LARGO** (el knob Filtro pasa a ser repeticiones **x2..x8**,
  default **x4**; el barrido de filtro lo aporta el Build):
  cantidad explícita de repeticiones previas. **Tiempo** 1/16 de
  fábrica (1/4..1/64), **Gate** suave 0,70 con fades 2–5 ms,
  **Build** 0,55 en el preset (fade-in/nivel −6 dB→full,
  aceleración de divisiones y pitch/filtro subiendo hacia la
  sílaba), **Pan** ping-pong moderado 0,37 que converge al centro
  al desembocar, mono-seguro. Gap fijo de 15 ms entre la última
  repetición y el ataque: la consonante aterriza limpia.
- **Presets**: **Antes de la silaba** (ANTES 1/16 x4) y **Antes
  al reves** (ANTES REV 1/16 x4). Total 23 presets.
- **Visual**: fantasma rojo hacia atrás desde la sílaba con ticks
  de slice que crecen en altura/brillo y se corren arriba/abajo
  según el pan, flecha de desembocadura y etiqueta «STUTTER ANTES
  x4 >»; previsualización mientras pintás, barrido al
  crear/seleccionar/ajustar y rayado + aviso donde falta aire o
  captura previa. Lo dibujado sale de la misma función que el
  audio. Exportar/DELTA/Arrastrar incluyen el pre-roll completo y
  el nombre avisa el compás de inicio real.
- **Onda blanca**: la voz pasa de ámbar a **blanco/hueso neutro**
  (`#EAE4D9`, brillo por energía, sin tinte de efecto) para no
  confundirse con el SWELL ámbar; **PHONE** pasa a gris frío
  `#77808A`. Headroom nuevo (~86% de la altura útil), barras más
  finas con aire y centro sutil.
- **Auditoría de la primera captura real** (V15 en Ableton):
  chips con nombre siempre legibles sobre cada zona y borde más
  firme; cola/curva del swell con más presencia; un solo primario
  ámbar (**CAPTURAR**), monitor MIX/DELTA/ORIGINAL activo en hueso
  y Arrastrar solo FX en hueso firme; el preset muestra su nombre
  («Sin preset» si no hay) y Deshacer va a la izquierda de
  Rehacer; textos de toolbar/regla/bloques con más contraste y
  +1 px; VU de papel más apagado/cálido con borde y sombra,
  escala legible y medidores IN/OUT/DELTA reforzados; íconos de
  efecto más grandes y etiquetas de knob +1 px. Guarda y
  quebracho intactos. Todo en la imagen cacheada: sin costo por
  frame nuevo.
- **Compatibilidad**: estado versión 16; los modos STUTTER de la
  V15 migran solos y suenan igual (el parámetro de modo se
  remapea de 5 a 7 casillas). Códigos `Trzo`/`Trz1` y tag
  `TRAZO` intactos.

## Qué cambió en la V15

**STUTTER desarrollado** (panel expandido como DELAY/SCRATCH, sin
achicar la onda), con la investigación aplicada: clásico 1/16 con
fades de 2–5 ms y build de nivel, roll que acelera por etapas
musicales hasta el buzz 1/64 con pitch y filtro subiendo y hueco
antes del drop, gate width/tail, palíndromo y azar determinista
(Stutter Edit / Soundy / Beat Repeat como mecanismo, identidad
FACON).

- **Modos**: **CLASICO** (repite el primer slice), **BUILD**
  (acelera 1/8→1/16→1/32→1/64, nivel −6 dB→full, hueco final),
  **PALINDROMO** (ventana de slices ida y vuelta, reversa al
  volver), **AZAR** (slices pseudoaleatorios con semilla fija por
  zona: mismo gesto siempre, 25% reversas, nunca repite el
  anterior) y **GATE** (corta la frase en ritmo con huecos, sin
  repetir slice).
- **Tiempo**: 1/4, 1/8, 1/8., **1/16 (default)**, 1/16., 1/32 y
  1/64, con los ms según BPM en el título.
- **Gate** (0,65): ancho audible del slice con tail en coseno.
  **Build** (0,40): subida de nivel y, en modo BUILD, aceleración.
  **Pitch** (0 st): rampa −12..+12 semitonos a lo largo de la zona,
  varispeed con anti-alias. **Filtro** (centro neutro): izquierda
  oscurece, derecha adelgaza; el build suma barrido. **Pan**
  (0,25): rebote ping-pong entre slices, mono-seguro. **MIX** 0,85.
  Snapshot por zona, recordado por efecto; compensación de nivel
  RMS acotada: pintar STUTTER no salta de volumen (−1,0 dB medido
  de fábrica contra la frase seca).
- **Visual**: la zona muestra las **líneas de corte de slice bien
  legibles** adentro (tick por slice, altura/brillo según el build;
  en BUILD se juntan hacia el final) y la marca del ancho audible;
  en preview/playhead un punto salta de slice en slice siguiendo la
  fuente que suena. Además cada píldora de efecto muestra un badge
  con **cuántas zonas tiene pintadas**.
- **Presets**: **Stutter de coro** (clásico 1/16), **Roll al drop**
  (build 1/8, pitch +4 st) y **Tartamudo criollo** (palíndromo).
  Total 21 presets.
- **Compatibilidad**: zonas y ajustes STUTTER de la V14 y
  anteriores migran solos (mismo tiempo, mismo ancho audible,
  mismo build, clásico sin pitch/pan: suena parecido). Estado
  versión 15, códigos `Trzo`/`Trz1` y tag `TRAZO` intactos.

## Qué cambió en la V14

**SCRATCH pintable** (efecto 12, lima apagado, atajo **=**):
pintás una palabra y la posición de lectura oscila adelante y
atrás sobre ella al tempo del proyecto, como vinilo bajo la mano:
el tono sigue a la velocidad (varispeed real, interpolación
cúbica, anti-alias que baja con la velocidad y crossfade de
bordes). Mecanismo de la referencia, identidad propia: nada de
bandeja dibujada ni colores ajenos; la zona muestra el **zigzag
del recorrido** sobre la onda y en preview/playhead un punto va y
viene siguiendo la posición real de lectura.

- **Patrones**: **BABY** (ida y vuelta suave), **CHIRP** (empuja
  sonando y corta al volver), **TRANSFORMER** (cortes de
  crossfader rítmicos, 4 por ciclo) y **SCRIBBLE** (vaivén rápido
  y corto, 3 por ciclo).
- **Tiempo**: 1/32, 1/16, 1/16., 1/8 (default), 3/16, 1/4, 1/4. y
  1/2 por vaivén completo, con los ms según BPM en el título.
- **Recorrido** (default 0,45): cuánto audio barre la mano.
  **Empuje** vs **Tirón** (0,50/0,50): velocidad y fuerza de cada
  sentido; la asimetría es el carácter (empuje fuerte = golpe
  corto y filoso, tirón fuerte = vuelta dramática). **Corte**
  (0,55): filo del crossfader en chirp/transformer. **Vinilo**
  (0,12): crackle y ruido de púa sutil generado sin samples.
  **MIX** default 0,85. Snapshot por zona, recordado por efecto;
  goma, undo, preview, DELTA y Arrastrar FX lo cubren como al
  resto. Compensación de nivel RMS por zona y misma posición en
  ambos canales: mono-seguro (medido 0,00 dB de pérdida).
- **Presets**: **Scratch de coro** (CHIRP 1/8, corte filoso) y
  **Frenada scratch** (BABY 1/4, tirón fuerte, más vinilo).
- **Compatibilidad**: índice nuevo al final del enum (16),
  proyectos V13 y anteriores abren igual (estado versión 14,
  códigos `Trzo`/`Trz1` y tag `TRAZO` intactos). Grilla de 12
  píldoras 2×6 exactas, sin achicar la onda; el zoom queda en
  rueda, **+** y Fit (la tecla **=** ahora elige SCRATCH).

## Qué cambió en la V13

Calibración de niveles según auditoría de uso medida con voz
sintética (defaults a 120 BPM) + flujo + piezas de El Pampa.

- **PHONE ya no está caliente**: makeup −5,5 dB y mix default
  0,85 → 0,70. De fábrica subía la frase +6,3 dB y triplicaba el
  pico; ahora pintar PHONE deja el nivel de la frase prácticamente
  igual (medido −1,7 dB con voz de formantes, pico 0,35 contra
  0,72 antes sobre la misma voz de referencia).
- **SWELL y REVERB mono-seguros**: las tomas de salida de la FDN
  pasan de anticorrelacionadas (1 / −0,72) a correlacionadas
  (1 / 0,28), con compensación de nivel estéreo. La pérdida en
  mono baja de −12,5/−13,6 dB a **−0,4/−0,8 dB** medidos: en el
  parlante del celular la cola ya no desaparece, y en estéreo
  sigue ancha.
- **Gestos parejos**: TAPE −2,5 dB (sumaba +2,6), REVERSE y
  STUTTER makeup +2,5 dB (restaban ~3). Pintar una transición ya
  no pega un salto de volumen.
- **OCTAVA en su punto**: mix default 0,45 → 0,35 y ganancias de
  capa ×0,65; con mix al máximo el wet queda ~2–3 dB bajo el dry
  (antes lo superaba).
- **Volumen del SWELL −12/+8 dB** (antes +12: la cola tapaba la
  palabra). Los proyectos viejos migran solos: valores hasta +8
  suenan igual, lo que pasaba se recorta a +8.
- **Feedback que respira según el tempo**: delay/throw/delay 2
  recortan el feedback efectivo hasta 15% a 60 BPM (rampa suave
  60→120, sin cambio desde 120). En balada la cola ya no pisa la
  frase siguiente.
- **Tooltips de una línea** en píldoras, botones, perillas y la
  onda, mismo tono que la ayuda contextual: se descubre sin
  README el clic derecho = goma, doble clic en la onda = preview
  y doble clic en perilla = reset.
- **Atajos**: **1–9, 0, −** eligen los 11 efectos en orden de
  grilla (antes 0 y − eran zoom; el zoom sigue en rueda, + y
  Fit), **C** arma/desarma CAPTURAR, **P** preview play/stop.
  Siguen E/B goma/pincel, D/O/M monitor y Ctrl+Z. El espacio no
  se captura.
- **Presets nuevos**: **Frenada de coro** (TAPE) y **Entrada al
  reves** (REVERSE), los dos gestos de transición que no tenían
  punto de partida.
- **Aviso «SWELL sin aire» también durante play**, no solo parado
  (la cola rayada de la V12 ya lo mostraba).
- **Piezas de El Pampa** (`PampaUI.h`, solo lo compatible con la
  piel Gauchesco Minimalista y el color por efecto): perillas con
  **borde estriado sutil + ticks alrededor + tapa metal/plata
  vieja con anillos concéntricos tenues** e indicador en el color
  del efecto activo (tamaños 52/68 px intactos); **guarda pampa
  de rombo escalonado** refinando la franja existente, fina y a
  baja opacidad; **esquinas de platería mínimas** (solo filigrana
  en espiral, línea fina plata a opacidad 0,10–0,15, en display y
  paneles, sin placas metálicas); **mini VU de papel** en SALIDA
  junto a IN/OUT/DELTA, con aguja y balística suave (0 VU =
  −18 dBFS), sin achicar la onda. Descartado de El Pampa: cuero
  con grano, placas de esquina grandes, header de metal, palanca
  hexagonal (la píldora con texto de Loop ya se lee mejor),
  lienzo fijo y la marca «Gaucho Audio» (sigue **GAUCHO
  PLUGINS**, textos ASCII).
- **Compatibilidad**: proyectos V12 y anteriores abren igual
  (estado versión 13, códigos `Trzo`/`Trz1` y tag `TRAZO`
  intactos). Ojo intencional: las compensaciones cambian cómo
  suenan zonas viejas PHONE/TAPE/REVERSE/STUTTER/OCTAVA (más
  parejas); los snapshots guardados no se reescriben, salvo el
  recorte de volumen swell mayor a +8.

## Qué cambió en la V12

- **El SWELL se ve crecer**: al pintar, seleccionar o ajustar
  una zona SWELL, el display muestra su cola completa
  extendiéndose hacia atrás desde la frase: región fantasma
  ámbar translúcida con gradiente (casi invisible al nacer,
  brillante al desembocar) y la curva de crecimiento dibujada
  sobre la onda según la curva elegida (Suave/Lineal/Dramática)
  y el volumen. Marcadores de inicio, pico, gap y ataque, con
  etiqueta «SWELL 1 compas» y flecha hacia la frase.
- **Barrido al crear/ajustar**: una pasada luminosa de ~800 ms
  recorre la cola desde atrás hacia la palabra mostrando cómo
  crece; mientras pintás, la cola ya se previsualiza antes de
  soltar el mouse, y al girar los knobs se actualiza en vivo.
  Durante preview/playhead, un punto luminoso sigue la
  envolvente real sobre la curva.
- **Coincide con el audio**: inicio = ataque − gap − largo en
  compases al BPM (`trazo::swellVisual`), envolvente idéntica a
  la del DSP (`trazo::swellEnvelopeAt`). Si falta aire antes de
  la palabra, ese tramo va rayado y tenue. Todas las zonas
  SWELL muestran su cola tenue siempre; la seleccionada,
  brillante con curva y marcadores.

## Qué cambió en la V11

- **Color por efecto, claro a la vista**: cada efecto tiene su
  color joya apagado dentro del sistema carbón/ámbar/hueso —
  SWELL ámbar `#E5A96D`, THROW cobre `#D97B4F`, DELAY verde
  salvia `#7BA05B`, DELAY 2 turquesa `#2EA8A4`, REVERB violeta
  `#9B7EB8`, REVERSE azul acero `#5B7DB1`, STUTTER rojo poncho
  `#C4554D`, TAPE ocre `#C9A227`, DOUBLER rosa viejo `#C47A8A`,
  OCTAVA celeste grisáceo `#93A8CC`, PHONE gris cálido `#B8AA96`.
  Se aplica en la píldora (activa llena de su color, inactiva con
  tinte/borde/ícono de su color), en la zona pintada (relleno
  translúcido + borde + chip de su color, legible incluso
  solapada con otra) y en el acento del panel de parámetros
  (arcos de perilla, título y píldoras de tiempo/modo/filtro).
  La onda base sigue ámbar. Tokens `gaucho::fx*` +
  `gaucho::effectColour()` en `Source/GauchoLookAndFeel.h`.
- **DELAY 2, otro delay extra creativo**: pincel independiente
  con el motor completo del DELAY (12 tiempos en píldoras,
  low/high-cut en el loop, feedback 0–90%, mono/estéreo/
  ping-pong, ducking, ancho, presets de filtro), ajustes
  recordados y zonas propios. Pintás DELAY 3/16 cálido y
  DELAY 2 1/4 oscuro sobre la misma frase y suenan los dos.
  Default distinto para estrenarlo como otra capa: 1/4
  ping-pong oscuro (350 Hz / 2,2 kHz) con ducking. Ícono de
  doble eco y color turquesa propio. Grilla de 11 píldoras
  (2 columnas × 6 filas, PHONE a ancho completo) sin achicar
  la onda. Preset nuevo **Doble eco criollo**: ajusta DELAY
  (3/16 cálido) y DELAY 2 (1/4 oscuro) al mismo tiempo.
- **Compatibilidad**: DELAY 2 es el índice 15 del enum (los
  viejos no se mueven); proyectos V10 y anteriores abren igual
  y DELAY 2 arranca en su default. Estado versión 11, códigos
  `Trzo`/`Trz1` y tag `TRAZO` intactos. Memoria Melodyne,
  preview, goma derecha, swell y rendimiento sin cambios.

## Qué cambió en la V10

Solo piel: **«Gauchesco Minimalista»**, el sistema de diseño de
Alejo aplicado con su paleta y proporciones exactas. DSP, memoria
Melodyne, delay, preview, goma con clic derecho, swell y
persistencia quedan intactos.

- **Tokens literales del CSS** en `Source/GauchoLookAndFeel.h`:
  cada variable es un `juce::Colour` dentro del
  `gaucho::CustomLookAndFeel` (ver tabla abajo).
- **Proporciones del CSS**: laterales de quebracho de 14px con
  sombra interna y vetas vectoriales casi invisibles, header de
  48px + barra de presets de 36px, display con radio 4, grilla
  12.5%×25% y radial cálido `#241F1A → #141311`, medidores
  verticales de 6px, perillas de 52px con anillo ámbar de 2px y
  tapa hueso de 34px, perilla hero MIX de 68px con glow, footer
  de 28px. Tipografía Inter (fallback Helvetica/Arial) y lecturas
  en JetBrains Mono (fallback Consolas/Courier), con
  letter-spacing en títulos y etiquetas.
- **Detalles gauchescos vectoriales** (`juce::Path`, sin
  imágenes): guarda pampa en línea fina de 1px en los bordes del
  display y bajo la barra de presets, y silueta del gaucho
  (sombrero, poncho, facón al cinto) en línea de 1px con
  opacidad 0.14 en una esquina del display, bajo la onda. Todo
  en la imagen cacheada: cero costo por frame.
- **Fuera el skeuomorfismo de la V9**: sin cuero, sin plata
  mecanizada, sin bordó ni dorado de juguete. La profundidad
  viene de gradientes sutiles, bordes finos de 1px y el glow
  ámbar. (En la V11 cada efecto sumó su color propio sobre
  esta piel; ver arriba.)

### Tokens (CSS → juce::Colour)

| CSS | Valor | Token |
|---|---|---|
| `--bg-chassis` | `#1D1C1A` | `gaucho::bgChassis` |
| `--bg-header` | `#252320` | `gaucho::bgHeader` |
| `--bg-display` | `#141311` | `gaucho::bgDisplay` |
| `--bg-knob-well` | `#121110` | `gaucho::bgKnobWell` |
| `.preset-bar` | `#1F1E1C` | `gaucho::presetBar` |
| `.footer` | `#171614` | `gaucho::footer` |
| borde ventana | `#33302C` | `gaucho::windowEdge` |
| radial display | `#241F1A` | `gaucho::displayGlow` |
| `--wood-light/mid/dark` | `#6B3A1E/#4A2511/#2B1408` | `gaucho::woodLight/Mid/Dark` |
| `--accent-amber` | `#E5A96D` | `gaucho::accentAmber` |
| `--accent-amber-hot` | `#F5CFA0` | `gaucho::accentAmberHot` |
| `--accent-glow` | `rgba(229,169,109,0.35)` | `gaucho::accentGlow` |
| medidor bajo | `#9C5A25` | `gaucho::meterLow` |
| `--text-primary` | `#EAE4D9` | `gaucho::textPrimary` |
| `--text-secondary` | `#8E877D` | `gaucho::textSecondary` |
| `--border-subtle` | `rgba(234,228,217,0.08)` | `gaucho::borderSubtle` |
| `--grid-line` | `rgba(234,228,217,0.06)` | `gaucho::gridLine` |
| `--knob-cap/shadow` | `#DDD6C9/#A69F92` | `gaucho::knobCap/knobCapShadow` |
| `--knob-indicator` | `#252320` | `gaucho::knobIndicator` |

## Qué cambió en la V9

- **Memoria de timeline tipo Melodyne**: con **CAPTURAR** armado,
  cada sección que suena queda guardada en su compás exacto y nada
  se olvida al grabar otra. Grabás el verso 9-16, después el coro
  33-48, y el verso sigue ahí. Repasar un tramo lo actualiza solo
  a él (punch-in con crossfade anti-click); el loop completa su
  sección sin borrar. Pintar ya no desarma la captura.
- **La memoria sobrevive al proyecto**: al guardar, los tramos
  capturados van dentro del estado del plugin (sparse, 16-bit,
  comprimido con GZIP; ~10 MB/min sin comprimir, bastante menos
  comprimido en voz, tope 48 MB con aviso si se excede). Al
  reabrir, onda, cobertura y efectos están sin recapturar. La
  carga es en hilo de fondo. Proyectos V8 y anteriores abren
  igual: zonas quedan y la primera pasada llena la memoria.
- **Mapa de cobertura**: rombito guarda lleno dorado en los
  bloques de 4 compases capturados, hueco tenue en los que
  faltan; lo no grabado se ve apagado y el estado dice
  «Memoria: 9-16 y 33-48 capturados».
- **Controles**: CAPTURAR arma/desarma la memoria, **Olvidar**
  borra solo el bloque de 4 compases del playhead, **Nueva toma**
  limpia memoria y zonas. Cargar audio llena su compás sin
  borrar el resto. Capacidad total 5 minutos de timeline.
- **Nombre y origen**: FACON sin acento en interfaz, presets,
  archivos exportados y este README; **HECHO EN ARGENTINA** en el
  header (con rombito guarda) y grabado al pie. Todos los textos
  de la interfaz van sin acentos para que nada se vea corrupto
  en Windows/Ableton.
- **Más premium**: paneles con gradiente de cuero y luz de borde,
  knobs plata mecanizados con marcas, arco dorado con punto
  luminoso y tapa central con rombito, botones con luz superior,
  píldora activa con filo dorado, guarda pampas más fina y onda
  con brillo controlado. Mismo layout, mismo rendimiento.

## Qué cambió en la V8

- **DELAY/THROW desarrollados**: 12 tiempos musicales en píldoras
  (1/32, 1/16, 1/16., 1/8T, 1/8, **3/16**, 1/4T, 1/4, 3/8, 1/2,
  1/2., 1 compás) con los ms según BPM en el título, **filtro en
  el loop** (Low-cut 20 Hz–1 kHz y High-cut 1–18 kHz: cada
  repetición se filtra más, como cinta), presets rápidos
  Abierto/Cálido/Teléfono/Oscuro, Feedback 0–90% sin
  autooscilación, modo Mono/Estéreo/Ping-pong, Ducking y Ancho.
  Cola completa hasta 1 compás con feedback alto en export/delta.
- **SWELL más presente y configurable**: default ~3 dB más arriba
  (de ~−8 a ~−5 dB bajo la palabra), **Volumen −12 a +12 dB** (V13: −12 a +8),
  **Largo en compases** (1/4 · 1/2 · 3/4 · 1 · 1½ · 2, con
  segundos según BPM), Brillo, Gap y **Curva**
  Suave/Lineal/Dramática. Si la palabra está muy al inicio avisa
  «falta aire antes de la palabra»; el pre-roll igual va completo
  en el export/delta.
- **Escuchar desde acá (preview interno)**: clic izquierdo en la
  regla de compases o doble clic en la onda reproduce la
  captura/render desde ese punto, con MIX/DELTA/ORIGINAL y
  playhead crema. Botón **Escuchar/Parar** y **Loop 4 compases**
  para repetir el bloque (9–12, 13–16...). No mueve el playhead
  de Ableton (un VST3 no puede: la API es de solo lectura); si el
  DAW arranca, el preview se detiene y nunca se suma. La tecla
  espacio no se captura, para no robársela a Ableton. Ruta futura
  real para mover el playhead de Live: companion Max for Live o
  Remote Script vía OSC (`current_song_time` / `start_playing` de
  la Live API), fuera de la V8.
- **Izquierdo pinta, derecho despinta**: clic derecho y arrastrar
  es la goma principal, sin cambiar de herramienta ni menú
  contextual; clic derecho simple borra ese tramo. El toggle
  Pincel/Goma y la tecla E quedan como alternativa. Ctrl+Z
  deshace el trazo completo.
- **Compatibilidad**: las zonas DELAY/THROW/SWELL viejas cargan
  con valores equivalentes (mismo tiempo, feedback, filtro y
  nivel que tenían).

## Qué cambió en la V7 (solo visual)

Rediseño desde las referencias de Alejo, sin tocar DSP ni
rendimiento: layout FACON/Voxgaucho (header con logo grande,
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
  de Ableton con TRAZO abren FACON con zonas y ajustes. Solo hay
  que borrar el `TRAZO.vst3` viejo para no verlo duplicado.

Rendimiento y estabilidad de la V5 intactos: pirámide de picos,
onda en imagen cacheada, timer liviano, crossfades al publicar
renders, hilos seguros. El SWELL no se tocó.

## Cómo se usa

- **Cargar la voz**: arrastrá un WAV/AIFF/FLAC/MP3 sobre la ventana
  (o **Cargar audio**); queda ubicado en el compás actual y se
  alinea con −/+ compás/tiempo. O dale play y FACON captura la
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
  pan, Shift+rueda pan. Snap off/compás/tiempo/1/16 con el botón
  Snap. **Atajos V14**: 1–9/0/−/= eligen efecto, **C** CAPTURAR,
  **P** preview; tooltips en todo al pasar el mouse.
- **Goma**: **clic derecho y arrastrar** despinta solo lo que toca
  y parte zonas, sin cambiar de herramienta; clic derecho simple
  borra ese tramo. Botón Goma y tecla **E** como alternativa.
  Ctrl+Z deshace el trazo completo, **B** pincel, Supr borra la
  zona seleccionada.
- **Escuchar desde acá**: clic en la regla o doble clic en la onda
  = preview interno desde ese punto (playhead crema), con
  **Loop 4 compases** opcional. Con el DAW sonando manda el DAW.
- **Escuchar en la pista**: play desde el mismo compás y suena con
  efecto puesto. **DELTA** (D) = solo lo agregado, **ORIGINAL** (O) =
  A/B seco, **MIX** (M) = resultado. Fuera de la zona capturada
  suena original (en DELTA, silencio: ahí no se agrega nada).
- **Arrastrar a la playlist**: agarrá **Arrastrar FX** y soltalo
  en una pista en el compás que indica el botón; queda una pista
  de solo efectos alineada en tiempo. **Arrastrar clip completo**
  hace lo mismo con voz + efectos. **Guardar WAV** (24 bits) sigue
  como opción discreta.

Sin zonas, FACON deja pasar el audio intacto, sin latencia agregada.

## Los 12 efectos (MIX + parámetros; DELAY/THROW/SWELL/SCRATCH/STUTTER expandidos)

| Efecto | Parámetros | Qué hace |
|---|---|---|
| SWELL | Largo (compases), Volumen, Brillo, Gap, Curva | Reverb invertida que crece antes del ataque, ~−5 dB bajo la palabra |
| THROW | Tiempo, Feedback, Low/High-cut, Modo, Ducking, Ancho | Eco que sale de la frase y se agacha bajo la voz |
| DELAY | Tiempo, Feedback, Low/High-cut, Modo, Ducking, Ancho | Delay filtrable en el loop, cada repetición más oscura |
| DELAY 2 | Tiempo, Feedback, Low/High-cut, Modo, Ducking, Ancho | Segunda capa de eco independiente, para doble delay creativo |
| REVERB | Tamaño, Tono, Predelay | FDN plate→hall modulada, retorno filtrado |
| REVERSE | Largo, Tono, Trémolo | Frase invertida + reverb, trémolo al tempo |
| STUTTER | Tiempo, Modo, Gate, Build, Pitch, Filtro, Pan | Slices al tempo: clásico, build que acelera, palíndromo, azar, gate |
| TAPE | Frenada, Wow, Saturación | Tape-stop con wow/flutter |
| DOUBLER | Ancho, Detune, Modulación | Doble voz modulada, abre el estéreo |
| OCTAVA | Octava (−12/+12/ambas), Tono, Ancho | Capa paralela de peso o aire |
| PHONE | Suciedad, Resonancia, Ancho banda | Teléfono con saturación paralela |
| SCRATCH | Tiempo, Patrón, Recorrido, Empuje, Tirón, Corte, Vinilo | Varispeed pintable al tempo: baby, chirp, transformer, scribble |

Presets: Entrada de cristal, Entrada profunda, Respiro corto, Throw
de coro (3/16 cálido), Doble eco criollo (DELAY 3/16 + DELAY 2
1/4 al mismo tiempo), Eco que florece, Eco de pulpería (1/4 oscuro
con ducking), Rebote criollo (1/8 ping-pong brillante), Reverb que
florece, Sombra, Peso, Brillo, Teléfono roto, Stutter de coro, Roll al drop y Tartamudo criollo (STUTTER),
Doble de coro, Frenada de coro (TAPE), Entrada al reves (REVERSE),
Scratch de coro y Frenada scratch (SCRATCH).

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
   la prueba automática de los 12 efectos, divisiones y filtro del
   delay, volumen/largo del swell, delta y bloques de 4 compases.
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

- `Source/TrazoDSP.h` — motor de los 12 efectos sin dependencias:
  FDN, ecos con ducking, swell, octava, presets, goma, delta
  exacto, bloques de 4 compases y marca/nombre en un solo lugar
  (`kBrandName` / `kProductName`).
- `Source/PluginProcessor.*` — captura/carga, render en fondo con
  debounce y cancelación, reproducción en el lugar con crossfade,
  monitor MIX/DELTA/ORIGINAL, preview interno, persistencia
  compatible V1–V10 (memoria incluida desde V9).
  El hilo de audio nunca bloquea ni libera memoria.
- `Source/PluginEditor.*` — interfaz V11 «Gauchesco
  Minimalista»: quebracho, ámbar y hueso, guarda y silueta
  vectoriales, onda con secciones de 4 compases, píldoras con
  ícono, 3 paneles, ayuda contextual y arrastre.
- `Source/GauchoLookAndFeel.h` — tokens del CSS como
  `juce::Colour`, tipografías, guarda/silueta en `juce::Path` y
  el `CustomLookAndFeel` (perillas 52/68px, botones, combo).
- `Tests/dsp_test.cpp` — prueba automática (también corre en CI).
- `CMakeLists.txt` — JUCE 8.0.12, VST3 + Standalone, versión 0.17.0,
  producto FACON, compañía GAUCHO PLUGINS.

Nombre, códigos (`Trzo`/`Trz1`) e identidad son propios. Si algún
día se vende: licencia JUCE y acuerdo VST3 de Steinberg. Pro Tools
(AAX) fuera de alcance a propósito.


## V22 visual obsidiana

Actualizacion puramente visual sobre V21: chasis #121214 con textura procedural, pads de efectos retroiluminados con paleta calibrada, perillas carbon con volumen, zonas luminosas con manija superior, VU lampara vintage con vidrio, medidores LED segmentados, controles segmentados y tildes UTF-8. DSP, captura, memoria, persistencia y drag & drop intactos.
