#!/usr/bin/env bash
# Publishes every Station app on GitHub after tools/station/build.sh: for each one, tools/station/release-one.sh brings
# its repository's main branch up to date (the app's README.md in place) and publishes a release of the version just
# built, its release zip attached, as the repository's latest release (the one its page shows). A release already
# published keeps its zip and is made the latest. The older releases are deleted with their tags (KEEP_OLD=1 keeps them).
#
#   tools/station/build.sh && tools/station/release.sh
#   tools/station/release.sh md snes        # only the systems named
#
# Every app is tried even when one fails; a summary at the end says which went through.
# The settings of release-one.sh apply (PUBLIC=1 for a new repository, NO_RELEASE=1, KEEP_OLD=1).
# Needs: gh, signed in (gh auth login), able to push (gh auth setup-git).
set -uo pipefail
here=$(cd "$(dirname "$0")" && pwd)
systems=("$@")
[[ ${#systems[@]} -gt 0 ]] || systems=(stub saturn pce md snes vb naomi)
ok=() failed=()
for s in "${systems[@]}"; do
    printf '\n\033[1m######## %s ########\033[0m\n' "$s"
    if SYSTEM=$s "$here/release-one.sh"; then ok+=("$s"); else failed+=("$s"); fi
done
printf '\n\033[1mPublished:\033[0m %s\n' "${ok[*]:-none}"
if [[ ${#failed[@]} -gt 0 ]]; then
    printf '\033[31mFailed:\033[0m %s (see their messages above)\n' "${failed[*]}"
    exit 1
fi
