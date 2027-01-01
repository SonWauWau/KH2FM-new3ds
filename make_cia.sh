#!/bin/bash
# Linux and WSL: installs what is missing, then builds everything from the disc in the folder "input". Windows: double-click START_WINDOWS.bat instead
# KH2_WINDOW: started by a program with a window, so nobody can type a password here: the system's own window asks for it (pkexec)
cd "$(dirname "$(readlink -f "$0")")" || exit 1
stop() { printf '\n  STOPPED\n'; printf '  %s\n' "$@"; echo; exit 1; }
# a Mac with an Apple chip runs the programs of a normal PC here, but may still say aarch64: then the system itself counts
[ "$(uname -m)" = x86_64 ] || [ "$(dpkg --print-architecture 2> /dev/null)" = amd64 ] || stop "This needs a normal 64 bit PC (x86_64), this one is: $(uname -m)"
# the names of the packages: git cmake ninja g++ python3 ffmpeg numpy cairo font
if command -v apt-get > /dev/null; then M=apt; N=(git cmake ninja-build g++ python3 ffmpeg python3-numpy libcairo2 fonts-ubuntu)
elif command -v dnf > /dev/null; then M=dnf; N=(git cmake ninja-build gcc-c++ python3 ffmpeg-free python3-numpy cairo "")
elif command -v pacman > /dev/null; then M=pacman; N=(git cmake ninja gcc python ffmpeg python-numpy cairo ttf-ubuntu-font-family)
elif command -v zypper > /dev/null; then M=zypper; N=(git cmake ninja gcc-c++ python3 ffmpeg python3-numpy libcairo2 "")
else M=; N=(git cmake ninja g++ python3 ffmpeg numpy cairo ""); fi
miss=""; i=0; for p in git cmake ninja g++ python3 ffmpeg; do command -v $p > /dev/null || [ $p = ffmpeg -a -n "$FFMPEG" ] || miss="$miss ${N[i]}"; i=$((i + 1)); done
python3 -c 'import numpy' 2> /dev/null || miss="$miss ${N[6]}"
python3 -c 'import ctypes; ctypes.CDLL("libcairo.so.2")' 2> /dev/null || miss="$miss ${N[7]}"
# the letters on the buttons; without this font another one is taken. So it is no reason to ask for a password in a window
font=""; [ -z "${N[8]}" ] || fc-list 2> /dev/null | grep -qi ubuntu || font=${N[8]}; [ -z "$KH2_WINDOW" -o "$(id -u)" = 0 ] || font=""
install() {      # dpkg --configure -a: an installation that was cut off is finished first, else apt refuses everything
    case $M in
        apt) c="export DEBIAN_FRONTEND=noninteractive; dpkg --configure -a; apt-get update -q; apt-get install -y -q $*";;
        dnf) c="dnf install -y $*";; pacman) c="pacman -S --needed --noconfirm $*";; zypper) c="zypper --non-interactive install $*";;
    esac
    if [ "$(id -u)" = 0 ]; then bash -c "$c"; elif [ -n "$KH2_WINDOW" ]; then pkexec bash -c "$c"; else sudo bash -c "$c"; fi > "$L" 2>&1 < /dev/null
}
if [ -n "$miss" ]; then
    L=$(mktemp); echo "Installing what is missing:$miss"
    case $M in apt) hand="sudo apt-get install$miss";; dnf) hand="sudo dnf install$miss";; pacman) hand="sudo pacman -S$miss";; zypper) hand="sudo zypper install$miss";; *) hand="";; esac
    [ -n "$M" ] || stop "Please install these programs yourself, then start again:$miss"
    if [ "$(id -u)" != 0 ]; then
        if [ -n "$KH2_WINDOW" ]; then command -v pkexec > /dev/null || stop "Some programs are missing. Open a terminal, enter this line, then press the button again:" "$hand"; echo "(Linux asks for your password in a window of its own.)"
        else echo "(Linux may ask for your password now. You do not see it while typing.)"; sudo -v || stop "Without the password nothing can be installed. You can also do it yourself: $hand"; fi
    fi
    install $miss || { tail -n 12 "$L"; rm -f "$L"; stop "The installation did not work. Is the internet working? Was the password right?" "You can also open a terminal, enter this line, and then start again:" "$hand"; }
    rm -f "$L"
fi
if [ -n "$font" ]; then L=/dev/null; [ "$(id -u)" = 0 ] || sudo -v; install $font $([ $M = apt ] && echo fontconfig) || true; fi
exec python3 make_cia.py
