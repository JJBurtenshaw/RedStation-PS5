<p align="center"><img src="../art/stereostation-logo.png" width="240" alt="Logo de StereoStation"></p>

# StereoStation-PS5

**Les jeux en 3D de la Master System et de la NES, en vraie 3D, pour PS5 jailbreakée**, par JJBurtenshaw.

[English](../../../README.md) · Français · [Português](README.pt.md) · [Español](README.es.md) · [日本語](README.ja.md)

À la fin des années 1980, Sega et Nintendo vendaient chacun des lunettes 3D : les SegaScope 3-D Glasses pour la Master
System et, au Japon, le Famicom 3D System, des lunettes à obturateurs qui montraient à chaque œil sa propre image, image
par image. Une poignée de jeux ont été faits pour elles, et quelques jeux NES américains faisaient de même avec des verres
colorés ou un seul verre sombre. StereoStation fait tourner ces jeux avec deux émulateurs précis,
[Gearsystem](https://github.com/drhelius/Gearsystem) (Master System) et [Mesen](https://github.com/SourMesen/Mesen) (NES
et Famicom), dans l'interface de [SwanStationPS5](https://github.com/darkxex/SwanStationPS5) d'AngelXex, et garde les
deux yeux séparés jusqu'à l'écran : dans un casque PS VR2, sur une TV 3D, avec des lunettes anaglyphes, ou en 2D sur
n'importe quelle TV. Tous les autres jeux Master System et NES tournent aussi, en 2D.

> **Version 0.1 : un premier aperçu.** Les jeux 3D ci-dessous sont testés sur PC ; les tests sur PS5 et dans un casque
> PS VR2 sont en cours.

## La précision d'abord

- **La 3D propre aux jeux** : rien n'est deviné, dessiné deux fois ou ajouté. Chaque image que voit un œil est une image
  que le jeu a dessinée pour cet œil, au moment où il l'a dessinée.
- **Chaque image pour son œil** : les lunettes passaient d'un œil à l'autre 60 fois par seconde, chaque œil en voyait
  donc 30. StereoStation montre à chaque œil toutes les images dessinées pour lui, et jamais une image destinée à l'autre.
- **Deux émulateurs réputés pour leur précision** : Gearsystem (Ignacio Sanchez) pour la Master System et Mesen (Sour)
  pour la NES, la Famicom et le Famicom Disk System, chacun en cœur libretro, choisi selon le fichier du jeu.
- **Les émulateurs laissés tels quels** : la prise en charge des SegaScope propre à Gearsystem est utilisée sans
  changement. Mesen n'est modifié qu'à un seul endroit, pour noter ce que les jeux Famicom 3D System disent à leurs
  lunettes (`tools/build-mesen.sh`, `cores/mesen/patches/`).

## Les jeux, un par un

Voici tous les jeux stéréoscopiques faits pour les lunettes 3D des deux consoles jusqu'en 1991. Le jeu est reconnu par
le nom de son fichier (tel que l'étagère l'affiche) : gardez-y le titre, par exemple `Rad Racer (USA).nes`,
`Highway Star (Japan).nes`.

### Master System : les SegaScope 3-D Glasses

Avant de dessiner chaque image, un jeu SegaScope écrit sur le port des lunettes (adresse `$FFF8`) quel obturateur
ouvrir. Gearsystem surveille cette écriture et donne chaque image à son œil ; StereoStation garde la dernière image de
chaque œil et montre les deux ensemble. Pour tous les jeux Master System, la colonne vide que la plupart des jeux
laissent à gauche de l'écran est aussi masquée, et l'image a la forme 4:3 d'une TV.

| Jeu | Ce que fait StereoStation |
|---|---|
| Blade Eagle 3-D | rien de plus : en 3D dès le départ |
| Maze Hunter 3-D | rien de plus : en 3D dès le départ |
| Out Run 3-D | rien de plus : en 3D dès le départ |
| Poseidon Wars 3-D | rien de plus : en 3D dès le départ |
| Space Harrier 3-D | rien de plus : en 3D dès le départ |
| Zaxxon 3-D | rien de plus : en 3D dès le départ |
| Missile Defense 3-D | en 3D dès le départ ; il se vise avec le pistolet Light Phaser, que StereoStation n'a pas encore : on peut le regarder en 3D, mais pas y jouer |
| Line of Fire | a un mode 3D caché, choisi en maintenant les boutons 1 et 2 au démarrage de la console : StereoStation les maintient pour vous pendant la première seconde et demie (90 images), alors n'appuyez sur rien avant l'écran titre |

### Famicom : le Famicom 3D System

Un jeu Famicom 3D System commande les obturateurs des lunettes par la ligne OUT1 du port manette (le bit 1 de chaque
écriture à `$4016`). Le Mesen modifié note cette ligne pour chaque image qu'il dessine : StereoStation sait ainsi à quel
œil l'image est destinée et la lui donne. Plusieurs de ces jeux démarrent en 2D et n'activent leur 3D qu'avec un bouton.
StereoStation l'active pour vous, en gardant dans la mémoire du jeu son propre réglage 3D activé : tous se jouent donc
en 3D.

| Jeu | Système | Ce que fait StereoStation |
|---|---|---|
| Attack Animal Gakuen | Famicom | rien de plus : en 3D dès le départ |
| Cosmic Epsilon | Famicom | rien de plus : en 3D dès le départ |
| Falsion | Famicom Disk System | rien de plus : « 3 Dimension Play » est déjà choisi sur son écran titre |
| Highway Star (le Rad Racer japonais) | Famicom | la 3D du jeu s'active avec Select pendant une course : StereoStation garde son réglage 3D (`$E0`) activé tant qu'une course a lieu (`$33` vaut 1) et désactivé entre les courses, où les menus et la carte du circuit s'afficheraient mal avec lui |
| JJ (Tobidase Daisakusen Part II) | Famicom | la 3D du jeu s'active avec Select : StereoStation garde son réglage 3D (`$2A`) activé dès le départ ; l'écran titre et la démo n'en sont pas affectés |
| Famicom Grand Prix II: 3D Hot Rally | Famicom Disk System | la 3D du jeu s'active avec Select pendant une course : StereoStation garde ses deux réglages 3D (`$32`, `$33`) activés |
| Fuuun Shourin Ken: Ankoku no Maou | Famicom Disk System | sa 3D se choisit en maintenant A en appuyant sur Start à l'écran titre : StereoStation garde son réglage 3D (`$C6`) activé dès le départ ; l'introduction, l'écran titre et les écrans d'histoire n'en sont pas affectés |

### NES et Disk System : rouge et bleu à tour de rôle

Les 3-D WorldRunner et Rad Racer américains étaient livrés avec des lunettes en carton rouge et bleu au lieu de lunettes
à obturateurs. Dans leur mode 3D, ils dessinent une image rouge pour l'œil gauche, puis une image cyan (vert et bleu)
pour le droit, à tour de rôle, 60 fois par seconde ; les lunettes et la rémanence de l'écran faisaient le reste. Le
japonais Tobidase Daisakusen, sur Disk System, fait de même.

StereoStation observe à quel point chaque image est rouge. Quand le rouge monte et descend d'une image à l'autre (six
alternances de suite), il sait que le jeu est dans son mode 3D et donne l'image rouge à l'œil gauche et l'image cyan au
droit, chacune en gris (faite à partir de sa couleur la plus vive : la couleur du verre est retirée et les deux yeux
sont aussi lumineux l'un que l'autre). La 3D fonctionne alors sans scintillement ni verres colorés : dans le casque, sur
une TV 3D ou avec les vues anaglyphes. Quelques images après que le jeu quitte son mode 3D, l'image revient aux deux
yeux, en couleur.

| Jeu | Système | Ce que fait StereoStation |
|---|---|---|
| 3-D WorldRunner | NES | la 3D du jeu s'active avec Select : StereoStation garde son réglage 3D (`$2A`) activé dès le départ ; les images rouges et bleues vont chacune à son œil, en gris |
| Rad Racer | NES | la 3D du jeu s'active avec Select pendant une course : StereoStation la garde activée pendant les courses (`$E0` tant que `$33` vaut 1), comme pour Highway Star ; les images rouges et bleues vont chacune à son œil, en gris. Rad Racer II n'a pas de 3D et n'est pas touché |
| Tobidase Daisakusen | Famicom Disk System | comme 3-D WorldRunner, qu'il est : `$2A` gardé activé, les images rouges et bleues à chaque œil, en gris |

### Orb-3D : l'effet Pulfrich

Orb-3D (NES) était livré avec des lunettes au verre gauche transparent et au verre droit sombre, et rien dans le jeu
n'est dessiné deux fois. Il repose sur l'effet Pulfrich : l'œil derrière un verre sombre reçoit moins de lumière, et le
cerveau met un peu plus de temps à voir une image sombre qu'une image claire ; l'œil droit voit donc tout un instant
après le gauche. Tout ce qui se déplace sur le côté est alors à une place légèrement différente pour chaque œil, et cet
écart se lit comme de la profondeur : dans un sens, l'objet sort de l'écran, dans l'autre, il s'y enfonce. Orb-3D fait
sans cesse osciller son Orb d'un côté à l'autre, pour que sa profondeur change sans arrêt.

StereoStation fait avec le temps ce que le verre faisait avec la lumière : l'œil gauche voit l'image que le jeu vient de
dessiner et l'œil droit celle d'il y a deux images (1/30 de seconde), toutes deux à pleine luminosité et en couleur. Plus
besoin de verre sombre, le décalage est le même pour tous les joueurs (avec de vraies lunettes, il dépend du verre et de
l'éclairage de la pièce), et cela fonctionne dans le casque, sur une TV 3D et avec les vues anaglyphes.

### Tous les autres jeux

Tous les autres jeux Master System, NES, Famicom et Famicom Disk System tournent comme ils l'ont toujours fait, en 2D (la
même image pour les deux yeux dans le casque). Les jeux Disk System demandent de temps en temps une face de disquette :
Mesen insère celle que le jeu demande.

## Les vues 3D

Paramètres > Affichage > Vue 3D choisit comment les deux yeux vous parviennent :

| Vue | Pour | Ce que vous voyez |
|---|---|---|
| **PS VR2** (Paramètres > PS VR2) | un casque PS VR2 | chaque œil sa propre image, sur un écran flottant dans le noir |
| **2D** | n'importe quelle TV | l'image de l'œil gauche, à plat |
| **Lunettes rouge/cyan**, **Lunettes rouge/bleu** | des lunettes anaglyphes | les deux yeux à la fois, en 3D |
| **Télé 3D** | une TV ou un moniteur 3D en mode côte à côte | les deux yeux côte à côte, chacun dans sa moitié de l'écran |
| **Yeux croisés** | vos propres yeux | les deux côte à côte, l'image de l'œil droit à gauche : louchez jusqu'à ce qu'elles se rejoignent. Déconseillé, car cela fatigue les yeux |

Avec Utiliser le PS VR2 activé, la 3D est celle du casque : Vue 3D est verrouillée et la TV montre l'image 2D. Désactivez
Utiliser le PS VR2 pour choisir à nouveau une vue pour la TV.

**PS VR2** : activez Paramètres > PS VR2 > Utiliser le PS VR2 (ou sur la page PS VR2 du premier démarrage). Dès qu'un casque
est branché et allumé, le jeu y est, chaque œil sur son propre écran dans le noir ; la TV continue d'afficher le jeu.
L'écran reste en place dans la pièce, devant l'endroit où vous regardiez quand le casque s'est allumé : vous pouvez
tourner la tête et regarder autour ; maintenez Options une seconde pour le ramener devant vous. Taille de l'écran (36 à
72 degrés de large), Distance (la 3D propre aux jeux se place devant et derrière l'écran) et Écran (Fixe dans la pièce,
ou Suit votre tête) sont à côté. L'étagère et les menus sont aussi dans le casque, les boîtiers de l'étagère en 3D sur
fond noir (Paramètres > PS VR2 > Étagère en 3D, Arrière-plan). Éteignez le casque et le jeu continue sur la TV.

## Ce qu'il vous faut

- **Une PS5 jailbreakée** avec [etaHEN](https://github.com/etaHEN/etaHEN) et kstuff chargés.
- **[ShadowMountPlus](https://github.com/drakmor/ShadowMountPlus)**, chargé à chaque démarrage : il met StereoStation
  sur l'écran d'accueil depuis `/data/homebrew/PPSA98648/`.
- **Un client FTP**, par exemple le serveur FTP d'etaHEN sur le port 2121 avec FileZilla.
- **Vos propres jeux**, copiés depuis des cartouches et disquettes que vous possédez : `.sms` (ou `.bin`), `.nes` (ou
  `.unf`), `.fds`, zippés ou non.
- **Pour les jeux Famicom Disk System seulement** : son BIOS, `disksys.rom`, dans `/data/StereoStation/bios/`.
- **Pour la 3D** : un casque PS VR2, une TV ou un moniteur 3D avec un mode côte à côte, ou des lunettes rouge/cyan ou
  rouge/bleu.

> **Aucun jeu, BIOS ni autre donnée protégée par le droit d'auteur n'est inclus avec StereoStation, et aucun ne sera
> fourni.**

## Pour commencer

1. **Téléchargez** `StereoStation-PS5-v<version>.zip` depuis la
   [dernière version](https://github.com/JJBurtenshaw/StereoStation-PS5/releases/latest) et décompressez-le : il contient
   le dossier `PPSA98648`.
2. **Installez l'application** : copiez le dossier `PPSA98648` dans `/data/homebrew/` par FTP, puis réglez ses
   permissions sur `777` (dans FileZilla : clic droit sur le dossier → *Droits d'accès au fichier* → `777`, en incluant
   les sous-dossiers).
3. **Redémarrez ShadowMountPlus** (ou la console). StereoStation apparaît sur l'écran d'accueil.
4. **Lancez StereoStation une fois.** Il crée ses dossiers dans `/data/StereoStation/` et ouvre une courte
   configuration, avec sa page PS VR2.
5. **Ajoutez vos jeux** dans `/data/StereoStation/games/`, tous ensemble ou dans vos propres dossiers, et `disksys.rom`
   dans `/data/StereoStation/bios/` pour les jeux Disk System.
6. **Redémarrez StereoStation.** L'étagère s'ouvre avec vos jeux.

### Dossiers

```text
/data/homebrew/PPSA98648/     l'application
/data/StereoStation/
├── games/                    vos jeux, tous ensemble ou dans vos propres dossiers
├── bios/                     disksys.rom, pour les jeux Famicom Disk System
├── saves/                    sauvegardes sur pile : <jeu>.sav
├── saves-export/             sauvegardes exportées depuis l'écran Sauvegardes (.sav)
├── import/                   sauvegardes .sav à importer
├── states/                   sauvegardes d'état
├── covers/                   vos propres images de jaquettes
├── logs/                     le journal de la session (à joindre aux rapports de bug)
└── StereoStation.ini         réglages
```

Sont aussi lus : sur les clés USB et le stockage étendu (`/mnt/usb0` à `/mnt/usb7`, `/mnt/ext0`, `/mnt/ext1`), un
dossier `stereo/` ou `StereoStation/` (Paramètres > Système > Dossier des jeux sur les unités), et les partages NFS de
Paramètres > Système > Partages NFS.

## L'étagère

- **Chaque jeu dans son propre boîtier, à sa taille réelle** : un jeu Master System dans son boîtier à clip, un jeu NES
  dans sa boîte en carton, un jeu Famicom dans sa boîte japonaise plus petite, et un jeu Disk System dans son boîtier
  transparent, la jaquette derrière la façade et la disquette jaune en bas. Quand un jeu démarre, sa cartouche sort de
  son boîtier ou de sa boîte ; la façade d'un boîtier Disk System se rabat vers le bas pour montrer la disquette.
- **Onglets** : Tous les jeux, Joués récemment, Favoris, **Sega** (les jeux Master System), **Nintendo** (les jeux NES,
  Famicom et Disk System), et par région. L1 et R1 passent de l'un à l'autre.
- **Des noms propres** : les noms au style TOSEC, comme `Rad Racer (1987-10)(Nintendo)(US)`, s'affichent
  `Rad Racer (US)` ; un jeu Disk System compte comme japonais. Les étiquettes de chaque jeu disent sur quoi il est
  sorti : cartouche Master System, cartouche NES, cartouche Famicom ou disquette Disk System.
- **Vos images récupérées** : jaquettes, dos de boîte, captures d'écran, écrans titres et logos déjà récupérés avec
  [Skraper](https://www.skraper.net/), Skyscraper, ES-DE ou RetroArch et gardés à côté de vos jeux sont utilisés sur
  les boîtiers et dans les détails de chaque jeu (Paramètres > Bibliothèque > Utiliser les images déjà récupérées à
  côté des jeux). StereoStation ne télécharge pas encore d'images : récupérez celles de vos jeux pour leurs jaquettes. Le logo
  du jeu s'affiche à côté de son nom (Paramètres > Bibliothèque > Logos des jeux).

## Thèmes

Quatre bien à lui, et quatre partagés :

| Thème | Apparence |
|---|---|
| **Stéréo** (par défaut) | l'espace profond et le bleu du logo : les boîtiers sur un sol sombre |
| **Anaglyphe** | du papier blanc et le rouge et le cyan des lunettes : clair, les jaquettes en grille |
| **SegaScope** | le noir des lunettes SegaScope et le rouge de la Master System : les boîtiers sur une grille rouge lumineuse |
| **Famicom 3D** | le rouge profond et l'or de la Famicom : les boîtiers sur la pierre |
| Arcade, Bubblegum, Midnight, Terminal | synthwave ; couleurs bonbon ; noir absolu pour les écrans OLED ; phosphore vert |

Chacun a sa propre police : Space Grotesk, Outfit, Tomorrow et Jura.

## Commandes

| DualSense | Master System | NES et Famicom |
|---|---|---|
| Croix directionnelle (ou le stick gauche) | croix directionnelle | croix directionnelle |
| Croix, Rond | 1, 2 | B, A |
| Create | | Select |
| Options | Pause (sur la console) | Start |

**Pendant une partie**, maintenez le pavé tactile et appuyez sur : R2 avance rapide, Carré capture d'écran, Triangle
lancer/mettre en pause le chrono, Rond le remettre à zéro. Le menu du jeu (sauvegardes d'état, réglages) s'ouvre avec
les boutons choisis dans Paramètres > Commandes > Menu du jeu. Dans le casque, maintenez Options une seconde pour ramener
l'écran devant vous.

## Aussi dans l'application

- **Sauvegardes** : la sauvegarde sur pile de chaque jeu, écrite seulement quand le jeu la modifie, sur un fil
  d'exécution à part pour que le jeu n'attende jamais le stockage. L'écran Sauvegardes les liste, les exporte, les
  importe et les supprime.
- **Sauvegardes d'état**, avance rapide, captures d'écran, chrono de speedrun, réglages par jeu, profils et temps de jeu.
- **Des jeux sur des serveurs NFS**, sur des clés USB et le stockage étendu, ainsi que sur la console.
- **Les réglages depuis votre téléphone** : chaque réglage est aussi sur une page dans le navigateur de votre téléphone
  ou ordinateur, sur le même réseau (Paramètres > Système > Réglages depuis votre téléphone).
- En anglais, français, portugais, espagnol et japonais.

## Compiler depuis les sources

Sous Linux ou WSL (Ubuntu 24.04) :

```bash
sudo apt install clang-18 lld-18 llvm-18 make ninja-build ccache pkg-config python3 python3-venv tar unzip wget curl cmake gh
gh auth login                                            # la compilation télécharge le pilote Vulkan de la PS5 avec gh
git clone <ce dépôt> StereoStation && cd StereoStation
SYSTEM=stereo tools/station/build-one.sh                 # -> dist/PPSA98648/ et StereoStation-PS5-v<version>.zip
```

La compilation clone Gearsystem (`~/Gearsystem`) et Mesen (`~/Mesen`) à côté du dépôt, aux commits sur lesquels cette
version a été testée. `tests/stereo_cores_test.c` fait tourner les deux émulateurs sur PC et compte les images de
chaque œil (`tools/make-stereo-test-roms.py` crée deux petites cartouches de test qui affichent une couleur différente
dans chaque œil). [docs/STEREOSTATION-3D.md](../../../docs/STEREOSTATION-3D.md) explique (en anglais) comment chaque
type de 3D est détecté et où se trouve le code.

## Remerciements

- **StereoStation-PS5** : JJBurtenshaw.
- **[Gearsystem](https://github.com/drhelius/Gearsystem)**, l'émulateur Master System, avec sa prise en charge des
  SegaScope 3-D Glasses : Ignacio Sanchez (drhelius).
- **[Mesen](https://github.com/SourMesen/Mesen)**, l'émulateur NES et Famicom : Sour.
- **[SwanStationPS5](https://github.com/darkxex/SwanStationPS5)**, l'interface : AngelXex.
- **PS VR2** : la bibliothèque du casque, hmd2, de [Photo Splat VR](https://github.com/Papyszoo/photo-splat-vr) par
  Papyszoo. On y trouve : la configuration du casque et l'envoi des images de [PS5VR](https://github.com/theghostonline/PS5VR)
  (Husam Osman) ; le rythme des images de [HLA-PSVR2](https://theghostonline.dev/theghostonline/HLA-PSVR2)
  (theghostonline) ; et la disposition en tuiles de la mémoire des yeux, du moteur de rendu CPU de
  [ps5-vulkan](https://github.com/mpereiraesaa/ps5-vulkan) (mpereiraesaa), que le dessin des yeux de StereoStation
  utilise aussi.
- **Polices des thèmes** : Space Grotesk, Outfit, Tomorrow et Jura, SIL Open Font License 1.1.
- Licences tierces : [THIRD-PARTY.txt](../THIRD-PARTY.txt).
