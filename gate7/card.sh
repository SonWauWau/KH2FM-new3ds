#!/bin/bash
# The files the app needs beside its program, into a folder kh2 on an SD card (or the emulator's): the owner's own disc in two files (without its movies), the converted models, the converted movies. usage: card.sh FOLDER   (for example /mnt/c/Users/YOU/kh2_test/azahar/user/sdmc)
# Files that are there with the right size are left alone. Contains game files: never share them
T=$1/kh2; ISO="$HOME/kh2-3ds/disc.iso"; S=1375627264; [ -d "$1" ] || { echo "no folder $1"; exit 1; }; mkdir -p "$T"; N=$(stat -L -c %s "$ISO"); cd ~/kh2-3ds || exit 1; G=build/game
put() { [ "$(stat -c %s "$1" 2>/dev/null)" = "$2" ] && { echo "$(basename "$1"): there"; return 0; }; cat > "$1.part" && [ "$(stat -c %s "$1.part")" = "$2" ] && mv "$1.part" "$1" && echo "$(basename "$1"): $2 bytes" || { echo "$(basename "$1"): FAILED"; return 1; }; }
[ -f $G/disc.idx ] && [ -f $G/disc.0 ] || python3 gate7/movie.py disc0 $PWD/$G/disc.0 || exit 1
for f in disc.idx disc.0 models.idx models.bin movies.idx movies.bin; do put "$T/$f" "$(stat -c %s $G/$f)" < $G/$f || exit 1; done; put "$T/disc.1" $((N - S)) < <(tail -c +$((S + 1)) "$ISO")
if [ -f $G/german.bin ]; then for f in german.idx german.bin; do put "$T/$f" "$(stat -c %s $G/$f)" < $G/$f || exit 1; done; fi      # the German files, made by gate8/german.py; without them the app does not ask for a language
if [ -f $G/english.bin ]; then for f in english.idx english.bin; do put "$T/$f" "$(stat -c %s $G/$f)" < $G/$f || exit 1; done; fi      # the English ones, made by gate8/english.py
if [ -f $G/original.bin ] && [ ! -f $G/english.bin ]; then for f in original.idx original.bin; do put "$T/$f" "$(stat -c %s $G/$f)" < $G/$f || exit 1; done; fi      # only without the English ones: the disc as it is, with our buttons (gate8/german.py original)
[ -f "$T/session.bin" ] || { head -c 4194304 /dev/zero > "$T/session.bin"; echo "session.bin: room for the notes of a session"; }      # new files grow slowly on the card, so the app finds its room already there
