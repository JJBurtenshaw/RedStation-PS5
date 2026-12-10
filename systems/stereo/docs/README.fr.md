<p align="center"><img src="../art/stereostation-logo.png" width="240" alt="Logo de StereoStation"></p>

# StereoStation-PS5

**Les jeux en 3D de la Master System, de la NES et de l'arcade, en 3D sur PS5 jailbreakée, conçu pour le PS VR2**, par
JJBurtenshaw.

[English](../../../README.md) · Français · [Português](README.pt.md) · [Español](README.es.md) · [日本語](README.ja.md)

StereoStation fait tourner [Gearsystem](https://github.com/drhelius/Gearsystem) (Master System),
[Mesen](https://github.com/SourMesen/Mesen) (NES, Famicom et Famicom Disk System) et
[MAME](https://www.mamedev.org/) (arcade) dans l'interface de
[SwanStationPS5](https://github.com/darkxex/SwanStationPS5) d'AngelXex. À la fin des années 1980, Sega et Nintendo
vendaient tous deux des lunettes 3D pour leurs consoles, et quelques jeux NES américains étaient livrés avec des lunettes
rouge et bleu ou un seul verre sombre. En arcade, quatre jeux avaient leur 3D intégrée à la borne : un viseur ou des
lunettes à obturateurs, ou deux moniteurs et un miroir. StereoStation a été conçu pour le PS VR2 et testé avec lui :
mettez le casque et tous ces jeux sont en 3D devant vous, sans scintillement ni verres colorés. Sans casque, ils se
jouent sur une TV 3D, avec des lunettes anaglyphes, ou en 2D sur n'importe quelle TV. StereoStation ne joue que ces jeux
en 3D : ce n'est pas un émulateur Master System, NES ou arcade généraliste.

## La précision d'abord

StereoStation est fait pour jouer aux jeux comme les consoles et les bornes :

- **Trois émulateurs précis** : Gearsystem d'Ignacio Sanchez pour la Master System, Mesen de Sour pour la NES, la
  Famicom et le Famicom Disk System, et MAME de MAMEdev pour les jeux d'arcade.
- **La 3D des jeux eux-mêmes** : rien n'est ajouté ni deviné. L'œil gauche voit exactement ce que le jeu a dessiné pour
  l'œil gauche, et l'œil droit ce qu'il a dessiné pour le droit.
- **Aucune image perdue** : les lunettes d'origine changeaient d'œil 60 fois par seconde. StereoStation montre chaque
  image à l'œil auquel elle était destinée.
- **Des émulateurs à peine modifiés** : la prise en charge SegaScope de Gearsystem est utilisée telle quelle. Mesen a un
  petit ajout pour dire à quel œil va chaque image Famicom 3D (`cores/mesen/patches/`). MAME connaît déjà les
  obturateurs de chaque jeu d'arcade : il active seulement la 3D de chaque jeu par défaut, et dessine séparément les
  deux moniteurs de Wyvern F-0 (`cores/mame/patches/`).

## Conçu pour le PS VR2

StereoStation a été conçu autour du PS VR2 et testé avec lui (firmware 13.40) :

- **La vraie 3D, comme les lunettes l'entendaient** : le jeu sur un grand écran dans le noir, en 3D.
- **Facile à lancer** : activez Paramètres > PS VR2 > Utiliser le PS VR2 (ou sur la page PS VR2 du premier démarrage).
  Dès que le casque est branché et allumé, le jeu y est. La TV continue d'afficher le jeu en 2D.
- **Un écran fixe dans la pièce** : regardez autour comme vous voulez. Maintenez Options une seconde pour le ramener
  devant vous.
- **Votre taille et votre distance** : taille de l'écran (36 à 72 degrés de large), distance (1, 2 ou 4 m) et écran
  (fixe dans la pièce, ou qui suit la tête).
- **Alignement des yeux** (Paramètres > Affichage) : si le fond d'un jeu paraît dédoublé, réglez le curseur depuis le
  menu du jeu jusqu'à ce qu'il s'aligne. Chaque jeu garde le sien.
- **Toute l'appli dans le casque** : l'étagère et les menus y sont aussi, les boîtiers en 3D (Paramètres > PS VR2 >
  Étagère en 3D, Arrière-plan).
- **Éteignez le casque** et le jeu continue sur la TV.
- **Firmware** : le casque fonctionne du firmware 5.50 au 13.60. Sur un autre firmware, ou sans casque, le jeu se joue
  sur la TV comme d'habitude.

## Nouveautés

Les dernières améliorations de l'interface, communes à toutes les applications Station :

- **Portugais du Brésil** partout : la traduction portugaise est le Português (Brasil), chaque ligne relue.
- **L'espace libre des disques** s'affiche sur les consoles où il ne se lisait pas : il est relu par les appels de fichiers du système lui-même, et jamais deviné.
- **Réglages > Bibliothèque** : Arrière-plan et Trier par sont avec Thème, dans le groupe Étagère en haut.
- **Une interface pour toutes les applications** : celle de StereoStation est celle que partagent toutes les applications Station, utilisée aussi comme étagère d'un portage de Supermodel (Sega Model 3) en cours, donc chacune reçoit les mêmes corrections.

## Comment marchaient les lunettes 3D

<p align="center">
  <img src="shutter-glasses.svg" width="85%" alt="Les lunettes à obturateurs LCD : la TV montre l'image de l'œil gauche pendant que le verre droit est sombre, puis l'image de l'œil droit pendant que le verre gauche est sombre">
</p>

- **Deux images, un écran** : un jeu en 3D dessine chaque scène deux fois, une pour chaque œil, sous des angles
  légèrement différents, et les montre l'une après l'autre : gauche, droite, gauche, droite, une par trame télé, 60
  trames par seconde (50 sur les TV européennes).
- **Des verres qui s'assombrissent** : chaque verre des lunettes est un petit écran LCD. Sous tension, il devient noir ;
  sans tension, il est transparent.
- **Au rythme du jeu** : le jeu dit aux lunettes quelle image est à l'écran. Les SegaScope se branchent dans le port
  carte de la Master System, le Famicom 3D System dans le port d'extension de la Famicom. Les jeux d'arcade avaient
  leurs obturateurs intégrés à la borne. Pendant l'image de l'œil gauche, le verre droit est sombre, et inversement.
- **Le cerveau fait le reste** : chaque œil ne voit que sa propre image, et le cerveau réunit les deux en une seule
  image en relief.
- **Le défaut** : chaque œil ne voit que 30 trames par seconde (25 en Europe), avec du noir entre elles, donc l'image
  scintille. Dans un casque PS VR2, StereoStation montre les deux images à la fois, une à chaque œil : plus de
  scintillement.

## Jeux en 3D pris en charge

Ce sont tous les jeux en 3D sortis sur ces consoles, et ceux de l'arcade à obturateurs ou à miroir :

- **Reconnus par leur nom de fichier** : gardez le titre du jeu dans le nom de son fichier, par exemple
  `Rad Racer (USA).nes` ou `Highway Star (Japan).nes`, et les noms de MAME pour les zips d'arcade (`subroc3d.zip`).
  Seuls ces jeux sont listés sur l'étagère ; tout autre jeu du dossier est ignoré.
- **La 3D dès le départ** : certains jeux démarrent en 2D et attendent qu'on active la 3D avec un bouton. StereoStation
  l'active pour vous.

### Master System : SegaScope 3-D Glasses

| Jeu | Ce que fait StereoStation |
|---|---|
| Blade Eagle 3-D | Rien de plus : il est en 3D dès le départ |
| Maze Hunter 3-D | Rien de plus : il est en 3D dès le départ |
| Out Run 3-D | Rien de plus : il est en 3D dès le départ |
| Poseidon Wars 3-D | Rien de plus : il est en 3D dès le départ |
| Space Harrier 3-D | Rien de plus : il est en 3D dès le départ |
| Zaxxon 3-D | Rien de plus : il est en 3D dès le départ |
| Missile Defense 3-D | En 3D dès le départ. Il se joue avec le pistolet Light Phaser de Sega : StereoStation en branche un pour vous, visé en inclinant la manette (voir *Light Phaser*, plus bas) |
| Line of Fire | Son mode 3D est caché : il faut maintenir les boutons 1 et 2 au démarrage de la console. StereoStation le fait pour vous : n'appuyez sur rien avant l'écran titre |

### Famicom : Famicom 3D System

| Jeu | Système | Ce que fait StereoStation |
|---|---|---|
| Attack Animal Gakuen | Famicom | Rien de plus : il est en 3D dès le départ |
| Cosmic Epsilon | Famicom | Rien de plus : il est en 3D dès le départ |
| Falsion | Disk System | Rien de plus : la 3D est déjà choisie sur l'écran titre |
| Highway Star (le Rad Racer japonais) | Famicom | Active la 3D du jeu pendant les courses. Elle reste coupée dans les menus et sur la carte du parcours, qui sont faux en 3D |
| JJ (Tobidase Daisakusen Part II) | Famicom | Active la 3D du jeu dès le départ |
| Famicom Grand Prix II: 3D Hot Rally | Disk System | Active la 3D du jeu. Le jeu dessine sa barre d'état pour l'œil droit seulement : StereoStation la copie pour l'œil gauche |
| Fuuun Shourin Ken: Ankoku no Maou | Disk System | Active la 3D du jeu dès le départ (normalement, il faut maintenir A en appuyant sur Start à l'écran titre) |

### NES et Disk System : lunettes rouge et bleu

- **Comment elles marchent** : ces jeux montrent une image rouge pour l'œil gauche et une bleue pour le droit, l'une
  après l'autre.
- **Ce que fait StereoStation** : il envoie les images rouges à l'œil gauche et les bleues à l'œil droit, toutes en
  gris. Vous avez la 3D sans scintillement ni verres colorés.
- **Retour à la couleur** : quand le jeu quitte son mode 3D, l'image redevient normale.

| Jeu | Système | Ce que fait StereoStation |
|---|---|---|
| 3-D WorldRunner | NES | Active la 3D du jeu dès le départ, et sépare les images rouges et bleues |
| Rad Racer | NES | Active la 3D du jeu pendant les courses (comme pour Highway Star), et sépare les images rouges et bleues. Rad Racer II n'a pas de 3D et n'est pas touché |
| Tobidase Daisakusen | Disk System | Le 3-D WorldRunner japonais : pareil |

### Orb-3D (NES) : l'effet Pulfrich

- **Comment il marche** : Orb-3D était livré avec des lunettes à un verre clair et un verre sombre. Le verre sombre fait
  voir les choses à cet œil une fraction de seconde en retard, donc ce qui bouge de côté semble plus près ou plus loin.
- **Ce que fait StereoStation** : la même chose sans le verre sombre. L'œil droit voit l'image d'il y a deux images
  (1/30 de seconde), et les deux yeux ont toute l'image, lumineuse.

### Arcade : lunettes à obturateurs et miroir

Quatre jeux d'arcade ont été faits en 3D. Ils tournent sur un troisième émulateur, [MAME](https://www.mamedev.org/)
(0.289), compilé avec seulement ces quatre jeux.

| Jeu | Zip | Sa 3D | Ce que fait StereoStation |
|---|---|---|---|
| SubRoc-3D (Sega, 1982) | `subroc3d.zip` | Un viseur périscope sur la borne, ses obturateurs au rythme de l'écran | Chaque image à l'œil pour lequel le jeu l'a dessinée ; le réglage 3D du jeu activé |
| 3-D Thunder Ceptor II (Namco, 1986) | `tceptor2.zip`, avec `tceptor.zip` à côté | Des lunettes à obturateurs LCD sur la borne | Pareil |
| Continental Circus (Taito, 1987) | `contcirc.zip`, `contcircu.zip`, `contcircua.zip`, `contcircj.zip` | Des lunettes à obturateurs LCD sur la borne | Pareil, une fois la course lancée |
| Wyvern F-0 (Taito, 1985) | `wyvernf0.zip`, `wyvernf0a.zip` | Deux moniteurs mêlés par un miroir semi-réfléchissant : le sol sur l'un, votre avion et les ennemis aériens flottant au-dessus sur l'autre | Dessine les deux moniteurs séparément et rapproche la couche aérienne, comme dans la borne |

- **Les zips** : les sets de MAME 0.289, avec les noms de MAME, comme ci-dessus.
- **Un jeu par titre** : les autres sets d'un jeu (ceux de Continental Circus pour le monde, les États-Unis et le Japon)
  forment un seul jeu sur l'étagère. Au lancement, un menu demande quelle version, sur le set Monde ou États-Unis.
- **Les sons de SubRoc-3D sont des samples** : mettez le set de samples `subroc3d.zip` de MAME dans un dossier `samples`
  à côté du zip du jeu (ou dans `/data/StereoStation/samples/`). Sans lui, le jeu est muet.
- **Sur l'étagère** : un onglet Arcade, chaque jeu sur une affiche (son flyer), et sa borne quand vous le lancez, si vos
  images scrapées en ont une.
- **Commandes** : une pression sur le pavé tactile insère une pièce, Options est Start. Continental Circus se dirige au
  stick gauche, R2 accélère et L2 freine.

## Points forts

- **La 3D sans casque aussi** (Paramètres > Affichage > Vue 3D) : lunettes rouge/cyan ou rouge/bleu, le mode côte à
  côte d'une TV 3D, la vision croisée (déconseillée : elle fatigue les yeux), ou la 2D sur n'importe quelle TV.
- **Une étagère de vrais boîtiers** en 3D, chacun à sa taille réelle : boîtiers Master System, boîtes en carton NES,
  boîtes Famicom plus petites, et les boîtiers transparents du Disk System avec la disquette jaune dedans. Au lancement
  d'un jeu, sa cartouche sort, ou le boîtier du Disk System s'ouvre. Les jeux d'arcade se dressent en affiches, leurs
  flyers.
- **Le Light Phaser** pour Missile Defense 3-D, visé en inclinant la manette, son viseur dans le casque aussi.
- **Des onglets** : Sega, Nintendo, Arcade, et par région ; l'onglet choisi dit combien de jeux il contient.
- **Les détails de chaque jeu** : qui l'a fait et quand, son système, son type de 3D, et quelques lignes sur lui.
- **Chargement rapide des disquettes** : les écrans de chargement et changements de face du Disk System passent environ
  dix fois plus vite.
- **Sauvegardes sur disquette** : ce que les jeux Disk System écrivent sur leurs disquettes (les meilleurs temps de 3D Hot
  Rally) est gardé tout seul, en `<jeu>.ips` dans le dossier des sauvegardes. Aucune des cartouches 3D n'a de sauvegarde
  sur pile.
- **Sauvegardes instantanées**, avance rapide, captures d'écran, chronomètre de speedrun, réglages par jeu, profils et
  temps de jeu.
- **Des jeux sur des serveurs NFS**, sur des clés USB et le stockage étendu, comme sur la console.
- En anglais, français, portugais du Brésil, espagnol et japonais.

## Aussi dans l'appli

- **Vos images scrapées** : jaquettes, dos de boîte, captures, écrans titres et logos déjà scrapés avec Skraper,
  Skyscraper, ES-DE ou RetroArch, à côté de vos jeux, servent pour les boîtiers et les détails de chaque jeu
  (Paramètres > Bibliothèque > Utiliser les images déjà récupérées à côté des jeux) (voir *Jaquettes : scrapez vos jeux avec
  Skraper*).
- **Jaquettes téléchargées** : jaquettes, écrans titres et images de jeu de libretro-thumbnails, pour tout ce qui manque
  à vos images scrapées (voir *Jaquettes*).
- **Des noms propres** : les étiquettes du nom de fichier sont enlevées, donc
  `Highway Star (Japan) (En) (Famicom 3D System)` et `Rad Racer (1987-10)(Nintendo)(US)` s'affichent `Highway Star` et
  `Rad Racer`. La région s'affiche sous le nom ; pour un fichier nommé sans région, c'est celle où le jeu est sorti.
- **Les réglages depuis votre téléphone** : chaque réglage est aussi sur une page dans le navigateur de votre téléphone
  ou ordinateur, sur le même réseau (activez Paramètres > Système > Réglages depuis votre téléphone, et scannez son code
  QR) ; la configuration du premier démarrage peut s'y faire aussi, une page à la fois (chacune finit par Continue, la
  dernière par Done). Un nouveau partage NFS commence avec le serveur et le dossier du précédent, comme sur la
  console.
- **Huit thèmes** : les quatre de StereoStation (Stereo, l'espace profond et le bleu du logo ; Anaglyph, clair, rouge
  et cyan ; SegaScope, noir et rouge sur une grille lumineuse ; Famicom 3D, rouge profond et or, sur la pierre) et
  Arcade, Bubblegum, Midnight et Terminal, chacun avec ses couleurs, ses polices et son étagère.

## Ce qu'il vous faut

- **Une PS5 jailbreakée** avec [etaHEN](https://github.com/etaHEN/etaHEN) et kstuff chargés.
- **[ShadowMountPlus](https://github.com/drakmor/ShadowMountPlus)**, chargé à chaque démarrage : il met StereoStation
  sur l'écran d'accueil depuis `/data/homebrew/PPSA98648/`.
- **Un client FTP**, par exemple le serveur FTP d'etaHEN sur le port 2121 avec FileZilla.
- **Vos propres jeux**, dumpés depuis des cartouches, disquettes et cartes d'arcade que vous possédez : `.sms` (ou
  `.bin`), `.nes` (ou `.unf`) et `.fds`, zippés ou non, et les jeux d'arcade en zips de MAME 0.289.
- **Un casque PS VR2**, pour la 3D pour laquelle il a été conçu (ou une TV 3D, ou des lunettes anaglyphes).
- **Pour les jeux Disk System, le BIOS du Disk System**, dumpé depuis le vôtre : `disksys.rom`. Les jeux Master System,
  NES et Famicom n'en ont pas besoin.

> **Aucun BIOS, jeu ou autre donnée protégée n'est inclus avec StereoStation, et aucun ne sera fourni.**

## Fichiers BIOS

Mettez-le dans `/data/StereoStation/bios/` :

| | Fichier | Pour |
|---|---|---|
| **Requis** pour les jeux Disk System | `disksys.rom` (le BIOS du Famicom Disk System, 8 Ko) | les jeux Famicom Disk System (`.fds`) |

## Pour commencer

1. **Téléchargez** `StereoStation-PS5-v<version>.zip` (par exemple `StereoStation-PS5-v0.1.0.zip`) depuis la
   [dernière version](https://github.com/JJBurtenshaw/StereoStation-PS5/releases/latest) et extrayez-le : il contient
   le dossier `PPSA98648`.
2. **Installez l'appli** : copiez le dossier `PPSA98648` dans `/data/homebrew/` par FTP, puis mettez ses permissions à
   `777` (dans FileZilla : clic droit sur le dossier → *Droits d'accès au fichier* → `777`, récursivement dans les
   sous-dossiers). Sans cela, la PS5 dit *« Impossible de démarrer le jeu ou l'application »* (CE-107750-0).
3. **Redémarrez ShadowMountPlus** (ou la console). StereoStation apparaît sur l'écran d'accueil.
4. **Lancez StereoStation une fois.** Il crée ses dossiers dans `/data/StereoStation/` et ouvre une courte
   configuration : la langue, la page PS VR2, puis soit toute la configuration depuis le navigateur de votre téléphone ou
   ordinateur (scannez le code QR affiché, puis *Configuration terminée*), soit les pages une à une sur la console.
   Appuyer sur Croix à chaque page garde les choix habituels.
5. **Ajoutez le BIOS du Disk System** (pour les jeux Disk System) dans `/data/StereoStation/bios/`, sous le nom
   `disksys.rom`.
6. **Ajoutez vos jeux** dans `/data/StereoStation/games/`, tous ensemble ou dans vos propres dossiers :
   ```text
   /data/StereoStation/games/Space Harrier 3-D (USA, Europe).sms
   /data/StereoStation/games/Rad Racer (USA).nes
   /data/StereoStation/games/Tobidase Daisakusen (Japan).fds
   /data/StereoStation/games/subroc3d.zip
   ```
7. **Redémarrez StereoStation.** L'étagère s'ouvre avec vos jeux, et leurs jaquettes sont téléchargées. Mieux encore :
   scrapez-les avec Skraper pour leurs vraies jaquettes (*Jaquettes : scrapez vos jeux avec Skraper*, plus bas).

### Dossiers

```text
/data/homebrew/PPSA98648/     l'appli
/data/StereoStation/
├── games/                    vos jeux, tous ensemble ou dans vos propres dossiers
├── bios/                     disksys.rom, pour les jeux Disk System
├── samples/                  subroc3d.zip, les samples de SubRoc-3D, s'ils ne sont pas à côté du jeu
├── saves/                    ce que les jeux Disk System écrivent sur leurs disquettes : <jeu>.ips
├── states/                   sauvegardes instantanées
├── covers/                   vos propres images de jaquette
├── logs/                     le journal de session (joignez-le aux rapports de bug)
└── StereoStation.ini         réglages
```

Aussi lus : sur les clés USB et le stockage étendu (`/mnt/usb0` à `/mnt/usb7`, `/mnt/ext0`, `/mnt/ext1`) un dossier
`stereo/` ou `StereoStation/` (Paramètres > Système > Dossier des jeux sur les unités), et les partages NFS de
Paramètres > Système > Partages NFS.

## Jaquettes : scrapez vos jeux avec Skraper

Vos jeux sont plus beaux avec leurs vraies jaquettes : si vous le pouvez, scrapez-les avec
[Skraper](https://www.skraper.net/) (images de [ScreenScraper](https://www.screenscraper.fr/)) et gardez son dossier
`media` à côté de vos jeux : dans le dossier des jeux, ou celui au-dessus. StereoStation l'utilise avant tout ce qu'il
télécharge, même téléchargements coupés, depuis la console, un disque ou un partage NFS (Paramètres > Bibliothèque >
Utiliser les images déjà récupérées à côté des jeux, activé par défaut). Choisissez ces médias dans Skraper (ici pour OutRun).
Les noms de dossiers de Skraper ne disent pas toujours ce qu'ils contiennent : le tableau plus bas donne le dossier de
chacun et où StereoStation l'utilise.

<p align="center">
  <img src="../../../docs/screenshots/skraper-media.png" width="100%" alt="Les médias de Skraper pour OutRun : Box 2D, Box 2D (back), Box 2D (side), Support, Screenshot, Title screenshot et Wheel">
</p>

Réglez la taille d'image de Skraper pour tenir en 1920×1080, en gardant les proportions. Les grands scans de boîtes
descendent alors à 1080 pixels de haut, le maximum qu'utilise StereoStation, et les images plus petites restent telles
qu'elles sont sur ScreenScraper (elles ne sont jamais agrandies).

<p align="center">
  <img src="../../../docs/screenshots/skraper-resize.png" width="63%" alt="La taille d'image de Skraper : largeur 1920, hauteur 1080, garder les proportions">
</p>

| Dans Skraper | Dossier dans `media` | Ce qu'il contient | Où il s'affiche |
|---|---|---|---|
| Box 2D | `box2dfront` (ou `covers`), ou `images` dans la disposition Recalbox de Skraper (à côté d'un dossier `mix`, ou nommé avec une somme de contrôle) | les faces des boîtes (le flyer d'un jeu d'arcade) | la face de chaque boîtier sur l'étagère (l'affiche d'un jeu d'arcade) |
| Box 2D (back), Box 2D (side) | `boxes` (ou `box2dback`, `box2dside`, `box2dtop`) | les dos et tranches des boîtes | L3 retourne un boîtier sur son dos ; la tranche va sur son dos de boîtier (Paramètres > Bibliothèque > Dos des boîtes, Tranches) |
| Support | `support` | **les scans des cartouches et disquettes** (la borne d'un jeu d'arcade) | la cartouche qui sort du boîtier au lancement d'un jeu (la borne d'un jeu d'arcade, au lancement ou avec Voir la borne) |
| Screenshot | `screenshot` | captures de jeu | les détails d'un jeu |
| Title screenshot | `screenshottitle` (ou `sstitle`) | écrans titres | les détails d'un jeu |
| Wheel | `wheels` (ou `wheel`) | logos | à côté du nom du jeu choisi (Paramètres > Bibliothèque > Logos des jeux) |

Les dossiers d'ES-DE (`covers`, `backcovers`, `physicalmedia`, `screenshots`, `titlescreens`, `marquees`) et de
RetroArch (`Named_Boxarts`, `Named_Snaps`, `Named_Titles`) marchent aussi. Ce qui manque est téléchargé depuis
libretro-thumbnails quand Paramètres > Bibliothèque > Télécharger les jaquettes manquantes est activé : celles de la
Master System, de la NES (les cartouches Famicom aussi), du Disk System, et les flyers d'arcade.

## Commandes

| DualSense | Master System | NES et Famicom |
|---|---|---|
| Croix directionnelle (et le stick gauche, si Stick gauche en croix est activé) | Croix directionnelle | Croix directionnelle |
| Croix, Rond | 1, 2 | B, A |
| Pavé tactile (une pression) | Pause (sur la console) | Select |
| Options | 1 (les jeux démarrent avec) | Start |

**Light Phaser :** Missile Defense 3-D reçoit le pistolet tout seul (Paramètres > Commandes > Pistolet). Pointez la
DualSense vers l'écran pour viser (capteur de mouvement), R2 tire, maintenez L2 ou Carré pour viser hors de l'écran, R3
recentre la visée. Le viseur est dessiné dans l'image du jeu, il apparaît donc aussi dans le casque.

**Jeux d'arcade :** une pression sur le pavé tactile insère une pièce, Options est Start, Croix et Rond sont les boutons
1 et 2 du jeu. Continental Circus se dirige au stick gauche, R2 accélère et L2 freine.

**Pendant une partie**, maintenez le pavé tactile et appuyez sur : R2 avance rapide, Carré capture d'écran, Triangle
démarrer/mettre en pause le chrono, Rond le remettre à zéro. Le menu du jeu (sauvegardes instantanées, réglages)
s'ouvre avec les boutons choisis dans Paramètres > Commandes > Menu du jeu : pavé tactile + R3, L3 + R3 ou Options +
pavé tactile. Dans le casque, maintenez Options une seconde pour ramener l'écran devant vous.

## Réglages à connaître

- **Paramètres > PS VR2** : Utiliser le PS VR2, la taille et la distance de l'écran, fixe dans la pièce ou qui suit la
  tête, l'étagère en 3D et son arrière-plan.
- **Paramètres > Affichage** : la vue 3D sur la TV (2D, rouge/cyan, rouge/bleu, TV 3D, vision croisée), et
  l'alignement des yeux, par jeu, pour un fond qui paraît dédoublé.
- **Paramètres > Système** : Chargement rapide des disquettes (activé par défaut), les partages NFS.
- **Paramètres > Commandes** : le Light Phaser (Automatique, activé ou désactivé) et son viseur.
- **Paramètres > Bibliothèque** : les logos des jeux, les dos des boîtes, l'animation de la cartouche.
- **Par jeu** : appuyez sur les gâchettes gauche et droite en haut des Paramètres pour changer un réglage pour un seul
  jeu.
- **Paramètres > Système > Rétablir les paramètres d'usine** : tous les réglages comme à l'installation de
  StereoStation, et les réglages propres à chaque jeu supprimés (vos jeux, sauvegardes et sauvegardes instantanées
  restent). Il demande d'abord. Après une mise à jour vos réglages sont gardés ; c'est le moyen de repartir à zéro si
  quelque chose ne va pas.

## Limites connues

- Le casque demande un firmware du 5.50 au 13.60 (testé sur 13.40). Sur un autre firmware, le jeu se joue sur la TV.
- Les jeux en 3D sont reconnus par leur nom de fichier : un jeu renommé sans son titre n'est pas listé (les jeux
  d'arcade : par le nom de leur zip).
- Pas encore de codes de triche, de retour en arrière ni de run-ahead.
- Les sauvegardes instantanées appartiennent à la version de l'émulateur qui les a faites : celles d'une autre version
  de StereoStation peuvent ne pas se charger. Les sauvegardes, elles, sont toujours gardées.

## Compiler depuis les sources

Sous Linux ou WSL (Ubuntu 24.04) :

```bash
sudo apt install clang-18 lld-18 llvm-18 make ninja-build ccache pkg-config python3 python3-venv tar unzip wget curl cmake gh
gh auth login                                            # la compilation télécharge le pilote Vulkan de la PS5 avec gh
git clone <ce dépôt> StereoStation && cd StereoStation
SYSTEM=stereo tools/station/build-one.sh                 # -> dist/PPSA98648/ et StereoStation-PS5-v<version>.zip
```

La compilation clone Gearsystem (`~/Gearsystem`), Mesen (`~/Mesen`) et MAME (`~/MAME`, celui de libretro) à côté du
dépôt, aux commits sur lesquels cette version a été testée, et ne compile de MAME que les pilotes des quatre jeux
d'arcade (`tools/build-mame.sh`, environ 1000 fichiers : c'est long). `tests/stereo_cores_test.c` fait tourner
Gearsystem et Mesen sur un PC et compte les images de chaque œil ; `tests/mame_stereo_test.c` fait de même pour les
jeux d'arcade. [`docs/STEREOSTATION-3D.md`](../../../docs/STEREOSTATION-3D.md) explique comment chaque type de 3D
marche dans le code (en anglais).

## Crédits

- **StereoStation-PS5** : JJBurtenshaw.
- **[Gearsystem](https://github.com/drhelius/Gearsystem)**, l'émulateur Master System, avec sa prise en charge des
  SegaScope 3-D Glasses : Ignacio Sanchez (drhelius).
- **[Mesen](https://github.com/SourMesen/Mesen)**, l'émulateur NES et Famicom : Sour.
- **[MAME](https://www.mamedev.org/)** ([celui de libretro](https://github.com/libretro/mame)), l'émulateur d'arcade :
  l'équipe de MAME, sous GPL (version 2 ou ultérieure).
- **[SwanStationPS5](https://github.com/darkxex/SwanStationPS5)**, l'interface : AngelXex.
- **PS VR2** : la bibliothèque du casque, hmd2, de [Photo Splat VR](https://github.com/Papyszoo/photo-splat-vr) par
  Papyszoo. Dedans : la configuration du casque et l'envoi des images de [PS5VR](https://github.com/theghostonline/PS5VR)
  (Husam Osman) ; le rythme des images de [HLA-PSVR2](https://theghostonline.dev/theghostonline/HLA-PSVR2)
  (theghostonline) ; et la disposition en mémoire des tampons des yeux, du rendu CPU de
  [ps5-vulkan](https://github.com/mpereiraesaa/ps5-vulkan) (mpereiraesaa), que le dessin des yeux de StereoStation
  utilise aussi.
- **Polices des thèmes** : Space Grotesk, Outfit, Tomorrow et Jura, SIL Open Font License 1.1.
- Tout le reste, avec sa licence : [`systems/stereo/THIRD-PARTY.txt`](../THIRD-PARTY.txt).

**Fait avec l'IA.** Les changements de StereoStation à SwanStationPS5 ont été écrits avec Claude d'Anthropic, dirigés
et testés sur une PS5 et un PS VR2 par JJBurtenshaw. Le logo et le fond de l'écran d'accueil ont été faits par
génération d'images par IA.

## Mentions légales

StereoStation est un logiciel libre sous la GNU General Public License v3 ou ultérieure ([`LICENSE`](../../../LICENSE)),
comme Gearsystem, Mesen et SwanStationPS5 ; MAME est sous GPL v2 ou ultérieure. Aucun BIOS ni jeu n'est inclus :
utilisez vos propres dumps. Il n'est pas affilié à Sega, Nintendo, Namco, Taito ou Sony. Sega, Master System et
SegaScope sont des marques de Sega ; Nintendo, NES, Famicom et Famicom Disk System sont des marques de Nintendo ; Namco
est une marque de Bandai Namco Entertainment ; Taito est une marque de Taito Corporation ; PlayStation, PS5 et PS VR2
sont des marques de Sony Interactive Entertainment.
