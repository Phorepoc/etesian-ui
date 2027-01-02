#!/usr/bin/env bash
# Copyright The Phorepoc Authors
# SPDX-License-Identifier: AGPL-3.0-only
#
# sis.sh -- the pdk's package.yml runs it after the components (package.conf): the Etesian shell as $PHOREPOC_BUILD/sis/etesian-ui-<arch>.sis (arm, x32, arm64 or x64).
# Contents: Home (etesianhome.exe + its resources and registration), the launcher (etesianlaunch.exe), the dialler, the contacts, the messages, the clock, the calculator, the calendar, the feeds and the shell chooser,
# the shell description file that core's shell selector reads (resource/phe/shells/etesian.txt), the licences. NOT in it: the Etesian theme and its
# typeface (Fira Sans): they are in the Phorepoc images (the etesian-theme repository, built into the ROM), or come from the "Etesian theme"
# package. Choosing the shell activates the theme by name and switching back restores the previous one. Nothing in an image; nothing that replaces a
# stock file (so no eclipse list: the safe-boot guard has nothing to disable). Removing the package removes the shell file; a choice that is not
# there falls back to S^3.
set -eu
ARCH=${PHOREPOC_ARCH:-x32}
case "$ARCH" in arm) AFL=--arm;; x32|arm64|x64) AFL=;; *) echo "ARCH must be arm, x32, arm64 or x64 (got $ARCH)"; exit 1;; esac
REPO=$(cd "$(dirname "$0")/.." && pwd)
FILES=()
FILES+=(--file "$REPO/shell/etesian.txt=!:/resource/phe/shells/etesian.txt")
# the shell app icon: a vector .mif from its SVG-Tiny source (the pdk tool: the launcher renders it sharp at any grid size)
mkdir -p "$PHOREPOC_BUILD/appicons"
python3 "$PHOREPOC_PDK/tools/app_icon_mif.py" "$REPO/os/src/etesianshell/data/etesianshell_icon_tiny.svg" "$PHOREPOC_BUILD/appicons/etesianshell_icon.mif"
FILES+=(--file "$PHOREPOC_BUILD/appicons/etesianshell_icon.mif=!:/resource/apps/etesianshell_icon.mif")
# the feeds' icon: this program has no counterpart in the system that a theme would know
python3 "$PHOREPOC_PDK/tools/app_icon_mif.py" "$REPO/os/src/etesianfeeds/data/etesianfeeds_icon_tiny.svg" "$PHOREPOC_BUILD/appicons/etesianfeeds_icon.mif"
FILES+=(--file "$PHOREPOC_BUILD/appicons/etesianfeeds_icon.mif=!:/resource/apps/etesianfeeds_icon.mif")
# the status menu's glyphs (tools/glyphs.py), vectors as well
for f in "$REPO"/os/src/etesianhome/data/glyphs/*.svg; do
  g=$(basename "$f" .svg)
  python3 "$PHOREPOC_PDK/tools/app_icon_mif.py" "$f" "$PHOREPOC_BUILD/appicons/$g.mif"
  FILES+=(--file "$PHOREPOC_BUILD/appicons/$g.mif=!:/resource/etesian/ui/glyphs/$g.mif")
done
# the lock screen wallpapers (original works of this repository, drawn by tools/gen_wallpapers.py)
for f in "$REPO"/os/src/etesianhome/data/wallpapers/*.png; do
  FILES+=(--file "$f=!:/resource/etesian/wallpapers/$(basename "$f")")
done
# the start-up animation with the word ETESIAN (made by core's os/src/phebootanim/data/make.py) and its sound (made here)
FILES+=(--file "$REPO/os/data/etesianboot/bootanim.dat=!:/resource/etesian/ui/bootanim/bootanim.dat")
python3 "$REPO/tools/startup.py" "$PHOREPOC_BUILD/appicons/startup.wav"
FILES+=(--file "$PHOREPOC_BUILD/appicons/startup.wav=!:/resource/etesian/ui/startup.wav")
# the sounds of the home screen
python3 "$REPO/tools/uisounds.py" "$PHOREPOC_BUILD/appicons/sounds"
for s in popup close close_multiple volume_max; do FILES+=(--file "$PHOREPOC_BUILD/appicons/sounds/$s.wav=!:/resource/etesian/ui/sounds/$s.wav"); done
for t in apps hides assoc; do
  FILES+=(--file "$REPO/shell/etesian.$t=!:/resource/phe/shells/etesian.$t")
done
for f in "$REPO/LICENSES/AGPL-3.0-only.txt" "$REPO/NOTICE"; do
  FILES+=(--file "$f=!:/resource/etesian/ui/licences/$(basename "$f")")
done
mkdir -p "$PHOREPOC_BUILD/sis"
# shellcheck disable=SC2086
python3 "$PHOREPOC_PDK/tools/make_sis.py" etesianhome etesianlaunch etesianshell etesianphone etesiancontacts etesianmessages etesianclock etesiancalc etesiancalendar etesianfeeds etesianbootend $AFL --unsigned --name "Etesian" --vendor Phorepoc \
  --version "${PHOREPOC_PACKAGE_VERSION:-0.1.0}" "${FILES[@]}" --out "$PHOREPOC_BUILD/sis/etesian-ui-$ARCH.sis"
