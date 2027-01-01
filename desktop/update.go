// The Updater, from top to bottom
package main

import (
	"archive/tar"
	"bytes"
	"compress/gzip"
	"crypto/sha256"
	"encoding/hex"
	"encoding/json"
	"errors"
	"fmt"
	"io"
	"net/http"
	"os"
	"path/filepath"
	"regexp"
	"strings"
	"time"
)

// the Mac takes the one for Linux, too: only the project in it is read, it is not started
const (
	asset       = "KH2FM-Builder-linux-x86_64.tar.gz"
	repo        = "https://github.com/SonWauWau/KH2FM-new3ds/"
	releasePage = repo + "releases/latest"
)

func update(c Card) error {
	status("Looking at your SD card ...")
	if e := checkCard(c); e != nil {
		return e
	}
	if !c.Game && !ask("The game is not on this card yet.\n\nCopy all of it to this card? That is about 7 GB and takes a while.") {
		return Stop("Nothing was changed. Put in the card that has the game on it.")
	}
	v, e := check(readSettings(settings))
	if e != nil {
		return Stop(e.Error() + "\nIs it on a drive that is not connected? Or open the KH2FM Builder and choose it again there.")
	}
	kept, e := keepSaves(c.Root)
	if e != nil {
		return e
	}
	tag, e := newest()
	if e != nil {
		return e
	}
	e = runBuild(v, func(old bool) error {
		if !old && !ask("The Builder's work files are not on this computer any more, so everything must be built again. That takes about as long as the first time.\n\nGo on?") {
			return Stop("Nothing was changed.")
		}
		return halted()
	})
	if e != nil {
		return e
	}
	n, e := bringFiles(v["output"], c.Root, .66)
	if e != nil {
		return e
	}
	bar(1)
	where := ""
	if kept {
		where = "\n\nYour saves were not touched. A copy of them is on this computer, too."
	}
	if n == 0 {
		status("Everything is up to date (version " + tag + ").")
		app.change(func() {
			app.s.After = "There was nothing new to copy. If the game on your 3DS is still the old one, install it again: open FBI, then SD, cias, kh2game.cia, Install CIA." + where
		})
	} else {
		status("Done! Your card has version " + tag + " now.")
		app.change(func() { app.s.After = "Now on your 3DS:\n" + install + "Start the game and have fun!" + where })
	}
	return nil
}

func fetch(url string, limit int64) ([]byte, error) {
	r, e := http.NewRequest("GET", url, nil)
	if e != nil {
		return nil, e
	}
	r.Header.Set("User-Agent", "KH2FM-Updater")
	a, e := (&http.Client{Timeout: 30 * time.Minute}).Do(r)
	if e != nil {
		return nil, e
	}
	defer a.Body.Close()
	if a.StatusCode != 200 {
		return nil, fmt.Errorf("%s: %s", url, a.Status)
	}
	b, e := io.ReadAll(io.LimitReader(a.Body, limit+1))
	if e == nil && int64(len(b)) > limit {
		e = errors.New(url + " is too big")
	}
	return b, e
}

// newest: the newest version from GitHub into the folder code -> its number. Without internet: the one that is here already
func newest() (string, error) {
	mark := filepath.Join(home, "version.txt")
	b, _ := os.ReadFile(mark)
	have := strings.TrimSpace(string(b))
	if !exists(filepath.Join(code, "make_cia.py")) {
		have = ""
	}
	status("Asking for the newest version ...")
	var r struct {
		Tag    string `json:"tag_name"`
		Body   string `json:"body"`
		Assets []struct {
			Name   string `json:"name"`
			URL    string `json:"browser_download_url"`
			Digest string `json:"digest"`
		} `json:"assets"`
	}
	offline := func(e error) (string, error) {
		say(e.Error())
		if have == "" {
			return "", Stop("GitHub cannot be reached. Is the internet working?\nThen press UPDATE again.")
		}
		if !ask("I cannot get a new version right now. Is the internet working?\n\nShall I go on with version " + strings.TrimPrefix(have, "v") + "? It is on this computer already.") {
			return "", Stop("Nothing was changed. Press UPDATE when the internet works again.")
		}
		return strings.TrimPrefix(have, "v"), nil
	}
	b, e := fetch(env("KH2_API", "https://api.github.com/repos/SonWauWau/KH2FM-new3ds/releases/latest"), 8<<20)
	if e == nil {
		e = json.Unmarshal(b, &r)
	}
	if e != nil {
		return offline(e)
	}
	if !regexp.MustCompile(`^[\w.\-]{1,40}$`).MatchString(r.Tag) {
		return offline(errors.New("the answer of GitHub looks wrong"))
	}
	news(r.Body)
	for _, a := range r.Assets {
		if a.Name != asset {
			continue
		}
		want, ok := strings.CutPrefix(a.Digest, "sha256:")
		if !ok || (os.Getenv("KH2_API") == "" && !strings.HasPrefix(a.URL, repo)) {
			return offline(errors.New("the answer of GitHub looks wrong"))
		}
		id := r.Tag + " " + want
		tag := strings.TrimPrefix(r.Tag, "v")
		if u, _ := os.ReadFile(filepath.Join(code, "unpacked.txt")); string(u) == id {
			say("version " + tag + " is here already")
			return tag, nil
		}
		status("Downloading version " + tag + " ...")
		b, e := fetch(a.URL, 256<<20)
		if e != nil {
			return offline(e)
		}
		if h := sha256.Sum256(b); !strings.EqualFold(hex.EncodeToString(h[:]), want) {
			return "", Stop("The download is damaged. Press UPDATE to try again.")
		}
		z := findPayload(program(b))
		if z == nil {
			return "", Stop("I do not understand this version. Please get the newest Updater from the GitHub page.")
		}
		if e := unpack(z, id); e != nil {
			return "", e
		}
		return tag, os.WriteFile(mark, []byte(r.Tag), 0o644)
	}
	return "", Stop("Version " + strings.TrimPrefix(r.Tag, "v") + " is not there for Linux and Mac yet. Nothing was changed, please try again later.")
}

// program: the largest file in the .tar.gz
func program(b []byte) []byte {
	g, e := gzip.NewReader(bytes.NewReader(b))
	if e != nil {
		return nil
	}
	var big []byte
	for t := tar.NewReader(g); ; {
		if _, e := t.Next(); e != nil {
			return big
		}
		if x, e := io.ReadAll(io.LimitReader(t, 256<<20)); e == nil && len(x) > len(big) {
			big = x
		}
	}
}

// news: the first part "New in ..." of the notes
func news(body string) {
	m := regexp.MustCompile(`(?s)\*\*(New in [^*]+)\*\*(.*)`).FindStringSubmatch(strings.ReplaceAll(body, "\r", ""))
	if m == nil {
		return
	}
	t, _, _ := strings.Cut(m[2], "**New in ")
	t = regexp.MustCompile(`\n+`).ReplaceAllString(strings.TrimSpace(strings.NewReplacer("**", "", "`", "").Replace(t)), "\n")
	app.change(func() { app.s.After = m[1] + ":\n" + t })
}
