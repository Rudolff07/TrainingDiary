#!/usr/bin/env python3
"""Stage a Linux/x86-64 binary with the matching Qt runtime and required plug-ins."""
import argparse
import os
from pathlib import Path
import re
import shutil
import subprocess

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("--binary", type=Path, required=True, help="cmake-installed bin/TrainingDiary")
parser.add_argument("--qt", type=Path, required=True, help="Qt SDK prefix with lib/ and plugins/")
parser.add_argument("--out", type=Path, required=True, help="nonexistent destination folder")
args = parser.parse_args()
binary, qt, dest = (p.resolve() for p in (args.binary, args.qt, args.out))
if dest.exists():
    parser.error("Choose a fresh output directory to avoid mixing build versions.")
if not binary.is_file() or not (qt / "lib").is_dir():
    parser.error("Provide the installed executable and the matching Qt SDK prefix.")
host = ("x86_64", "amd64")
if os.uname().machine not in host:
    parser.error("This release directory is intended for native Linux x86-64 builds.")

# ldd is used only on the executable/workspace and Qt SDK files just built/installed.
plugins = ["platforms/libqxcb.so", "platforms/libqoffscreen.so", "sqldrivers/libqsqlite.so"]
for optional in ("imageformats/libqjpeg.so", "imageformats/libqsvg.so", "iconengines/libqsvgicon.so", "tls/libqopensslbackend.so", "tls/libqcertonlybackend.so"):
    if (qt / "plugins" / optional).is_file():
        plugins.append(optional)
plugin_seeds = [qt / "plugins" / name for name in plugins]
for file in plugin_seeds:
    if not file.is_file():
        parser.error(f"Required Qt plug-in missing: {file.name}")
env = {**os.environ, "LC_ALL": "C", "LD_LIBRARY_PATH": f"{qt / 'lib'}:{qt}"}
to_copy = {}
system = set()
missing = set()
pattern = re.compile(r'^\s*(\S+)\s+=>\s+(/\S+|not found)')
for seed in [binary, *plugin_seeds]:
    result = subprocess.run(["ldd", str(seed)], env=env, text=True, capture_output=True, check=True)
    for line in result.stdout.splitlines():
        match = pattern.match(line)
        if not match:
            continue
        name, resolved = match.groups()
        if resolved == "not found":
            missing.add(name)
            continue
        path = Path(resolved).resolve()
        if name.startswith("libQt6"):
            if not path.is_relative_to(qt):
                raise SystemExit(f"Interrupted: mixed system and SDK Qt ({name}: {path})")
            to_copy[name] = path
        elif name.startswith(("libicui18n.so.", "libicuuc.so.", "libicudata.so.")) and path.is_relative_to(qt):
            # Some SDKs require an ICU ABI absent from the target system.
            to_copy[name] = path
        else:
            system.add(name)
if missing:
    raise SystemExit("Install missing system libraries before staging: " + ", ".join(sorted(missing)))
for lib in ["Widgets", "Gui", "Core", "Sql", "Network"]:
    if f"libQt6{lib}.so.6" not in to_copy:
        raise SystemExit(f"Unexpected dependency closure: Qt {lib} is missing")
(dest / "bin").mkdir(parents=True)
(dest / "lib").mkdir()
shutil.copy2(binary, dest / "bin" / "TrainingDiary")
for name, path in sorted(to_copy.items()):
    shutil.copy2(path, dest / "lib" / name)
for path in plugin_seeds:
    target = dest / path.relative_to(qt)
    target.parent.mkdir(parents=True, exist_ok=True)
    shutil.copy2(path, target)
(dest / "bin" / "qt.conf").write_text("[Paths]\nPrefix=..\nLibraries=lib\nPlugins=plugins\n", encoding="utf-8")
runner = dest / "TrainingDiary"
runner.write_text('''#!/bin/sh
set -eu
root=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
# Explicit portable runtime path (also applies to dependencies of Qt plug-ins).
export LD_LIBRARY_PATH="$root/lib"
export QT_PLUGIN_PATH="$root/plugins"
export QT_QPA_PLATFORM_PLUGIN_PATH="$root/plugins/platforms"
exec "$root/bin/TrainingDiary" "$@"
''', encoding="utf-8")
runner.chmod(0o755)
(dest / "system-libraries.txt").write_text(
    "# Libraries supplied by the target Linux (glibc/graphics/etc. are not redistributed)\n"
    + "\n".join(sorted(system)) + "\n", encoding="utf-8"
)
notice = """TrainingDiary uses Qt runtime libraries. Qt sources/licenses: https://code.qt.io/cgit/qt/qtbase.git/
Qt open-source licensing overview: https://www.qt.io/licensing/open-source-lgpl-obligations
ICU, if bundled in lib/: https://github.com/unicode-org/icu/blob/main/icu4c/LICENSE
These dynamic libraries remain in separate files. The Qt SDK license terms apply.
"""
(dest / "THIRD-PARTY-NOTICES.txt").write_text(notice, encoding="utf-8")
print(f"{dest}: {len(to_copy)} dynamic libraries and {len(plugins)} Qt plug-ins staged.")
