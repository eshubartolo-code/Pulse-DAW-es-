```
# Pulse (nombre de código PocketDAW)

<img src="resources/icon/pulse-512.png" width="96" alt="Icono de Pulse">

by Semanti Labs. El nombre que se ve en pantalla es Pulse, y los nombres del repositorio, paquetes y carpetas de datos siguen usando PocketDAW tal cual.

Una DAW que apunta a un entorno de composición al nivel de una DAW de PC en Android (aarch64).
Arriba tiene pistas, abajo editor·mezclador·teclado, y soporta táctil y teclado·ratón al mismo nivel.

- Motor: [Tracktion Engine](https://github.com/Tracktion/tracktion_engine) (motor de Waveform DAW)
- UI·Plataforma: JUCE 9, C++20
- Fuentes: Google Sans Flex, Pretendard (coreano) (ambas SIL OFL 1.1)
- Licencia: GPL-3.0-or-later (ver "Licencia" abajo)

## Composición de pantalla

```

┌ Barra de control: Proyecto · Deshacer | Al inicio · Detener · Reproducir · LCD(posición·tempo) · Bucle · Metrónomo | Configuración ┐
│ [Navegador/Inspector] │ Área de Tracks: barra de menú(+ · Trim/Split · Select/Copy · Snap) + pistas       │
│                     ├─ Manija: arrastrar para altura, toque = maximizar, bajar hasta el final = cerrar ─────────────────┤
│                     │ Área inferior: Editor · Plugin · Mezclador · Teclado (uno de ellos)                        │
└ Barra de vista: Navegador · Inspector | Editor · Plugin · Mezclador · Teclado (doble toque = cerrar todo, arrastrar hacia arriba = teclado) ┘

```

Apariencia: fondo gris oscuro, regiones de color por pista (cabecera + líneas de notas oscuras),
ciclo amarillo, línea de reproducción blanca, mute azul·solo amarillo, notas del piano roll que cambian de color según intensidad (violeta→verde→amarillo→rojo),
botones encendidos en gris claro. Fuente Pretendard.

La pantalla básica es **Material 3** (el mismo lenguaje de diseño que las apps básicas de Google), y en Android 12+ sigue el color del fondo de pantalla (Material You).


## Funciones incluidas (v0.13)

- **Área de Tracks**: añadir·eliminar·renombrar·color de pistas de instrumento, mute·solo·volumen, crear·mover clips (también a otra pista)·longitud·duplicar·eliminar
  - Modo de edición **Trim**(por defecto)·**Split**(cortar donde se pulsa), botón auxiliar **Select**(elegir varios)·**Copy**(arrastrar para copiar)
  - Botón auxiliar: toque = encender/apagar, mantener pulsado y editar con otro dedo = activo solo mientras tanto
  - Snap(automático·compás·tiempo·1/8·1/16), toque en la regla = mover, arrastrar = región de bucle, **doble toque = reproducir/detener ahí**
- **Piano roll** (editor): modo **Trim·Pencil·Brush·Velocity**, botón auxiliar Select·Copy, Snap(1/4~1/32, tresillos), Q(cuantizar)
  - Trim: mover notas·longitud (extremo inicial·final), pulsación larga para escuchar, tocar de nuevo una nota seleccionada = menú contextual
  - Pencil: toque = añadir (arrastrar = longitud), toque en nota = eliminar / Brush: frotar para pintar, pulsación larga = eliminar / Velocity: arrastrar arriba/abajo
  - Ratón: arrastrar en vacío = selección rectangular, doble clic·Ctrl+clic = añadir, clic derecho = menú, Shift = Select, Alt = Copy
  - Al abrir un clip se ajusta automáticamente al tamaño del clip, con su propia regla·bucle·posición de reproducción
- **Área de plugins**: instrumentos y efectos de la pista como mosaicos (encender/apagar, perillas principales, reordenar, quitar, preajustes)
  - Tocar el nombre del mosaico o pulsar 'Pantalla'·'Editar' hace que la **pantalla del plugin** aparezca **dentro del área inferior**.
    Arriba la pista·reproducción siguen funcionando, y en la cabecera hay volver · preajuste(◀ ▶) · encender/apagar · pantalla propia↔parámetros · ver en grande
  - Los que permiten cambiar tamaño (VitaRM·OB-Xf) se redibujan a ese tamaño, los que no (Dexed) se escalan manteniendo proporción
- **Táctil·velocidad**: cuando la posición de reproducción se mueve solo se redibuja esa línea, los medidores·cabeceras·tiras solo se dibujan cuando cambian.
  Android dibuja la pantalla de la app con GPU(OpenGL) (se puede desactivar en Configuración ⚙). Solo mientras está visible una pantalla de plugin dibujada con OpenGL (VitaRM) se vuelve a software
  (para que no se superpongan dos pantallas OpenGL). Deslizar la cabecera de pista arriba/abajo hace scroll,
  doble toque en vacío del piano roll = añadir nota, los deslizadores no saltan aunque el dedo los roce, el botón de reproducción responde al instante
- **Navegador**: instrumentos (5 preajustes de 4OSC + sinks de código abierto, toque = a la pista actual / + = nueva pista) · efectos 35(por categoría)
- **Descargar plugins**: .vst3 · VST2 .dll · LV2 · .zip, y también **instaladores(.exe · .msi)**. El instalador detecta el tipo (Inno·NSIS·MSI·
  InstallShield·WiX) y si puede lo descomprime, si no lo instala sin ventana dentro del runtime Wine y busca los plugins nuevos para abrirlos ahí mismo.
- **Puente PC**: los plugins que no pueden correr en el móvil, como iLok·Native Access·Waves, corren en el PC. Se enciende PocketDAWBridge en el PC y
  en el móvil se busca → código de 6 dígitos → al conectar, los plugins del PC entran al navegador, y por la misma Wi-Fi se envían teclas·perillas y se recibe sonido.
- **Muestras**: pestaña de muestras del navegador. Se importan archivos del dispositivo·packs zip a `Samples/` de la app, y se leen categoría·BPM·tonalidad del nombre para
  buscar·clasificar. Toque = preescuchar (si el ajuste a tempo está activo, se estira al tempo de la canción), + = poner en la posición del cabezal (los bucles se ajustan automáticamente al tempo)
- **Puente VST3**: se lanza el plugin en un proceso separado (PocketDAWBridge) y se intercambia audio por memoria compartida.
  Al escanear una carpeta desde el navegador, los VST3 encontrados se pueden poner como pista·instrumento·efecto, y funcionan parámetros·programas·guardar estado·
  ventana propia del plugin. Si el plugin muere la DAW sigue viva y solo esa pista queda en silencio. Ver "Puente de plugins" abajo
- **Sinks de código abierto integrados** (compilados dentro de la app sin construir VST3 aparte, corren directamente en arm64, con su propia pantalla)
  - **Dexed** (sinte FM DX7, GPLv3) — 32 preajustes, los 184 parámetros conectados al motor
  - **OB-Xf** (sintetizador virtual analógico estilo OB-X, Surge Synth Team, GPLv3) — 621 parches de fábrica en menú por carpetas
  - **VitaRM** (sinte de wavetable espectral hecho con el código de Vital, GPLv3) — pantalla OpenGL tal cual, 6 preajustes básicos de PocketDAW +
    preajustes `.vital` de la carpeta de datos de VitaRM. Los preajustes de fábrica de Vital gratis no se incluyen porque no se pueden redistribuir.
    En Android, las ventanas de abrir·guardar archivo dentro de la pantalla de VitaRM todavía no funcionan (porque no hay ventana modal)
  - **mda** (Paul Kellett, port JUCE de M.I. Hollemans, MIT) — EPiano(rodas), Piano, JX10(analógico poli), DX10(FM).
    Ligeros y traen preajustes (8·8·52·32).
- **Pulse Sounds** (instrumento integrado): piano · piano eléctrico · órgano · bajo · guitarra · cuerdas · metales · maderas · mallets · instrumentos del mundo · sinte 98 tipos. 27 colecciones de instrumentos grabadas y
  motores de órgano de ruedas y sinte hechos a mano. Solo las perillas necesarias para cada sonido, y la técnica (staccato · pizzicato …) se elige por nota. Fuentes y cómo reconstruir en [docs/SOUNDS.md](docs/SOUNDS.md)
- **Pulse Drums** (instrumento integrado): tres kits de batería grabados (estudio · vintage · jazz) y cuatro kits electrónicos (808 · trap · house · lofi), con 27 instrumentos de percusión que usan todos los kits.
  Capas de intensidad · golpeo alterno · corte de hi-hat · micrófono de sala('reverb de sala'). Los sonidos son grabaciones CC0 · CC BY retocadas y sintetizadas directamente
  (`docs/SOUNDS.md`, `tools/sounds/`), incluidas en la app (unos 18MB). En pistas de batería el piano roll · paso · pad muestran nombres de batería
- **Guía** (`src/ui/Guide.cpp`): al elegirla en la pantalla inicial o en configuración, señala los botones reales de la pantalla paso a paso. Si el usuario lo hace avanza solo, y también hay 'hazlo por mí'
- **Pulse Orchestra** (instrumento integrado, sfizz BSD-2): interpreta cuerdas·maderas·metales con bibliotecas SFZ de orquesta como VSCO 2 CE(CC0)·Virtual Playing Orchestra.
  Las bibliotecas no vienen en la app, se descargan desde la pantalla del instrumento (VSCO, GitHub) o se importa un zip (VPO·otros SFZ).
  Los archivos SFZ por técnica se agrupan en un instrumento y **la técnica se elige por nota**: en el piano roll se selecciona la nota y se usa
  el botón **Técnica** de la barra de menú o el menú de nota → técnica. Las notas nuevas y la interpretación en el teclado usan la técnica seleccionada, y dentro de la nota se ve el nombre corto (Stac·Pizz).
  Los avisos de licencia están en 'Avisos' de la pantalla del instrumento y en `docs/INSTRUMENT_NOTICES.md`
- **Separador de stems** (mantener pulsada una región de audio → Separador de stems): separa una canción en voz · batería · bajo · resto y la pone en pistas nuevas debajo de la pista original
  (la configuración de la región igual que la original, la región original silenciada, un solo deshacer). Corre el modelo de IA Spleeter 4stems(MIT, Deezer) solo en el dispositivo,
  escrito directamente en C++ (sin librería de inferencia). El modelo (unos 80MB) no viene en el repositorio, el CI lo descarga con `tools/fetch_stem_model.sh` y lo mete en los assets del APK.
  A diferencia de Spleeter, separa también por encima de 11kHz y si se suman las cuatro sale el sonido original
- **Grabación MIDI** (botón de grabación · R): graba lo que se toca con el teclado en pantalla·teclado MIDI externo en la pista seleccionada. Durante la grabación crece una región roja y
  se ven las notas, y al parar se convierte en clip por compases. Si se activa el bucle se apilan en el mismo tramo cada vuelta (overdub). Un solo deshacer
- **Importar** (pista + → archivo, 'Empezar con archivo' de la pantalla inicial, ventana de proyecto): lo que sea de una vez, y varios también. Audio(WAV·AIFF·FLAC·OGG·MP3),
  grabaciones de voz del móvil·sonido de vídeo(M4A·AAC·MP4·AMR…, se decodifica con el códec del móvil), MIDI(pistas de instrumento por pista·canal, tempo también si el proyecto está vacío),
  canciones de otras DAW(DAWproject) y LMMS. El audio se guarda como WAV en la carpeta `<nombre>_Audio` del proyecto y se coloca en una pista nueva como región con forma de onda
- **Intercambio con otras DAW (DAWproject)**: orden de pistas·carpetas(grupos)·color·volumen·pan·mute, cambios de tempo·compás y marcadores, automatización de volumen·pan, repeticiones y regiones dentro de regiones,
  audio estirado al compás (dividido en cada punto de ajuste)·fundidos, todo se lee y se escribe. Las pistas hechas con Vital·Dexed·OB-Xf se transfieren con el sonido guardado en el mismo sinte dentro de la app,
  y los instrumentos que no existen se sustituyen por sonidos nativos similares y se avisa qué se cambió (`src/engine/DawProject.*`, `DawProjectImport.cpp`)
- **Exportar**: canción completa·tramo de bucle·por pista en WAV·M4A·FLAC·OGG·AIFF, un clip o la canción en MIDI, para otras DAW(DAWproject·Reaper).
  Se hace en segundo plano (tarjeta de progreso, cancelar), en Android 10+ se guarda en la carpeta de música y luego se comparte directamente por mensajería, etc.
- **Añadir pista** (+): grabación·batería·archivo·banda en bloques grandes y sonidos por categoría. Los sonidos usados recientemente aparecen primero. 'Banda → todo de una vez' mete baterista·bajista·teclista junto con acordes
- **Dispositivo de audio**: elige el búfer solo a tiempo y detecta al instante lo que se conecta y desconecta ([docs/AUDIO.md](docs/AUDIO.md))
- **Novedades**: al cambiar a una nueva versión y encender por primera vez lo recomienda una vez, y se puede ver en cualquier momento en Configuración → Información. Muestra `docs/RELEASE_NOTES.md` tal cual
- **Tempo**: en el LCD se arrastra el tempo izquierda/derecha, o se toca para escribir (decimales también), se sube y baja de uno en uno, se hace mitad·doble, y se mide golpeando al compás (`src/ui/TempoPad.h`).
  En canciones con cambios de tempo a mitad cambia el que toca en la posición de reproducción
- **Sincronizar con otros dispositivos**: con Ableton Link se sincronizan tempo·compás·reproducción con Logic·Live·otras apps en la misma Wi-Fi (menú de compás o Configuración → Reproducción).
  El inicio se deja en el bloque de audio del siguiente compás, y durante la reproducción se compara con lo que suena de verdad y se mantiene dentro del 0.4% (`src/engine/LinkSync.h`)
- **Edición**: copiar·cortar·pegar clips (Ctrl+C/X/V, en la posición de reproducción), renombrar clip, duplicar pista·subir/bajar
- **Inspector**: nombre·color·volumen·pan de pista, información de clip·mover notas(±1, ±12)·ajustar longitud, en clips de audio ganancia(±1, ±6 dB)
- **Proporciones de pantalla**: se verifican con pruebas automáticas móvil(20:9·móvil estrecho·móvil plegable exterior), interior de plegable, tablet 4:3·3:2·16:10, pantalla dividida, ventana pequeña, 16:9, 21:9.
  En pantallas bajas y anchas como móvil apaisado, la barra de vista pasa a un raíl vertical a la izquierda para ganar espacio vertical
- **Mezclador**: fader·pan·mute·solo·medidor de nivel por pista + máster / **Teclado**: teclado en pantalla (multitáctil)
- **Efectos integrados 53** (todos compilados dentro de la app, sin emulación en arm64)
  - Tracktion: EQ, Low/High Pass, Compressor, Reverb, Delay, Chorus, Phaser, Pitch Shift
  - Airwindows(MIT): EQ, Highpass 2, Air, Bass Kit, Pressure 4, ButterComp 2, VariMu, DeEss, PocketVerbs,
    Nonlinear Space, Tape Delay, StarChild, Chorus Ensemble, Tremolo, Vibrato, Wider, Density, Purest Drive,
    Drive, Mojo, Spiral 2, DeRez 2, ToTape 5, IronOxide 5, Console 5 Channel/Buss, Focus
  - mda(MIT): Ambience, Delay, Detune, RingMod, Stereo, Image, Dynamics, Limiter, Overdrive, Bandisto, Degrade,
    RezFilter, SubSynth, Dither
  - Dragonfly(GPLv3): Hall, Room, Plate, Early Reflections reverb (preajustes originales 25·25·8·8)
  - Pulse Tune: corrección de tono (Retuner de x42 Fat1 / zita-AT1, GPLv2+) · clave·escala
  - NAM Amp(MIT, Neural Amp Modeler): capturas de amplificador de guitarra·bajo(.nam) y IR de gabinete(.wav), nativo arm64·latencia 0
- Orientación de pantalla: Android solo apaisado (ambos apaisados, `userLandscape`). Lo básico es sujetar el dispositivo con una mano (barra del pulgar) y trabajar con la otra.
  La pantalla interior del plegable (unos 20:18) y la exterior (unos 21:9 apaisado) también están en las pantallas de prueba.
- En la barra superior el nombre del proyecto (al pulsar, pantalla de proyecto). Si no hay sitio, aparece como texto bajo el LCD.
- Splice en el navegador de muestras: en la pestaña de muestras se cambia a 'Mis muestras | Splice' y al conectar la cuenta Splice (el login es en el navegador) se busca pulsando el nombre del instrumento o escribiendo en coreano.
  Se filtra por tempo y tonalidad de la canción, se buscan sonidos que encajen con el elegido o con toda la canción, y pulsando se descarga y se pone directo (conexión oficial de Splice, cada sonido nuevo gasta un crédito).
  El sitio de Splice no se muestra dentro de la app: se abre en el navegador del dispositivo desde '⋯', y las muestras·packs descargados ahí se traen con 'Importar' del mismo menú. Todo se junta en Samples/Splice
  y se usa directo con la fila 'muestras recibidas' y 'Poner' del aviso. Con 'Ventana pequeña' se elige en una ventanita sobre la línea de tiempo.
  Los sonidos compartidos a Pulse desde la app de Splice o la app de archivos también entran aquí.
- **Preajustes**: guardar·cargar el sonido actual como preajuste en cualquier plugin, importar desde archivo(.vital·.syx·.fxp·.fxb·.vstpreset),
  exportar. Se juntan en la carpeta propia de la app `Presets/<plugin>`
- **Proyecto**: autoguardado(cada 15 segundos·al pasar la app a segundo plano·al salir), listar·abrir·guardar con nuevo nombre·eliminar, exportar WAV
- **Teclado MIDI externo**: entrada MIDI USB·Bluetooth se conecta automáticamente a la pista seleccionada
- **Barra del pulgar**: en el borde de tablet·pantalla apaisada, reproducción grande(circular)·grabar·al inicio·ciclo·deshacer. Se agrupa a la altura donde descansa el pulgar de la mano que sujeta,
  para reproducir·detener con una mano sin barra espaciadora. En Configuración se elige izquierda/derecha/apagado, y se oculta en móvil vertical
- **Pantallas superpuestas unificadas en una sola hoja**: Configuración(engranaje)·Proyecto·Configuración de audio usan el mismo marco. En tablet tarjeta centrada, en móvil hoja que sube desde abajo.
  Se cierra con × · toque fuera · arrastrar hacia abajo la línea de título · botón atrás, y las páginas internas (Configuración → Audio) retroceden paso a paso con atrás
- **Sistema de diseño**: `docs/DESIGN.md` (principios·roles de color·espaciado·tipografía·esquinas·tamaño·tokens de movimiento, componentes comunes `src/ui/Components.h`)
- **Área segura de pantalla**: los botones no entran bajo la barra de estado·barra de navegación·agujero de cámara, se dibujan hacia dentro tanto como haga falta
- **Configuración de audio**: hoja dentro de la app(cerrar con Listo·atrás·toque fuera), muestra kHz·latencia de búfer actual, "Ajustar al valor de baja latencia"
- **Optimización para Snapdragon(SoC móvil)**
  - Al encender por primera vez se abre a 48kHz(ruta básica de Android) para ir por la ruta de baja latencia sin remuestreo del sistema.
    El búfer es el menor múltiplo de la ráfaga del dispositivo que sea ≥10ms (JUCE básico unos 40ms). Si se cambia en Configuración de audio se guarda ese valor
  - El grafo de audio se reparte solo en tantos hilos como núcleos grandes (para que los núcleos pequeños A510/A520 no retrasen cada bloque y bloqueen todo,
    detectado con `cpu_capacity`, si no con la frecuencia máxima)
  - Pista de rendimiento ADPF en el stream Oboe (Android 13+, sube el reloj por adelantado cuando la carga sube de golpe)
  - La pantalla de VitaRM se dibuja según la tasa de refresco(vsync) (dibujar sin límite de fotogramas hace que el reloj baje por el calor y hasta el audio se corta)
  - La build de Android usa `-O3`, `-ffp-contract=fast-honor-pragmas`(NEON FMA, VitaRM lo desactiva para sonar igual que en x86), `-fno-math-errno`, los instrumentos integrados con denormales desactivados

## Atajos de teclado

| Tecla | Acción | Tecla | Acción |
|---|---|---|---|
| Space | Reproducir/Detener | Enter | Detener·Al inicio |
| C | Bucle | K | Metrónomo |
| E | Editor | X | Mezclador |
| B | Área de plugins | P | Teclado |
| Y | Navegador | I | Inspector |
| Q | Cuantizar | Delete | Borrar |
| Ctrl+Z / Ctrl+Shift+Z | Deshacer / Rehacer | Ctrl+D | Duplicar |
| Ctrl+A | Seleccionar todo | Flechas, Shift+↑↓ | Mover, Octava |
| Ctrl+S / Ctrl+O | Guardar / Ventana de proyecto | Shift / Alt (mantener) | Select / Copy |

Delete·Ctrl+D·flechas se aplican al área tocada por última vez (pista o editor).

## Build: PC (el desarrollo empieza aquí)

Se necesita CMake 3.22 o superior y compilador C++20. Tracktion Engine y JUCE se descargan solos.
Como el motor es grande, la primera build tarda mucho.

```

cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build

```

Si ya tienes el motor descargado, añade `-DTRACKTION_DIR=ruta` (debe contener hasta `modules/juce`).

## Pruebas automáticas

```

build/PocketDAW_artefacts/Release/PocketDAW --selftest   # motor·proyecto·efectos·sinks integrados·puente (100 elementos)
build/PocketDAW_artefacts/Release/PocketDAW --uitest     # manejo de pantalla (84 elementos) + capturas por tamaño

```

- `--selftest`: render de demo(longitud·volumen·sonido en cada compás), mute·solo, preajustes, render de los 35 efectos integrados uno a uno,
  orden·bypass de la cadena de efectos, Dexed(sonido·programa·pantalla propia·cambio de instrumento y deshacer),
  puente(escanear carpeta·sonido·parámetros·programa·ventana del plugin·guardar/cargar·cuando muere el proceso del puente), edición·corte de clip y deshacer, cambio de tempo, guardar·cargar(nombres en coreano·con efectos),
  autoguardado al salir.
- `--uitest`: simula ratón·táctil(toque, pulsación larga, arrastre, pinza)·teclado y verifica el resultado, y
  deja capturas PNG en `uitest-output/` de pantallas de escritorio·tablet·móvil.
  También comprueba que los botones de la barra superior no se solapen ni salgan de pantalla.

Si ambas tienen éxito el código de salida es 0. En Linux, si no hay pantalla, se ejecuta con `xvfb-run`.

## Build: Android

El CMake de JUCE no soporta Android, así que se exporta con Projucer.

GitHub Actions(`.github/workflows/android.yml`) construye el APK(arm64-v8a) con el mismo proceso.

1. Clona tracktion_engine **al lado** de esta carpeta. Como la URL del submódulo de JUCE es SSH, se cambia a https.
```

git clone https://github.com/Tracktion/tracktion_engine.git
cd tracktion_engine
git checkout a0d03c5d7f2c6c24c7c25f6e8ead39e7cccf2d99
git config submodule.modules/juce.url https://github.com/juce-framework/JUCE.git
git submodule update --init modules/juce

```
2. Construye `tracktion_engine/modules/juce/extras/Projucer` y ejecuta `tools/prepare_android.sh <Projucer>`.
   Se regenera el `.jucer` y se crea `Builds/Android`.
   En ese momento `tools/patch_juce_android.py` parchea el código Oboe de JUCE: cambiar el búfer sin cerrarlo, detectar dispositivos conectados, etc. (se puede ejecutar varias veces, solo aplica una vez.
   El motivo está al principio de ese archivo y en [docs/AUDIO.md](docs/AUDIO.md)). El motor lo parchea `tools/patch_tracktion.sh`.
3. Abre `Builds/Android` en Android Studio e instala en el móvil. (Mínimo Android 8.0, Release arm64-v8a, audio Oboe)

GitHub Actions construye el APK(arm64-v8a) (resultado `PocketDAW-android` de Actions). Todavía no se ha ejecutado en dispositivo real.
Como targetSdk es 28 no se puede subir a Play Store, se instala directamente (ver "Puente de plugins" arriba).
El NDK es 28.1, el que usa JUCE (los headers AAudio del NDK más reciente chocan con el Oboe incluido en JUCE).

## Estructura de carpetas

```

src/
Main.cpp                  Inicio de la app, --selftest / --uitest, ciclo de vida Android(guardar en segundo plano, atrás)
engine/Session.*          Capa que envuelve Tracktion Engine(Engine + Edit): pistas·clips·transporte·guardar·preajustes·medidores
input/Actions.h           Lista de acciones y tabla de atajos
input/PointerInput.h      Ratón·táctil·lápiz → gestos comunes (pulsación larga, pinza, rueda)
engine/PluginCatalog.h    Lista de efectos integrados
plugins/BuiltIns.*        Lista de plugins de código abierto metidos en la app + formato de plugin 'PocketDAW' (se ve como plugin externo para Tracktion)
bridge/Bridge.*           Lado DAW del puente de plugins: runtime, escanear carpetas, formato 'Bridge', plugins al otro lado del puente
ui/MainComponent.*        Composición general, reparto de atajos
ui/ControlBar.h           Barra de control y LCD
ui/ViewBar.h              Barra de vista
ui/TracksArea.h           Barra de menú del área de Tracks + ArrangeView
ui/ArrangeView.*          Cabeceras de pista + carriles de clip + regla
ui/EditorPanel.h          Barra de menú del editor + piano roll
ui/PianoRoll.*            Piano roll (modos de edición)
ui/PluginControls.h       Perillas de parámetros, alojar pantalla de plugin, lista de parámetros
ui/PluginDetailView.h     Ver un plugin en grande (+ barra de captura de sonido)
ui/PluginsArea.h          Mosaicos de plugin y área de plugins
ui/BrowserPanel.h         Navegador (pestañas instrumento·efecto·muestra)
ui/SampleBrowser.h        Lista de muestras, preescucha
ui/InspectorPanel.h       Inspector
ui/Widgets.h              Botones de modo·auxiliar·snap
ui/MixerView.*            Mezclador
ui/KeyboardPanel.h        Teclado en pantalla
ui/ProjectBrowser.h       Ventana de proyecto
ui/Theme.* / Icons.h      Colores·fuentes·forma de botón, iconos
tests/                    Pruebas automáticas
resources/fonts/            Fuentes Google Sans Flex·Pretendard y licencias
third_party/dexed/          Código de Dexed (cambios en POCKETDAW_CHANGES.md)
third_party/obxf/           Código de OB-Xf y librerías usadas (cambios en POCKETDAW_CHANGES.md)
third_party/vital/          VitaRM(código de Vital) y librerías usadas (cambios en POCKETDAW_CHANGES.md)
third_party/mda/            Instrumentos·efectos mda (MIT, original tal cual + archivos del grupo pocketdaw/)
third_party/dragonfly/      DSP de reverbs Dragonfly y parte de freeverb3 (cambios en POCKETDAW_CHANGES.md)
third_party/fat1/           Retuner·Resampler de x42 Fat1 (GPLv2+, cambios en POCKETDAW_CHANGES.md)
third_party/nam/            Neural Amp Modeler Core (MIT) + headers Eigen 3.4 (MPL2) + nlohmann json (MIT)
third_party/link/           Ableton Link (GPLv2+) + headers asio (Boost)
bridge/                     Protocolo del puente(Protocol.h) y programa anfitrión PocketDAWBridge
tests/plugin/               Sinte VST3 PDTestSynth para probar el puente
tools/gen_jucer.py          Generador de PocketDAW.jucer para Android

```

## Notas de diseño

- La pantalla no guarda mucho tiempo punteros a objetos dentro del Edit. Porque al deshacer se pueden crear objetos nuevos,
  la selección·arrastre·cabeceras de pista recuerdan todo con `EditItemID` y se buscan cada vez que se usan.
- Mientras se arrastra un clip no se cambia el modelo, solo se dibuja la sombra, y al soltar se aplica todo de una vez
  (se vuelve con un solo deshacer y no se reconstruye el grafo de reproducción en cada fotograma).
- Los parámetros del sinte se cambian junto con el valor guardado y el parámetro real. Si solo se cambia el guardado, el sonido lo refleja tarde.
- La exportación de mezcla usa un método de render que respeta mute·solo (el método por pistas es para stems y desactiva el mute).
- Los sinks integrados se registran con el formato de plugin propio `PocketDAW`. En el proyecto se guardan como identificador `pocketdaw:dexed`,
  y para el motor son plugins externos igual que un VST3, así que guardar·deshacer·automatización funcionan tal cual.
  El puente VST de Windows también se engancha en el mismo sitio (nuevo formato de plugin).
- El código de los sinks integrados se compila junto con el mismo JUCE que la app (para no meter JUCE dos veces). Para que no choquen nombres de recursos,
  los recursos de Dexed se agrupan aparte como `DexedBinaryData`, y en Android(Projucer) se meten en el BinaryData de la app y solo se enlaza el nombre.

## Puente de plugins

```

PocketDAW ──TCP(control: cargar·parámetros·estado·ventana)──▶ PocketDAWBridge ──▶ plugin VST3
◀──memoria compartida(audio·MIDI·parámetros por bloque)──

```

- El control es un mensaje sobre TCP de bucle local(ValueTree), el audio se intercambia mapeando en memoria el mismo archivo en los dos procesos.
  Los programas de Windows dentro de Wine también ven la misma memoria mapeando el archivo Linux como `Z:\...` (`bridge/Protocol.h`).
- En cada bloque la DAW sube el número de petición y el anfitrión lo procesa y responde con el mismo número. Durante la reproducción en tiempo real espera solo dentro de la longitud del bloque,
  y si llega tarde vacía solo ese bloque (las demás pistas no se cortan). Al renderizar espera hasta el final.
- En el proyecto se guarda como `bridge:<runtime>|<ruta del plugin>`. Al reabrir se restaura el estado con un nuevo proceso de puente.

Runtimes (cómo se lanza el anfitrión):

| Runtime | Plataforma | Anfitrión | Estado |
|---|---|---|---|
| `native` | Linux·Mac·Windows | `PocketDAWBridge` junto a la app | Funciona (prueba automática) |
| `wine` | Linux | `wine PocketDAWBridge.exe` | Para VST3 de Windows |
| `wine-box64` | Android | Box64(arm64 glibc) + Wine(amd64) del paquete de runtime | Sonido y pantalla verificados en dispositivos reales Snapdragon · Exynos · MediaTek |
| (paquete) | Donde sea | Ejecutor definido por `runtime.json` dentro del zip | Funciona (prueba automática) |

- `PocketDAWBridge.exe` se compila en Windows(MSVC) porque JUCE 9 no soporta MinGW.
  GitHub Actions(`.github/workflows/bridge-windows.yml`) lo compila cada vez que cambia `bridge/` o `tests/plugin/` y lo sube como
  artefacto `pocketdaw-bridge-windows`(exe del puente + sinte de prueba PDTestSynth.vst3). Este exe se coloca junto al ejecutable de la app.
- **Paquete de runtime**: al elegir un zip en 'Instalar paquete de runtime…' del navegador se descomprime en `Runtimes/` de los datos de la app. El
  `runtime.json` en la raíz del paquete define el ejecutor(`launcher`), las variables de entorno(`env`), el anfitrión y la carpeta VST3 (sustitución de `{root}` `{nativeLibs}`).
  El paquete para Android(`pocketdaw-wine-runtime.zip`) lo hace `tools/make_wine_runtime.sh` con puente Windows + Box64(arm64 glibc) +
  arm64 glibc + Wine(amd64) + librerías x86_64, y GitHub Actions tras compilar el puente Windows lo construye junto.
  La build Android(bionic) de Box64 no puede ejecutar programas Linux, así que se usa la build glibc, y la ruta del intérprete ELF
  se mete como marcador de 128 caracteres y al instalar se cambia por la ruta real (`patchRoot` de `runtime.json`).
  Este método se verificó sobre qemu-aarch64: el Box64 con el marcador cambiado ejecuta programas Linux x86_64.
  Como el Box64·Wine del paquete tienen que ejecutarse entre sí, el targetSdk de la app es 28 como Termux·Winlator
  (la 'prohibición de ejecutar archivos de datos de la app' de Android 10+ aplica desde targetSdk 29. No se puede subir a Play Store, es para instalación directa).
- **Descargar runtime**: un rato después de encender la app se descarga por Wi-Fi el paquete de la release de GitHub `windows-runtime`(unos 300 MB, descomprimido unos 1.1 GB) y se instala,
  dejando Windows preparado (`src/bridge/RuntimeSetup.cpp`, se puede desactivar en Configuración). La build del puente Windows de main cambia esa release.
  La versión nueva se descomprime en una carpeta aparte y cuando los plugins de Windows están cerrados (si no, en el siguiente arranque) se cambia solo el nombre de la carpeta.
  El prefijo(`prefix`) con plugins·preajustes·autenticaciones instalados se conserva tal cual.
- **Pantalla del plugin**: Wine abre la ventana con winex11 en el servidor X dentro de la app(Winlator, `third_party/winlator`). Direct2D·Direct3D 11 se dibuja con
  DXVK → Vortek → driver Vulkan del dispositivo. En el paquete hay dos versiones de DXVK(2.4.1·1.10.3) y la app elige según la GPU
  (`src/bridge/GpuInfo.h`: los drivers Mali no tienen `VK_EXT_robustness2`, que 2.4.1 necesita sí o sí). OpenGL lo dibuja Mesa(llvmpipe) del paquete
  en CPU (`bridge/gl/pulse_egl.c`: EGL de Wine → Box64 → Mesa arm64 → servidor X en la app. hasta 30 por segundo). Las direcciones de internet que abre el plugin
  (botón de autenticación) se abren en el navegador del dispositivo, y el archivo de licencia descargado se pone en la carpeta Downloads de Windows con 'Poner archivo' sobre la pantalla del plugin.
  Si la pantalla queda en blanco, en `adb logcat -s PulseVortek` queda lo que rechazó el driver.
- Variables de entorno: `POCKETDAW_BRIDGE_HOST`(ruta del anfitrión native), `POCKETDAW_BRIDGE_EXE`(ruta del anfitrión Windows),
  `POCKETDAW_WINE`(ruta de wine), `POCKETDAW_BRIDGE_LOG`(archivo donde el anfitrión anota los comandos·choques recibidos)
- En entornos sin `/run/user/<uid>` como contenedores, Wine 9.0 de Ubuntu muere nada más arrancar. Basta con crear esa carpeta.

## Plan de plugins

La revisión de soporte de instrumentos virtuales de terceros y la tabla de emparejamiento con instrumentos integrados está en `docs/PLUGINS.md`.


1. **Portado integrado**: compilar sinks de código abierto directamente dentro de la app. Sin emulación. Dexed·OB-Xf·VitaRM completados, siguiente candidato Surge XT.
2. **Capa de compatibilidad**: ejecutar VST3 de Windows en proceso aparte con Wine + Box64 e intercambiar audio por memoria compartida (estilo yabridge).
   Puente, runtime Wine para Android y pantalla del plugin dentro de la app ya completados. Siguiente ARM64EC (más ligero).
3. **Puente PC**: los plugins que no van con los dos anteriores corren en el PC y se conectan por red.

## Roadmap

Las tareas se gestionan como issues de GitHub (48 funciones pendientes, hitos M1~M7).


1. ~~Composición de pantalla de tablet, multipista, guardar proyecto~~ (v0.3)
1. ~~Controles(modo de edición·botón auxiliar·barra de vista), 35 efectos integrados~~ (v0.4)
1. ~~Primer paso de sinks de código abierto integrados: Dexed, pantalla propia del plugin, selección de programa~~ (v0.5)
2. Build en dispositivo real Android y ajuste de latencia
3. ~~Grabación MIDI, importar archivos de audio, E/S de archivos MIDI~~ (v0.8) / pendiente: grabación de micrófono, automatización, envíos·buses, cuenta atrás
4. Meter más sinks de código abierto (Surge XT)
5. ~~Lanzar el puente con runtime Wine + Box64 en Android~~ (v0.14), ~~pantalla propia del plugin~~ (v0.15)
6. Puente PC

## Licencia

El código de este repositorio es GPL-3.0-or-later (`LICENSE`).
Como se usa Tracktion Engine bajo GPLv3 y JUCE bajo AGPLv3, al distribuir la app construida hay que
publicar todo el código fuente bajo las mismas condiciones. Que JUCE sea AGPL significa que también
hay obligación de publicar el código si se ofrece como servicio por red, lo cual es distinto de GPL normal.
Los efectos Airwindows son licencia MIT (Chris Johnson, incluidos en Tracktion Engine).
Dexed es GPLv3 (Pascal Gauthier y otros, `third_party/dexed/LICENSE`).
OB-Xf es GPLv3 (Surge Synth Team, OB-Xd original de 2DaT·discoDSP, `third_party/obxf/LICENSE`).
Las librerías que usa OB-Xf, fmt(MIT), simde(MIT), sst(MIT/GPLv3), siguen la licencia de cada carpeta. La tuning-library y
surgesynthteam_tuningui de Dexed son MIT, el cliente MTS-ESP tiene licencia tipo 0BSD de ODDSound (LICENSE en cada carpeta).
VitaRM se hizo con el código de Vital(GPLv3, Matt Tytel, `third_party/vital/LICENSE`). Por petición del autor original no se
distribuye con el nombre "Vital", y no se conecta al servicio vital.audio. Las librerías que usa VitaRM, concurrentqueue(BSD), nlohmann json(MIT),
kissfft(BSD), fuentes Lato·Montserrat·Droid Sans Mono(OFL/Apache), siguen cada licencia.
El time stretch usa Signalsmith Stretch(MIT) incluido en Tracktion Engine.
La sincronización con otros dispositivos usa Ableton Link(GPL-2.0-or-later, `third_party/link/LICENSE.md`) y asio(Boost Software License 1.0).
El modelo del separador de stems es Spleeter 4stems de Deezer (MIT, https://github.com/deezer/spleeter). En el repositorio solo hay herramientas de conversión y el modelo se descarga al construir.
El motor SFZ de Pulse Orchestra es sfizz(BSD-2, `third_party/sfizz`), y Abseil(Apache-2.0), pugixml(MIT),
dr_libs·stb_vorbis(dominio público/MIT) incluidos siguen la licencia de cada carpeta. Las bibliotecas de muestras de orquesta no vienen en la app
(VSCO 2 CE es CC0, VPO son las condiciones de virtualplaying.com, `docs/INSTRUMENT_NOTICES.md`).
Las fuentes Google Sans Flex y Pretendard son SIL Open Font License 1.1 (`resources/fonts/OFL-*.txt`).
Google Sans Flex se extrajo en grosores fijos (Regular·Medium·Display) desde la fuente variable.
```
