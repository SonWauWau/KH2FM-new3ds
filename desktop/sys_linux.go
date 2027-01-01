package main

import (
	"os"
	"strings"
)

type drive struct{ path, kind string }

func mounts() []drive {
	b, _ := os.ReadFile("/proc/mounts")
	var L []drive
	for _, l := range strings.Split(string(b), "\n") {
		if f := strings.Fields(l); len(f) > 2 {
			L = append(L, drive{strings.NewReplacer(`\040`, " ", `\011`, "\t", `\012`, "\n", `\134`, `\`).Replace(f[1]), f[2]})
		}
	}
	return L
}

// cardDrives: only the kinds a card can have. Others are not touched: a network drive that sleeps would hold us up
func cardDrives() []drive {
	var L []drive
	for _, d := range mounts() {
		switch d.kind {
		case "vfat":
			L = append(L, drive{d.path, ""})
		case "exfat", "ntfs", "ntfs3", "fuseblk":
			L = append(L, drive{d.path, strings.Replace(d.kind, "fuseblk", "exFAT or NTFS", 1)})
		}
	}
	return L
}
func drives() []string {
	var L []string
	for _, d := range mounts() {
		for _, p := range []string{"/media/", "/run/media/", "/mnt/"} {
			if strings.HasPrefix(d.path, p) && !strings.HasPrefix(d.path, "/mnt/wsl") {
				L = append(L, d.path)
			}
		}
	}
	return L
}
func memory() int64 {
	return 8 << 30 // only the tests use the small Linux here
}
func appleChip() bool { return false }
