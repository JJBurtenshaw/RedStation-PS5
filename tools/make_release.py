#!/usr/bin/env python3
"""Compiles SwanStationPS5 and packs the release asset, PPSA98510.zip, in the project root.

    python3 tools/make_release.py                 # the disc daemon payload, make, then PPSA98510.zip
    python3 tools/make_release.py --skip-build    # only pack what dist/ already holds
    python3 tools/make_release.py --jobs 12 --no-nice
    python3 tools/make_release.py --ip 192.168.1.90 [--port 2121]   # also deploys to the PS5 over FTP

The zip holds just the app folder, PPSA98510/, as the releases have since 1.0.0: that is what the
in-app updater installs, and what you copy to /data/homebrew. The release tag is the version from
SwanStationPS5_VERSION in src/SwanStationPS5.h, without a "v" (1.0.1).

The disc daemon payload (payload/discd.c) is built too, to dist/<App>-DiscDaemon.elf; it is not in the zip:
it is sent to the console's ELF loader (port 9021), not installed with the app.

SPDX-License-Identifier: GPL-3.0-or-later
"""
import argparse
import hashlib
import os
import re
import subprocess
import sys
import zipfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
APP = "PPSA98510"


SYSTEM = os.environ.get("SYSTEM", "stub")  # the Station app being built (make SYSTEM=...): its profile
PROFILE = ROOT / "src/profiles" / f"{SYSTEM}.h"
PARAM = ROOT / ("sce_sys/param.json" if SYSTEM == "stub" else f"systems/{SYSTEM}/sce_sys/param.json")


def read_version():
    text = PROFILE.read_text()
    m = re.search(r'#define\s+SwanStationPS5_VERSION\s+"([^"]+)"', text)
    if not m:
        sys.exit(f"error: SwanStationPS5_VERSION not found in {PROFILE.relative_to(ROOT)}")
    return m.group(1)


def sync_content_version(version):
    """Writes SwanStationPS5_VERSION into sce_sys/param.json as contentVersion: 1.0.2 -> 01.000.002 (a release
    candidate's suffix, 1.0.0-rc1, isn't part of it)."""
    m = re.fullmatch(r"(\d+)\.(\d+)\.(\d+)(?:-[0-9A-Za-z.]+)?", version)
    if not m:
        sys.exit(f'error: SwanStationPS5_VERSION "{version}" is not X.Y.Z')
    major, minor, patch = (int(g) for g in m.groups())
    if major > 99 or minor > 999 or patch > 999:
        sys.exit(f'error: SwanStationPS5_VERSION "{version}" does not fit contentVersion (00-99.000-999.000-999)')
    content = f"{major:02d}.{minor:03d}.{patch:03d}"
    path = PARAM
    text = path.read_text()
    new, n = re.subn(r'("contentVersion"\s*:\s*)"[^"]*"', lambda mm: f'{mm.group(1)}"{content}"', text, count=1)
    if n != 1:
        sys.exit(f"error: contentVersion not found in {path.relative_to(ROOT)}")
    if new != text:
        path.write_text(new)
    print(f"==> contentVersion {content} ({path.relative_to(ROOT)})")


def build(jobs, use_nice):
    env = dict(os.environ, BUILD_JOBS=str(jobs))
    cmd = ["make"]
    if use_nice:
        cmd = ["nice", "-n", "19"] + cmd
    print("==> " + " ".join(cmd) + f"   (BUILD_JOBS={jobs})", flush=True)
    result = subprocess.run(cmd, cwd=ROOT, env=env)
    if result.returncode != 0:
        sys.exit(f"error: the build failed (make exit code {result.returncode}); no zip was made")


def refresh_cheat_indexes():
    """The cheat file lists in assets/, downloaded again; the current ones stay if there is no connection."""
    for script in ("make-cheat-index.py", "make-chtdb-index.py"):
        print(f"==> python3 tools/{script}", flush=True)
        if subprocess.run([sys.executable, str(ROOT / "tools" / script)], cwd=ROOT).returncode != 0:
            print(f"warning: tools/{script} failed; keeping the current index")


def build_daemon():
    """The disc daemon payload, dist/<App>-DiscDaemon.elf (make disc-daemon)."""
    print("==> make disc-daemon", flush=True)
    result = subprocess.run(["make", "disc-daemon"], cwd=ROOT)
    elves = sorted((ROOT / "dist").glob("*-DiscDaemon.elf"))
    elf = elves[0] if elves else ROOT / "dist" / "DiscDaemon.elf"
    if result.returncode != 0 or not elf.is_file():
        sys.exit(f"error: the disc daemon payload did not build (make exit code {result.returncode})")
    return elf


def deploy(ip, port):
    env = dict(os.environ, PS5_HOST=ip, FTP_PORT=str(port))
    print(f"==> deploy to ftp://{ip}:{port}/data/homebrew/{APP}/", flush=True)
    result = subprocess.run(["bash", "tools/deploy.sh"], cwd=ROOT, env=env)
    if result.returncode != 0:
        sys.exit(f"error: the deploy failed (deploy.sh exit code {result.returncode})")


def pack():
    app_dir = ROOT / "dist" / APP
    if not (app_dir / "eboot.bin").is_file():
        sys.exit(f"error: {app_dir / 'eboot.bin'} is missing: build first (drop --skip-build)")
    out = ROOT / f"{APP}.zip"
    if out.exists():
        out.unlink()
    count = 0
    with zipfile.ZipFile(out, "w", zipfile.ZIP_DEFLATED, compresslevel=9) as zf:
        for path in sorted(app_dir.rglob("*")):
            if path.is_file():
                zf.write(path, f"{APP}/{path.relative_to(app_dir).as_posix()}")
                count += 1
    return out, count


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    ap.add_argument("--sync-version", action="store_true", help="only write the version into sce_sys/param.json (make deploy does it)")
    ap.add_argument("--skip-build", action="store_true", help="do not run make; pack dist/ as it is")
    ap.add_argument("--jobs", type=int, default=10, help="parallel compile jobs (default 10)")
    ap.add_argument("--no-nice", action="store_true", help="run make at normal priority (faster, hogs the PC)")
    ap.add_argument("--ip", help="PS5 address: after packing, deploy the app folder to it over FTP")
    ap.add_argument("--port", type=int, default=2121, help="FTP port of the PS5 (default 2121)")
    args = ap.parse_args()

    version = read_version()
    print(f"SwanStationPS5 {version}")
    if args.sync_version:
        sync_content_version(version)
        return
    if not args.skip_build:
        refresh_cheat_indexes()
        sync_content_version(version)
        # the payload first: it takes seconds, and if it fails nobody waits for the app to build to find out
        daemon = build_daemon()
        build(args.jobs, not args.no_nice)
        print(f"==> {daemon}  ({daemon.stat().st_size / 1e3:.0f} KB)")
        print(f"    sha256 {hashlib.sha256(daemon.read_bytes()).hexdigest()}")
    out, count = pack()
    digest = hashlib.sha256(out.read_bytes()).hexdigest()
    print(f"==> {out}  ({count} files, {out.stat().st_size / 1e6:.1f} MB)")
    print(f"    sha256 {digest}")
    if args.ip:
        deploy(args.ip, args.port)
    print(f"    publish: gh release create {version} {out.name} --repo darkxex/SwanStationPS5 "
          f"--title \"SwanStationPS5 {version}\" --generate-notes --latest")
    # How to send the disc daemon: only printed, never sent for you (the loader runs whatever it is given).
    daemon_elf = ROOT / "dist" / "SwanStationPS5-DiscDaemon.elf"
    if daemon_elf.is_file():
        print(f"    disc daemon payload: dist/{daemon_elf.name}  (not sent; it is not in the zip)")
        print(f"      send it once, with the app closed:  socat -t 99999999 - TCP:{args.ip or '<PS5 IP>'}:9021 "
              f"< dist/{daemon_elf.name}")
    if args.ip:
        print(f"    live log (open the app first): nc {args.ip} 3232 | grep --line-buffered SwanStationPS5")


main()
