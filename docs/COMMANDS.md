# Station apps: build and release commands

Every command below runs from `~/StubStation`, the one checkout that builds all five apps. Each block starts with
`cd ~/StubStation`, so you can paste any of them on its own.

## 1. Set up a new computer (Ubuntu 24.04 or WSL)

Run once on a fresh install. It installs the tools, signs you in to GitHub, clones the source and builds all five apps.
Put your own name and email in the `git config` line.

```bash
sudo apt update && sudo apt install -y git clang-18 lld-18 llvm-18 make ninja-build ccache pkg-config python3 python3-venv python3-numpy python3-pil python3-scipy tar unzip wget curl cmake gh
gh auth login && gh auth setup-git
git config --global user.name "<your name>" && git config --global user.email "<your email>"
git clone https://github.com/JJBurtenshaw/StubStation-PS5.git ~/StubStation
cd ~/StubStation && tools/station/build.sh
```

- `gh auth login` lets the build fetch the PS5's Vulkan driver, and fall back on your private Station-deps backup if a
  source disappears.
- `gh auth setup-git` lets the release scripts push to your five repositories.
- The first build clones each emulator beside the checkout (`~/Ymir`, `~/Geargrafx`, `~/BlastEm`, `~/bsnes`) at the
  version the apps were tested on, so it takes a while.
- The PS5 is expected at `192.168.1.199`. If it moves, put `PS5_HOST=<address>` in front of any upload command.
- The numpy, Pillow and SciPy packages are only for the art scripts (logos, icons, case art).

## 2. Rebuild and upload all apps

Builds all five apps from what's committed and checked out, then sends each one's changed files to the PS5 over FTP.

```bash
cd ~/StubStation && tools/station/build.sh && tools/station/upload.sh
```

- The build order is StubStation, YmirStation, TurboStation, MegaStation, CycleStation. Built apps land in
  `dist/<title ID>/`, with a release zip beside each.
- The upload stops at the first app that fails. Run the same command again and it picks up where it stopped.
- To send every file again (after reinstalling an app on the PS5): `cd ~/StubStation && tools/station/upload.sh --all`.
- To see what would be sent without sending: `cd ~/StubStation && tools/station/upload.sh --dry`.

## 3. Rebuild and upload one app

Name the app by its system (table in section 8). For example, MegaStation:

```bash
cd ~/StubStation && tools/station/build.sh md && tools/station/upload.sh md
```

Swap `md` for `stub`, `saturn`, `pce` or `snes`. Several at once also works:
`tools/station/build.sh md snes && tools/station/upload.sh md snes`.

- After changing a core's patches (for example `cores/blastem/patches`), the first build regenerates that emulator from
  scratch, so it takes longer.
- To send every file of one app again: `cd ~/StubStation && SYSTEM=md tools/station/upload-one.sh --all`.

## 4. Create a new app using StubStation as a base

A new app is a new system in this same checkout, not a separate project. The example makes PocketStation for a system
called `gb`; pick your own name, system and a title ID no other app uses (the next free one is PPSA98648).

1. Create the system. This writes its profile, settings, `systems/gb/` folder (README, `sce_sys`, placeholder art in the
   accent colour) and its Makefile block:

   ```bash
   cd ~/StubStation && python3 tools/new-station.py gb PocketStation PPSA98648 --accent '#8bc34a'
   ```

2. Build it and put it on the PS5. It installs and runs StubStation's test core until an emulator is plugged in:

   ```bash
   cd ~/StubStation && tools/station/build.sh gb && tools/station/upload.sh gb
   ```

3. Optional: your own logo and background. Save them as `systems/gb/art/pocketstation-logo-source.png` and
   `systems/gb/art/pocketstation-background-source.png`, then:

   ```bash
   cd ~/StubStation && python3 tools/make-station-art.py gb && python3 tools/make-ymirstation-case-textures.py --system gb
   ```

4. Commit it, so the release scripts will publish it:

   ```bash
   cd ~/StubStation && git add -A && git commit -m "PocketStation: a new app"
   ```

- Plugging in the real emulator is in `docs/STATION.md`, section 5.
- The build, upload and release scripts take the new system by name (`gb`). To include it when you run them with no
  names, add it to the `systems=(stub saturn pce md snes vb)` line in `tools/station/build.sh`, `upload.sh`, `release.sh`
  and `check-github.sh`.

## 5. Publish an app to GitHub (first time)

Creates the app's repository `JJBurtenshaw/<App>-PS5`, pushes the source with the app's own README and `sce_sys` at the
top, and publishes its release zip. Build and commit first: the script refuses uncommitted changes and needs the app's
zip in `dist/`.

```bash
cd ~/StubStation && tools/station/build.sh gb && PUBLIC=1 SYSTEM=gb tools/station/release-one.sh
```

- `PUBLIC=1` creates the repository public. Leave it out to create it private, and make it public later on GitHub.
- The app's branch is kept in its own folder beside the checkout (`~/PocketStation-repo`), so `~/StubStation` stays on
  its branch.
- To create the repository and push the source without publishing a release yet:
  `cd ~/StubStation && NO_RELEASE=1 SYSTEM=gb tools/station/release-one.sh`.

## 6. Update one app's GitHub with the latest build

Pushes the committed source to the app's repository and publishes its newest zip as the latest release. For example,
MegaStation:

```bash
cd ~/StubStation && tools/station/build.sh md && tools/station/release.sh md
```

- **Same version again:** the release's zip is replaced by this build's, and it stays the latest release. Nobody's app is
  told about an update.
- **New version** (people get the update offer): bump it first, then run the command above. For MegaStation 1.0.2, set
  `SwanStationPS5_VERSION` to `"1.0.2"` in `src/profiles/md.h` and `contentVersion` to `"01.000.002"` in
  `systems/md/sce_sys/param.json`, then commit:

  ```bash
  cd ~/StubStation && git commit -am "MegaStation 1.0.2"
  ```

- **What's new:** a new version's release page lists `docs/release-notes/<system>.md` (for MegaStation, `md.md`). Its
  first line is the version it describes, `## 1.0.2`, then the changes, one `- ` line each. Rewrite it for each new
  version and commit it with the version bump: `release.sh` won't publish a new version whose notes name another one.
  With no file, the release has no "What's new".
- **Release candidate** (to try a new version on your PS5 first, and the update to it): with the new version set as
  above, build it with `RC=1` (then `RC=2`, and so on) and send it to the console. It is never published:

  ```bash
  cd ~/StubStation && RC=1 tools/station/build.sh md && tools/station/upload.sh md
  ```

  `BETA=1` does the same for a beta, shown as `1.0.2-beta1` (use one or the other for a version, not both).
  The app shows its version as `1.0.2-rc1`. Once you publish 1.0.2 (the command above, without `RC`), its updater offers
  it 1.0.2: a release is newer than its own candidates. `release.sh` refuses to run with `RC` set, or when the last build
  was a candidate, so build without it first.
- When a new version is published, the app's older releases are deleted with their tags. `KEEP_OLD=1` in front of
  `tools/station/release.sh` keeps them.
- StubStation's repository is the `station` branch itself. For StubStation, use `stub` in place of `md`.

## 7. Update all apps' GitHub pages

Builds all five, sends them to the PS5, then updates every repository (source, README, `sce_sys`) and publishes each
app's newest zip. The last command checks every repository as a store sees it.

```bash
cd ~/StubStation && tools/station/build.sh && tools/station/upload.sh && tools/station/release.sh && tools/station/check-github.sh
```

- To update the repositories without building (the zips in `dist/` are already current):
  `cd ~/StubStation && tools/station/release.sh`.
- Every app is tried even when one fails. A summary at the end says which went through.
- Each app publishes its own version. An app whose version didn't change keeps its release, with the zip replaced by this
  build's.
- To also refresh the private backup of everything the build downloads: `cd ~/StubStation && tools/station/backup-deps.sh`.

## Back up the whole project

Makes `STATION-backup-<date>_<time>.tar.gz`: the checkout with every branch and its full history, uncommitted work, and
the upload records. The build's output and downloads are left out (`build/`, `dist/`, `.deps/`), because the build makes
them again.

```bash
cd ~/StubStation && BACKUP_DIR=/mnt/c/Users/jon/Documents tools/station/backup.sh
```

Leave out `BACKUP_DIR=…` to save it in your home folder. To restore it, on this computer or another:

```bash
tar -xzf STATION-backup-<date>_<time>.tar.gz -C ~ && cd ~/StubStation && git worktree prune && tools/station/build.sh
```

## Start fresh: what you need

The newest backup file and your GitHub account are enough to start over on a new computer. Everything else comes back
from them.

| What | Where it lives | Notes |
| --- | --- | --- |
| `STATION-backup-<date>_<time>.tar.gz` | your own copy | Every branch and its history, all five apps' source, the BlastEm patches, logos, backgrounds, art sources, uncommitted work, upload records. Make a new one after each change you care about. |
| Your GitHub account | GitHub | Holds the five app repositories and the private `Station-deps` repository: the copy of everything the build downloads, plus the pre-flatten history archive. Keep its login, and any two-factor recovery codes, somewhere safe. |
| Your BIOS files and games | your NAS | Not part of the project, so not in the backup. |
| `station-scripts.zip` | your own copy | Optional: a readable copy of the scripts, which are also in the backup. |
| This document | `docs/COMMANDS.md`, or exported | How to restore, and every step after. |

Left out of the backup on purpose: `build/`, `dist/` and `.deps/`, the emulators' sources (`~/Ymir`, `~/Geargrafx`,
`~/BlastEm`, `~/bsnes`) and the apps' folders (`~/YmirStation-repo` and the others). The build and the release scripts
make them again.

To start over from the backup on a new Ubuntu 24.04 or WSL install, run the `apt` and `gh auth` lines from section 1,
then:

```bash
tar -xzf /mnt/c/Users/jon/Documents/STATION-backup-<date>_<time>.tar.gz -C ~ && cd ~/StubStation && git worktree prune && tools/station/build.sh
```

Without the backup, GitHub alone still gets you back: section 1 clones `StubStation-PS5`, which has everything except
uncommitted work.

## Other scripts

Each runs from the checkout and starts with `cd ~/StubStation`. All of them are in `tools/` and `tools/station/`.

| When | Command |
| --- | --- |
| After a release: check every repository as a store sees it (public, latest release, zip, title ID, icon) | `cd ~/StubStation && tools/station/check-github.sh` |
| Keep a private copy of everything the build downloads, in Station-deps | `cd ~/StubStation && tools/station/backup-deps.sh` |
| A download source has gone away: put back the build's downloads from that copy | `cd ~/StubStation && tools/station/restore-deps.sh` |
| A new computer: check the tools the build needs are installed | `cd ~/StubStation && tools/doctor.sh` |
| Try MegaStation's emulator on the PC first, with a game of yours | `cd ~/StubStation && tools/test-blastem.sh game.md` |
| Try CycleStation's emulator on the PC first, and see how fast it runs | `cd ~/StubStation && tools/test-bsnes.sh game.sfc` |
| Build RedStation alone | `cd ~/StubStation && SYSTEM=vb tools/station/build-one.sh && tools/station/upload.sh vb` |
| Try RedStation's emulator on the PC first: both eyes, and a picture of each 3D view | `cd ~/StubStation && tools/test-beetle-vb.sh game.vb` |
| After adding interface text: list strings missing a translation (39 is the normal count) | `cd ~/StubStation && python3 tools/i18n_missing.py` |
| The same, for each app as it's built (its own settings, its name in the text): what lacks a translation in any app | `cd ~/StubStation && python3 tools/i18n_check_apps.py` |
| New logo or background for an app (then build it) | `cd ~/StubStation && python3 tools/make-station-art.py snes` |
| New case art for an app | `cd ~/StubStation && python3 tools/make-ymirstation-case-textures.py --system snes` |
| Remake one app's home screen icon from its logo | `cd ~/StubStation && python3 tools/station_icon.py snes` |
| See what an upload would send, without sending | `cd ~/StubStation && tools/station/upload.sh --dry` |

## 8. Reference

| App | System | Title ID | Version | Folder | GitHub repository |
| --- | --- | --- | --- | --- | --- |
| StubStation | `stub` | PPSA98644 | 1.1.0 | `systems/stub/` | JJBurtenshaw/StubStation-PS5 (the `station` branch) |
| YmirStation | `saturn` | PPSA98642 | 1.1.0 | `systems/saturn/` | JJBurtenshaw/YmirStation-PS5 |
| TurboStation | `pce` | PPSA98643 | 1.1.0 | `systems/pce/` | JJBurtenshaw/TurboStation-PS5 |
| MegaStation | `md` | PPSA98645 | 1.1.1 | `systems/md/` | JJBurtenshaw/MegaStation-PS5 |
| CycleStation | `snes` | PPSA98646 | 1.1.0 | `systems/snes/` | JJBurtenshaw/CycleStation-PS5 |
| RedStation | `vb` | PPSA98647 | 1.0.0 | `systems/vb/` | JJBurtenshaw/RedStation-PS5 (`PUBLIC=1` the first time: `tools/station/release-one.sh` makes it) |

| Setting | Default | Used by |
| --- | --- | --- |
| `PS5_HOST` | `192.168.1.199` | upload scripts |
| `PS5_PORT` | `2121` | upload scripts |
| `BACKUP_DIR` | your home folder | `backup.sh` |
| `PUBLIC=1` | private | release scripts, when creating a repository |
| `NO_RELEASE=1` | off | release scripts: push the source only |
| `KEEP_OLD=1` | off | release scripts: keep older releases |

Each app's source branch lives in its own folder beside the checkout (`~/YmirStation-repo`, `~/TurboStation-repo`,
`~/MegaStation-repo`, `~/CycleStation-repo`). The release scripts create and update these, so you don't edit them
yourself. The private `JJBurtenshaw/Station-deps` repository holds the backup of everything the build downloads.
