#!/usr/bin/env bash
# Packages one archive per platform from the build-*/ directories (run
# util/build_all.sh first), plus a source archive.  A platform whose build
# directory is missing is skipped.  Usage: util/make_release.sh [version]
set -euo pipefail
cd "$(dirname "$0")/.."
VER="${1:-1.3.1}"
NAME="anetprism_v$VER"
REL="releases/$NAME"
if [ -e "$REL" ]; then echo "Refusing to overwrite existing release directory: $REL" >&2; exit 1; fi
mkdir -p "$REL"

# FILE_ID.DIZ for one archive: the shared description plus the platform
# line, CRLF, at most 10 lines of 45 columns (what BBS file tools read)
write_diz() {
    local out="$1" what="$2" uses="$3"
    {
        printf 'ANETPRISM v%s - match-3 duel RPG door\n' "$VER"
        printf '%s\n' "$what" "$uses"
        printf '%s\n' \
            "The Hueless King stole the world's color:" \
            "match gems to win it back. 11 battles, the" \
            "Daily Prism, the endless Gauntlet. 16/256/" \
            "24-bit color, SyncTERM HD pixel gems, mouse," \
            "sound + MIDI. A-Net lobby + InterBBS scores." \
            "by StingRay - A-Net Online BBS"
    } | sed 's/$/\r/' > "$out"
    awk 'length($0) > 46 { bad = 1 } END { exit bad || NR > 10 }' "$out" || { echo "$out: too long for a DIZ"; exit 1; }
}

package() {
    local platform="$1" dir="$2" bin="$3" strip="$4" ext="$5" what="$6" uses="$7"
    if [ ! -f "$dir/$bin" ]; then echo "skip $platform (no $dir/$bin)"; return; fi
    local pkg="${NAME}_$platform" out="$REL/${NAME}_$platform"
    mkdir -p "$out/docs"
    cp "$dir/$bin" "$out/"
    # Preserve the exact bytes qualified natively; do not strip the staged copy.
    cp docs/*.md "$out/docs/"
    cp README.md install-xtrn.ini LICENSE THIRD-PARTY.txt "$out/"
    write_diz "$out/FILE_ID.DIZ" "$what" "$uses"
    cp "$out/FILE_ID.DIZ" "$REL/FILE_ID.DIZ"      # also at the archive root
    cp third_party/OpenDoors/LICENSE "$out/docs/OPENDOORS-LICENSE.txt"
    ( cd "$REL" && case "$ext" in
        tar.gz) tar -czf "$pkg.tar.gz" FILE_ID.DIZ "$pkg" ;;
        zip)    zip -qr "$pkg.zip" FILE_ID.DIZ "$pkg" ;;
      esac && rm -rf "$pkg" FILE_ID.DIZ )
    echo "packaged $REL/$pkg.$ext"
}

package linux-x64-static build-static anetprism     strip                    tar.gz \
    "FOR: Linux x86-64 (static, any distro)" "BBS: Synchronet, Mystic, ENiGMA, others"
package linux-arm64-pi   build-pi     anetprism     aarch64-linux-gnu-strip  tar.gz \
    "FOR: Raspberry Pi / ARM64 Linux (64-bit)" "BBS: Synchronet, Mystic, ENiGMA, others"
package win64            build-win    anetprism.exe x86_64-w64-mingw32-strip zip \
    "FOR: Windows 64-bit (console door)" "BBS: Synchronet, Mystic, others"
package win32            build-win32  anetprism.exe i686-w64-mingw32-strip   zip \
    "FOR: Windows 32-bit (console door)" "BBS: Synchronet, Mystic, others"

# These two are built and tested by the GitHub workflow; see docs/BUILDING.md.
package freebsd-x64      build-freebsd anetprism    strip                    tar.gz \
    "FOR: FreeBSD 14 and newer, x86-64 (static)" "BBS: Synchronet, Mystic, ENiGMA, others"
package macos            build-macos  anetprism     strip                    tar.gz \
    "FOR: macOS 11+, Apple silicon and Intel" "BBS: Synchronet, Mystic, ENiGMA, others"

# source: everything needed to build, nothing generated (always under anetprism/)
python3 util/package_source.py "$REL/${NAME}_source.zip"
write_diz "$REL/FILE_ID.DIZ" "FOR: source code (C99 + CMake), any OS" "Linux, Pi, Windows, FreeBSD and macOS"
( cd "$REL" && zip -q "${NAME}_source.zip" FILE_ID.DIZ && rm -f FILE_ID.DIZ )
echo "packaged $REL/${NAME}_source.zip"
