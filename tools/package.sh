#!/bin/sh
# Makes MiSTerShots-VERSION.zip, laid out like the SD card.
# Usage: tools/package.sh VERSION [FOLDER]
set -e
[ "$1" ] || { echo "usage: $0 VERSION [FOLDER]" >&2; exit 1; }
out=$(cd "${2:-.}" && pwd)/MiSTerShots-$1.zip
cd "$(dirname "$0")/.."
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
to=$work/Scripts/MiSTerShots
mkdir -p "$to"
gallery/build.sh "$1"
cp tools/MiSTerShots.sh "$work/Scripts/"
cp gallery/mistershots fpga/output_files/MiSTerShots.rbf "$to/"
cp LICENSE "$to/LICENSE.txt"
sed '/^\*\/$/,$d; s|^/\* ||' gallery/fonts.h >"$to/LICENSE-fonts.txt"
chmod 755 "$work/Scripts/MiSTerShots.sh" "$to/mistershots"
rm -f "$out"
(cd "$work" && zip -qrX "$out" Scripts)
echo "$out"
