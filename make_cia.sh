#!/bin/bash
# Linux and WSL: installs what is missing (Ubuntu, Debian), then builds everything from the disc in the folder "input". Windows: double-click START_WINDOWS.bat instead
cd "$(dirname "$(readlink -f "$0")")" || exit 1
[ "$(uname -m)" = x86_64 ] || { echo "This needs a normal 64 bit PC (x86_64), this one is: $(uname -m)"; exit 1; }
miss=""; for p in git:git cmake:cmake ninja:ninja-build g++:g++ python3:python3 ffmpeg:ffmpeg; do command -v ${p%%:*} > /dev/null || miss="$miss ${p#*:}"; done
python3 -c 'import numpy' 2> /dev/null || miss="$miss python3-numpy"
python3 -c 'import ctypes; ctypes.CDLL("libcairo.so.2")' 2> /dev/null || miss="$miss libcairo2"
if [ -n "$miss" ] && [ -z "$FFMPEG" -o "$miss" != " ffmpeg" ]; then
    echo "Installing what is missing:$miss"
    command -v apt-get > /dev/null || { echo "Please install these yourself, then start again:$miss"; exit 1; }
    S=""; [ "$(id -u)" = 0 ] || { S=sudo; echo "(Linux may ask for your password now. You do not see it while typing.)"; }
    $S apt-get update -q > /dev/null < /dev/null; DEBIAN_FRONTEND=noninteractive $S apt-get install -y -q $miss > /dev/null < /dev/null || { echo "The installation failed. Is the internet working?"; exit 1; }
fi
fc-list 2> /dev/null | grep -qi "ubuntu" || { S=""; [ "$(id -u)" = 0 ] || S=sudo; DEBIAN_FRONTEND=noninteractive $S apt-get install -y -q fonts-ubuntu fontconfig > /dev/null 2>&1 < /dev/null; }      # the letters on the buttons; without it another font is taken
exec python3 make_cia.py
