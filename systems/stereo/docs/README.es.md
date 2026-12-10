<p align="center"><img src="../art/stereostation-logo.png" width="240" alt="Logo de StereoStation"></p>

# StereoStation-PS5

**Los juegos en 3D de Master System, NES y arcade, en 3D en PS5 con jailbreak, hecho para PS VR2**, de JJBurtenshaw.

[English](../../../README.md) · [Français](README.fr.md) · [Português](README.pt.md) · Español · [日本語](README.ja.md)

StereoStation ejecuta [Gearsystem](https://github.com/drhelius/Gearsystem) (Master System),
[Mesen](https://github.com/SourMesen/Mesen) (NES, Famicom y Famicom Disk System) y
[MAME](https://www.mamedev.org/) (arcade) dentro de la interfaz de
[SwanStationPS5](https://github.com/darkxex/SwanStationPS5) de AngelXex. A finales de los años 80, Sega y Nintendo
vendían gafas 3D para sus consolas, y unos pocos juegos estadounidenses de NES venían con gafas rojo y azul o con una
lente oscura. En los arcades, cuatro juegos tenían el 3D integrado en el gabinete: un visor o gafas con obturadores, o
dos monitores y un espejo. StereoStation se hizo para PS VR2 y se probó con él: ponte el visor y todos estos juegos
están en 3D frente a ti, sin parpadeo ni lentes de colores. Sin visor, se juegan en una TV 3D, con gafas anaglifo o en
2D en cualquier TV. StereoStation solo juega estos juegos en 3D: no es un emulador general de Master System, NES ni
arcade.

## La precisión primero

StereoStation está hecho para jugar los juegos como lo hacían las consolas y los gabinetes:

- **Tres emuladores precisos**: Gearsystem, de Ignacio Sanchez, para Master System; Mesen, de Sour, para NES, Famicom y
  Famicom Disk System; y MAME, de MAMEdev, para los juegos de arcade.
- **El 3D de los propios juegos**: no se añade ni se adivina nada. El ojo izquierdo ve exactamente lo que el juego
  dibujó para el ojo izquierdo, y el derecho lo que dibujó para el derecho.
- **Ningún cuadro perdido**: las gafas originales cambiaban de ojo 60 veces por segundo. StereoStation muestra cada
  cuadro al ojo al que iba destinado.
- **Los emuladores casi no cambiaron**: el soporte de Gearsystem para SegaScope se usa tal cual. Mesen tiene un pequeño
  añadido para decir a qué ojo va cada cuadro de Famicom 3D (`cores/mesen/patches/`). MAME ya conoce los obturadores de
  cada juego de arcade: solo activa el 3D de cada juego por defecto y dibuja por separado los dos monitores de
  Wyvern F-0 (`cores/mame/patches/`).

## Hecho para PS VR2

StereoStation se diseñó alrededor de PS VR2 y se probó con él (firmware 13.40):

- **3D de verdad, como lo querían las gafas**: el juego en una gran pantalla a oscuras, en 3D.
- **Fácil de empezar**: activa Configuración > PS VR2 > Usar PS VR2 (o en la página de PS VR2 del primer inicio).
  Siempre que el visor esté conectado y encendido, el juego aparece en él. La TV sigue mostrando el juego en 2D.
- **Una pantalla fija en la habitación**: mira a su alrededor como quieras. Mantén Options un segundo para traerla de
  nuevo frente a ti.
- **Tu tamaño y tu distancia**: Tamaño de la pantalla (36 a 72 grados de ancho), Distancia (1, 2 o 4 m) y Pantalla
  (fija en la habitación o siguiendo la cabeza).
- **Alineación de los ojos** (Configuración > Pantalla): si el fondo de un juego se ve doble, mueve el control desde el
  menú del juego hasta que se alinee. Cada juego guarda la suya.
- **Toda la app en el visor**: la estantería y los menús también están ahí, las cajas de los juegos en 3D
  (Configuración > PS VR2 > Estantería en 3D, Fondo).
- **Apaga el visor** y el juego sigue en la TV.
- **Firmware**: el visor funciona del firmware 5.50 al 13.60. Con otro firmware, o sin visor, el juego se ve en la TV
  como siempre.

## Novedades

Las últimas mejoras de la interfaz, compartidas por todas las apps Station:

- **Portugués de Brasil** en todo: la traducción portuguesa es Português (Brasil), cada línea revisada.
- **El espacio libre de las unidades** se muestra en las consolas donde antes no se leía: se vuelve a leer con las llamadas de archivo del propio sistema, y nunca se adivina.
- **Configuración > Biblioteca**: Fondo y Ordenar por están junto a Tema, en el grupo Estantería arriba.
- **Una interfaz para todas las apps**: la de StereoStation es la que comparten todas las apps Station, usada también como estantería de un port de Supermodel (Sega Model 3) en curso, así que todas reciben las mismas correcciones.

## Cómo funcionaban las gafas 3D

<p align="center">
  <img src="shutter-glasses.svg" width="85%" alt="Cómo funcionan las gafas con obturadores LCD: la TV muestra la imagen del ojo izquierdo mientras la lente derecha está oscura, y luego la del ojo derecho mientras la izquierda está oscura">
</p>

- **Dos imágenes, una pantalla**: un juego en 3D dibuja cada escena dos veces, una para cada ojo, desde ángulos un poco
  distintos, y las muestra una tras otra: izquierda, derecha, izquierda, derecha, una por campo de televisión, 60
  campos por segundo (50 en las TV europeas).
- **Lentes que se oscurecen**: cada lente de las gafas es un pequeño panel LCD. Con voltaje se vuelve negra; sin él, es
  transparente.
- **Al ritmo del juego**: el juego le dice a las gafas qué imagen está en pantalla. Las SegaScope se conectan a la
  ranura de tarjetas de Master System, el Famicom 3D System al puerto de expansión de Famicom. Los juegos de arcade
  tenían los obturadores integrados en el gabinete. Mientras está la imagen del ojo izquierdo, la lente derecha está
  oscura, y al revés.
- **El cerebro hace el resto**: cada ojo solo ve su propia imagen, y el cerebro une las dos en una sola imagen con
  profundidad.
- **El problema**: cada ojo ve solo 30 campos por segundo (25 en Europa), con negro entre ellos, así que la imagen
  parpadea. En un visor PS VR2, StereoStation muestra las dos imágenes a la vez, una a cada ojo, así que no hay
  parpadeo.

## Juegos en 3D compatibles

Estos son todos los juegos en 3D que salieron para estas consolas, y los de arcade con obturadores o espejo:

- **Se encuentran por el nombre del archivo**: deja el título del juego en el nombre de su archivo, por ejemplo
  `Rad Racer (USA).nes` o `Highway Star (Japan).nes`, y los nombres de MAME para los zips de arcade (`subroc3d.zip`).
  Solo estos juegos aparecen en la estantería; cualquier otro juego de la carpeta se deja fuera.
- **3D desde el inicio**: algunos juegos empiezan en 2D y esperan a que actives el 3D con un botón. StereoStation lo
  activa por ti.

### Master System: SegaScope 3-D Glasses

| Juego | Lo que hace StereoStation |
|---|---|
| Blade Eagle 3-D | Nada más: es 3D desde el inicio |
| Maze Hunter 3-D | Nada más: es 3D desde el inicio |
| Out Run 3-D | Nada más: es 3D desde el inicio |
| Poseidon Wars 3-D | Nada más: es 3D desde el inicio |
| Space Harrier 3-D | Nada más: es 3D desde el inicio |
| Zaxxon 3-D | Nada más: es 3D desde el inicio |
| Missile Defense 3-D | Es 3D desde el inicio. Se juega con la pistola Light Phaser de Sega: StereoStation conecta una por ti, apuntada inclinando el control (ver *Light Phaser*, más abajo) |
| Line of Fire | Su modo 3D está oculto: hay que mantener los botones 1 y 2 al encender la consola. StereoStation lo hace por ti, así que no pulses nada hasta la pantalla de título |

### Famicom: Famicom 3D System

| Juego | Sistema | Lo que hace StereoStation |
|---|---|---|
| Attack Animal Gakuen | Famicom | Nada más: es 3D desde el inicio |
| Cosmic Epsilon | Famicom | Nada más: es 3D desde el inicio |
| Falsion | Disk System | Nada más: el 3D ya viene elegido en la pantalla de título |
| Highway Star (el Rad Racer japonés) | Famicom | Activa el 3D del juego durante las carreras. Se queda apagado en los menús y en el mapa del recorrido, que se ven mal en 3D |
| JJ (Tobidase Daisakusen Part II) | Famicom | Activa el 3D del juego desde el inicio |
| Famicom Grand Prix II: 3D Hot Rally | Disk System | Activa el 3D del juego. El juego dibuja su barra de estado solo para el ojo derecho, así que StereoStation la copia al izquierdo |
| Fuuun Shourin Ken: Ankoku no Maou | Disk System | Activa el 3D del juego desde el inicio (normalmente se mantiene A al pulsar Start en la pantalla de título) |

### NES y Disk System: gafas rojo y azul

- **Cómo funcionan**: estos juegos muestran una imagen roja para el ojo izquierdo y una azul para el derecho, una tras
  otra.
- **Lo que hace StereoStation**: envía los cuadros rojos al ojo izquierdo y los azules al derecho, todos en gris. Tienes
  el 3D sin el parpadeo ni las lentes de colores.
- **De vuelta al color**: cuando el juego sale de su modo 3D, la imagen vuelve a la normalidad.

| Juego | Sistema | Lo que hace StereoStation |
|---|---|---|
| 3-D WorldRunner | NES | Activa el 3D del juego desde el inicio y separa los cuadros rojos y azules |
| Rad Racer | NES | Activa el 3D del juego durante las carreras (como en Highway Star) y separa los cuadros rojos y azules. Rad Racer II no tiene 3D y se deja como está |
| Tobidase Daisakusen | Disk System | El 3-D WorldRunner japonés: lo mismo |

### Orb-3D (NES): el efecto Pulfrich

- **Cómo funciona**: Orb-3D venía con gafas de una lente clara y otra oscura. La lente oscura hace que ese ojo lo vea
  todo una fracción de segundo tarde, así que lo que se mueve de lado parece más cerca o más lejos.
- **Lo que hace StereoStation**: lo mismo sin la lente oscura. El ojo derecho ve la imagen de dos cuadros antes (1/30
  de segundo), y los dos ojos reciben la imagen completa y luminosa.

### Arcade: gafas con obturadores y un espejo

Cuatro juegos de arcade se hicieron en 3D. Se juegan con un tercer emulador, [MAME](https://www.mamedev.org/) (0.289),
compilado solo con estos cuatro juegos.

| Juego | Zip | Su 3D | Lo que hace StereoStation |
|---|---|---|---|
| SubRoc-3D (Sega, 1982) | `subroc3d.zip` | Un visor de periscopio en el gabinete, con obturadores al ritmo de la pantalla | Cada cuadro al ojo para el que el juego lo dibujó; la opción 3D del juego activada |
| 3-D Thunder Ceptor II (Namco, 1986) | `tceptor2.zip`, con `tceptor.zip` al lado | Gafas con obturadores LCD en el gabinete | Lo mismo |
| Continental Circus (Taito, 1987) | `contcirc.zip`, `contcircu.zip`, `contcircua.zip`, `contcircj.zip` | Gafas con obturadores LCD en el gabinete | Lo mismo, una vez que empieza la carrera |
| Wyvern F-0 (Taito, 1985) | `wyvernf0.zip`, `wyvernf0a.zip` | Dos monitores mezclados con un espejo semitransparente: el suelo en uno, tu avión y los enemigos aéreos flotando encima en el otro | Dibuja los dos monitores por separado y acerca la capa aérea, como en el gabinete |

- **Los zips**: los sets de MAME 0.289, con los nombres de MAME, como arriba.
- **Un juego por título**: los otros sets de un juego (los de Continental Circus para el mundo, EE. UU. y Japón) son un
  solo juego en la estantería. Al empezar, un menú pregunta qué versión, ya en el set Mundo o EE. UU.
- **Los sonidos de SubRoc-3D son samples**: pon el set de samples `subroc3d.zip` de MAME en una carpeta `samples` junto
  al zip del juego (o en `/data/StereoStation/samples/`). Sin él, el juego no tiene sonido.
- **En la estantería**: una pestaña Arcade, cada juego en un póster (su flyer), y su gabinete cuando lo inicias, si tus
  imágenes descargadas tienen uno.
- **Controles**: un toque en el panel táctil inserta una moneda, Options es Start. Continental Circus se maneja con el
  stick izquierdo, R2 acelera y L2 frena.

## Lo destacado

- **3D también sin visor** (Configuración > Pantalla > Vista 3D): gafas rojo/cian o rojo/azul, el modo lado a lado de
  una TV 3D, la visión cruzada (no recomendada: cansa la vista) o 2D en cualquier TV.
- **Una estantería de cajas de verdad** en 3D, cada una a su tamaño real: estuches de Master System, cajas de cartón de
  NES, las cajas más pequeñas de Famicom y los estuches transparentes del Disk System con el disquete amarillo dentro.
  Al empezar un juego, su cartucho se desliza hacia fuera o el estuche del Disk System se abre. Los juegos de arcade se
  muestran de pie como pósteres, sus flyers.
- **La Light Phaser** para Missile Defense 3-D, apuntada inclinando el control, con su mira también en el visor.
- **Pestañas**: Sega, Nintendo, Arcade y por región; la pestaña elegida dice cuántos juegos tiene.
- **Los detalles de cada juego**: quién lo hizo y cuándo, su sistema, su tipo de 3D y unas líneas sobre él.
- **Carga rápida del disquete**: las pantallas de carga y los cambios de cara del Disk System pasan unas diez veces más
  rápido.
- **Guardado en disquete**: lo que los juegos del Disk System escriben en sus disquetes (los mejores tiempos de 3D Hot
  Rally) se conserva solo, como `<juego>.ips` en la carpeta de partidas guardadas. Ninguno de los cartuchos 3D tiene
  guardado con batería.
- **Estados guardados**, avance rápido, capturas de pantalla, cronómetro de speedrun, configuración por juego, perfiles
  y tiempo de juego.
- **Juegos en servidores NFS**, en memorias USB y en el almacenamiento extendido, además de en la consola.
- En inglés, francés, portugués de Brasil, español y japonés.

## También en la app

- **Tus imágenes descargadas**: portadas, reversos de caja, capturas, pantallas de título y logotipos ya descargados con
  Skraper, Skyscraper, ES-DE o RetroArch, junto a tus juegos, se usan en las cajas y en los detalles de cada juego
  (Configuración > Biblioteca > Usar las imágenes ya descargadas junto a los juegos) (ver *Portadas: descarga las de tus
  juegos con Skraper*).
- **Portadas descargadas**: portadas, pantallas de título e imágenes de juego de libretro-thumbnails, para lo que no
  tengan tus imágenes descargadas (ver *Portadas*).
- **Nombres limpios**: las etiquetas del nombre del archivo se quitan, así que
  `Highway Star (Japan) (En) (Famicom 3D System)` y `Rad Racer (1987-10)(Nintendo)(US)` se muestran como `Highway Star`
  y `Rad Racer`. La región se muestra bajo el nombre; para un archivo sin región en el nombre, es la región donde salió
  el juego.
- **Configuración desde tu teléfono**: cada opción también está en una página del navegador de tu teléfono o
  computadora, en la misma red (actívala en Configuración > Sistema > Configuración desde tu teléfono y escanea su
  código QR); la configuración del primer inicio también se puede hacer desde ahí, una página a la vez (cada una termina
  con Continue, la última con Done). Un nuevo recurso NFS empieza con el servidor y la carpeta del anterior, como en la
  consola.
- **Ocho temas**: los cuatro de StereoStation (Stereo, el espacio profundo y el azul del logo; Anaglyph, claro, rojo y
  cian; SegaScope, negro y rojo sobre una cuadrícula brillante; Famicom 3D, rojo intenso y dorado, sobre piedra) y
  Arcade, Bubblegum, Midnight y Terminal, cada uno con sus colores, fuentes y estantería.

## Lo que necesitas

- **Una PS5 con jailbreak** con [etaHEN](https://github.com/etaHEN/etaHEN) y kstuff cargados.
- **[ShadowMountPlus](https://github.com/drakmor/ShadowMountPlus)**, cargado en cada arranque: pone StereoStation en la
  pantalla de inicio desde `/data/homebrew/PPSA98648/`.
- **Un cliente FTP**, como el servidor FTP de etaHEN en el puerto 2121 con FileZilla.
- **Tus propios juegos**, volcados de cartuchos, disquetes y placas de arcade que tengas: `.sms` (o `.bin`), `.nes`
  (o `.unf`) y `.fds`, comprimidos o no, y los juegos de arcade como zips de MAME 0.289.
- **Un visor PS VR2**, para el 3D para el que se hizo (o una TV 3D, o gafas anaglifo).
- **Para los juegos del Disk System, la BIOS del Disk System**, volcada del tuyo: `disksys.rom`. Los juegos de Master
  System, NES y Famicom no necesitan ninguna.

> **StereoStation no incluye ninguna BIOS, juego ni otro dato con derechos de autor, y no se proporcionará ninguno.**

## Archivos BIOS

Ponla en `/data/StereoStation/bios/`:

| | Archivo | Para |
|---|---|---|
| **Necesaria** para los juegos del Disk System | `disksys.rom` (la BIOS del Famicom Disk System, 8 KB) | juegos del Famicom Disk System (`.fds`) |

## Primeros pasos

1. **Descarga** `StereoStation-PS5-v<versión>.zip` (por ejemplo `StereoStation-PS5-v0.1.0.zip`) desde la
   [última versión](https://github.com/JJBurtenshaw/StereoStation-PS5/releases/latest) y extráelo: contiene la carpeta
   `PPSA98648`.
2. **Instala la app**: copia la carpeta `PPSA98648` a `/data/homebrew/` por FTP y luego pon sus permisos en `777` (en
   FileZilla: clic derecho en la carpeta → *Permisos de archivo* → `777`, aplicando a las subcarpetas). Sin esto, la PS5
   dice *"No se puede iniciar el juego o la aplicación"* (CE-107750-0).
3. **Reinicia ShadowMountPlus** (o la consola). StereoStation aparece en la pantalla de inicio.
4. **Abre StereoStation una vez.** Crea sus carpetas en `/data/StereoStation/` y abre una configuración breve: el idioma,
   la página de PS VR2 y luego toda la configuración desde el navegador de tu teléfono o computadora (escanea el código
   QR que muestra y luego *Configuración terminada*) o las páginas una a una en la consola. Pulsar X en cada página
   mantiene las opciones habituales.
5. **Añade la BIOS del Disk System** (para los juegos del Disk System) a `/data/StereoStation/bios/`, como
   `disksys.rom`.
6. **Añade tus juegos** a `/data/StereoStation/games/`, todos juntos o en carpetas tuyas:
   ```text
   /data/StereoStation/games/Space Harrier 3-D (USA, Europe).sms
   /data/StereoStation/games/Rad Racer (USA).nes
   /data/StereoStation/games/Tobidase Daisakusen (Japan).fds
   /data/StereoStation/games/subroc3d.zip
   ```
7. **Reinicia StereoStation.** La estantería se abre con tus juegos y se descargan sus portadas. Mejor aún: descarga
   sus portadas reales con Skraper (*Portadas: descarga las de tus juegos con Skraper*, más abajo).

### Carpetas

```text
/data/homebrew/PPSA98648/     la app
/data/StereoStation/
├── games/                    tus juegos, todos juntos o en carpetas tuyas
├── bios/                     disksys.rom, para los juegos del Disk System
├── samples/                  subroc3d.zip, los samples de SubRoc-3D, si no están junto al juego
├── saves/                    lo que los juegos del Disk System escriben en sus disquetes: <juego>.ips
├── states/                   estados guardados
├── covers/                   tus propias imágenes de portada
├── logs/                     el registro de la sesión (envíalo con los reportes de errores)
└── StereoStation.ini         configuración
```

También se leen: en memorias USB y en el almacenamiento extendido (`/mnt/usb0` a `/mnt/usb7`, `/mnt/ext0`,
`/mnt/ext1`) una carpeta `stereo/` o `StereoStation/` (Configuración > Sistema > Carpeta de juegos en unidades), y los
recursos NFS de Configuración > Sistema > Recursos compartidos NFS.

## Portadas: descarga las de tus juegos con Skraper

Tus juegos se ven mejor con sus portadas reales, así que, si puedes, descarga sus imágenes con
[Skraper](https://www.skraper.net/) (imágenes de [ScreenScraper](https://www.screenscraper.fr/)) y deja su carpeta
`media` junto a tus juegos: en la carpeta de los juegos o en la de arriba. StereoStation la usa antes que todo lo que
descarga, incluso con las descargas apagadas, desde la consola, una unidad o un recurso NFS (Configuración > Biblioteca
> Usar las imágenes ya descargadas junto a los juegos, activado por defecto). Elige estos medios en Skraper (aquí para
OutRun). Los nombres de las carpetas de Skraper no siempre dicen lo que contienen, así que la tabla de abajo da la
carpeta de cada uno y dónde la usa StereoStation.

<p align="center">
  <img src="../../../docs/screenshots/skraper-media.png" width="100%" alt="Los medios de Skraper para OutRun: Box 2D, Box 2D (back), Box 2D (side), Support, Screenshot, Title screenshot y Wheel">
</p>

Ajusta el tamaño de imagen de Skraper para que quepa en 1920×1080, manteniendo la proporción. Los escaneos grandes de
cajas quedan entonces en 1080 píxeles de alto, lo máximo que usa StereoStation, y las imágenes más pequeñas se quedan
como están en ScreenScraper (nunca se agrandan).

<p align="center">
  <img src="../../../docs/screenshots/skraper-resize.png" width="63%" alt="El tamaño de imagen de Skraper: ancho 1920, alto 1080, mantener la proporción">
</p>

| En Skraper | Carpeta en `media` | Qué tiene | Dónde se ve |
|---|---|---|---|
| Box 2D | `box2dfront` (o `covers`), o `images` en el formato Recalbox de Skraper (junto a una carpeta `mix`, o con un checksum en el nombre) | frentes de caja (el flyer de un juego de arcade) | el frente de cada caja en la estantería (el póster de un juego de arcade) |
| Box 2D (back), Box 2D (side) | `boxes` (o `box2dback`, `box2dside`, `box2dtop`) | reversos y laterales de las cajas | L3 gira una caja para mostrar su reverso; el lateral va en su lomo (Configuración > Biblioteca > Reverso de las cajas, Lomos) |
| Support | `support` | **escaneos de cartuchos y disquetes** (el gabinete de un juego de arcade) | el cartucho que sale de la caja al empezar un juego (el gabinete de un juego de arcade, al empezar o con Mostrar el gabinete) |
| Screenshot | `screenshot` | capturas de juego | los detalles de un juego |
| Title screenshot | `screenshottitle` (o `sstitle`) | pantallas de título | los detalles de un juego |
| Wheel | `wheels` (o `wheel`) | logotipos | junto al nombre del juego elegido (Configuración > Biblioteca > Logotipos de los juegos) |

Las carpetas de ES-DE (`covers`, `backcovers`, `physicalmedia`, `screenshots`, `titlescreens`, `marquees`) y de
RetroArch (`Named_Boxarts`, `Named_Snaps`, `Named_Titles`) también funcionan. Lo que falte se descarga de
libretro-thumbnails cuando Configuración > Biblioteca > Descargar portadas faltantes está activado: las de Master
System, NES (también los cartuchos de Famicom), Disk System y los flyers de arcade.

## Controles

| DualSense | Master System | NES y Famicom |
|---|---|---|
| Cruceta (y el stick izquierdo, si Stick izquierdo como cruceta está activado) | Cruceta | Cruceta |
| X, Círculo | 1, 2 | B, A |
| Panel táctil (un toque) | Pausa (en la consola) | Select |
| Options | 1 (los juegos empiezan con él) | Start |

**Light Phaser:** Missile Defense 3-D recibe la pistola solo (Configuración > Controles > Pistola de luz). Apunta el
DualSense a la pantalla para apuntar (sensor de movimiento), R2 dispara, mantén L2 o Cuadrado para apuntar fuera de la
pantalla, R3 vuelve a centrar la mira. La mira se dibuja en la imagen del juego, así que también se ve en el visor.

**Juegos de arcade:** un toque en el panel táctil inserta una moneda, Options es Start, X y Círculo son los botones 1
y 2 del juego. Continental Circus se maneja con el stick izquierdo, R2 acelera y L2 frena.

**Durante una partida**, mantén el panel táctil y pulsa: R2 avance rápido, Cuadrado captura de pantalla, Triángulo
iniciar/pausar el cronómetro, Círculo reiniciarlo. El menú del juego (estados guardados, configuración) se abre con los
botones elegidos en Configuración > Controles > Menú del juego: panel táctil + R3, L3 + R3 u Options + panel táctil. En
el visor, mantén Options un segundo para traer la pantalla frente a ti.

## Opciones que conviene conocer

- **Configuración > PS VR2**: Usar PS VR2, el tamaño y la distancia de la pantalla, fija en la habitación o siguiendo
  la cabeza, la estantería en 3D y su fondo.
- **Configuración > Pantalla**: la vista 3D en la TV (2D, rojo/cian, rojo/azul, TV 3D, visión cruzada) y la Alineación
  de los ojos, por juego, para un fondo que se ve doble.
- **Configuración > Sistema**: Carga rápida del disquete (activada por defecto), los recursos NFS.
- **Configuración > Controles**: la Light Phaser (Automática, activada o desactivada) y su mira.
- **Configuración > Biblioteca**: los logotipos de los juegos, los reversos de las cajas, la animación del cartucho.
- **Por juego**: pulsa los gatillos izquierdo y derecho arriba en Configuración para cambiar una opción solo para un
  juego.
- **Configuración > Sistema > Restablecer configuración de fábrica**: toda la configuración como cuando se instaló
  StereoStation, y la configuración propia de cada juego eliminada (tus juegos, partidas guardadas y estados guardados
  se quedan). Pregunta antes. Tras una actualización tu configuración se conserva; esta es la vuelta atrás si algo sale
  mal.

## Limitaciones conocidas

- El visor necesita un firmware del 5.50 al 13.60 (probado en 13.40). Con otro firmware, el juego se ve en la TV.
- Los juegos en 3D se encuentran por el nombre del archivo: un juego renombrado sin su título no aparece (los juegos de
  arcade: por el nombre de su zip).
- Todavía sin trucos, rebobinado ni run-ahead.
- Los estados guardados pertenecen a la versión del emulador que los hizo: los de otra versión de StereoStation pueden
  no cargar. Las partidas guardadas siempre se conservan.

## Compilar desde el código fuente

En Linux o WSL (Ubuntu 24.04):

```bash
sudo apt install clang-18 lld-18 llvm-18 make ninja-build ccache pkg-config python3 python3-venv tar unzip wget curl cmake gh
gh auth login                                            # la compilación descarga el controlador Vulkan de la PS5 con gh
git clone <este repositorio> StereoStation && cd StereoStation
SYSTEM=stereo tools/station/build-one.sh                 # -> dist/PPSA98648/ y StereoStation-PS5-v<versión>.zip
```

La compilación clona Gearsystem (`~/Gearsystem`), Mesen (`~/Mesen`) y MAME (`~/MAME`, el de libretro) junto al
repositorio, en los commits con los que se probó esta versión, y de MAME compila solo los drivers de los cuatro juegos
de arcade (`tools/build-mame.sh`, unos 1000 archivos: tarda). `tests/stereo_cores_test.c` ejecuta Gearsystem y Mesen en
una PC y cuenta los cuadros de cada ojo; `tests/mame_stereo_test.c` hace lo mismo con los juegos de arcade.
[`docs/STEREOSTATION-3D.md`](../../../docs/STEREOSTATION-3D.md) explica cómo funciona cada tipo de 3D en el código (en
inglés).

## Créditos

- **StereoStation-PS5**: JJBurtenshaw.
- **[Gearsystem](https://github.com/drhelius/Gearsystem)**, el emulador de Master System, con su soporte de las
  SegaScope 3-D Glasses: Ignacio Sanchez (drhelius).
- **[Mesen](https://github.com/SourMesen/Mesen)**, el emulador de NES y Famicom: Sour.
- **[MAME](https://www.mamedev.org/)** ([el de libretro](https://github.com/libretro/mame)), el emulador de arcade: el
  equipo de MAME, bajo la GPL (versión 2 o posterior).
- **[SwanStationPS5](https://github.com/darkxex/SwanStationPS5)**, la interfaz: AngelXex.
- **PS VR2**: la biblioteca del visor, hmd2, de [Photo Splat VR](https://github.com/Papyszoo/photo-splat-vr), de
  Papyszoo. En ella: la preparación del visor y el envío de cuadros de [PS5VR](https://github.com/theghostonline/PS5VR)
  (Husam Osman); el ritmo de los cuadros de [HLA-PSVR2](https://theghostonline.dev/theghostonline/HLA-PSVR2)
  (theghostonline); y la disposición en mosaico de la memoria de los búferes de los ojos, del renderizador por CPU de
  [ps5-vulkan](https://github.com/mpereiraesaa/ps5-vulkan) (mpereiraesaa), que el dibujo de los ojos de StereoStation
  también usa.
- **Fuentes de los temas**: Space Grotesk, Outfit, Tomorrow y Jura, SIL Open Font License 1.1.
- Todo lo demás, con su licencia: [`systems/stereo/THIRD-PARTY.txt`](../THIRD-PARTY.txt).

**Hecho con IA.** Los cambios de StereoStation a SwanStationPS5 se escribieron con Claude, de Anthropic, dirigidos y
probados en una PS5 y un PS VR2 por JJBurtenshaw. El logo y el fondo de la pantalla de inicio se hicieron con generación
de imágenes por IA.

## Aviso legal

StereoStation es software libre bajo la GNU General Public License v3 o posterior ([`LICENSE`](../../../LICENSE)), igual
que Gearsystem, Mesen y SwanStationPS5; MAME está bajo la GPL v2 o posterior. No se incluye ninguna BIOS ni juego: usa
tus propios volcados. No está afiliado a Sega, Nintendo, Namco, Taito ni Sony. Sega, Master System y SegaScope son
marcas de Sega; Nintendo, NES, Famicom y Famicom Disk System son marcas de Nintendo; Namco es una marca de Bandai Namco
Entertainment; Taito es una marca de Taito Corporation; PlayStation, PS5 y PS VR2 son marcas de Sony Interactive
Entertainment.
