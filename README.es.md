# Lyman Bar Analyzer (VST3 + AU + app independiente)

**by Blacklight Spectrum Tools**

*[Read in English](README.md)*

Analizador de espectro de referencia que muestra la energía por banda de
frecuencia en **barras** (como un EQ gráfico) o en una **curva** detallada,
para ver qué bandas sobresalen y por cuánto, y decidir qué comprimir o
ecualizar. También revisa fase, ancho estéreo y volumen para streaming.
Funciona como plugin VST3 en tu DAW o como app independiente.

Nunca cambia tu mezcla: es un medidor. El único control que toca el audio
es el botón de escucha Mono / Side, que solo funciona mientras escuchas y
se apaga solo al exportar.

**Gratis de verdad.** Sin demo, sin cuenta, sin caducidad. Lo que hoy es
gratis se queda gratis.

Lyman es gratis. Si te sirve, puedes apoyar su desarrollo (firmar el
instalador de Windows, los siguientes plugins):

[![Apoya a Lyman en Ko-fi](https://ko-fi.com/img/githubbutton_sm.svg)](https://ko-fi.com/blacklightspectrumtools)

## Descargar

**[Descarga la versión más reciente (instaladores para Windows y Mac)](https://github.com/blacklight-spectrum-tools/LymanBarAnalyzer/releases/latest)**

**Windows:** abre `Lyman-Bar-Analyzer-...-Windows-Setup.exe` y luego vuelve a buscar
plugins en tu DAW. El instalador pone el plugin en
`C:\Program Files\Common Files\VST3\`, la app independiente en el menú
Inicio (opcional, viene marcada) y, si marcas la casilla, el manual de uso (PDF). Se instala encima de
una versión anterior: tus proyectos y ajustes se conservan. Se puede quitar
desde Configuración de Windows → Aplicaciones.

> **Windows puede mostrar "Windows protegió tu PC".** El instalador todavía
> no está firmado, así que SmartScreen no lo reconoce. Dale a
> **Más información → Ejecutar de todas formas**. GitHub arma el
> instalador automáticamente a partir del código de este repositorio.

**Mac (Apple Silicon e Intel, macOS 10.13 o posterior):** abre
`Lyman-Bar-Analyzer-...-Mac.pkg`. Está firmado y notarizado por Apple, así
que se instala sin avisos. En **Personalizar** eliges el Audio Unit (Logic
Pro, GarageBand), el VST3 y la app independiente; las tres vienen marcadas.
También hay un `-Mac-manual.zip` para copiar los archivos tú.

¿Prefieres copiarlo tú? Cada versión trae también un `.zip` con la carpeta
`.vst3`.

**Manual de uso:** cada función explicada, con capturas:
[Español](https://blacklightspectrumtools.com/lyman/manual/) ·
[English](https://blacklightspectrumtools.com/en/lyman/manual/)

![Pestaña Spectrum, barras en vista M/S: las barras que pasan la referencia se iluminan y dicen por cuántos dB, Side en cian](docs/images/spectrum.png)

![Estilo curva: las notas del kick y del bajo salen como picos separados](docs/images/spectrum-curve.png)

![Pestaña Phase: goniómetro, correlación de fase, revisión de graves en mono y balance L/R](docs/images/phase.png)

![Pestaña Master en el master: sonoridad integrada, True Peak, PLR y qué hace cada plataforma de streaming con tu nivel](docs/images/master.png)

**Nuevo en la 1.8**

![Quick check: siete lecturas en una lista con su luz; pasa el mouse por un renglón y te dice qué mide y dónde revisar](docs/images/quick-check.png)

**Nuevo en la 1.7**

![Aviso de choque: con Ghost prendido, una franja rayada magenta marca las bandas donde los dos canales suenan fuerte al mismo tiempo](docs/images/clash.png)

![El mismo kick y bajo con sidechain: se turnan, así que no hay choque aunque sus espectros se encimen](docs/images/ghost.png)

![Hold: el promedio de 3 segundos queda como línea punteada menta, con el volumen igualado, y la gráfica en vivo es el "después"](docs/images/hold.png)

![Tilt Custom: tu propia pendiente y frecuencia pivote](docs/images/tilt-custom.png)

![Escuchar una zona: cuánto pesa en la mezcla, y la misma zona en el canal fantasma](docs/images/zone-weight.png)

![App independiente: mide un micrófono, una entrada de línea o lo que suena en tu PC](docs/images/standalone.png)

![Metal limpio: el mismo chasis sin rayas](docs/images/clean-metal.png)

![Graphite con metal limpio: gris neutro para sesiones largas](docs/images/graphite.png)

**Más**

![Guide: zonas por instrumento arriba de la gráfica; la zona se ilumina cuando algo suyo pasa la referencia](docs/images/guide.png)

![En un canal la pestaña Master se vuelve Loudness: sin tabla de streaming, con margen y dinámica de ese elemento](docs/images/loudness-channel.png)

![Botón de escucha MONO fijo: marco amarillo y MONO CHECK en la cabecera; los exports nunca se afectan](docs/images/mono.png)

![Techo de la gráfica en -18 dB: el número del techo se pinta amarillo y la barra que lo rebasa lleva una marca amarilla](docs/images/graph-top.png)

![Lectura del pico en Curve: el kick en 52.1 Hz, su nota musical y qué tan lejos está de la referencia](docs/images/spectrum-hover.png)

![Lectura con el mouse en M/S: cuánto está el Side del Mid en esa frecuencia, con aviso de cancelación de fase y qué revisar](docs/images/ms-hover.png)

## Compatibilidad

Compatible con cualquier DAW que cargue VST3 (Windows y Mac) o Audio Unit
(AU) (Mac). También como app independiente (Standalone), sin DAW. ¿Pro
Tools? Todavía no: usa AAX.

**Requisitos del sistema**
- Windows 10 u 11 de 64 bits, o macOS 10.13 o posterior en una Mac con
  Apple Silicon o Intel; y un DAW que cargue VST3 o AU de 64 bits (o la app
  independiente).
- Mínimo: procesador de 2 núcleos y 4 hilos, 4 GB de RAM y gráficos
  integrados.
- Recomendado: procesador de 4 núcleos y 8 hilos, y 8 GB de RAM.
- Memoria: unos 150 MB con el primer Lyman del proyecto y 1–2 MB por cada
  uno que agregues.
- En un equipo modesto, cierra las ventanas de Lyman que no estés viendo:
  medir con la ventana cerrada casi no usa procesador; lo que cuesta es
  dibujar la gráfica.

## Funciones

**Pestaña Spectrum**
- 28 barras espaciadas logarítmicamente entre 20 Hz y 20 kHz, calibradas:
  un tono a -20 dBFS marca -20 en su barra.
- Resolución real en graves: debajo de 240 Hz cada barra tiene su propio
  filtro, así que las bandas vecinas quedan 38 dB separadas. El kick y el
  bajo caen en barras distintas.
- Estilo **Barras o Curva**. Las barras reaccionan al instante (para
  decidir); la curva se promedia como en la mayoría de los analizadores (para comparar), con 240 puntos
  y resolución de ~3 Hz en graves, así las notas del kick y del bajo salen
  como picos separados. Velocidad de la curva: Fast / Normal / Slow.
- Línea de referencia de compresión: lo que la pasa se ilumina y muestra
  cuántos dB la rebasa (por ejemplo `+3.2`), el dato que necesitas para el
  umbral.
- Peak hold en cada barra: normal (baja después de 1 s) o **infinito** (lo
  más fuerte que llegó cada banda en toda la canción; doble clic para
  reiniciar).
- **Freeze** para congelar la gráfica y estudiarla (los medidores siguen).
- **Lectura al pasar el mouse:** frecuencia, nota musical (por ejemplo
  `52 Hz · G#1 +3¢`), nivel y distancia a la referencia. En M/S también dice
  cuánto está el Side del Mid y qué significa (casi mono, estéreo, muy
  abierto o riesgo de cancelación).
- **Aviso de fase por banda:** marca roja en las bandas que se cancelarían
  al sumar a mono, con qué revisar (polaridad, retraso L/R, ensanchador).
  Ajustado para no saltar con estéreo normal (reverbs, pads).
- Tilt (0 / 3 / 4.5 dB por octava) para juzgar el balance tonal, o
  **Custom**: tu propia pendiente (-3 a +9 dB por octava) y frecuencia
  pivote (clic derecho en cualquier botón de TILT). Usa 0 para poner el
  umbral de un compresor.
- **Hold (antes / después):** guarda el promedio de los siguientes 3
  segundos como una línea punteada menta (barras y curva), con el volumen
  igualado, así comparas el tono y no el volumen. La gráfica en vivo es el
  "después"; otro clic la borra.
- Medidor de nivel L/R con zonas de intensidad (-12, -6 y -1 dB), lecturas
  de Peak, RMS y LUFS de corto plazo, y luz de CLIP que se queda encendida
  (clic para apagarla).
- Vista Sum o M/S: en M/S el canal Side se dibuja en cian, para ver qué
  frecuencias están abiertas y cuáles en el centro.
- Rango vertical de 60 / 72 / 84 dB, en el menú de configuración (engrane
  junto al logo).
- **Techo de la gráfica:** 0 dBFS de fábrica, para ver el espacio real hasta
  el clip. Lo puedes bajar a -6, -12 o -18 dB para que las pistas bajitas se
  vean más grandes, como lo muestran muchos analizadores; el número del
  techo se pinta amarillo y las barras que lo rebasan llevan una marca
  amarilla. El medidor L/R siempre queda en dBFS reales.
- **Lectura del pico en Curve:** al pasar el mouse, la lectura se pega al
  pico más cercano y da su frecuencia y nota exactas (`Peak 49.0 Hz · G1 -2¢`),
  para afinar un kick o un 808. Con **Shift** lees justo donde está el mouse.
  Debajo de 60 Hz la nota se marca como aproximada.
- **Escuchar una zona:** con Guide prendido, clic en el nombre de una zona
  (Growl, Mud...) y oyes solo ese rango. Ctrl + clic sostenido en la gráfica
  para oír una banda angosta alrededor del cursor, y arrastra para barrerla.
  Mientras escuchas, Lyman dice cuánto pesa esa zona en la mezcla
  (`22% of the mix · -6.6 dB vs total`) y, con Ghost prendido, la misma zona
  en el otro canal. Es momentáneo, no se guarda en el proyecto y se apaga al
  exportar.
- **Fantasma (Ghost):** encima de tu gráfica, otro Lyman del mismo proyecto
  (por ejemplo, el bajo sobre el kick), elegido por el nombre de la pista,
  para ver dónde comparten frecuencias. El otro canal se ve en durazno y la
  energía que comparten se sombrea. Se reconecta solo al abrir el proyecto.
  Funciona entre plugins abiertos en el mismo proceso del DAW.
- **Aviso de choque (con Ghost):** Lyman compara los dos canales instante
  por instante, y una franja rayada magenta marca las bandas donde los dos
  suenan fuerte *al mismo tiempo*; pasa el mouse para ver qué tan seguido.
  Como mira el mismo instante, ve tu sidechain: un kick y un bajo que se
  turnan casi no marcan choque, aunque sus espectros se encimen.
- **Guide:** zonas por instrumento arriba de la gráfica (voz, kick, bajo /
  808, caja, guitarra, teclados o la mezcla completa). Se eligen solas por
  el nombre de la pista ("Lead Vox", "Kik", "808"...) o a mano. Al pasar el
  mouse por una zona ves su rango, qué hace, qué pasa si sobra o si falta,
  y qué tan lejos está de la referencia. La zona se ilumina cuando algo
  suyo pasa la referencia.

**Pestaña Phase**
- Goniómetro con escala Auto o Level (el borde es 0 dBFS).
- Medidor de correlación de fase de -1 a +1 con luz: verde (compatible con
  mono), amarillo (muy abierto, revisa en mono), rojo debajo de -0.3
  (partes de la mezcla se cancelan al sumar a mono).
- Mínimo y máximo de correlación alcanzados mientras suena, con reinicio.
- Revisión de graves: correlación de todo lo que está debajo de 120 Hz,
  con su propia luz. Te dice si lo ancho está en el grave, donde estorba,
  o solo en los agudos.
- Medidor de balance L/R.

**Pestaña Master**
- Sonoridad según ITU-R BS.1770 / EBU R128: **Integrated** (la canción
  completa, el número que usan las plataformas), Momentary, Short-term,
  LRA (rango de sonoridad) y máximos, con reinicio.
- **True Peak** con sobremuestreo 4x (el pico entre muestras, el que
  distorsiona al convertir a MP3/AAC), luz en -1 dBTP y contador de clips.
- **PLR** (True Peak menos Integrated): cuánto golpe le queda a tu master.
  Avisa cuando está sobrecomprimido.
- Qué harían Spotify, YouTube, Apple Music, Amazon / TIDAL y Deezer con tu
  nivel.
- **Quick check:** todo lo que Lyman midió en una lista (True Peak,
  sonoridad, PLR, LRA, graves en mono, fase y balance), con las mismas luces
  de cada medidor. Pasa el mouse por un renglón para ver qué mide y dónde
  revisar; graves, fase y balance te llevan a la pestaña Phase. Viene apagado.
- **Sabe dónde está:** el DAW manda el nombre de la pista (FL Studio lo
  hace). En el master ves la tabla de streaming; en un canal o bus la
  pestaña se llama **Loudness** y muestra lo que sirve ahí (comparar LUFS
  entre canales, dejar margen). Botones Auto / Master / Channel por si
  quieres elegirlo a mano.

**En cualquier pestaña:**
- **Botón de escucha MONO / SIDE** en la cabecera: mantenlo presionado para
  escuchar, suéltalo para volver a estéreo; clic derecho (o Shift + clic)
  para dejarlo fijo. Se puede ligar a un pad MIDI (en FL Studio: clic
  derecho en el parámetro "Listen" → Link to controller). Nunca se queda
  prendido: el proyecto siempre abre en estéreo y los exports no se
  afectan.
- Aviso de DC offset en la cabecera.
- **Check for updates** en el menú de configuración abre la página de
  descarga en tu navegador. Lyman nunca se conecta a internet.
- Temas de color en el menú de configuración: **Blacklight**, **Graphite**
  (neutro, para sesiones largas) y **Dim** (cuartos oscuros), más avisos
  aptos para daltonismo y **Clean metal** (el chasis sin rayas). Tu elección
  la comparten todos los Lyman que abras.
- **User manual** en el menú de configuración: abre el manual en el sitio de
  Blacklight, en español si tu Windows está en español y en inglés si no.
- Modo de **lecturas grandes** para grabar pantalla y dar clases: números y
  etiquetas más grandes que se leen en un video comprimido.

La ventana se puede redimensionar (de 640 × 420 a 1920 × 1200) y recuerda
su tamaño y la última pestaña abierta.

**App independiente** (menú Inicio → Lyman Bar Analyzer): mide cualquier
entrada sin DAW: un micrófono, una entrada de línea, o lo que suena en tu PC
con un cable de audio virtual o la "Mezcla estéreo" de Windows. Elige la
entrada en **Options** (arriba a la izquierda). Nunca manda sonido a tus
bocinas, así que no hay retroalimentación. **Keep window on top** en el menú
de configuración la deja flotando encima de otras apps.

## Uso

1. Vuelve a buscar plugins en tu DAW. En FL Studio: **Options → Manage
   Plugins → Find plugins**.
2. Inserta **"Lyman Bar Analyzer"** en la pista o bus que quieras
   medir. Muestra la señal tal como está en ese punto de la cadena: en el
   último slot ves lo que el canal realmente manda; antes de un compresor
   ves lo que el compresor recibe. También puedes usar dos instancias, una
   antes y otra después de un plugin, para comparar.
3. Mueve el slider de **referencia de compresión** hasta el nivel donde
   quieres que el compresor empiece a actuar. Lo que pasa la referencia se
   ilumina, y el número de arriba te dice por cuánto.
4. Abre la pestaña **Phase** para revisar el ancho estéreo y la
   compatibilidad con mono.
5. En el master, abre la pestaña **Master**, dale **Reset** y reproduce la
   canción completa para leer su sonoridad integrada, True Peak y PLR.

## Roadmap (versión gratuita)

Todo lo de esta lista es para la versión **gratuita**. Sin fechas: cada
versión sale cuando está probada en mezclas reales.

**1.8 — publicada**

- [x] Quick check en la pestaña Master: el último vistazo antes de exportar
- [x] Listo para el Blacklight Link con Planck, nuestro ecualizador de
      válvulas gratis (llega en enero de 2027)
- [x] Windows: el DAW ya no se congela al quitar Lyman, y Lyman abre en
      Premiere Pro

**1.7 — publicada**

- [x] Nueva imagen con los materiales de la serie Blacklight, más metal
      limpio
- [x] Aviso de choque medido en el mismo instante (ve tu sidechain)
- [x] Hold (antes / después), promedio de 3 segundos con volumen igualado
- [x] Tilt Custom (pendiente y pivote)
- [x] Peso de la zona mientras la escuchas
- [x] App independiente
- [x] Manual de uso (español e inglés), en el sitio, en PDF y en el
      instalador

**1.6 — publicada**

- [x] Fantasma: otro Lyman del proyecto encima del tuyo (kick contra bajo),
      con la energía compartida sombreada
- [x] Escuchar una zona de Guide, o barrer una banda con Ctrl + clic
- [x] En Curve, la lectura del mouse se pega al pico más cercano (nota
      exacta; Shift para leer donde está el mouse)
- [x] Techo de la gráfica ajustable (0 / -6 / -12 / -18 dB)
- [x] Buscar actualizaciones en el menú; el instalador reemplaza la versión
      anterior limpio

**1.5 — publicada**

- [x] Guide: zonas por instrumento (voz, kick, bajo / 808, caja, guitarra,
      teclados, mezcla), elegidas por el nombre de la pista
- [x] Pestaña Master que sabe en qué canal está (tabla de streaming solo en
      el master; vista Loudness en canales y buses)
- [x] Modo de lecturas grandes para grabar pantalla y dar clases
- [x] Temas de color: Graphite (neutro), Dim y avisos para daltonismo
- [x] Menú de configuración y textos de ayuda rediseñados; aviso de escucha
      que ya no tapa la gráfica

**1.4 — publicada**

- [x] Curva más estable y con más detalle: promediada como en la mayoría de los analizadores, resolución de
      ~3 Hz en graves (las notas del kick y del bajo salen como picos separados)
- [x] Rango vertical (60 / 72 / 84 dB) y menú de configuración
- [x] Freeze y hold infinito de picos (lo más fuerte que llegó cada banda en
      toda la canción)
- [x] Lectura al pasar el mouse: frecuencia, nota musical, nivel, distancia a la
      referencia y veredicto Mid/Side por frecuencia
- [x] Botón de escucha Mono / Side (se mantiene presionado; se apaga solo
      al exportar)
- [x] Aviso de fase por banda (marca roja donde una banda se cancelaría en
      mono)

**Más adelante**

- [ ] Vista de 31 bandas ISO
- [x] macOS (AU y VST3), desde la 1.7.1

Ideas y comentarios son bienvenidos en
[Issues](https://github.com/blacklight-spectrum-tools/LymanBarAnalyzer/issues).

## Preguntas frecuentes

**¿Por qué Lyman se ve más bajo que otros analizadores?**
Muchos analizadores muestran la gráfica de -18 dB hacia abajo y le agregan
una pendiente de 4.5 dB por octava de fábrica. Lyman arranca en 0 dBFS para
que veas el espacio real hasta el clip, y con tilt en 0. Los valores son los
mismos: una banda en -38 dB marca -38 en los dos. Para compararlos lado a
lado, pon Tilt en 4.5 y baja el **techo de la gráfica** a -18 dB en el menú
de configuración.

**¿Por qué al bajar el fader de un canal Lyman sigue mostrando lo mismo?**
En casi todos los DAW, los plugins de un canal van antes de su fader, y
ningún plugin puede leer el fader. La forma del espectro no cambia con el
volumen; para comparar niveles entre canales, revísalos en un bus o en el
master.

## Compilar desde el código

Solo hace falta si quieres modificar el código; para usar Lyman basta con
el instalador de arriba.

**Requisitos:** Git, CMake 3.15 o más reciente, y Visual Studio 2022 o más
reciente (o sus Build Tools) con el componente "Desktop development with
C++". JUCE viene incluido como submódulo de git.

```
git clone --recurse-submodules https://github.com/blacklight-spectrum-tools/LymanBarAnalyzer.git
cd LymanBarAnalyzer
cmake -S . -B build -A x64
cmake --build build --config Release
```

Si lo clonaste sin `--recurse-submodules` y la carpeta `JUCE/` está vacía,
corre `git submodule update --init`.

El plugin queda en
`build/BarSpectrumAnalyzer_artefacts/Release/VST3/Lyman Bar Analyzer.vst3`
y la app independiente en
`build/BarSpectrumAnalyzer_artefacts/Release/Standalone/Lyman Bar Analyzer.exe`.
La compilación también intenta copiarlo a
`C:\Program Files\Common Files\VST3\`; eso requiere permisos de
administrador, así que un `Permission denied` al final solo significa que
tienes que copiar la carpeta `.vst3` a mano (o usar
`-DLYMAN_COPY_AFTER_BUILD=OFF`).

Las versiones anteriores (la 1.0 y "Bar Spectrum Analyzer Dev") usan otros
identificadores de plugin, así que pueden seguir instaladas junto a Lyman y
tus proyectos viejos las siguen encontrando.

## Licencia

Gratis para uso personal y comercial: tus canciones y mezclas son tuyas. No
se vale revender Lyman ni subir el instalador a otros sitios; comparte el
link del sitio o de este repositorio. El código es público para que puedas
revisarlo, pero no es código abierto. Texto completo:
[blacklightspectrumtools.com/licencia](https://blacklightspectrumtools.com/licencia/).
