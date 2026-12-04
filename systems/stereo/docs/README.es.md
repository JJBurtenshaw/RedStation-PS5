<p align="center"><img src="../art/stereostation-logo.png" width="240" alt="Logotipo de StereoStation"></p>

# StereoStation-PS5

**Los juegos en 3D de Master System y NES, en 3D de verdad, en PS5 con jailbreak**, por JJBurtenshaw.

[English](../../../README.md) · [Français](README.fr.md) · [Português](README.pt.md) · Español · [日本語](README.ja.md)

- **Los juegos:** a finales de los 80, Sega vendía las SegaScope 3-D Glasses para Master System, y Nintendo el Famicom
  3D System en Japón. Algunos juegos estadounidenses de NES usaban en su lugar gafas rojas y azules, o una lente oscura.
- **Dónde ver el 3D:** en un visor PS VR2, en una TV 3D, o con gafas rojo/cian o rojo/azul. En una TV normal, los juegos
  se ven en 2D.
- **Los emuladores:** [Gearsystem](https://github.com/drhelius/Gearsystem) (Master System) y
  [Mesen](https://github.com/SourMesen/Mesen) (NES, Famicom y Famicom Disk System), ambos precisos.
- **La interfaz:** [SwanStationPS5](https://github.com/darkxex/SwanStationPS5) de AngelXex.
- **Otros juegos:** todos los demás juegos de Master System y NES también funcionan, en 2D.

> **Versión 0.1: primera versión.** Los juegos 3D de abajo están probados en un PC. Las pruebas en PS5 y PS VR2 siguen
> en curso.

## La precisión, lo primero

- **El 3D es el del propio juego.** StereoStation no añade ni adivina profundidad. El ojo izquierdo ve exactamente lo
  que el juego dibujó para el ojo izquierdo, y el derecho lo que dibujó para el derecho.
- **Ningún fotograma perdido.** Las gafas originales cambiaban de ojo 60 veces por segundo. StereoStation muestra cada
  fotograma al ojo al que iba destinado.
- **Emuladores precisos, casi sin cambios.** El soporte de las SegaScope del propio Gearsystem se usa tal cual. Mesen
  solo tiene un pequeño añadido, para indicar a qué ojo va cada fotograma del Famicom 3D (`cores/mesen/patches/`).

## Juegos 3D compatibles

Son todos los juegos 3D que salieron para estas consolas hasta 1991.

- StereoStation los reconoce por el nombre del archivo: deja el título del juego en él, por ejemplo
  `Rad Racer (USA).nes` o `Highway Star (Japan).nes`.
- Algunos juegos empiezan en 2D y esperan que actives el 3D con un botón. StereoStation lo activa por ti: todos se
  juegan en 3D desde el principio.

### Master System (SegaScope 3-D Glasses)

| Juego | Qué hace StereoStation |
|---|---|
| Blade Eagle 3-D | Nada más: en 3D desde el principio |
| Maze Hunter 3-D | Nada más: en 3D desde el principio |
| Out Run 3-D | Nada más: en 3D desde el principio |
| Poseidon Wars 3-D | Nada más: en 3D desde el principio |
| Space Harrier 3-D | Nada más: en 3D desde el principio |
| Zaxxon 3-D | Nada más: en 3D desde el principio |
| Missile Defense 3-D | En 3D desde el principio, pero necesita la pistola Light Phaser, que aún no es compatible. Se puede ver, pero no jugar |
| Line of Fire | Su modo 3D está oculto: hay que mantener los botones 1 y 2 al encender la consola. StereoStation lo hace por ti: no pulses nada hasta que aparezca el título |

- En todos los juegos de Master System también se oculta la franja vacía de la izquierda de la pantalla, y la imagen se
  ve en 4:3.

### Famicom (Famicom 3D System)

| Juego | Sistema | Qué hace StereoStation |
|---|---|---|
| Attack Animal Gakuen | Famicom | Nada más: en 3D desde el principio |
| Cosmic Epsilon | Famicom | Nada más: en 3D desde el principio |
| Falsion | Disk System | Nada más: el 3D ya está elegido en la pantalla de título |
| Highway Star (el Rad Racer japonés) | Famicom | Activa el 3D del juego durante las carreras. Se queda apagado en los menús y en el mapa del circuito, que se ven mal en 3D |
| JJ (Tobidase Daisakusen Part II) | Famicom | Activa el 3D del juego desde el principio |
| Famicom Grand Prix II: 3D Hot Rally | Disk System | Activa el 3D del juego. El juego solo dibuja su barra de estado para el ojo derecho, así que StereoStation la copia también al izquierdo |
| Fuuun Shourin Ken: Ankoku no Maou | Disk System | Activa el 3D del juego desde el principio (normalmente hay que mantener A al pulsar Start en la pantalla de título) |

### NES y Disk System (gafas rojas y azules)

- Estos juegos muestran una imagen roja para el ojo izquierdo y una azul para el derecho, una tras otra.
- StereoStation lo detecta y manda los fotogramas rojos al ojo izquierdo y los azules al derecho, ambos en gris.
- Tienes el 3D sin parpadeo y sin lentes de colores.
- Cuando el juego sale de su modo 3D, la imagen vuelve a sus colores normales.

| Juego | Sistema | Qué hace StereoStation |
|---|---|---|
| 3-D WorldRunner | NES | Activa el 3D del juego desde el principio y separa los fotogramas rojos y azules |
| Rad Racer | NES | Activa el 3D del juego durante las carreras (como en Highway Star) y separa los fotogramas rojos y azules. Rad Racer II no tiene 3D y se deja como está |
| Tobidase Daisakusen | Disk System | El 3-D WorldRunner japonés: igual que el de arriba |

### Orb-3D (NES): el efecto Pulfrich

- Orb-3D venía con unas gafas de una lente transparente y una oscura. El juego en sí es plano.
- La lente oscura hace que ese ojo lo vea todo una fracción de segundo más tarde, así que lo que se mueve de lado parece
  estar a otra profundidad.
- StereoStation crea el mismo efecto sin lente oscura: el ojo derecho ve la imagen de dos fotogramas antes (1/30 de
  segundo).
- Los dos ojos reciben la imagen completa y luminosa.

### Todos los demás juegos

- Todos los demás juegos de Master System, NES, Famicom y Disk System funcionan con normalidad, en 2D.

## Ver en 3D

Elige cómo ver el 3D en **Configuración > Pantalla > Vista 3D**:

| Vista 3D | Úsala con | Lo que ves |
|---|---|---|
| **PS VR2** (Configuración > PS VR2) | un visor PS VR2 | el juego en 3D en una pantalla grande delante de ti |
| **2D** | cualquier TV | el juego, plano |
| **Gafas rojo/cian**, **Gafas rojo/azul** | gafas anaglifo | el juego en 3D |
| **TV 3D** | una TV o monitor 3D en modo lado a lado | el juego en 3D |
| **Ojos cruzados** | sin gafas | dos imágenes lado a lado: cruza los ojos hasta que se superpongan. No recomendado, porque cansa la vista |

### Usar PS VR2

- **Activarlo:** Configuración > PS VR2 > Usar PS VR2 (o en la página PS VR2 la primera vez que abras la app).
- **Después:** siempre que el visor esté conectado y encendido, el juego se ve en él.
- **La TV** sigue mostrando el juego en 2D. La Vista 3D queda bloqueada mientras Usar PS VR2 esté activado.
- **La pantalla** se queda quieta en la habitación, así que puedes mirar alrededor. Mantén **Options** un segundo para
  traerla de nuevo delante de ti.
- **Tamaño de la pantalla, Distancia y Pantalla** (fija en la habitación, o siguiendo tu cabeza) están en la misma
  configuración.
- **La estantería y los menús** también se ven en el visor, con las cajas en 3D.
- **Apaga el visor** y el juego sigue en la TV.
- **Firmware:** el visor funciona con los firmwares 5.50 a 13.60 (probado en 13.40). Con otro firmware, el juego se ve
  en la TV como siempre.

### Si el fondo se ve doble

- Abre el menú del juego mientras juegas y ve a **Configuración > Pantalla > Alineación de los ojos**.
- Mueve el control hasta que el fondo se alinee.
- Cada juego guarda su propio ajuste.

## Lo que necesitas

- **Una PS5 con jailbreak** con [etaHEN](https://github.com/etaHEN/etaHEN) y kstuff cargados.
- **[ShadowMountPlus](https://github.com/drakmor/ShadowMountPlus)**, cargado en cada arranque. Pone StereoStation en la
  pantalla de inicio.
- **Un cliente FTP**, como FileZilla, conectado al servidor FTP de etaHEN (puerto 2121).
- **Tus propios juegos**, volcados de tus cartuchos y disquetes: `.sms` o `.bin` (Master System), `.nes` o `.unf` (NES
  y Famicom), `.fds` (Disk System). Comprimidos en zip o no.
- **Solo para juegos de Disk System**: la BIOS del Disk System, `disksys.rom`.
- **Para el 3D**: un visor PS VR2, una TV o monitor 3D con modo lado a lado, o gafas rojo/cian o rojo/azul.

> **StereoStation no incluye juegos, BIOS ni otros archivos con derechos de autor, y no se proporcionará ninguno.**

## Instalación

1. **Descarga** `StereoStation-PS5-v<versión>.zip` de la
   [última versión](https://github.com/JJBurtenshaw/StereoStation-PS5/releases/latest) y descomprímelo. Dentro hay una
   carpeta llamada `PPSA98648`.
2. **Copia la carpeta `PPSA98648`** a `/data/homebrew/` en la PS5, por FTP.
3. **Pon los permisos de la carpeta en `777`.** En FileZilla: clic derecho en la carpeta, *Permisos de archivo*, escribe
   `777` y marca la opción de aplicarlo a las subcarpetas.
4. **Reinicia ShadowMountPlus** (o la consola). StereoStation aparece en la pantalla de inicio.
5. **Abre StereoStation una vez.** Crea sus carpetas en `/data/StereoStation/` y te guía en una configuración breve.
6. **Copia tus juegos** en `/data/StereoStation/games/`. Puedes usar subcarpetas. Para los juegos de Disk System, copia
   también `disksys.rom` en `/data/StereoStation/bios/`.
7. **Reinicia StereoStation.** Tus juegos están en la estantería.

- **Otros sitios para los juegos:** una memoria USB o el almacenamiento ampliado, en una carpeta `StereoStation` o
  `stereo`, o un recurso compartido de red (Configuración > Sistema > Recursos compartidos NFS).

### Carpetas

```text
/data/homebrew/PPSA98648/     la app
/data/StereoStation/
├── games/                    tus juegos
├── bios/                     disksys.rom, para los juegos de Disk System
├── saves/                    partidas guardadas
├── saves-export/             partidas exportadas desde la pantalla Partidas guardadas
├── import/                   archivos .sav para importar
├── states/                   estados guardados
├── covers/                   tus propias portadas
├── logs/                     el registro (envíalo con los informes de errores)
└── StereoStation.ini         configuración
```

## Controles

| DualSense | Master System | NES y Famicom |
|---|---|---|
| Cruceta (o stick izquierdo) | cruceta | cruceta |
| Equis, Círculo | 1, 2 | B, A |
| Create | Pausa | Select |
| Options | 1 (para empezar un juego) | Start |

- **Durante una partida**, mantén el panel táctil y pulsa:
  - R2: avance rápido
  - Cuadrado: captura
  - Triángulo: iniciar o pausar el cronómetro; Círculo: ponerlo a cero
- **El menú del juego** (estados guardados, configuración) se abre con los botones elegidos en Configuración >
  Controles > Menú del juego.
- **En el visor**, mantén Options un segundo para traer la pantalla delante de ti.

## Ajustes útiles

- **Alineación de los ojos** (Configuración > Pantalla): corrige un fondo que se ve doble. Ajústalo para cada juego,
  desde el menú del juego.
- **Carga rápida del disquete** (Configuración > Sistema, activado por defecto): las pantallas de carga y los cambios de
  disquete del Disk System van unas diez veces más rápido.
- **Logotipos de los juegos** (Configuración > Biblioteca): muestra el logotipo del juego junto a su nombre.

## La estantería

- **Cada juego en su caja real, a su tamaño real**: estuches de cierre para Master System, cajas de cartón para NES,
  las cajas japonesas más pequeñas para Famicom, y estuches transparentes con el disquete amarillo para Disk System. Al
  empezar un juego, el cartucho sale (o el estuche del Disk System se abre).
- **Pestañas**: Todos los juegos, Jugados recientemente, Favoritos, **Sega**, **Nintendo**, y una por región. Cambia
  con L1 y R1.
- **Nombres limpios**: los nombres largos como `Rad Racer (1987-10)(Nintendo)(US)` se ven como `Rad Racer (US)`.
- **Portadas**: StereoStation aún no descarga portadas. Si descargas las imágenes de tus juegos con
  [Skraper](https://www.skraper.net/) (o Skyscraper, ES-DE, RetroArch) y las guardas junto a tus juegos, usa las
  portadas, traseras, capturas, pantallas de título y logotipos.

## Temas

| Tema | Aspecto |
|---|---|
| **Estéreo** (predeterminado) | el espacio azul oscuro, las cajas sobre un suelo oscuro |
| **Anaglifo** | claro: blanco con rojo y cian, portadas en cuadrícula |
| **SegaScope** | negro y rojo, las cajas sobre una cuadrícula roja luminosa |
| **Famicom 3D** | rojo intenso y dorado, las cajas sobre piedra |
| Arcade, Bubblegum, Midnight, Terminal | synthwave, colores de caramelo, negro puro para pantallas OLED, terminal verde |

## Partidas guardadas

- **Ninguno de los juegos 3D** usa pila para guardar.
- **Los juegos de Disk System** pueden guardar en su propio disquete, y algunos guardan así récords o mejores tiempos.
  Eso se guarda en la carpeta `saves` como `<juego>.ips`, y vuelve al disquete la próxima vez que juegues.
- **Los estados guardados** funcionan en todos los juegos.
- **Otros juegos** con pila guardan en `<juego>.sav`, en la carpeta `saves`. La pantalla Partidas guardadas puede
  exportarlas, importarlas y borrarlas.

## También en la app

- Estados guardados, avance rápido, capturas, cronómetro de speedrun, ajustes por juego, perfiles y tiempo de juego.
- Juegos en un recurso compartido de red, memoria USB o almacenamiento ampliado, además de en la consola.
- Cambia cualquier ajuste desde el navegador de tu teléfono u ordenador (Configuración > Sistema > Configuración desde
  tu teléfono).
- Inglés, francés, portugués, español y japonés.

## Compilar desde el código fuente

En Linux o WSL (Ubuntu 24.04):

```bash
sudo apt install clang-18 lld-18 llvm-18 make ninja-build ccache pkg-config python3 python3-venv tar unzip wget curl cmake gh
gh auth login                                            # la compilación descarga el controlador Vulkan de la PS5 con gh
git clone <este repositorio> StereoStation && cd StereoStation
SYSTEM=stereo tools/station/build-one.sh                 # -> dist/PPSA98648/ y StereoStation-PS5-v<versión>.zip
```

- La compilación descarga Gearsystem (`~/Gearsystem`) y Mesen (`~/Mesen`) en las versiones probadas con esta versión.
- `tests/stereo_cores_test.c` ejecuta los dos emuladores en un PC.
- [docs/STEREOSTATION-3D.md](../../../docs/STEREOSTATION-3D.md) explica (en inglés) cómo funciona cada tipo de 3D en el
  código.

## Créditos

- **StereoStation-PS5**: JJBurtenshaw.
- **[Gearsystem](https://github.com/drhelius/Gearsystem)**, el emulador de Master System, con su soporte de las
  SegaScope: Ignacio Sanchez (drhelius).
- **[Mesen](https://github.com/SourMesen/Mesen)**, el emulador de NES y Famicom: Sour.
- **[SwanStationPS5](https://github.com/darkxex/SwanStationPS5)**, la interfaz: AngelXex.
- **Soporte de PS VR2**: hmd2, la biblioteca del visor de [Photo Splat VR](https://github.com/Papyszoo/photo-splat-vr)
  de Papyszoo, basada en [PS5VR](https://github.com/theghostonline/PS5VR) (Husam Osman),
  [HLA-PSVR2](https://theghostonline.dev/theghostonline/HLA-PSVR2) (theghostonline) y
  [ps5-vulkan](https://github.com/mpereiraesaa/ps5-vulkan) (mpereiraesaa).
- **Fuentes de los temas**: Space Grotesk, Outfit, Tomorrow y Jura (SIL Open Font License 1.1).
- Licencias de terceros: [THIRD-PARTY.txt](../THIRD-PARTY.txt).
