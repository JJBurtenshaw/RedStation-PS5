<p align="center"><img src="../art/stereostation-logo.png" width="240" alt="Logo de StereoStation"></p>

# StereoStation-PS5

**Les jeux en 3D de la Master System et de la NES, en vraie 3D, sur PS5 jailbreakée**, par JJBurtenshaw.

[English](../../../README.md) · Français · [Português](README.pt.md) · [Español](README.es.md) · [日本語](README.ja.md)

- **Les jeux :** à la fin des années 1980, Sega vendait les SegaScope 3-D Glasses pour la Master System, et Nintendo le
  Famicom 3D System au Japon. Quelques jeux NES américains utilisaient à la place des lunettes rouge et bleu, ou un seul
  verre sombre.
- **Où voir la 3D :** dans un casque PS VR2, sur une TV 3D, ou avec des lunettes rouge/cyan ou rouge/bleu. Sur une TV
  normale, les jeux sont en 2D.
- **Les émulateurs :** [Gearsystem](https://github.com/drhelius/Gearsystem) (Master System) et
  [Mesen](https://github.com/SourMesen/Mesen) (NES, Famicom et Famicom Disk System), tous deux précis.
- **L'interface :** [SwanStationPS5](https://github.com/darkxex/SwanStationPS5) d'AngelXex.
- **Les autres jeux :** tous les autres jeux Master System et NES fonctionnent aussi, en 2D.

> **Version 0.1 : première version.** Les jeux 3D ci-dessous sont testés sur PC. Les tests sur PS5 et PS VR2 sont en
> cours.

## La précision d'abord

- **La 3D est celle du jeu.** StereoStation n'ajoute ni ne devine la profondeur. L'œil gauche voit exactement ce que le
  jeu a dessiné pour l'œil gauche, et l'œil droit ce qu'il a dessiné pour le droit.
- **Aucune image perdue.** Les lunettes d'origine changeaient d'œil 60 fois par seconde. StereoStation montre chaque
  image à l'œil auquel elle était destinée.
- **Des émulateurs précis, à peine modifiés.** La prise en charge des SegaScope propre à Gearsystem est utilisée telle
  quelle. Mesen a un seul petit ajout, pour indiquer à quel œil va chaque image Famicom 3D (`cores/mesen/patches/`).

## Les jeux 3D pris en charge

Ce sont tous les jeux 3D sortis sur ces consoles jusqu'en 1991.

- StereoStation les reconnaît par le nom du fichier : gardez-y le titre du jeu, par exemple `Rad Racer (USA).nes` ou
  `Highway Star (Japan).nes`.
- Certains jeux démarrent en 2D et attendent qu'on active la 3D avec un bouton. StereoStation l'active pour vous : ils
  sont tous en 3D tout de suite.

### Master System (SegaScope 3-D Glasses)

| Jeu | Ce que fait StereoStation |
|---|---|
| Blade Eagle 3-D | Rien de plus : en 3D dès le départ |
| Maze Hunter 3-D | Rien de plus : en 3D dès le départ |
| Out Run 3-D | Rien de plus : en 3D dès le départ |
| Poseidon Wars 3-D | Rien de plus : en 3D dès le départ |
| Space Harrier 3-D | Rien de plus : en 3D dès le départ |
| Zaxxon 3-D | Rien de plus : en 3D dès le départ |
| Missile Defense 3-D | En 3D dès le départ, mais il faut le pistolet Light Phaser, pas encore pris en charge. On peut le regarder, pas y jouer |
| Line of Fire | Son mode 3D est caché : il faut maintenir les boutons 1 et 2 au démarrage de la console. StereoStation le fait pour vous : n'appuyez sur rien avant l'écran titre |

- La bande vide à gauche de l'écran est aussi masquée dans tous les jeux Master System, affichés en 4:3.

### Famicom (Famicom 3D System)

| Jeu | Système | Ce que fait StereoStation |
|---|---|---|
| Attack Animal Gakuen | Famicom | Rien de plus : en 3D dès le départ |
| Cosmic Epsilon | Famicom | Rien de plus : en 3D dès le départ |
| Falsion | Disk System | Rien de plus : la 3D est déjà choisie à l'écran titre |
| Highway Star (le Rad Racer japonais) | Famicom | Active la 3D du jeu pendant les courses. Elle reste éteinte dans les menus et sur la carte du circuit, qui s'affichent mal en 3D |
| JJ (Tobidase Daisakusen Part II) | Famicom | Active la 3D du jeu dès le départ |
| Famicom Grand Prix II: 3D Hot Rally | Disk System | Active la 3D du jeu. Le jeu ne dessine sa barre d'état que pour l'œil droit : StereoStation la copie aussi pour l'œil gauche |
| Fuuun Shourin Ken: Ankoku no Maou | Disk System | Active la 3D du jeu dès le départ (normalement, il faut maintenir A en appuyant sur Start à l'écran titre) |

### NES et Disk System (lunettes rouge et bleu)

- Ces jeux affichent une image rouge pour l'œil gauche et une bleue pour le droit, l'une après l'autre.
- StereoStation le repère et envoie les images rouges à l'œil gauche et les bleues à l'œil droit, toutes deux en gris.
- Vous avez la 3D sans le scintillement ni les verres colorés.
- Quand le jeu quitte son mode 3D, l'image revient en couleur.

| Jeu | Système | Ce que fait StereoStation |
|---|---|---|
| 3-D WorldRunner | NES | Active la 3D du jeu dès le départ et sépare les images rouges et bleues |
| Rad Racer | NES | Active la 3D du jeu pendant les courses (comme pour Highway Star) et sépare les images rouges et bleues. Rad Racer II n'a pas de 3D et n'est pas touché |
| Tobidase Daisakusen | Disk System | Le 3-D WorldRunner japonais : comme ci-dessus |

### Orb-3D (NES) : l'effet Pulfrich

- Orb-3D était livré avec des lunettes à un verre transparent et un verre sombre. Le jeu lui-même est plat.
- Le verre sombre fait voir tout un instant plus tard à cet œil : ce qui bouge sur le côté semble alors à une autre
  profondeur.
- StereoStation crée le même effet sans verre sombre : l'œil droit voit l'image d'il y a deux images (1/30 de seconde).
- Les deux yeux ont l'image complète et lumineuse.

### Tous les autres jeux

- Tous les autres jeux Master System, NES, Famicom et Disk System tournent normalement, en 2D.

## Voir la 3D

Choisissez comment voir la 3D dans **Paramètres > Affichage > Vue 3D** :

| Vue 3D | Avec | Ce que vous voyez |
|---|---|---|
| **PS VR2** (Paramètres > PS VR2) | un casque PS VR2 | le jeu en 3D sur un grand écran devant vous |
| **2D** | n'importe quelle TV | le jeu, à plat |
| **Lunettes rouge/cyan**, **Lunettes rouge/bleu** | des lunettes anaglyphes | le jeu en 3D |
| **Télé 3D** | une TV ou un moniteur 3D en mode côte à côte | le jeu en 3D |
| **Yeux croisés** | sans lunettes | deux images côte à côte : louchez jusqu'à ce qu'elles se superposent. Déconseillé, car cela fatigue les yeux |

### Utiliser le PS VR2

- **L'activer :** Paramètres > PS VR2 > Utiliser le PS VR2 (ou sur la page PS VR2 au premier lancement).
- **Ensuite :** dès que le casque est branché et allumé, le jeu s'y affiche.
- **La TV** continue d'afficher le jeu en 2D. Le réglage Vue 3D est verrouillé tant qu'Utiliser le PS VR2 est activé.
- **L'écran** reste en place dans la pièce : vous pouvez regarder autour. Maintenez **Options** une seconde pour le
  ramener devant vous.
- **Taille de l'écran, Distance et Écran** (fixe dans la pièce, ou qui suit votre tête) sont dans les mêmes réglages.
- **L'étagère et les menus** s'affichent aussi dans le casque, avec les boîtiers en 3D.
- **Éteignez le casque** et le jeu continue sur la TV.
- **Firmware :** le casque fonctionne avec les firmwares 5.50 à 13.60 (testé en 13.40). Avec un autre firmware, le jeu
  s'affiche sur la TV comme d'habitude.

### Si le décor paraît dédoublé

- Ouvrez le menu du jeu pendant la partie et allez dans **Paramètres > Affichage > Alignement des yeux**.
- Déplacez le curseur jusqu'à ce que le décor se superpose.
- Chaque jeu garde son propre réglage.

## Ce qu'il vous faut

- **Une PS5 jailbreakée** avec [etaHEN](https://github.com/etaHEN/etaHEN) et kstuff chargés.
- **[ShadowMountPlus](https://github.com/drakmor/ShadowMountPlus)**, chargé à chaque démarrage. Il met StereoStation sur
  l'écran d'accueil.
- **Un client FTP**, comme FileZilla, connecté au serveur FTP d'etaHEN (port 2121).
- **Vos propres jeux**, copiés depuis vos cartouches et disquettes : `.sms` ou `.bin` (Master System), `.nes` ou `.unf`
  (NES et Famicom), `.fds` (Disk System). Zippés ou non.
- **Pour les jeux Disk System seulement** : le BIOS du Disk System, `disksys.rom`.
- **Pour la 3D** : un casque PS VR2, une TV ou un moniteur 3D avec mode côte à côte, ou des lunettes rouge/cyan ou
  rouge/bleu.

> **Aucun jeu, BIOS ni autre fichier protégé n'est fourni avec StereoStation, et aucun ne le sera.**

## Installation

1. **Téléchargez** `StereoStation-PS5-v<version>.zip` depuis la
   [dernière version](https://github.com/JJBurtenshaw/StereoStation-PS5/releases/latest) et décompressez-le. Il contient
   un dossier `PPSA98648`.
2. **Copiez le dossier `PPSA98648`** dans `/data/homebrew/` sur la PS5, par FTP.
3. **Réglez les droits du dossier sur `777`.** Dans FileZilla : clic droit sur le dossier, *Droits d'accès au fichier*,
   saisissez `777` et cochez l'option pour l'appliquer aux sous-dossiers.
4. **Redémarrez ShadowMountPlus** (ou la console). StereoStation apparaît sur l'écran d'accueil.
5. **Lancez StereoStation une fois.** Il crée ses dossiers dans `/data/StereoStation/` et vous guide dans une courte
   configuration.
6. **Copiez vos jeux** dans `/data/StereoStation/games/`. Les sous-dossiers sont acceptés. Pour les jeux Disk System,
   copiez aussi `disksys.rom` dans `/data/StereoStation/bios/`.
7. **Redémarrez StereoStation.** Vos jeux sont sur l'étagère.

- **Autres emplacements :** une clé USB ou le stockage étendu, dans un dossier `StereoStation` ou `stereo`, ou un
  partage réseau (Paramètres > Système > Partages NFS).

### Dossiers

```text
/data/homebrew/PPSA98648/     l'application
/data/StereoStation/
├── games/                    vos jeux
├── bios/                     disksys.rom, pour les jeux Disk System
├── saves/                    sauvegardes
├── saves-export/             sauvegardes exportées depuis l'écran Sauvegardes
├── import/                   fichiers .sav à importer
├── states/                   sauvegardes d'état
├── covers/                   vos propres images de jaquette
├── logs/                     le journal (à joindre aux rapports de bug)
└── StereoStation.ini         réglages
```

## Commandes

| DualSense | Master System | NES et Famicom |
|---|---|---|
| Croix directionnelle (ou stick gauche) | croix directionnelle | croix directionnelle |
| Croix, Rond | 1, 2 | B, A |
| Create | Pause | Select |
| Options | 1 (pour lancer un jeu) | Start |

- **Pendant une partie**, maintenez le pavé tactile et appuyez sur :
  - R2 : avance rapide
  - Carré : capture d'écran
  - Triangle : lancer ou mettre en pause le chrono ; Rond : le remettre à zéro
- **Le menu du jeu** (sauvegardes d'état, réglages) s'ouvre avec les boutons choisis dans Paramètres > Commandes > Menu
  du jeu.
- **Dans le casque**, maintenez Options une seconde pour ramener l'écran devant vous.

## Réglages utiles

- **Alignement des yeux** (Paramètres > Affichage) : corrige un décor dédoublé. À régler pour chaque jeu, depuis le menu
  du jeu.
- **Chargement rapide des disquettes** (Paramètres > Système, activé par défaut) : les écrans de chargement et les
  changements de disquette du Disk System vont environ dix fois plus vite.
- **Logos des jeux** (Paramètres > Bibliothèque) : affiche le logo du jeu à côté de son nom.

## L'étagère

- **Chaque jeu dans son vrai boîtier, à sa vraie taille** : boîtiers à clip pour la Master System, boîtes en carton pour
  la NES, boîtes japonaises plus petites pour la Famicom, et boîtiers transparents avec la disquette jaune pour le Disk
  System. Au lancement d'un jeu, la cartouche sort (ou le boîtier Disk System s'ouvre).
- **Onglets** : Tous les jeux, Joués récemment, Favoris, **Sega**, **Nintendo**, et un par région. L1 et R1 pour
  changer.
- **Des noms propres** : les longs noms comme `Rad Racer (1987-10)(Nintendo)(US)` s'affichent `Rad Racer (US)`.
- **Jaquettes** : StereoStation ne télécharge pas encore de jaquettes. Si vous récupérez les images de vos jeux avec
  [Skraper](https://www.skraper.net/) (ou Skyscraper, ES-DE, RetroArch) et les gardez à côté de vos jeux, il utilise les
  jaquettes, dos de boîte, captures, écrans titres et logos.

## Thèmes

| Thème | Apparence |
|---|---|
| **Stéréo** (par défaut) | l'espace bleu sombre, les boîtiers sur un sol sombre |
| **Anaglyphe** | clair : blanc avec du rouge et du cyan, les jaquettes en grille |
| **SegaScope** | noir et rouge, les boîtiers sur une grille rouge lumineuse |
| **Famicom 3D** | rouge profond et or, les boîtiers sur la pierre |
| Arcade, Bubblegum, Midnight, Terminal | synthwave, couleurs bonbon, noir absolu pour les écrans OLED, terminal vert |

## Sauvegardes

- **Aucun des jeux 3D** n'a de sauvegarde sur pile.
- **Les jeux Disk System** peuvent sauvegarder sur leur propre disquette, et certains y gardent des meilleurs scores ou
  temps. Ces données sont gardées dans le dossier `saves` sous le nom `<jeu>.ips`, et remises sur la disquette à la
  partie suivante.
- **Les sauvegardes d'état** fonctionnent dans tous les jeux.
- **Les autres jeux** avec sauvegarde sur pile sauvegardent dans `<jeu>.sav`, dans le dossier `saves`. L'écran
  Sauvegardes permet de les exporter, les importer et les supprimer.

## Aussi dans l'application

- Sauvegardes d'état, avance rapide, captures d'écran, chrono de speedrun, réglages par jeu, profils et temps de jeu.
- Des jeux sur un partage réseau, une clé USB ou le stockage étendu, en plus de la console.
- Changez n'importe quel réglage depuis le navigateur de votre téléphone ou ordinateur (Paramètres > Système > Réglages
  depuis votre téléphone).
- Anglais, français, portugais, espagnol et japonais.

## Compiler depuis les sources

Sous Linux ou WSL (Ubuntu 24.04) :

```bash
sudo apt install clang-18 lld-18 llvm-18 make ninja-build ccache pkg-config python3 python3-venv tar unzip wget curl cmake gh
gh auth login                                            # la compilation télécharge le pilote Vulkan de la PS5 avec gh
git clone <ce dépôt> StereoStation && cd StereoStation
SYSTEM=stereo tools/station/build-one.sh                 # -> dist/PPSA98648/ et StereoStation-PS5-v<version>.zip
```

- La compilation télécharge Gearsystem (`~/Gearsystem`) et Mesen (`~/Mesen`) dans les versions testées pour cette
  version.
- `tests/stereo_cores_test.c` fait tourner les deux émulateurs sur PC.
- [docs/STEREOSTATION-3D.md](../../../docs/STEREOSTATION-3D.md) explique (en anglais) le fonctionnement de chaque type
  de 3D dans le code.

## Remerciements

- **StereoStation-PS5** : JJBurtenshaw.
- **[Gearsystem](https://github.com/drhelius/Gearsystem)**, l'émulateur Master System, avec sa prise en charge des
  SegaScope : Ignacio Sanchez (drhelius).
- **[Mesen](https://github.com/SourMesen/Mesen)**, l'émulateur NES et Famicom : Sour.
- **[SwanStationPS5](https://github.com/darkxex/SwanStationPS5)**, l'interface : AngelXex.
- **Prise en charge du PS VR2** : hmd2, la bibliothèque du casque de
  [Photo Splat VR](https://github.com/Papyszoo/photo-splat-vr) par Papyszoo, qui s'appuie sur
  [PS5VR](https://github.com/theghostonline/PS5VR) (Husam Osman),
  [HLA-PSVR2](https://theghostonline.dev/theghostonline/HLA-PSVR2) (theghostonline) et
  [ps5-vulkan](https://github.com/mpereiraesaa/ps5-vulkan) (mpereiraesaa).
- **Polices des thèmes** : Space Grotesk, Outfit, Tomorrow et Jura (SIL Open Font License 1.1).
- Licences tierces : [THIRD-PARTY.txt](../THIRD-PARTY.txt).
