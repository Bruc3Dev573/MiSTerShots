#!/bin/sh
# Builds the gallery for the MiSTer with Zig (https://ziglang.org), static.
cd "$(dirname "$0")" || exit 1
exec zig cc -target arm-linux-musleabihf -mcpu=cortex_a9 -O2 -Wall -Wextra -static -s \
	-o mistershots gallery.c timing.c -lm -lpthread
