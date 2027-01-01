// The SD card: which one, the copy of the saves, and bringing the files that are different
package main

import (
	"bytes"
	"errors"
	"fmt"
	"io"
	"io/fs"
	"os"
	"path/filepath"
	"sort"
	"strings"
	"syscall"
	"time"
)

// Card is an SD card that was in a 3DS before: it has the folder "Nintendo 3DS"
type Card struct {
	Root string `json:"root"`
	Name string `json:"name"`
	Game bool   `json:"game"` // has our folder kh2
	Kind string `json:"kind"` // "" = FAT32, or what it is instead
}

func cards() []Card {
	L := []Card{}
	add := func(root, kind string) {
		if isDir(filepath.Join(root, "Nintendo 3DS")) {
			free, _ := room(root)
			L = append(L, Card{root, fmt.Sprintf("%s (%.0f GB free)", filepath.Base(root), float64(free)/(1<<30)), isDir(filepath.Join(root, "kh2")), kind})
		}
	}
	if t := os.Getenv("KH2_TESTCARD"); t != "" {
		for _, c := range strings.Split(t, ";") {
			add(c, "")
		}
		return L
	}
	for _, d := range cardDrives() {
		add(d.path, d.kind)
	}
	sort.Slice(L, func(i, j int) bool { return L[i].Game && !L[j].Game })
	return L
}
func card(root string) *Card {
	for _, c := range cards() {
		if c.Root == root {
			return &c
		}
	}
	return nil
}
func room(p string) (int64, error) {
	var s syscall.Statfs_t
	e := syscall.Statfs(p, &s)
	return int64(s.Bavail) * int64(s.Bsize), e
}

func checkCard(c Card) error {
	if c.Kind != "" {
		return Stop("This card is formatted as " + c.Kind + ". A 3DS can only read FAT32. Use the card that is normally in your 3DS.")
	}
	return nil
}

const install = "1.  Eject the card and put it back into the 3DS.\n2.  Open FBI, then SD, cias, kh2game.cia, Install CIA.\n3.  "

func copyResult(from string, c Card) error {
	if e := checkCard(c); e != nil {
		return e
	}
	if _, e := bringFiles(from, c.Root, 0); e != nil {
		return e
	}
	bar(1)
	status("Everything is on the card.")
	app.change(func() {
		app.s.After = "Now:\n" + install + "No sound? Start the small app DSP1 once (see the README)."
	})
	return nil
}

// keepSaves: a copy of the saves onto the computer, before anything else happens. The ten newest are kept
func keepSaves(root string) (bool, error) {
	s, n := filepath.Join(root, "kh2", "save"), 0
	if !isDir(s) {
		say("no saves on the card yet")
		return false, nil
	}
	status("Keeping a copy of your saves on this computer ...")
	all := filepath.Join(updaterHome, "save-backups")
	t := filepath.Join(all, time.Now().Format("2006-01-02 15-04-05"))
	for name, i := t, 2; exists(t); i++ { // pressed twice in one second
		t = fmt.Sprintf("%s (%d)", name, i)
	}
	e := filepath.WalkDir(s, func(p string, d fs.DirEntry, e error) error {
		if e != nil || d.IsDir() {
			return e
		}
		r, _ := filepath.Rel(s, p)
		o := filepath.Join(t+".part", r)
		b, e := os.ReadFile(p)
		if e != nil {
			return e
		}
		if e := os.MkdirAll(filepath.Dir(o), 0o755); e != nil {
			return e
		}
		n++
		return os.WriteFile(o, b, 0o644)
	})
	if e != nil {
		return false, fmt.Errorf("the saves could not be copied to this computer, so nothing was changed: %w", e)
	}
	if n == 0 {
		say("no saves on the card yet")
		return false, nil
	}
	if e := os.Rename(t+".part", t); e != nil {
		return false, e
	}
	say(fmt.Sprintf("%d files of your saves: copied to %s", n, t))
	L, _ := os.ReadDir(all) // sorted by name, so by time
	for i := 0; i < len(L)-10; i++ {
		os.RemoveAll(filepath.Join(all, L[i].Name()))
	}
	return true, nil
}

// bringFiles -> how many files were copied. Only our own files in cias and kh2 are written; kh2/save is a folder, and folders are never looked at. start: where the bar is already
func bringFiles(from, root string, start float64) (int, error) {
	if !isDir(filepath.Join(root, "Nintendo 3DS")) {
		return 0, Stop("The SD card is gone. Put it back in and press the button again.")
	}
	status("Looking which files are new ...")
	var todo []string
	var sum, need, done int64
	for _, d := range []string{"kh2", "cias"} {
		L, e := os.ReadDir(filepath.Join(from, d))
		if e != nil {
			return 0, e
		}
		for _, x := range L {
			n := filepath.Join(d, x.Name())
			a, e := os.Stat(filepath.Join(from, n))
			if e != nil {
				return 0, e
			}
			if !a.Mode().IsRegular() || strings.HasPrefix(x.Name(), ".") || strings.HasSuffix(n, ".part") || (d == "cias" && x.Name() != "kh2game.cia") {
				continue
			}
			t := filepath.Join(root, n)
			os.Remove(t + ".part") // left by a copy that was cut off
			b, e := os.Stat(t)
			if e == nil && b.Size() == a.Size() {
				if df := b.ModTime().Sub(a.ModTime()); x.Name() == "session.bin" || df.Abs() < 3*time.Second {
					say(n + ": there already")
					continue
				}
				status("Comparing " + x.Name() + " ...")
				same, e := sameFile(filepath.Join(from, n), t)
				if h := halted(); h != nil {
					return 0, h
				}
				if e == nil && same {
					os.Chtimes(t, a.ModTime(), a.ModTime())
					say(n + ": there already (compared)")
					continue
				}
			}
			todo = append(todo, n)
			sum += a.Size()
			need += a.Size()
			if e == nil {
				need -= b.Size()
			}
		}
	}
	free, e := room(root)
	if e != nil {
		return 0, e
	}
	if need += 1 << 24; len(todo) > 0 && need > free {
		return 0, Stop(fmt.Sprintf("Not enough room on the card: %.1f GB more are needed.\nThe card was not changed.", float64(need-free)/(1<<30)+.05))
	}
	for _, n := range todo {
		status("Copying " + filepath.Base(n) + " to the card ...")
		s, t := filepath.Join(from, n), filepath.Join(root, n)
		if e := copyFile(s, t, func(k int) { done += int64(k); bar(start + (.99-start)*float64(done)/float64(max(1, sum))) }); e != nil {
			os.Remove(t + ".part")
			var st Stop
			if errors.As(e, &st) {
				return 0, e
			}
			say(e.Error())
			if errors.Is(e, syscall.ENOSPC) {
				return 0, Stop("The SD card is full. Please make some room on it, then press the button again.")
			}
			return 0, Stop("The card could not be written. Is it still in the computer, and not locked (small switch at its side)?\nPress the button to try again.")
		}
		say(n + ": copied")
	}
	return len(todo), nil
}

// copyFile: the new file arrives as .part and takes the place of the old one when it is complete
func copyFile(s, t string, tick func(int)) error {
	i, e := os.Open(s)
	if e != nil {
		return e
	}
	defer i.Close()
	a, e := i.Stat()
	if e != nil {
		return e
	}
	if e := os.MkdirAll(filepath.Dir(t), 0o755); e != nil {
		return e
	}
	if free, e := room(filepath.Dir(t)); e == nil && a.Size()+1<<24 > free {
		os.Remove(t) // no room for both: the old one goes first
	}
	o, e := os.OpenFile(t+".part", os.O_RDWR|os.O_CREATE|os.O_TRUNC, 0o644)
	if e != nil {
		return e
	}
	defer o.Close()
	b := make([]byte, 1<<20)
	var n, since int64
	for {
		if h := halted(); h != nil {
			return h
		}
		k, e := i.Read(b)
		if k > 0 {
			if _, e := o.Write(b[:k]); e != nil {
				return e
			}
			n += int64(k)
			if since += int64(k); since >= 32<<20 { // else the system collects gigabytes, and the bar would be a lie
				since = 0
				if e := o.Sync(); e != nil {
					return e
				}
			}
			tick(k)
		}
		if e == io.EOF {
			break
		}
		if e != nil {
			return e
		}
	}
	if e := o.Sync(); e != nil {
		return e
	}
	if e := o.Close(); e != nil {
		return e
	}
	if b, e := os.Stat(t + ".part"); e != nil || b.Size() != a.Size() || n != a.Size() {
		return errors.New(filepath.Base(t) + " did not arrive completely")
	}
	os.Chtimes(t+".part", a.ModTime(), a.ModTime())
	if e := os.Rename(t+".part", t); e != nil {
		return e
	}
	os.Remove(filepath.Join(filepath.Dir(t), "._"+filepath.Base(t))) // a Mac may leave notes of its own beside a file
	os.Remove(filepath.Join(filepath.Dir(t), "._"+filepath.Base(t)+".part"))
	if d, e := os.Open(filepath.Dir(t)); e == nil {
		d.Sync()
		d.Close()
	}
	return nil
}
func sameFile(a, b string) (bool, error) {
	f, e := os.Open(a)
	if e != nil {
		return false, e
	}
	defer f.Close()
	g, e := os.Open(b)
	if e != nil {
		return false, e
	}
	defer g.Close()
	x, y := make([]byte, 1<<20), make([]byte, 1<<20)
	for !stopping() {
		n, e1 := io.ReadFull(f, x)
		k, e2 := io.ReadFull(g, y)
		if n != k || !bytes.Equal(x[:n], y[:k]) {
			return false, nil
		}
		if e1 != nil || e2 != nil {
			end := func(e error) bool { return e == io.EOF || e == io.ErrUnexpectedEOF }
			return end(e1) && end(e2), nil
		}
	}
	return false, nil
}
