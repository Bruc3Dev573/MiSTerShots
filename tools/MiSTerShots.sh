#!/bin/sh
# Starts the gallery, which loads the MiSTerShots core and ends with it.
cd /media/fat/Scripts/MiSTerShots || exit 1
killall mistershots 2>/dev/null
setsid ./mistershots </dev/null >/tmp/mistershots.log 2>&1 &
sleep 2
