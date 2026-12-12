#!/bin/sh
# Onion OS app launcher. The game is rotated 180 degrees by default on Miyoo Mini.
# If your screen shows upside down, toggle "ROTATE 180" in the title menu
# (saved in stickfight.sav), or add --norot / --rot180 to the command below.
progdir="$(dirname "$0")"
cd "$progdir" || exit 1
export HOME="$progdir"
export LD_LIBRARY_PATH="/mnt/SDCARD/miyoo/lib:/config/lib:/customer/lib:$LD_LIBRARY_PATH"
./stickfight
