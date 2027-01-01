// KH2FM Builder and KH2FM Updater for Linux and Mac: one program, build.py makes both out of it (role). The window is a page in the browser, shown by this program itself and reachable only from this computer.
// Builder: unpacks the project (payload.bin, packed into the program), runs make_cia.sh and shows how far it is, copies the result onto the SD card.
// Updater: gets the newest version from GitHub, builds again what is new, and brings the changed files onto the card. Saves are never written, only copied to the computer first.
// On Linux everything runs directly. A Mac needs a small Linux for it: vm.go. Contains nothing of the game
package main

import (
	"crypto/rand"
	_ "embed"
	"encoding/hex"
	"encoding/json"
	"errors"
	"fmt"
	"io"
	"net"
	"net/http"
	"os"
	"os/exec"
	"path/filepath"
	"runtime"
	"strings"
	"sync"
	"syscall"
	"time"
)

var (
	role    = "builder" // or updater: set by build.py
	version = "dev"     // set by build.py
)

//go:embed page.html
var page string

func env(n, other string) string {
	if v := os.Getenv(n); v != "" {
		return v
	}
	return other
}

// KH2_BUILDER_HOME, KH2_UPDATER_HOME, KH2_API, KH2_TESTCARD, KH2_NOBROWSER, KH2_VM: only for tests
var (
	user, _     = os.UserHomeDir()
	builderHome = env("KH2_BUILDER_HOME", filepath.Join(user, "KH2FM-Builder"))
	updaterHome = env("KH2_UPDATER_HOME", filepath.Join(user, "KH2FM-Updater"))
	settings    = filepath.Join(builderHome, "settings.txt")
	isUpdater   bool
	home, code  string
	useVM       = runtime.GOOS == "darwin" || os.Getenv("KH2_VM") != ""
)

// Stop: an end with a reason a person can read
type Stop string

func (s Stop) Error() string { return string(s) }

const stoppedText = "Stopped. Press the button to go on where it was."

// State is everything the page shows
type State struct {
	Role     string            `json:"role"`
	Version  string            `json:"version"`
	Mac      bool              `json:"mac"`
	Running  bool              `json:"running"`
	Stopping bool              `json:"stopping"`
	Status   string            `json:"status"`
	Bad      bool              `json:"bad"`
	Bar      int               `json:"bar"`
	After    string            `json:"after"`
	Question string            `json:"question"`
	AskID    int               `json:"askId"`
	Fields   map[string]string `json:"fields"`
	There    bool              `json:"there"` // the result is complete
	Cards    []Card            `json:"cards"`
	Never    bool              `json:"never"` // the Updater without a Builder before it
	Other    string            `json:"other"` // somebody tried to start the other program
}

type App struct {
	sync.Mutex
	s       State
	log     []string
	logBase int
	runs    int           // counts up at every start: the page clears its messages then
	wake    chan struct{} // closed and renewed at every change
	answer  chan bool
	halt    chan struct{} // closed when Stop was pressed
	pages   int
	left    time.Time
	token   string
}

var app = &App{wake: make(chan struct{}), left: time.Now()}

func (a *App) change(f func()) {
	a.Lock()
	f()
	close(a.wake)
	a.wake = make(chan struct{})
	a.Unlock()
}
func say(s string) {
	app.change(func() {
		app.log = append(app.log, s)
		if len(app.log) > 5000 {
			app.log = app.log[1000:]
			app.logBase += 1000
		}
	})
}
func status(s string) {
	say("> " + s)
	app.change(func() { app.s.Status, app.s.Bad = s, false })
}
func bar(part float64) {
	q := int(part * 1000)
	app.change(func() {
		if q > app.s.Bar || q == 0 {
			app.s.Bar = min(q, 1000)
		}
	})
}
func stopping() bool {
	select {
	case <-app.halt:
		return true
	default:
		return false
	}
}
func halted() error {
	if stopping() {
		return Stop(stoppedText)
	}
	return nil
}

// ask waits for the answer of the person
func ask(q string) bool {
	c := make(chan bool, 1)
	app.change(func() { app.s.Question = q; app.s.AskID++; app.answer = c })
	say("[asked] " + strings.ReplaceAll(q, "\n", " "))
	y := false
	select {
	case y = <-c:
	case <-app.halt:
	}
	app.change(func() { app.s.Question = ""; app.answer = nil })
	return y
}

// work runs f beside the page. Only one at a time
func work(f func() error) bool {
	ok := false
	app.change(func() {
		if app.s.Running {
			return
		}
		ok = true
		app.s.Running, app.s.Stopping, app.s.Bar, app.s.After = true, false, 0, ""
		app.logBase += len(app.log)
		app.log = nil
		app.runs++
		app.halt = make(chan struct{})
	})
	if !ok {
		return false
	}
	go func() {
		awake := keepAwake()
		err := f()
		awake()
		if stopping() {
			err = Stop(stoppedText)
		}
		if err != nil {
			t := err.Error()
			var s Stop
			if !errors.As(err, &s) {
				t = "It did not work: " + t
			}
			say("> " + t)
			app.change(func() { app.s.Status, app.s.Bad = t, !stopping() })
		}
		os.MkdirAll(home, 0o755)
		app.Lock()
		text := strings.Join(app.log, "\n")
		app.Unlock()
		os.WriteFile(filepath.Join(home, "last-run.txt"), []byte(text+"\n"), 0o644)
		app.change(func() { app.s.Running, app.s.Stopping = false, false })
		look()
	}()
	return true
}

// look: what is there now? The result, the cards
func look() {
	app.Lock()
	run, out := app.s.Running, app.s.Fields["output"]
	app.Unlock()
	if run {
		return
	}
	L := cards()
	there := exists(filepath.Join(out, "cias", "kh2game.cia")) && exists(filepath.Join(out, "kh2", "session.bin"))
	never := isUpdater && readSettings(settings)["game"] == ""
	app.Lock()
	same := there == app.s.There && never == app.s.Never && fmt.Sprint(L) == fmt.Sprint(app.s.Cards)
	app.Unlock()
	if !same {
		app.change(func() { app.s.There, app.s.Never, app.s.Cards = there, never, L })
	}
}
func exists(p string) bool { _, e := os.Stat(p); return e == nil }
func isDir(p string) bool  { i, e := os.Stat(p); return e == nil && i.IsDir() }
func readSettings(f string) map[string]string {
	d := map[string]string{}
	b, _ := os.ReadFile(f)
	for _, l := range strings.Split(string(b), "\n") {
		if k, v, ok := strings.Cut(strings.TrimRight(l, "\r"), "="); ok {
			d[k] = v
		}
	}
	return d
}
func writeSettings(f string, d map[string]string) error {
	t := ""
	for _, k := range []string{"game", "english", "german", "output"} {
		if v, ok := d[k]; ok {
			t += k + "=" + v + "\n"
		}
	}
	os.MkdirAll(filepath.Dir(f), 0o755)
	return os.WriteFile(f, []byte(t), 0o644)
}

// ---- the page
func main() {
	isUpdater = role == "updater"
	home = builderHome
	if isUpdater {
		home = updaterHome
	}
	code = filepath.Join(home, "code")
	if runtime.GOOS == "linux" && runtime.GOARCH != "amd64" {
		fmt.Println("This needs a normal 64 bit PC (x86_64).")
		os.Exit(1)
	}
	// both programs use the same folders, so only one of them may run. The lock file says where its page is
	os.MkdirAll(builderHome, 0o755)
	lock, err := os.OpenFile(filepath.Join(builderHome, "running.lock"), os.O_RDWR|os.O_CREATE, 0o600)
	if err != nil {
		fmt.Println("The folder cannot be used:", err)
		os.Exit(1)
	}
	if syscall.Flock(int(lock.Fd()), syscall.LOCK_EX|syscall.LOCK_NB) != nil {
		b, _ := io.ReadAll(lock)
		u := strings.TrimSpace(string(b))
		fmt.Println("It is open already:", u)
		if r, e := http.Post(strings.Replace(u, "/?", "/other?role="+role+"&", 1), "", nil); e == nil {
			r.Body.Close()
		}
		browse(u)
		return
	}
	l, err := net.Listen("tcp", "127.0.0.1:"+env("KH2_PORT", "0"))
	if err != nil {
		fmt.Println(err)
		os.Exit(1)
	}
	t := make([]byte, 16)
	rand.Read(t)
	app.token = hex.EncodeToString(t)
	url := fmt.Sprintf("http://%s/?t=%s", l.Addr(), app.token)
	lock.Truncate(0)
	lock.WriteAt([]byte(url), 0)
	app.s = State{Role: role, Version: version, Mac: runtime.GOOS == "darwin", Cards: []Card{}, Fields: map[string]string{"game": "", "english": "", "german": "", "output": filepath.Join(user, "KH2FM for the SD card")}}
	app.s.Status = "Choose your files, then press Start."
	if isUpdater {
		app.s.Status = ""
	} else {
		for k, v := range readSettings(settings) {
			app.s.Fields[k] = v
		}
	}
	look()
	go func() {
		for range time.Tick(1500 * time.Millisecond) {
			look()
			app.Lock()
			end := app.pages == 0 && !app.s.Running && time.Since(app.left) > 20*time.Second
			app.Unlock()
			if end && os.Getenv("KH2_NOBROWSER") == "" { // the page was closed and there is nothing to do
				lock.Truncate(0)
				os.Exit(0)
			}
		}
	}()
	app.left = time.Now().Add(2 * time.Minute) // a slow browser may take its time
	fmt.Printf("KH2FM %s %s\nThe window is a page in your browser. If it does not open by itself, open this address:\n  %s\n", role, version, url)
	go browse(url)
	fmt.Println(http.Serve(l, http.HandlerFunc(serve)))
}

func browse(u string) {
	if os.Getenv("KH2_NOBROWSER") == "" {
		openIt(u)
	}
}

func serve(w http.ResponseWriter, r *http.Request) {
	q := r.URL.Query()
	h := w.Header()
	h.Set("Cache-Control", "no-store")
	h.Set("Referrer-Policy", "no-referrer")
	h.Set("X-Frame-Options", "DENY")
	h.Set("X-Content-Type-Options", "nosniff")
	if q.Get("t") != app.token { // other pages in the same browser do not know it
		http.Error(w, "Please start the program again.", http.StatusForbidden)
		return
	}
	if r.URL.Path == "/" {
		h.Set("Content-Type", "text/html; charset=utf-8")
		io.WriteString(w, page)
		return
	}
	if r.URL.Path == "/events" {
		events(w, r)
		return
	}
	if r.Method != http.MethodPost {
		http.NotFound(w, r)
		return
	}
	var in struct {
		Fields map[string]string `json:"fields"`
		Path   string            `json:"path"`
		Key    string            `json:"key"`
		Yes    bool              `json:"yes"`
		ID     int               `json:"id"`
		Card   string            `json:"card"`
	}
	json.NewDecoder(io.LimitReader(r.Body, 1<<20)).Decode(&in)
	reply := func(v any) { h.Set("Content-Type", "application/json"); json.NewEncoder(w).Encode(v) }
	fail := func(e error) { reply(map[string]string{"error": e.Error()}) }
	switch r.URL.Path {
	case "/other":
		o := q.Get("role")
		if o != role && (o == "builder" || o == "updater") {
			app.change(func() { app.s.Other = o })
		}
	case "/list":
		reply(list(in.Path, in.Key))
	case "/fields":
		app.change(func() {
			if !app.s.Running && !isUpdater {
				for k := range app.s.Fields {
					if v, ok := in.Fields[k]; ok {
						app.s.Fields[k] = v
					}
				}
			}
		})
		look()
	case "/start":
		if isUpdater {
			c := card(in.Card)
			if c == nil {
				fail(errors.New("This card is not there any more."))
				return
			}
			work(func() error { return update(*c) })
			break
		}
		v, e := check(in.Fields)
		if e != nil {
			fail(e)
			return
		}
		app.change(func() { app.s.Fields = v })
		work(func() error { return build(v) })
	case "/copy":
		c := card(in.Card)
		if c == nil || isUpdater {
			fail(errors.New("This card is not there any more."))
			return
		}
		app.Lock()
		from := app.s.Fields["output"]
		app.Unlock()
		work(func() error { return copyResult(from, *c) })
	case "/stop":
		app.change(func() {
			if app.s.Running && !stopping() {
				close(app.halt)
				app.s.Stopping = true
			}
		})
	case "/answer":
		app.Lock()
		if app.answer != nil && in.ID == app.s.AskID {
			select {
			case app.answer <- in.Yes:
			default:
			}
		}
		app.Unlock()
	case "/open":
		app.Lock()
		p := map[string]string{"output": app.s.Fields["output"], "logs": filepath.Join(code, "logs"), "page": releasePage}[in.Key]
		app.Unlock()
		if in.Key == "logs" && !exists(p) {
			p = home
		}
		if p != "" {
			go openIt(p)
		}
	default:
		http.NotFound(w, r)
		return
	}
	if h.Get("Content-Type") == "" {
		reply(map[string]string{})
	}
}

// events: the state at every change, and the lines that came since
func events(w http.ResponseWriter, r *http.Request) {
	f, ok := w.(http.Flusher)
	if !ok {
		return
	}
	w.Header().Set("Content-Type", "text/event-stream")
	app.Lock()
	app.pages++
	app.Unlock()
	defer func() { app.Lock(); app.pages--; app.left = time.Now(); app.Unlock() }()
	at, run := 0, -1
	for {
		app.Lock()
		if at < app.logBase {
			at = app.logBase
		}
		b, _ := json.Marshal(map[string]any{"state": app.s, "clear": run != app.runs, "lines": append([]string{}, app.log[at-app.logBase:]...)})
		at, run = app.logBase+len(app.log), app.runs
		wake := app.wake
		app.Unlock()
		if _, e := fmt.Fprintf(w, "data: %s\n\n", b); e != nil {
			return
		}
		f.Flush()
		select {
		case <-wake:
			time.Sleep(50 * time.Millisecond) // many changes at once: one message
		case <-time.After(15 * time.Second):
		case <-r.Context().Done():
			return
		}
	}
}

// Entry is a line in the window that chooses files
type Entry struct {
	Name string `json:"name"`
	Path string `json:"path"`
	Dir  bool   `json:"dir"`
	Size int64  `json:"size"`
}

func list(p, key string) map[string]any {
	if p == "" {
		p = user
	}
	p = filepath.Clean(expand(p))
	for !isDir(p) && p != "/" && p != "." {
		p = filepath.Dir(p)
	}
	L, patches := []Entry{}, 0
	d, err := os.ReadDir(p)
	for _, e := range d {
		n := e.Name()
		f := filepath.Join(p, n)
		i, x := os.Stat(f) // also through links
		if x != nil || strings.HasPrefix(n, ".") {
			continue
		}
		low := strings.ToLower(n)
		if strings.HasSuffix(low, ".kh2patch") {
			patches++
		}
		if i.IsDir() || (key != "output" && (strings.HasSuffix(low, ".iso") || strings.HasSuffix(low, ".chd"))) {
			L = append(L, Entry{n, f, i.IsDir(), i.Size()})
		}
	}
	places := []Entry{{Name: "Home", Path: user}}
	for _, n := range []string{"Downloads", "Desktop", "Documents"} {
		if f := filepath.Join(user, n); exists(f) {
			places = append(places, Entry{Name: n, Path: f})
		}
	}
	for _, m := range drives() {
		places = append(places, Entry{Name: filepath.Base(m), Path: m})
	}
	o := map[string]any{"path": p, "up": filepath.Dir(p), "entries": L, "places": places, "patches": patches}
	if err != nil {
		o["error"] = "This folder cannot be read: " + err.Error()
	}
	return o
}
func expand(p string) string {
	p = strings.TrimSpace(p)
	if len(p) > 1 && (p[0] == '"' || p[0] == '\'') && p[len(p)-1] == p[0] {
		p = p[1 : len(p)-1]
	}
	p = strings.TrimPrefix(p, "file://")
	if p == "~" || strings.HasPrefix(p, "~/") {
		p = user + p[1:]
	}
	return p
}

// check: can this work? The files themselves are looked at by make_cia.py
func check(in map[string]string) (map[string]string, error) {
	v := map[string]string{}
	for _, k := range []string{"game", "english", "german", "output"} {
		v[k] = expand(in[k])
		if strings.ContainsAny(v[k], "\r\n") {
			return nil, errors.New("This name has a line break in it, please rename the file: " + v[k])
		}
		if v[k] != "" {
			if !filepath.IsAbs(v[k]) {
				return nil, errors.New("Please give the whole path, from the first / on: " + v[k])
			}
			v[k] = filepath.Clean(v[k])
		}
	}
	file := func(p string) bool { i, e := os.Stat(p); return e == nil && i.Mode().IsRegular() }
	if strings.HasSuffix(strings.ToLower(v["german"]), ".kh2patch") {
		v["german"] = filepath.Dir(v["german"])
	}
	switch {
	case v["game"] == "":
		return nil, errors.New("Please choose the game first: the .iso of the Japanese Final Mix.")
	case !file(v["game"]):
		return nil, errors.New("The game is not there: " + v["game"])
	case v["english"] != "" && !file(v["english"]):
		return nil, errors.New("The English copy is not there: " + v["english"])
	case v["german"] != "" && !exists(v["german"]):
		return nil, errors.New("The German copy or folder is not there: " + v["german"])
	case v["output"] == "":
		return nil, errors.New("Please choose a folder for the result.")
	case v["output"] == "/" || v["output"] == filepath.Clean(user) || exists(filepath.Join(v["output"], "Nintendo 3DS")):
		return nil, errors.New("Please choose a folder of its own for the result, not a whole drive or the SD card. The files get onto the card with the button \"Copy to SD card\" afterwards.")
	}
	if e := os.MkdirAll(v["output"], 0o755); e != nil {
		return nil, errors.New("The folder for the result cannot be used: " + e.Error())
	}
	return v, nil
}

func openIt(p string) {
	c := exec.Command("xdg-open", p)
	if runtime.GOOS == "darwin" {
		c = exec.Command("open", p)
	}
	c.Run()
}

// keepAwake: the computer must not fall asleep meanwhile. -> the function that ends it
func keepAwake() func() {
	c := exec.Command("systemd-inhibit", "--what=idle:sleep", "--who=KH2FM", "--why=Building", "sh", "-c", fmt.Sprintf("while kill -0 %d; do sleep 5; done", os.Getpid()))
	if runtime.GOOS == "darwin" {
		c = exec.Command("caffeinate", "-i", "-w", fmt.Sprint(os.Getpid()))
	}
	c.SysProcAttr = &syscall.SysProcAttr{Setpgid: true}
	if c.Start() != nil {
		return func() {}
	}
	return func() { syscall.Kill(-c.Process.Pid, syscall.SIGKILL); c.Wait() }
}
