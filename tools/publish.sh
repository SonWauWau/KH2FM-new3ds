#!/bin/bash
# publish.sh FOLDER: copies our own code, tools and notes into the folder of the GitHub repo. Nothing of the game, nothing built, nothing of the German patch. Names of folders on this computer become YOU
cd ~/kh2-3ds; O=${1:?folder}; mkdir -p "$O"; find "$O" -mindepth 1 -maxdepth 1 ! -name .git ! -name README.md ! -name .gitignore ! -name screenshots -exec rm -rf {} +
tar c --exclude=__pycache__ --exclude='*.pyc' --exclude=gate7/art --exclude=gate8/numbers_de.py --exclude='*.keys' --exclude='*.warp' --exclude='*.scr' gate2 gate3 gate4 gate5 gate6 gate7 gate8 tools patches GATES.md | tar x -C "$O"
grep -rIl YOU "$O" --exclude-dir=.git | tr '\n' '\0' | xargs -0 -r sed -i "s/YOU/YOU/g; s/a second player/a second player/g; s/a second player/a second player/g"
# the guard: only text, small, and no file that is part of the game. Allowed besides: a few screenshots for the front page
[ $(find "$O/screenshots" -type f 2>/dev/null | wc -l) -le 8 ] || { echo 'too many screenshots'; exit 1; }
bad=0; while IFS= read -r -d '' f; do n=$(stat -c %s "$f"); if ! grep -Iq . "$f" && [ $n -gt 0 ]; then echo "NOT TEXT: $f"; bad=1; fi; [ $n -gt 400000 ] && { echo "LARGE: $f"; bad=1; }; done < <(find "$O" \( -path "$O/.git" -o -path "$O/screenshots" \) -prune -o -type f -print0)
find "$O" \( -path "$O/.git" -o -path "$O/screenshots" \) -prune -o -type f -print | grep -iE '\.(iso|cia|3dsx|elf|bin|idx|img|irx|x|75|bmp|jpg|png|kh2patch|exe|wav|raw)$' && bad=1; grep -rIlE '[A-Za-z0-9._]+@(gmail|gmx|web|hotmail)' "$O" --exclude-dir=.git && bad=1
find "$O" \( -path "$O/.git" -o -path "$O/screenshots" \) -prune -o -type f -print | wc -l; du -sh --exclude=.git "$O" | cut -f1; [ $bad = 0 ] && echo "CLEAN" || echo "NOT CLEAN"; exit $bad
