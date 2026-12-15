# Contributing

Bug reports, fixes and testing are all welcome.

**Reporting a bug**

- Include your firmware, how you loaded etaHEN and kstuff, and the game (its name, as on the shelf, and its file name).
- Attach `/data/RedStation/logs/RedStation.log`. After a crash, the log has a `crash:` section with addresses. Include which build you ran (its version, or the Actions run).

**Changing the code**

- Every push is built by GitHub Actions. A change should build there: the PS5 app and the desktop compile check.
- Keep the SPDX header (`GPL-3.0-or-later`) on new source files.
- Never commit BIOS files, games, keys, `.env`, `build/` or `dist/`.
- Release tags are `vMAJOR.MINOR.PATCH`, matching `SwanStationPS5_VERSION` in `src/profiles/vb.h`.
