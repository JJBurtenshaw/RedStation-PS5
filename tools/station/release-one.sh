#!/usr/bin/env bash
# Publishes one Station app on GitHub from this checkout, after tools/station/build.sh: its repository
# (JJBurtenshaw/<App>-PS5) gets this checkout's commits, with the app's README.md in place, and a release of the version
# built, its release zip attached, as the repository's latest release. tools/station/release.sh publishes them all.
#
#   SYSTEM=pce tools/station/release-one.sh
#
# StubStation's repository (JJBurtenshaw/StubStation-PS5) is this checkout's branch itself: the repository's own app, its
# README.md the top-level one. Each other app's main branch is this branch plus one commit putting its README
# (systems/<system>/README.md) in place, kept in its own folder beside this one (../<App>-repo, a git worktree on the
# branch <app>, lower case) so this checkout stays as it is.
#
# Settings (environment variables, all optional):
#   SYSTEM    stub (default), saturn, pce, md, snes or vb
#   TS_DIR    the worktree of the app's branch                            (default: ../<App>-repo)
#   TS_REPO   the GitHub repository                                       (default: JJBurtenshaw/<App>-PS5)
#   PUBLIC=1  create the repository public (it is created private otherwise; change it later on GitHub)
#   NO_RELEASE=1  the repository and its main branch only: no release published
#   FORCE=1   StubStation: replace GitHub's main with this branch when they have parted (history rewritten)
#   KEEP_OLD=1    keep the older releases (they are deleted otherwise, with their tags, once the new one is published)
#
# Needs: gh, signed in (gh auth login), able to push (gh auth setup-git).
set -euo pipefail
push_force=()

SYSTEM=${SYSTEM:-stub}
BASE=stub # the repository's own app: its repository is this checkout's branch itself
YS_DIR=$(git -C "$(dirname "$0")" rev-parse --show-toplevel)

step() { printf '\n\033[1m==> %s\033[0m\n' "$*"; }
die() { printf '\n\033[31mERROR:\033[0m %s\n' "$*" >&2; exit 1; }

step "Checking"
[[ $SYSTEM =~ ^[a-z][a-z0-9]{1,15}$ ]] || die "SYSTEM is saturn, pce, md, snes, stub or another system"
command -v gh >/dev/null || die "gh is missing: sudo apt install gh, then gh auth login"
gh auth status >/dev/null 2>&1 || die "gh isn't signed in: gh auth login"
cd "$YS_DIR"
SRC=$(git branch --show-current)
[[ -n $SRC ]] || die "$YS_DIR isn't on a branch (git switch main)"
[[ -z $(git status --porcelain --untracked-files=no --ignore-submodules) ]] ||
    die "$YS_DIR has uncommitted changes: commit them first (what is published is what is committed)"
profile=$(git show "$SRC:src/profiles/$SYSTEM.h" 2>/dev/null) || die "no src/profiles/$SYSTEM.h on the $SRC branch: check SYSTEM"
field() { sed -n "s/^#define $1 \"\\([A-Za-z0-9._-]*\\)\".*/\\1/p" <<<"$profile" | head -n 1; }
app=$(field SwanStationPS5_TITLE) version=$(field SwanStationPS5_VERSION) title_id=$(field SwanStationPS5_TITLE_ID)
[[ -n $app && -n $version && -n $title_id ]] || die "no name, version or title ID in src/profiles/$SYSTEM.h"
[[ $SYSTEM == "$BASE" ]] || git cat-file -e "$SRC:systems/$SYSTEM/README.md" 2>/dev/null ||
    die "no systems/$SYSTEM/README.md on the $SRC branch"
branch=$(tr '[:upper:]' '[:lower:]' <<<"$app")
[[ $SYSTEM == "$BASE" || $branch != "$SRC" ]] ||
    die "this checkout's branch is called $SRC, the name $app's own branch takes: rename it (git branch -m $SRC main)"
remote=$branch # the app's GitHub repository, as a remote of this checkout
TS_DIR=${TS_DIR:-$(dirname "$YS_DIR")/$app-repo}
TS_REPO=${TS_REPO:-JJBurtenshaw/$app-PS5}
zip=$YS_DIR/dist/$app-PS5-v$version.zip
[[ -z ${RC:-}${BETA:-} ]] || die "RC or BETA is set: candidates and betas go on the console (tools/station/upload.sh), not on GitHub"
# (the zip only matters for a release: NO_RELEASE=1 pushes the source alone, after a release candidate too)
[[ ${NO_RELEASE:-0} == 1 || -f $zip ]] || die "no $zip: build it first (tools/station/build.sh $SYSTEM)"
# the last build must be this one: after a release candidate (RC=N), dist/ still holds an older X.Y.Z zip
last=$YS_DIR/dist/$title_id.zip
if [[ ${NO_RELEASE:-0} != 1 && -f $last ]] &&
    ! cmp -s <(unzip -p "$zip" "$title_id/eboot.bin") <(unzip -p "$last" "$title_id/eboot.bin"); then
    die "$(basename "$zip") isn't the last build (a release candidate came after it?): build it again (tools/station/build.sh $SYSTEM)"
fi
if [[ ${NO_RELEASE:-0} == 1 ]]; then
    echo "$app $version, the source only (NO_RELEASE=1) -> $TS_REPO"
else
    unzip -l "$zip" | grep -q "$title_id/eboot.bin" || die "$zip doesn't hold $title_id/eboot.bin"
    echo "$app $version, $(basename "$zip") ($(du -h "$zip" | cut -f1)) -> $TS_REPO"
fi
# a new version's notes (docs/release-notes/<system>.md, "## X.Y.Z" on its first line) must be this version's, so an
# older version's list never goes out under the new one's name; checked before anything is pushed
notes_file=docs/release-notes/$SYSTEM.md
news=""
if ! gh release view "v$version" --repo "$TS_REPO" >/dev/null 2>&1 && [[ ${NO_RELEASE:-0} != 1 ]]; then
    if news=$(git show "$SRC:$notes_file" 2>/dev/null) && [[ -n $news ]]; then
        noted=$(sed -n '1s/^## *\([^ ]*\) *$/\1/p' <<<"$news")
        [[ -n $noted ]] || die "$notes_file has no \"## <version>\" first line: put \"## $version\" there, above what's new"
        [[ $noted == "$version" ]] || die "$notes_file is $noted's: write $version's (its first line \"## $version\"), commit, and run again"
        news=$(tail -n +2 <<<"$news" | sed '/./,$!d')
        echo "release notes: $notes_file ($version)"
    else
        news=""
        echo "release notes: none ($notes_file isn't there): the release has no \"What's new\""
    fi
fi

# ---------------------------------------------------------------------------------------------------------------------
if [[ $SYSTEM == "$BASE" ]]; then
    # StubStation: its repository is this checkout's branch itself (its README.md is the repository's)
    step "The $SRC branch"
    TS_DIR=$YS_DIR
    branch=$SRC
    if git ls-remote --exit-code "https://github.com/$TS_REPO.git" main >/dev/null 2>&1; then
        git fetch --quiet "https://github.com/$TS_REPO.git" main
        if ! git merge-base --is-ancestor FETCH_HEAD "$SRC"; then
            # the branch built again from the patches (new commits for the same changes): FORCE=1 replaces GitHub's main
            [[ ${FORCE:-0} == 1 ]] ||
                die "GitHub's main has commits the $SRC branch doesn't. If the branch was built again from the patches, FORCE=1 replaces GitHub's main with it (FORCE=1 tools/station/release.sh stub); otherwise pull them first"
            push_force=(--force)
            echo "FORCE=1: GitHub's main is replaced by the $SRC branch"
        fi
    fi
    echo "$SRC at $(git log -1 --format='%h %s' "$SRC")"
else
step "The $branch branch ($TS_DIR)"
git_id=()
[[ -n $(git config user.email || true) ]] || git_id=(-c user.name="JJBurtenshaw" -c user.email="jonburtenshaw@gmail.com")
# The app's folder may be a worktree of an earlier checkout of this source, deleted and cloned again since: its .git
# points at a repository that is gone. It only ever holds what this script puts there, so it is moved aside (nothing
# is deleted) and made again from this checkout; GitHub's main is merged into it below as always.
if [[ -f $TS_DIR/.git ]] && ! git -C "$TS_DIR" rev-parse --git-dir >/dev/null 2>&1; then
    stale=$TS_DIR.stale-$(date +%Y%m%d-%H%M%S)
    mv "$TS_DIR" "$stale"
    echo "$TS_DIR was a worktree of a checkout that is gone: moved to $stale, made again"
fi
git worktree prune
git rev-parse --verify --quiet "$branch" >/dev/null || git branch "$branch" "$SRC"
[[ -d $TS_DIR ]] || git worktree add --quiet "$TS_DIR" "$branch"
cd "$TS_DIR"
[[ $(git branch --show-current) == "$branch" ]] || die "$TS_DIR isn't on the $branch branch"
[[ -z $(git status --porcelain --untracked-files=no --ignore-submodules) ]] || die "$TS_DIR has uncommitted changes"
readme() { git show "$SRC:systems/$SYSTEM/README.md" | sed '1,3{/^<!--/,/-->$/d}'; }
# The app's own README.md, and its param.json, icon and backgrounds as the top-level sce_sys: what a homebrew store reads
# from a repository for its app (the source's top-level sce_sys is StubStation's; the builds use systems/<system>/sce_sys)
app_files=(README.md sce_sys/param.json sce_sys/icon0.png sce_sys/pic0.dds sce_sys/pic1.dds)
put_app_files() {
    readme >README.md
    local f
    for f in param.json icon0.png pic0.dds pic1.dds; do
        git show "$SRC:systems/$SYSTEM/sce_sys/$f" >"sce_sys/$f"
    done
}
# main on GitHub may have moved on without this worktree (pushed from elsewhere): its commits come in first, so the
# push below stays a fast-forward
if git ls-remote --exit-code "https://github.com/$TS_REPO.git" main >/dev/null 2>&1; then
    git fetch --quiet "https://github.com/$TS_REPO.git" main
    if ! git merge-base --is-ancestor FETCH_HEAD HEAD; then
        git "${git_id[@]}" merge --quiet --no-edit FETCH_HEAD >/dev/null 2>&1 || {
            git checkout --theirs -- . 2>/dev/null || true
            git add -A
            git "${git_id[@]}" commit --quiet --no-edit || die "couldn't merge GitHub's main into $branch"
        }
        echo "merged GitHub's main ($(git rev-parse --short FETCH_HEAD))"
    fi
fi
# this checkout's new commits; the only files the branch changes are the app's own (app_files), the app's win there
# (they conflict every time both changed them: expected, and settled here, so git's conflict message is kept quiet)
if ! git "${git_id[@]}" merge --quiet --no-edit "$SRC" >/dev/null 2>&1; then
    git diff --name-only --diff-filter=U | grep -qvxF -f <(printf '%s\n' "${app_files[@]}") &&
        echo "note: files other than $app's own conflicted; the $SRC branch's versions are kept"
    git checkout --theirs -- . 2>/dev/null || true
    put_app_files
    git add -A
    git "${git_id[@]}" commit --quiet --no-edit || die "couldn't merge $SRC into $branch"
fi
put_app_files
if ! git diff --quiet -- "${app_files[@]}"; then
    git add -- "${app_files[@]}"
    git "${git_id[@]}" commit --quiet -m "$app's README and app files" \
        -m "README.md is systems/$SYSTEM/README.md, and sce_sys/ holds systems/$SYSTEM/sce_sys's param.json, icon and backgrounds: this repository is $app's (the source's own are StubStation's, in StubStation-PS5)."
    echo "README.md and sce_sys: $app's"
fi
echo "$branch at $(git log -1 --format='%h %s')"
fi

# ---------------------------------------------------------------------------------------------------------------------
step "GitHub repository $TS_REPO"
if gh repo view "$TS_REPO" >/dev/null 2>&1; then
    echo "already there"
else
    visibility=--private
    [[ ${PUBLIC:-0} == 1 ]] && visibility=--public
    gh repo create "$TS_REPO" "$visibility" --description "$(sed -n 's/^\*\*\(.*\)\*\*.*/\1/p' README.md | head -n 1)"
    echo "created ($visibility)"
fi
url=https://github.com/$TS_REPO.git
if git remote get-url "$remote" >/dev/null 2>&1; then
    git remote set-url "$remote" "$url"
else
    git remote add "$remote" "$url"
fi
git push "${push_force[@]}" "$remote" "$branch:main"
gh repo edit "$TS_REPO" --default-branch main >/dev/null

# ---------------------------------------------------------------------------------------------------------------------
tag=v$version
if [[ ${NO_RELEASE:-0} == 1 ]]; then
    step "Release"
    echo "none (NO_RELEASE=1): publish $tag later with SYSTEM=$SYSTEM tools/station/release-one.sh"
    step "Done"
    echo "Repository: https://github.com/$TS_REPO"
    exit 0
fi
step "Release $tag"
if gh release view "$tag" --repo "$TS_REPO" >/dev/null 2>&1; then
    # already published (perhaps as a pre-release, which the repository's page never shows as its latest): its zip is
    # replaced by this build's (the same version built again), and it is made the repository's latest release
    gh release upload "$tag" "$zip" --repo "$TS_REPO" --clobber
    gh release edit "$tag" --repo "$TS_REPO" --prerelease=false --latest >/dev/null
    echo "$tag was already published: its zip replaced by this build's, marked as the latest release"
else
    notes=$(mktemp)
    # what changed in this version: docs/release-notes/<system>.md on the $SRC branch, when there is one
    whats_new=""
    if [[ -n $news ]]; then
        whats_new="### What's new in $version"$'\n'"$news"$'\n\n'
    fi
    case $SYSTEM in
    pce)
        cat >"$notes" <<NOTES
**TurboStation $version**: PC Engine / TurboGrafx-16 emulation for jailbroken PS5, with HuCards, the CD-ROM² (Super and Arcade too) and the SuperGrafx. Geargrafx 1.8.9 in SwanStationPS5's interface.

${whats_new}### Install
1. Extract \`$(basename "$zip")\`: it holds the \`$title_id\` folder.
2. Copy \`$title_id\` to \`/data/homebrew/\` over FTP and set its permissions to \`777\` (recursively).
3. Restart ShadowMountPlus (or the console), start TurboStation once, then put your games in \`/data/TurboStation/games/\` and, for CD games, your own System Card dump in \`/data/TurboStation/bios/\` (any name).

The [README](https://github.com/$TS_REPO#readme) has the rest: folders, controls, settings.

### Highlights
- Geargrafx, a very accurate PC Engine emulator: the entire HuCard catalogue, the CD-ROM², Super CD-ROM², Arcade CD-ROM² and SuperGrafx
- CD games started from your own System Card dump, the one each game was made for, as on the hardware
- Each frame shown when the game's own clock says, at the console's own refresh rate rather than the TV's: on a VRR TV, no frame dropped or shown twice
- A 3D shelf of jewel cases: HuCard games open on a HuCard, CD games on their disc; covers download by themselves, Japanese covers for Japanese games
- System Cards recognised by their contents, the right one put in for each CD game
- The two-button pad with turbo buttons, the Avenue Pad 6, the Turbo Tap (up to 4 players)
- Saves (each game's backup memory) to export and import, save states, NFS shares, USB drives
- English, French, Portuguese, Spanish and Japanese

No BIOS, System Card, games or other copyrighted data are included.
NOTES
        ;;
    md)
        cat >"$notes" <<NOTES
**MegaStation $version**: Mega Drive / Genesis, Sega CD / Mega-CD and 32X emulation for jailbroken PS5. BlastEm, Michael Pavone's cycle-accurate emulator, in SwanStationPS5's interface.

${whats_new}### Install
1. Extract \`$(basename "$zip")\`: it holds the \`$title_id\` folder.
2. Copy \`$title_id\` to \`/data/homebrew/\` over FTP and set its permissions to \`777\` (recursively).
3. Restart ShadowMountPlus (or the console), start MegaStation once, then put your games in \`/data/MegaStation/games/\` and, for Sega CD and 32X games, your own BIOS dumps in \`/data/MegaStation/bios/\` (any names).

The [README](https://github.com/$TS_REPO#readme) has the rest: folders, controls, settings.

### Highlights
- BlastEm, cycle-accurate: the 68000, the Z80 and the VDP in step clock cycle by clock cycle, as on the hardware; the Sega CD and the 32X too, with fixes of ours found while testing games (32X CD video, multi-disc games, Sega CD games that would not start)
- Each frame shown when the game's own clock says, at the console's own refresh rate rather than the TV's: on a VRR TV, no frame dropped or shown twice
- Mega Drive / Genesis cartridges in black snap cases, Sega CD discs in jewel cases, 32X games; covers download by themselves
- Six-button pads; the Menacer and the Justifier aimed with the controller's motion sensor (Lethal Enforcers I and II, the Menacer 6-Game Cartridge...)
- BIOS dumps told apart by their contents; the Sega CD's backup RAM kept with the saves
- Battery saves to export and import, save states, NFS shares, USB drives

No BIOS, games or other copyrighted data are included.
NOTES
        ;;
    snes)
        cat >"$notes" <<NOTES
**CycleStation $version**: cycle-accurate Super Nintendo / Super Famicom emulation for jailbroken PS5. bsnes, every part of the console emulated clock cycle by clock cycle, in SwanStationPS5's interface.

${whats_new}### Install
1. Extract \`$(basename "$zip")\`: it holds the \`$title_id\` folder.
2. Copy \`$title_id\` to \`/data/homebrew/\` over FTP and set its permissions to \`777\` (recursively).
3. Restart ShadowMountPlus (or the console), start CycleStation once, then put your games in \`/data/CycleStation/games/\` and any coprocessor firmware of your own in \`/data/CycleStation/bios/\`.

The [README](https://github.com/$TS_REPO#readme) has the rest: folders, controls, settings.

### Highlights
- bsnes at full accuracy: the cycle-based PPU and DSP, coprocessors (SA-1, Super FX, DSP, Cx4...) in step with the CPU; heavy games get a CPU core of their own
- Each frame shown when the game's own clock says, at the Super Nintendo's own refresh rate (60.10 Hz, 50.01 Hz for European games) rather than the TV's: on a VRR TV, no frame dropped or shown twice
- A 3D shelf of cardboard boxes, the cartridge coming up out of the box (a Super Famicom one for Japanese games); covers download by themselves
- The Super Scope and the Justifier aimed with the controller's motion sensor, adaptive-trigger feel; the SNES Mouse on the touchpad; the Super Multitap
- Coprocessor firmware listed in Settings > About, found or missing; high-level emulation where bsnes has it
- Battery saves (\`.sav\`) written as you play, save states, NFS shares, USB drives

No firmware, games or other copyrighted data are included.
NOTES
        ;;
    saturn)
        cat >"$notes" <<NOTES
**YmirStation $version**: Sega Saturn emulation for jailbroken PS5. Ymir, by StrikerX3, in SwanStationPS5's interface.

${whats_new}### Install
1. Extract \`$(basename "$zip")\`: it holds the \`$title_id\` folder.
2. Copy \`$title_id\` to \`/data/homebrew/\` over FTP and set its permissions to \`777\` (recursively).
3. Restart ShadowMountPlus (or the console), start YmirStation once, then put your games in \`/data/YmirStation/games/\` and your own Saturn BIOS dump in \`/data/YmirStation/bios/\` (any name).

The [README](https://github.com/$TS_REPO#readme) has the rest: folders, controls, settings.

### Highlights
- Ymir, an accurate Saturn emulator: both SH-2 CPUs (with their caches, for the games that rely on them), both video chips, the sound and the CD drive, from your own BIOS
- Each frame shown when the game's own clock says, at the console's own refresh rate rather than the TV's: on a VRR TV, no frame dropped or shown twice
- The CD read at its real speed (2x) by default, as games timed their loading and streaming for
- A 3D shelf of Saturn cases, tall and square; covers download by themselves
- The Control Pad, the 3D Control Pad, the Virtua Gun (aimed with the controller's motion sensor) and the Arcade Racer, picked by game
- Multi-disc games as one game; each game's own backup memory, save states, NFS shares, USB drives

No BIOS, games or other copyrighted data are included.
NOTES
        ;;
    *)
        cat >"$notes" <<NOTES
**$app $version**: $(sed -n 's/^\*\*\(.*\)\*\*.*/\1/p' README.md | head -n 1).

${whats_new}### Install
1. Extract \`$(basename "$zip")\`: it holds the \`$title_id\` folder.
2. Copy \`$title_id\` to \`/data/homebrew/\` over FTP and set its permissions to \`777\` (recursively).
3. Restart ShadowMountPlus (or the console) and start $app once: it creates \`/data/$app/\`.

The [README](https://github.com/$TS_REPO#readme) has the rest.
NOTES
        ;;
    esac
    assets=("$zip")
    # every version, a release candidate (1.0.0-rc7) too, is the repository's latest release: the one its page shows
    # beside the README (a pre-release never is, so the page kept showing an older version)
    kind=(--latest)
    gh release create "$tag" "${assets[@]}" --repo "$TS_REPO" --target main --title "$app $version" --notes-file "$notes" "${kind[@]}"
    rm -f "$notes"
fi

# the older releases go, with their tags: the repository keeps only the version just published (KEEP_OLD=1 keeps them);
# the "deps" release (tools/station/backup-deps.sh) stays
if [[ -z ${KEEP_OLD:-} ]]; then
    step "Older releases"
    old=$(gh release list --repo "$TS_REPO" --limit 200 --json tagName --jq '.[].tagName' | grep -vxF "$tag" | grep -vx 'deps' || true)
    if [[ -z $old ]]; then
        echo "none: $tag is the only release"
    else
        while read -r t; do
            gh release delete "$t" --repo "$TS_REPO" --yes --cleanup-tag && echo "deleted $t"
        done <<<"$old"
    fi
fi

step "Done"
echo "Repository: https://github.com/$TS_REPO"
echo "Release:    https://github.com/$TS_REPO/releases/tag/$tag"
[[ $SYSTEM == "$BASE" ]] || echo "$YS_DIR is unchanged (still on $SRC); the $branch branch is checked out in $TS_DIR."
