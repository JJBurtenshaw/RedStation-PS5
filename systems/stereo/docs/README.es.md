<p align="center"><img src="../art/stereostation-logo.png" width="240" alt="Logotipo de StereoStation"></p>

# StereoStation-PS5

**Los juegos en 3D de Master System y NES, en 3D de verdad, para PS5 con jailbreak**, por JJBurtenshaw.

[English](../../../README.md) · [Français](README.fr.md) · [Português](README.pt.md) · Español · [日本語](README.ja.md)

A finales de los años 80, Sega y Nintendo vendieron gafas 3D: las SegaScope 3-D Glasses para Master System y, en Japón,
el Famicom 3D System, gafas con obturadores que mostraban a cada ojo su propia imagen, fotograma a fotograma. Se hicieron
un puñado de juegos para ellas, y algunos juegos estadounidenses de NES hacían lo mismo con lentes de colores o con una
sola lente oscura. StereoStation ejecuta esos juegos con dos emuladores precisos,
[Gearsystem](https://github.com/drhelius/Gearsystem) (Master System) y [Mesen](https://github.com/SourMesen/Mesen) (NES y
Famicom), dentro de la interfaz de [SwanStationPS5](https://github.com/darkxex/SwanStationPS5) de AngelXex, y mantiene
los dos ojos separados hasta la pantalla: en un visor PS VR2, en una TV 3D, con gafas anaglifo o en 2D en cualquier TV.
Todos los demás juegos de Master System y NES también funcionan, en 2D.

> **Versión 0.1: un primer vistazo.** Los juegos 3D de abajo están probados en un PC; las pruebas en la PS5 y en un
> visor PS VR2 están en curso.

## La precisión, lo primero

- **El 3D de los propios juegos**: nada se adivina, se dibuja dos veces ni se añade. Cada imagen que ve un ojo es una que
  el juego dibujó para ese ojo, en el momento en que la dibujó.
- **Cada fotograma para su ojo**: las gafas pasaban de un ojo al otro 60 veces por segundo, así que cada ojo veía 30.
  StereoStation muestra a cada ojo todas las imágenes dibujadas para él, y nunca una pensada para el otro ojo.
- **Dos emuladores conocidos por su precisión**: Gearsystem (Ignacio Sanchez) para Master System y Mesen (Sour) para NES,
  Famicom y Famicom Disk System, cada uno como núcleo libretro, elegido según el archivo del juego.
- **Los emuladores tal como son**: el soporte de las SegaScope del propio Gearsystem se usa sin cambios. Mesen solo se
  cambia en un punto, para anotar lo que los juegos del Famicom 3D System les dicen a sus gafas
  (`tools/build-mesen.sh`, `cores/mesen/patches/`).

## Los juegos, uno por uno

Estos son todos los juegos estereoscópicos hechos para las gafas 3D de las dos consolas hasta 1991. El juego se reconoce
por el nombre de su archivo (tal como lo muestra la estantería), así que deja el título en él: `Rad Racer (USA).nes`,
`Highway Star (Japan).nes`.

### Master System: las SegaScope 3-D Glasses

Antes de dibujar cada fotograma, un juego SegaScope escribe en el puerto de las gafas (dirección `$FFF8`) qué obturador
abrir. Gearsystem vigila esa escritura y entrega cada fotograma a su ojo; StereoStation guarda la última imagen de cada
ojo y muestra las dos juntas. En todos los juegos de Master System, además, se oculta la columna vacía que la mayoría de
los juegos deja a la izquierda de la pantalla, y la imagen tiene la forma 4:3 de una TV.

| Juego | Qué hace StereoStation |
|---|---|
| Blade Eagle 3-D | nada más: en 3D desde el principio |
| Maze Hunter 3-D | nada más: en 3D desde el principio |
| Out Run 3-D | nada más: en 3D desde el principio |
| Poseidon Wars 3-D | nada más: en 3D desde el principio |
| Space Harrier 3-D | nada más: en 3D desde el principio |
| Zaxxon 3-D | nada más: en 3D desde el principio |
| Missile Defense 3-D | en 3D desde el principio; se apunta con la pistola Light Phaser, que StereoStation todavía no tiene, así que se puede ver en 3D pero no jugar |
| Line of Fire | tiene un modo 3D oculto que se elige manteniendo los botones 1 y 2 al encender la consola: StereoStation los mantiene por ti durante el primer segundo y medio (90 fotogramas), así que no pulses nada hasta que aparezca el título |

### Famicom: el Famicom 3D System

Un juego del Famicom 3D System cambia los obturadores de las gafas con la línea OUT1 del puerto del mando (el bit 1 de
cada escritura en `$4016`). El Mesen modificado anota esa línea en cada fotograma que dibuja, así que StereoStation sabe
para qué ojo es el fotograma y se lo da a ese ojo. Varios de estos juegos empiezan en 2D y solo activan su 3D con un
botón. StereoStation lo activa por ti, manteniendo activada en la memoria del juego su propia opción de 3D, así que
todos se juegan en 3D.

| Juego | Sistema | Qué hace StereoStation |
|---|---|---|
| Attack Animal Gakuen | Famicom | nada más: en 3D desde el principio |
| Cosmic Epsilon | Famicom | nada más: en 3D desde el principio |
| Falsion | Famicom Disk System | nada más: "3 Dimension Play" ya está elegido en su pantalla de título |
| Highway Star (el Rad Racer japonés) | Famicom | el 3D del juego se activa con Select durante una carrera: StereoStation mantiene su opción de 3D (`$E0`) activada mientras hay una carrera (`$33` vale 1) y desactivada entre carreras, donde los menús y el mapa del circuito se verían mal con ella |
| JJ (Tobidase Daisakusen Part II) | Famicom | el 3D del juego se activa con Select: StereoStation mantiene su opción de 3D (`$2A`) activada desde el principio; el título y la demo no cambian |
| Famicom Grand Prix II: 3D Hot Rally | Famicom Disk System | el 3D del juego se activa con Select durante una carrera: StereoStation mantiene activadas sus dos opciones de 3D (`$32`, `$33`) |
| Fuuun Shourin Ken: Ankoku no Maou | Famicom Disk System | su 3D se elige manteniendo A al pulsar Start en la pantalla de título: StereoStation mantiene su opción de 3D (`$C6`) activada desde el principio; la introducción, el título y las pantallas de la historia no cambian |

### NES y Disk System: rojo y azul por turnos

Los estadounidenses 3-D WorldRunner y Rad Racer venían con gafas de cartón rojas y azules en lugar de gafas con
obturadores. En su modo 3D dibujan una imagen roja para el ojo izquierdo y luego una cian (verde y azul) para el derecho,
por turnos, 60 veces por segundo; las gafas y la persistencia de la pantalla hacían el resto. El japonés Tobidase
Daisakusen, en Disk System, hace lo mismo.

StereoStation observa lo rojo que es cada fotograma. Cuando el rojo sube y baja fotograma tras fotograma (seis turnos
seguidos), sabe que el juego está en su modo 3D y da el fotograma rojo al ojo izquierdo y el cian al derecho, cada uno
en gris (hecho a partir de su color más intenso, así que el color de la lente desaparece y los dos ojos quedan igual de
claros). El 3D funciona entonces sin parpadeo y sin lentes de colores: en el visor, en una TV 3D o con las vistas
anaglifo. Unos fotogramas después de que el juego salga de su modo 3D, la imagen vuelve a los dos ojos, en color.

| Juego | Sistema | Qué hace StereoStation |
|---|---|---|
| 3-D WorldRunner | NES | el 3D del juego se activa con Select: StereoStation mantiene su opción de 3D (`$2A`) activada desde el principio; los fotogramas rojos y azules van cada uno a su ojo, en gris |
| Rad Racer | NES | el 3D del juego se activa con Select durante una carrera: StereoStation lo mantiene activado durante las carreras (`$E0` mientras `$33` vale 1), como en Highway Star; los fotogramas rojos y azules van cada uno a su ojo, en gris. Rad Racer II no tiene 3D y se deja como está |
| Tobidase Daisakusen | Famicom Disk System | como 3-D WorldRunner, que es lo que es: `$2A` mantenido activado, los fotogramas rojos y azules a cada ojo, en gris |

### Orb-3D: el efecto Pulfrich

Orb-3D (NES) venía con unas gafas de lente izquierda transparente y lente derecha oscura, y nada en el juego se dibuja
dos veces. Se basa en el efecto Pulfrich: el ojo detrás de una lente oscura recibe menos luz, y el cerebro tarda un poco
más en ver una imagen oscura que una clara, así que el ojo derecho lo ve todo un instante después que el izquierdo. Todo
lo que se mueve de lado queda entonces en un sitio un poco distinto para cada ojo, y esa diferencia se percibe como
profundidad: en un sentido sale de la pantalla, en el otro se hunde en ella. Orb-3D mantiene su Orb oscilando de un lado
a otro para que su profundidad no deje de cambiar.

StereoStation hace con el tiempo lo que la lente hacía con la luz: el ojo izquierdo ve el fotograma que el juego acaba de
dibujar y el derecho el de dos fotogramas antes (1/30 de segundo), los dos con todo su brillo y en color. No hace falta
lente oscura, el retraso es el mismo para todos (con gafas de verdad depende de la lente y de la luz de la habitación), y
funciona en el visor, en una TV 3D y con las vistas anaglifo.

### Todos los demás juegos

Todos los demás juegos de Master System, NES, Famicom y Famicom Disk System funcionan como siempre, en 2D (la misma imagen
en los dos ojos en el visor). Los juegos de Disk System piden de vez en cuando una cara del disquete: Mesen pone la que
el juego pide.

## Las vistas 3D

Configuración > Pantalla > Vista 3D elige cómo te llegan los dos ojos:

| Vista | Para | Lo que ves |
|---|---|---|
| **PS VR2** (Configuración > PS VR2) | un visor PS VR2 | cada ojo su propia imagen, en una pantalla que flota en la oscuridad |
| **2D** | cualquier TV | la imagen del ojo izquierdo, plana |
| **Gafas rojo/cian**, **Gafas rojo/azul** | gafas anaglifo | los dos ojos a la vez, en 3D |
| **TV 3D** | una TV o monitor 3D en modo lado a lado | los dos ojos lado a lado, cada uno en su mitad de la pantalla |
| **Ojos cruzados** | tus propios ojos | los dos lado a lado, la imagen del ojo derecho a la izquierda: cruza los ojos hasta que se junten. No recomendado, porque cansa la vista |

Con Usar PS VR2 activado, el 3D es el del visor: Vista 3D se bloquea y la TV muestra la imagen 2D. Desactiva Usar PS VR2
para volver a elegir una vista para la TV.

**PS VR2**: activa Configuración > PS VR2 > Usar PS VR2 (o en la página PS VR2 del primer inicio). Siempre que haya un
visor conectado y encendido, el juego está en él, cada ojo en su propia pantalla en la oscuridad; la TV sigue mostrando
el juego. La pantalla se queda quieta en la habitación, delante de donde mirabas cuando se encendió el visor, así que
puedes girar la cabeza y mirar alrededor; mantén Options un segundo para traerla de nuevo delante de ti. Tamaño de la
pantalla (de 36 a 72 grados de ancho), Distancia (el 3D de los juegos queda delante y detrás de la pantalla) y Pantalla
(Fijo en la habitación, o Sigue tu cabeza) están al lado. La estantería y los menús también están en el visor, las cajas
de la estantería en 3D sobre negro (Configuración > PS VR2 > Estantería en 3D, Fondo). Apaga el visor y el juego sigue
en la TV.

## Lo que necesitas

- **Una PS5 con jailbreak** con [etaHEN](https://github.com/etaHEN/etaHEN) y kstuff cargados.
- **[ShadowMountPlus](https://github.com/drakmor/ShadowMountPlus)**, cargado en cada arranque: pone StereoStation en la
  pantalla de inicio desde `/data/homebrew/PPSA98648/`.
- **Un cliente FTP**, como el servidor FTP de etaHEN en el puerto 2121 con FileZilla.
- **Tus propios juegos**, volcados de cartuchos y disquetes que tengas: `.sms` (o `.bin`), `.nes` (o `.unf`), `.fds`,
  comprimidos en zip o no.
- **Solo para los juegos de Famicom Disk System**: su BIOS, `disksys.rom`, en `/data/StereoStation/bios/`.
- **Para el 3D**: un visor PS VR2, una TV o monitor 3D con modo lado a lado, o gafas rojo/cian o rojo/azul.

> **StereoStation no incluye juegos, BIOS ni otros datos con derechos de autor, y no se proporcionará ninguno.**

## Primeros pasos

1. **Descarga** `StereoStation-PS5-v<versión>.zip` de la
   [última versión](https://github.com/JJBurtenshaw/StereoStation-PS5/releases/latest) y descomprímelo: contiene la
   carpeta `PPSA98648`.
2. **Instala la app**: copia la carpeta `PPSA98648` a `/data/homebrew/` por FTP y pon sus permisos en `777` (en
   FileZilla: clic derecho en la carpeta → *Permisos de archivo* → `777`, incluyendo las subcarpetas).
3. **Reinicia ShadowMountPlus** (o la consola). StereoStation aparece en la pantalla de inicio.
4. **Abre StereoStation una vez.** Crea sus carpetas en `/data/StereoStation/` y abre una breve configuración, con su
   página de PS VR2.
5. **Añade tus juegos** a `/data/StereoStation/games/`, todos juntos o en carpetas tuyas, y `disksys.rom` a
   `/data/StereoStation/bios/` para los juegos de Disk System.
6. **Reinicia StereoStation.** La estantería se abre con tus juegos.

### Carpetas

```text
/data/homebrew/PPSA98648/     la app
/data/StereoStation/
├── games/                    tus juegos, todos juntos o en carpetas tuyas
├── bios/                     disksys.rom, para los juegos de Famicom Disk System
├── saves/                    partidas guardadas con pila: <juego>.sav
├── saves-export/             partidas exportadas desde la pantalla Partidas guardadas (.sav)
├── import/                   partidas .sav para importar
├── states/                   estados guardados
├── covers/                   tus propias imágenes de portada
├── logs/                     el registro de la sesión (envíalo con los informes de errores)
└── StereoStation.ini         configuración
```

También se leen: en memorias USB y almacenamiento ampliado (`/mnt/usb0` a `/mnt/usb7`, `/mnt/ext0`, `/mnt/ext1`) una
carpeta `stereo/` o `StereoStation/` (Configuración > Sistema > Carpeta de juegos en unidades), y los recursos
compartidos de Configuración > Sistema > Recursos compartidos NFS.

## La estantería

- **Cada juego en su propia caja, a su tamaño real**: un juego de Master System en su estuche de cierre, un juego de NES
  en su caja de cartón, un juego de Famicom en su caja japonesa más pequeña y un juego de Disk System en su estuche
  transparente, con la portada detrás del frontal y el disquete amarillo abajo. Al empezar un juego, su cartucho sale de
  la caja; el frontal del estuche de Disk System se abre hacia abajo y deja ver el disquete.
- **Pestañas**: Todos los juegos, Jugados recientemente, Favoritos, **Sega** (los juegos de Master System),
  **Nintendo** (los juegos de NES, Famicom y Disk System) y por región. L1 y R1 pasan de una a otra.
- **Nombres limpios**: los nombres al estilo TOSEC, como `Rad Racer (1987-10)(Nintendo)(US)`, se muestran como
  `Rad Racer (US)`; un juego de Disk System cuenta como japonés. Las etiquetas de cada juego dicen en qué viene:
  cartucho de Master System, cartucho de NES, cartucho de Famicom o disquete de Disk System.
- **Tus imágenes descargadas**: portadas, traseras de caja, capturas, pantallas de título y logotipos ya descargados con
  [Skraper](https://www.skraper.net/), Skyscraper, ES-DE o RetroArch y guardados junto a tus juegos se usan en las cajas
  y en los detalles de cada juego (Configuración > Biblioteca > Usar las imágenes ya descargadas junto a los juegos).
  StereoStation todavía no descarga imágenes: usa uno de esos programas para las portadas de tus juegos. El logotipo
  del juego aparece junto a su nombre (Configuración > Biblioteca > Logotipos de los juegos).

## Temas

Cuatro propios y cuatro compartidos:

| Tema | Aspecto |
|---|---|
| **Estéreo** (el predeterminado) | el espacio profundo y el azul del logotipo: las cajas sobre un suelo oscuro |
| **Anaglifo** | papel blanco y el rojo y el cian de las gafas: claro, las portadas en cuadrícula |
| **SegaScope** | el negro de las gafas SegaScope y el rojo de Master System: las cajas sobre una cuadrícula roja luminosa |
| **Famicom 3D** | el rojo intenso y el dorado de Famicom: las cajas sobre piedra |
| Arcade, Bubblegum, Midnight, Terminal | synthwave; colores de caramelo; negro puro para pantallas OLED; fósforo verde |

Cada uno tiene su propia fuente: Space Grotesk, Outfit, Tomorrow y Jura.

## Controles

| DualSense | Master System | NES y Famicom |
|---|---|---|
| Cruceta (o el stick izquierdo) | cruceta | cruceta |
| Equis, Círculo | 1, 2 | B, A |
| Create | | Select |
| Options | Pausa (en la consola) | Start |

**Durante una partida**, mantén el panel táctil y pulsa: R2 avance rápido, Cuadrado captura, Triángulo iniciar/pausar el
cronómetro, Círculo ponerlo a cero. El menú del juego (estados guardados, configuración) se abre con los botones elegidos
en Configuración > Controles > Menú del juego. En el visor, mantén Options un segundo para traer la pantalla delante de
ti.

## También en la app

- **Partidas guardadas**: la partida con pila de cada juego, escrita solo cuando el juego la cambia, en un hilo aparte
  para que el juego nunca espere al almacenamiento. La pantalla Partidas guardadas las lista, las exporta, las importa y
  las borra.
- **Estados guardados**, avance rápido, capturas, cronómetro de speedrun, ajustes por juego, perfiles y tiempo de juego.
- **Juegos en servidores NFS**, en memorias USB y almacenamiento ampliado, además de en la consola.
- **Configuración desde tu teléfono**: todos los ajustes están también en una página en el navegador de tu teléfono u
  ordenador, en la misma red (Configuración > Sistema > Configuración desde tu teléfono).
- En inglés, francés, portugués, español y japonés.

## Compilar desde el código fuente

En Linux o WSL (Ubuntu 24.04):

```bash
sudo apt install clang-18 lld-18 llvm-18 make ninja-build ccache pkg-config python3 python3-venv tar unzip wget curl cmake gh
gh auth login                                            # la compilación descarga el controlador Vulkan de la PS5 con gh
git clone <este repositorio> StereoStation && cd StereoStation
SYSTEM=stereo tools/station/build-one.sh                 # -> dist/PPSA98648/ y StereoStation-PS5-v<versión>.zip
```

La compilación clona Gearsystem (`~/Gearsystem`) y Mesen (`~/Mesen`) junto al repositorio, en los commits con los que se
probó esta versión. `tests/stereo_cores_test.c` ejecuta los dos emuladores en un PC y cuenta los fotogramas de cada ojo
(`tools/make-stereo-test-roms.py` crea dos pequeños cartuchos de prueba que muestran un color distinto en cada ojo).
[docs/STEREOSTATION-3D.md](../../../docs/STEREOSTATION-3D.md) explica (en inglés) cómo se detecta cada tipo de 3D y dónde
está el código.

## Créditos

- **StereoStation-PS5**: JJBurtenshaw.
- **[Gearsystem](https://github.com/drhelius/Gearsystem)**, el emulador de Master System, con su soporte de las
  SegaScope 3-D Glasses: Ignacio Sanchez (drhelius).
- **[Mesen](https://github.com/SourMesen/Mesen)**, el emulador de NES y Famicom: Sour.
- **[SwanStationPS5](https://github.com/darkxex/SwanStationPS5)**, la interfaz: AngelXex.
- **PS VR2**: la biblioteca del visor, hmd2, de [Photo Splat VR](https://github.com/Papyszoo/photo-splat-vr) de
  Papyszoo. En ella: la preparación del visor y el envío de fotogramas de [PS5VR](https://github.com/theghostonline/PS5VR)
  (Husam Osman); el ritmo de los fotogramas de [HLA-PSVR2](https://theghostonline.dev/theghostonline/HLA-PSVR2)
  (theghostonline); y la disposición en mosaico de la memoria de los ojos, del renderizador por CPU de
  [ps5-vulkan](https://github.com/mpereiraesaa/ps5-vulkan) (mpereiraesaa), que el dibujo de los ojos de StereoStation
  también usa.
- **Fuentes de los temas**: Space Grotesk, Outfit, Tomorrow y Jura, SIL Open Font License 1.1.
- Licencias de terceros: [THIRD-PARTY.txt](../THIRD-PARTY.txt).
