## 1.1.0

- Brazilian Portuguese: the Portuguese translation is now Português (Brasil), every text reread and corrected
- Saves are written on a thread of their own: a game that changes its battery save often no longer delays a frame each
  time it's written
- Video output says plainly what's known about VRR, without the 60 Hz figures that made a 120 Hz TV look as if it
  weren't working
- Covers: Skraper's box fronts in `media/images` (its Recalbox layout) are found, so those libraries show their covers;
  and Look for every missing cover checks beside each game first, then downloads only if Download missing covers is on
- A zipped folder of scraped pictures beside the games (`media.zip`, `images.zip` and the like) is no longer listed as
  a game
- The README says which Skraper media to select, what each folder holds, and the image size to scrape at
- The first start's setup has no BIOS page, as the test core needs none
- Settings > PS VR2 and the first start's PS VR2 page, for a new app with a headset view to start from (StubStation
  itself has none)
- RedStation, the Virtual Boy app, is built from this repository too
- For building the apps: `RC=1` builds a release candidate (version X.Y.Z-rc1) to try on the console, and
  `release.sh` won't publish a stale build or another version's release notes; `docs/COMMANDS.md` lists every
  command, `tools/station/backup.sh` keeps the whole project in one file, and `tools/station/check-github.sh` checks
  every app's repository
