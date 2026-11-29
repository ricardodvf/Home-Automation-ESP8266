#!/bin/sh
# Regenerates the data/ screen images from build.mjs (needs Node and Microsoft Edge).
set -e
cd "$(dirname "$0")"
node build.mjs
E="/c/Program Files (x86)/Microsoft/Edge/Application/msedge.exe"
W=$(cygpath -w "$PWD")
"$E" --headless=new --disable-gpu --hide-scrollbars --force-device-scale-factor=1 --window-size=1650,320 --screenshot="$W\atlas.png" "file:///$W/atlas.html"
"$E" --headless=new --disable-gpu --hide-scrollbars --force-device-scale-factor=1 --window-size=2050,1140 --screenshot="$W\mock.png" "file:///$W/mock.html"
powershell.exe -NoProfile -ExecutionPolicy Bypass -File crop.ps1
