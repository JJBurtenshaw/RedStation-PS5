# Features in detail

The longer story of what the app's README sums up under *Also in the app*: playing from a network share, zipped games
and BIOS packs, art already scraped for another frontend, settings from your phone, and how each game's frames reach
the screen.

## Each game at its own pace

The app shows each frame **when the game's own clock says**, not when the TV's refresh happens to come: a Super
Nintendo game at 60.10 frames a second, a Mega Drive one at 59.92, a European game at 50. On a TV with VRR (and VRR on
in the PS5's Screen and Video settings), the TV refreshes with the game, so nothing is dropped or shown twice. Without
VRR, the picture is fitted to the screen's refresh as smoothly as it allows. Settings > Display > Video output shows the
mode in use and whether VRR was found.

## Made for NFS shares

The app is tuned for games kept on a NAS or a PC on your network, so a share plays like a drive in the console:

- **Discs read ahead** (disc games). While a game plays, what it will read next is already on its way, in large
  pieces, and by default the whole disc ends up in the console's memory as you play (Settings > System > Load whole disc into
  memory). A game that jumps across its disc for a cutscene or a song doesn't wait for the network, and doesn't stutter.
- **Copies on the console, if you want them** (disc games). Settings > System > Keep disc copies on the console keeps the discs you
  play (10 to 100 GB, on an extended storage drive when one is plugged in): the next time, a game starts at once, with
  nothing read from the network. The least recently played make room for new ones. Off by default.
- **Cartridges read once.** A cartridge game is read whole as it starts, so nothing waits for the network while you play.
- **A quick library.** Scanning a share lists the games without opening them, multi-disc games get their playlists in
  the app's own folder (a share is only read, never written to), and a cover that can't be found anywhere isn't looked
  for again on every scan.
- **Several shares at once** (Settings > System > NFS shares), listed on the shelf like drives.

## Zipped games and BIOS packs

- **Cartridge games in zips** (Mega Drive / 32X, PC Engine and Super Nintendo games): a `.zip` holding a game plays as it is. The
  file in it with the system's extension is played (or its only file); saves, states and settings go by the zip's name,
  so a game zipped later keeps them. CD games in zips aren't supported: use CHD, which is smaller anyway.
- **BIOS packs**: a `.zip` in the app's BIOS folder counts as the files in it, found by their checksums whatever their
  names, so a pack of every BIOS there is can go in as it is. They are unpacked once into the BIOS folder's hidden
  `.unzipped` folder, again only when the zip changes.

## Already scraped? Your art is used

A library already set up for RetroPie / EmulationStation, ES-DE or RetroArch keeps its pictures. They are found beside
the games, in the game's folder or the one above it (a system folder with its games in region subfolders), by the
game's file name:

| | Skraper, Skyscraper (RetroPie, EmulationStation) | ES-DE | RetroArch |
|---|---|---|---|
| Covers | `media/box2dfront`, `media/covers` | `covers` | `Named_Boxarts` |
| Gameplay screenshots | `media/screenshot`, `media/screenshots` | `screenshots` | `Named_Snaps` |
| Title screens | `media/sstitle`, `media/titlescreens` | `titlescreens` | `Named_Titles` |
| Disc and cartridge scans, shown as the disc or cartridge that comes out of the case (else the drawn one) | `media/support` (Skraper's name for them) | `physicalmedia` | |

**Box backs and spines** (Settings > Library > Box backs, Spines, on by default): when the selected game has its own
box back (Skraper's `media/box2dback` or `media/boxes`, ES-DE's `backcovers`), L3, on the shelf or in its details,
turns the case round to it and to its front again. The right stick still tilts the case only as far as its
sides. Spines puts the game's own box side (Skraper's `media/box2dside`,
or `media/boxes` in its Recalbox layout) down the selected case's spine, and on a cardboard box its top end too
(Skraper's box top). Without them, the case's own back and spine.

A game's details (on the shelf) say where its cover came from: your pick, beside the game, scraped art, the covers
folder, or downloaded from libretro-thumbnails.

**Game logos** (Settings > Library > Game logos, off by default): the selected game's logo beside its name, at the
right, from Skraper's wheel pictures (`media/wheel`, `media/wheels`), marquees (`media/marquee`, ES-DE's `marquees`) or
Batocera's `images/<game>-marquee.png`; just the name when there is none.

Skraper's own folder names are read too: title screens in `media/screenshottitle`, and covers in `media/images` when a
`media/mix` folder sits beside it (Skraper's Recalbox layout, the mix kept apart). Without one, `media/images` is left
alone: Skraper's RetroPie default makes it a mix of cover, screenshot and logo. The older single folder
(`images/<game>-thumb.png`) works for covers too.

Skraper's folder names don't always say what they hold. Each one, as it is in a scraped library, the media that fills
it in Skraper, and where the apps use it:

<p align="center">
  <img src="screenshots/skraper-media.png" width="100%" alt="Skraper's media for OutRun: Box 2D, Box 2D (back), Box 2D (side), Support, Screenshot, Title screenshot and Wheel">
</p>

Set Skraper's image size to fit 1920×1080, keeping the ratio. Big box scans then come down to 1080 pixels high, the
most the apps use, and smaller pictures stay as they are on ScreenScraper (they are never enlarged).

<p align="center">
  <img src="screenshots/skraper-resize.png" width="63%" alt="Skraper's image size: Resize width to 1920, Resize height to 1080, Keep image ratio">
</p>

| In Skraper | Folder in `media` | What's in it | Where it shows |
|---|---|---|---|
| Box 2D | `box2dfront` (or `covers`), or `images` in Skraper's Recalbox layout (beside a `mix` folder, or named with a checksum) | box fronts | the front of each case or box on the shelf |
| Box 2D (back), Box 2D (side) | `boxes` (or `box2dback`, `box2dside`, `box2dtop`) | box backs, sides and tops | L3 turns a case round to its back; the side down its spine, the top on a box's top end |
| Support | `support` | **cartridge and disc scans** | the cartridge or disc that comes out of the case when a game starts |
| Screenshot | `screenshot` | gameplay screenshots | a game's details |
| Title screenshot | `screenshottitle` (or `sstitle`) | title screens | a game's details |
| Wheel | `wheels` (or `wheel`) | logos | beside the selected game's name |

The apps look their best with real box art, so the READMEs recommend scraping with Skraper (ScreenScraper's art).

They come before anything downloaded, and work with downloads off; a cover picked on the shelf, or an image named like
the game next to it, still comes first. A copy sized for the screen (covers up to 1080 pixels high, the interface's own
height) is kept on the console, so a share's pictures are read once, and again only when they change (a library scraped
again). Settings > Library > Use scraped art beside games turns it all off, and with it the few looks at the share it
costs.

## Settings from your phone

Every setting is also on a small web page that the app serves on your network, so a phone or a computer on the same
network can change them with a real keyboard: NFS share addresses, folder names, the theme, anything in Settings.

- **Turning it on**: Settings > System > Settings from your phone. The page's QR code and address
  (`http://<the console's address>:8095/`) show beside it; scan the code or type the address.
- **At the first start**, the setup's second page offers the same: the whole setup from the phone, then *Finished
  setting up* on the console, or *Set up here instead* for the setup's pages one at a time.
- A change made on the phone applies on the console at once, with a notice saying what changed.
- **Saves**: the page also lists each game's save slots, to download a save or upload one, and to write a note on a slot.

The page is only on your own network, with no password: turn it off if others share that network.
