// Building: the project out of the program, make_cia.sh, and its words turned into a status and a bar
package main

import (
	"archive/zip"
	"bufio"
	"bytes"
	"crypto/sha256"
	_ "embed"
	"encoding/binary"
	"encoding/hex"
	"fmt"
	"io"
	"os"
	"os/exec"
	"path/filepath"
	"regexp"
	"strconv"
	"strings"
	"sync"
	"syscall"
	"time"
)

// payload.bin: a mark, the length, a zip of the project. The Updater finds it the same way inside a downloaded Builder. In the Updater itself it is empty
//
//go:embed payload.bin
var payload []byte

// findPayload looks for the project in a program. The mark is put together here, so that this code does not contain it
func findPayload(b []byte) []byte {
	mark := []byte("KH2FM-" + strings.ToUpper("payload") + "-1\n")
	for at := 0; ; {
		i := bytes.Index(b[at:], mark)
		if i < 0 {
			return nil
		}
		at += i + len(mark)
		if at+8 > len(b) {
			return nil
		}
		n := binary.LittleEndian.Uint64(b[at:])
		if n > 22 && n <= uint64(len(b)-at-8) && bytes.HasPrefix(b[at+8:], []byte("PK\x03\x04")) {
			return b[at+8 : at+8+int(n)]
		}
	}
}

// unpack brings the project into the folder code. The files get the time of now: in the zip everything is dated 2026-01-01, and the compiler would take a changed file for an old one
func unpack(z []byte, id string) error {
	mark := filepath.Join(code, "unpacked.txt")
	if b, _ := os.ReadFile(mark); string(b) == id {
		return nil
	}
	damaged := Stop("The program is damaged. Please download it again.")
	r, e := zip.NewReader(bytes.NewReader(z), int64(len(z)))
	if e != nil {
		return damaged
	}
	part := code + ".part"
	if e := os.RemoveAll(part); e != nil {
		return e
	}
	for _, f := range r.File {
		if strings.HasSuffix(f.Name, "/") {
			continue
		}
		if !filepath.IsLocal(f.Name) {
			return damaged
		}
		o := filepath.Join(part, f.Name)
		if e := os.MkdirAll(filepath.Dir(o), 0o755); e != nil {
			return e
		}
		s, e := f.Open()
		if e != nil {
			return damaged
		}
		b, e := io.ReadAll(s)
		s.Close()
		if e != nil {
			return damaged
		}
		if e := os.WriteFile(o, b, 0o755); e != nil {
			return e
		}
	}
	if !exists(filepath.Join(part, "make_cia.sh")) || !exists(filepath.Join(part, "make_cia.py")) {
		return damaged
	}
	if e := os.WriteFile(filepath.Join(part, "unpacked.txt"), []byte(id), 0o644); e != nil {
		return e
	}
	if e := os.RemoveAll(code); e != nil {
		return e
	}
	return os.Rename(part, code)
}

func build(v map[string]string) error {
	status("Getting ready ...")
	if e := writeSettings(settings, v); e != nil {
		return e
	}
	z := findPayload(payload)
	if z == nil {
		return Stop("The program is damaged. Please download it again.")
	}
	h := sha256.Sum256(z)
	if e := unpack(z, hex.EncodeToString(h[:])); e != nil {
		return e
	}
	if e := runBuild(v, nil); e != nil {
		return e
	}
	bar(1)
	status("Finished! Now copy it to the SD card.")
	return nil
}

// runBuild builds what is not finished yet. before: a question that needs to know whether there is anything from an earlier time
func runBuild(v map[string]string, before func(old bool) error) error {
	if e := writeSettings(filepath.Join(code, "files.txt"), nonEmpty(v)); e != nil {
		return e
	}
	var c *exec.Cmd
	if useVM {
		m, e := startVM(v)
		if m != nil {
			defer m.stop()
		}
		if e != nil {
			return e
		}
		if before != nil {
			if e := before(m.finishedBefore()); e != nil {
				return e
			}
		}
		c = m.command(v)
	} else {
		if before != nil {
			if e := before(exists(filepath.Join(env("KH2_WORK", filepath.Join(user, "kh2fm-build")), "done", "models"))); e != nil {
				return e
			}
		}
		c = exec.Command("bash", "./make_cia.sh")
		c.Dir = code
		c.Env = append(os.Environ(), "KH2_WINDOW=1", "KH2_NATIVE=1", "KH2_OUTPUT=", "PYTHONDONTWRITEBYTECODE=1")
	}
	if e := halted(); e != nil {
		return e
	}
	p := progress{}
	bad, after, finished := "", false, false
	e := lines(c, func(l string) {
		t := strings.TrimSpace(l)
		if t == "STOPPED" {
			after = true
		} else if after && bad == "" {
			bad = t
		}
		if strings.Contains(l, "FINISHED after") {
			finished = true
		}
		say(l)
		p.line(l)
	})
	if h := halted(); h != nil {
		return h
	}
	if e != nil || !finished {
		if bad == "" {
			bad = "the messages say why."
		}
		if e != nil {
			say(e.Error())
		}
		t := "It stopped: " + bad
		if isUpdater {
			t += "\nYour card was not changed."
		}
		return Stop(t)
	}
	return nil
}
func nonEmpty(v map[string]string) map[string]string {
	o := map[string]string{}
	for k, x := range v {
		if x != "" {
			o[k] = x
		}
	}
	return o
}

// lines runs a program and hands over each line it says. Its input stays open as long as it may run: make_cia.py ends with everything it started as soon as that is closed, also when this program dies
func lines(c *exec.Cmd, f func(string)) error {
	c.SysProcAttr = &syscall.SysProcAttr{Setpgid: true}
	in, e := c.StdinPipe()
	if e != nil {
		return e
	}
	r, w, e := os.Pipe()
	if e != nil {
		return e
	}
	c.Stdout, c.Stderr = w, w
	if e := c.Start(); e != nil {
		r.Close()
		w.Close()
		return e
	}
	w.Close()
	done := make(chan struct{})
	var wg sync.WaitGroup
	wg.Add(1)
	go func() {
		defer wg.Done()
		select {
		case <-done:
			return
		case <-app.halt:
		}
		in.Close()
		select {
		case <-done:
		case <-time.After(5 * time.Second):
			syscall.Kill(-c.Process.Pid, syscall.SIGKILL)
		}
	}()
	s := bufio.NewReader(r)
	for {
		l, e := s.ReadString('\n')
		if l = strings.TrimRight(l, "\r\n"); l != "" {
			f(l)
		}
		if e != nil {
			break
		}
	}
	e = c.Wait()
	close(done)
	wg.Wait()
	in.Close()
	r.Close()
	return e
}

var (
	stepLine = regexp.MustCompile(`^\[\s*(\d+)/(\d+)\] (.*?)( \.\.\.|: already done)$`)
	partLine = regexp.MustCompile(`^\s+(\d+) of (\d+)(?:, at most (\d+) min left)?$`)
)

// progress: the weights are about the minutes each step takes
type progress struct{ done, all, now float64 }

func weight(t string) float64 {
	for _, x := range []struct {
		s string
		w float64
	}{{"rooms and characters", 50}, {"movies", 12}, {"German", 8}, {"compiler", 6}, {"Building the app", 6}, {"SD card", 1}} {
		if strings.Contains(t, x.s) {
			return x.w
		}
	}
	return 3
}
func (p *progress) line(l string) {
	share := .99
	if isUpdater {
		share = .65 // the rest is the card
	}
	part := 0.0
	if m := stepLine.FindStringSubmatch(l); m != nil {
		i, _ := strconv.Atoi(m[1])
		k, _ := strconv.Atoi(m[2])
		if i == 1 {
			p.done, p.now, p.all = 0, 0, 79+3*float64(k-4)
		}
		p.done += p.now
		p.now = weight(m[3])
		app.change(func() { app.s.Status, app.s.Bad = fmt.Sprintf("Step %d of %d: %s", i, k, m[3]), false })
	} else if m := partLine.FindStringSubmatch(l); m != nil {
		a, _ := strconv.ParseFloat(m[1], 64)
		b, _ := strconv.ParseFloat(m[2], 64)
		part = p.now * a / max(1, b)
		t := "Rooms and characters: " + m[1] + " of " + m[2]
		if m[3] != "" {
			t += ", at most " + m[3] + " minutes left for this step"
		}
		app.change(func() { app.s.Status, app.s.Bad = t, false })
	} else {
		if strings.HasPrefix(l, "Looking at") || strings.HasPrefix(l, "Installing what") || strings.HasPrefix(l, "   Unpacking") {
			app.change(func() { app.s.Status, app.s.Bad = strings.TrimSpace(l), false })
		}
		return
	}
	if p.all > 0 {
		bar(share * min(1, (p.done+part)/p.all))
	}
}
