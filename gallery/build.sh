#!/bin/sh
# Builds the gallery for the MiSTer with Zig (https://ziglang.org), static.
# Usage: build.sh [VERSION], the number the menu shows.
cd "$(dirname "$0")" || exit 1
exec zig cc -target arm-linux-musleabihf -mcpu=cortex_a9 -O2 -Wall -Wextra -static -s \
	${1:+"-DVERSION=\"$1\""} -o mistershots gallery.c timing.c -lm -lpthread
