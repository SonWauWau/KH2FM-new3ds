package main

import (
	"os"
	"os/exec"
	"path/filepath"
	"strconv"
	"strings"
	"syscall"
)

type drive struct{ path, kind string }

func drives() []string {
	var L []string
	d, _ := os.ReadDir("/Volumes")
	for _, e := range d {
		p := filepath.Join("/Volumes", e.Name())
		if i, x := os.Lstat(p); x == nil && i.IsDir() && !strings.HasPrefix(e.Name(), ".") { // the own disk is a link
			L = append(L, p)
		}
	}
	return L
}
func cardDrives() []drive {
	var L []drive
	for _, p := range drives() {
		var s syscall.Statfs_t
		if syscall.Statfs(p, &s) != nil {
			continue
		}
		k := ""
		for _, c := range s.Fstypename {
			if c == 0 {
				break
			}
			k += string(rune(c))
		}
		switch k {
		case "msdos":
			L = append(L, drive{p, ""})
		case "exfat", "ntfs", "apfs", "hfs":
			L = append(L, drive{p, k})
		}
	}
	return L
}
func sysctl(n string) string {
	b, _ := exec.Command("/usr/sbin/sysctl", "-n", n).Output()
	return strings.TrimSpace(string(b))
}
func memory() int64 { n, _ := strconv.ParseInt(sysctl("hw.memsize"), 10, 64); return n }

// not GOARCH: the program for Intel may run on an Apple chip
func appleChip() bool { return sysctl("hw.optional.arm64") == "1" }
