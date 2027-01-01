#!/bin/bash
# Runs as root in the small Linux on a Mac (vm.go). guest.sh FOLDER ... -- COMMAND ...: makes a plain Ubuntu 24.04 for PCs in /kh2root (once), puts the folders of the Mac in it at the same places, and runs the command there
R=/kh2root; LAYER=973cd1c1109b3f09e66de7df94ff94586a69c1363c6fa3ceee2dc99f975cdd55      # Ubuntu's own image on Docker Hub, 24.04 of 2026-12-14, amd64
stop() { printf '\n  STOPPED\n  %s\n\n' "$1"; exit 1; }
F=(); while [ $# -gt 0 ] && [ "$1" != -- ]; do F+=("$1"); shift; done; shift
if [ ! -e $R/ready ]; then
    echo "Installing what is missing: a plain Ubuntu (29 MB)"; T=/var/tmp/kh2layer.tar.gz
    K=$(curl -fsS --retry 3 'https://auth.docker.io/token?service=registry.docker.io&scope=repository:library/ubuntu:pull' < /dev/null | python3 -c 'import json,sys; print(json.load(sys.stdin)["token"])') &&
    curl -fsSL --retry 3 -H "Authorization: Bearer $K" -o $T "https://registry-1.docker.io/v2/library/ubuntu/blobs/sha256:$LAYER" < /dev/null || stop "The download did not work. Is the internet working? Then press the button again."
    echo "$LAYER  $T" | sha256sum -c --quiet || { rm -f $T; stop "The download is damaged. Press the button to try again."; }
    rm -rf $R; mkdir -p $R && tar xzf $T -C $R --numeric-owner && touch $R/ready || stop "The plain Ubuntu could not be unpacked."
    rm -f $T
fi
bind() { mkdir -p "$2" && { mountpoint -q "$2" || mount --bind "$1" "$2"; } || stop "This folder cannot be used for building: ${2#$R}"; }
mountpoint -q $R/proc || mount -t proc proc $R/proc; for d in sys dev dev/pts; do bind /$d $R/$d; done
cat /etc/resolv.conf > $R/etc/resolv.conf; [ -e /run/systemd/resolve/resolv.conf ] && cat /run/systemd/resolve/resolv.conf > $R/etc/resolv.conf
i=0; for p in "${F[@]}"; do bind /mnt/kh2-$i "$R$p"; i=$((i + 1)); done
exec chroot $R /usr/bin/env -i HOME=/root PATH=/usr/local/sbin:/usr/local/bin:/usr/sbin:/usr/bin:/sbin:/bin LANG=C.UTF-8 KH2_WINDOW=1 KH2_NATIVE=1 PYTHONDONTWRITEBYTECODE=1 KH2_ONLY="$KH2_ONLY" "$@"
