#!/usr/bin/env bash
set -euo pipefail

# Fetch the binary assets that are not tracked in this repository from the
# upstream Amiga release.  gzip-compressed maps and raw screens are expanded
# into the filenames expected by PlatformMega65.c.
ASSET_DIR=${1:-${ASSET_DIR:-assets}}
BASE=https://raw.githubusercontent.com/zeropolis79/PETSCIIRobots-Amiga/main

mkdir -p "$ASSET_DIR"

fetch() {
    local source=$1
    local destination=$2
    printf 'Fetching %s -> %s\n' "$source" "$destination"
    curl -fsSL "$BASE/$source" -o "$destination"
}

fetch_gzip() {
    local source=$1
    local destination=$2
    printf 'Fetching %s -> %s\n' "$source" "$destination"
    curl -fsSL "$BASE/$source" | gzip -dc > "$destination"
}

for letter in {a..n}; do
    fetch_gzip "Amiga/Data/level-$letter.gz" "$ASSET_DIR/level-$letter"
done

# PlatformMega65.c copies these files verbatim into extended RAM.  The .iff
# names are retained for compatibility with the original port, but the data
# currently supplied by upstream is the raw 320x200 screen.
fetch_gzip "Amiga/Data/IntroScreen.raw.gz" "$ASSET_DIR/introscreen.iff"
fetch_gzip "Amiga/Data/GameScreen.raw.gz" "$ASSET_DIR/gamescreen.iff"
fetch_gzip "Amiga/Data/GameOver.raw.gz" "$ASSET_DIR/gameover.iff"

fetch "Music/mod.soundfx" "$ASSET_DIR/mod.soundfx"
fetch "Music/mod.metal%20heads" "$ASSET_DIR/mod.metal heads"
fetch "Music/mod.win" "$ASSET_DIR/mod.win"
fetch "Music/mod.lose" "$ASSET_DIR/mod.lose"
fetch "Music/mod.get%20psyched" "$ASSET_DIR/mod.get psyched"
fetch "Music/mod.metallic%20bop%20amiga" "$ASSET_DIR/mod.metallic bop"
fetch "Music/mod.robot%20attack" "$ASSET_DIR/mod.robot attack"
fetch "Music/mod.rushin%20in" "$ASSET_DIR/mod.rushin in"

echo "Assets are in $ASSET_DIR"
