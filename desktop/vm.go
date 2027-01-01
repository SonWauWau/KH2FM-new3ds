// The small Linux a Mac needs for building, as Windows uses WSL: Lima (https://lima-vm.io), which uses the virtual machine that is part of macOS. Nothing is installed in the system, all of it lies in KH2FM-Builder/lima. It only runs while something is built.
// The compilers are programs for a normal PC. So inside it there is a plain Ubuntu for PCs in a folder (guest.sh), and on a Mac with an Apple chip Apple's Rosetta runs it
package main

import (
	"archive/tar"
	"bytes"
	"compress/gzip"
	"crypto/sha256"
	_ "embed"
	"encoding/hex"
	"encoding/json"
	"fmt"
	"io"
	"os"
	"os/exec"
	"path/filepath"
	"regexp"
	"runtime"
	"sort"
	"strings"
)

//go:embed guest.sh
var guest []byte

const limaVersion = "2.3.2"

var limaSums = map[string]string{
	"Darwin-arm64":  "40fcf4757d218735382c25ac69b82eb6cff87e85f55eb476352372080d92cf51",
	"Darwin-x86_64": "ee8fdd7001c04ae27056b212cef451a5453fa9533858a2d74773dc8a179f9f6f",
	"Linux-x86_64":  "3abeb717581deae347d8ef0ae3e27483ece12b21416000774f6865008dafe399", // for tests
}

const vmName = "kh2"

type VM struct {
	ctl    string
	places []place
}

// place: a folder of this computer inside the small Linux. It lies at /mnt/kh2-N first, guest.sh brings it to the same path as here
type place struct {
	path  string
	write bool
}

func (m *VM) cmd(a ...string) *exec.Cmd {
	c := exec.Command(m.ctl, a...)
	c.Dir = "/"
	c.Env = append(os.Environ(), "LIMA_HOME="+filepath.Join(builderHome, "lima"), "LIMA_WORKDIR=")
	return c
}

var limaLine = regexp.MustCompile(`^time="[^"]*" level=(\w+) msg="((?:[^"\\]|\\.)*)"(.*)`)

// run: only what Lima says itself, without the times. All folders may overlap, and nobody here needs a shell
func (m *VM) run(a ...string) error {
	return lines(m.cmd(a...), func(l string) {
		if x := limaLine.FindStringSubmatch(l); x != nil {
			for _, no := range []string{"overlaps with", "orwarding ", "limactl", "Terminal is not available", "Specifying args"} {
				if strings.Contains(x[2], no) && x[1] != "fatal" && x[1] != "error" {
					return
				}
			}
			l = "   " + strings.ReplaceAll(strings.TrimPrefix(x[2], "[hostagent] "), `\"`, `"`)
			if x[1] == "fatal" || x[1] == "error" {
				l += x[3]
			}
		}
		say(l)
	})
}

// places: only what is needed. Discs can be read only
func placesFor(v map[string]string) []place {
	w := map[string]bool{code: true, v["output"]: true}
	for _, k := range []string{"game", "english", "german"} {
		p := v[k]
		if p == "" {
			continue
		}
		if !isDir(p) {
			p = filepath.Dir(p)
		}
		w[p] = w[p] // stays writable if it is
	}
	var L []place
	for p, x := range w {
		L = append(L, place{p, x})
	}
	sort.Slice(L, func(i, j int) bool { return L[i].path < L[j].path }) // the outer folder before the inner one
	return L
}

func startVM(v map[string]string) (*VM, error) {
	key := map[string]string{"darwin": "Darwin", "linux": "Linux"}[runtime.GOOS] + "-x86_64"
	apple := appleChip()
	if apple {
		key = "Darwin-arm64"
	}
	if runtime.GOOS == "darwin" {
		if e := macReady(apple); e != nil {
			return nil, e
		}
	}
	if e := os.WriteFile(filepath.Join(code, "guest.sh"), guest, 0o755); e != nil {
		return nil, e
	}
	lima := filepath.Join(builderHome, "lima-"+limaVersion)
	m := &VM{ctl: filepath.Join(lima, "bin", "limactl"), places: placesFor(v)}
	inst := filepath.Join(builderHome, "lima", vmName)
	if !exists(filepath.Join(lima, "ready.txt")) || !exists(filepath.Join(inst, "lima.yaml")) {
		if free, e := room(builderHome); e == nil && free < 35<<30 {
			return nil, Stop(fmt.Sprintf("Not enough room: 35 GB are needed on the disk of this Mac, %d GB are free.", free>>30))
		}
	}
	if !exists(filepath.Join(lima, "ready.txt")) {
		status("Downloading the small Linux for building ...")
		u := fmt.Sprintf("https://github.com/lima-vm/lima/releases/download/v%s/lima-%s-%s.tar.gz", limaVersion, limaVersion, key)
		b, e := fetch(u, 256<<20)
		if e != nil {
			say(e.Error())
			return nil, Stop("The download did not work. Is the internet working? Then press the button again.")
		}
		if h := sha256.Sum256(b); hex.EncodeToString(h[:]) != limaSums[key] {
			return nil, Stop("The download is damaged. Press the button to try again.")
		}
		os.RemoveAll(lima)
		if e := untar(b, lima); e != nil {
			return nil, e
		}
		if e := os.WriteFile(filepath.Join(lima, "ready.txt"), nil, 0o644); e != nil {
			return nil, e
		}
	}
	if e := halted(); e != nil {
		return nil, e
	}
	type mount struct {
		Location   string `json:"location"`
		MountPoint string `json:"mountPoint"`
		Writable   bool   `json:"writable"`
	}
	M := []mount{}
	for i, p := range m.places {
		M = append(M, mount{p.path, fmt.Sprintf("/mnt/kh2-%d", i), p.write})
	}
	mounts, _ := json.Marshal(M)
	if !exists(filepath.Join(inst, "lima.yaml")) {
		mem := min(memory()*6/10, 24<<30)
		vm := map[string]any{"vmType": "vz", "mountType": "virtiofs", "vmOpts": map[string]any{"vz": map[string]any{"rosetta": map[string]any{"enabled": apple, "binfmt": apple}}}}
		if runtime.GOOS == "linux" {
			vm = map[string]any{"vmType": "qemu", "mountType": "9p"}
		}
		vm["base"] = "template:_images/ubuntu-24.04"
		vm["cpus"] = runtime.NumCPU()
		vm["memory"] = fmt.Sprintf("%dMiB", mem>>20)
		vm["disk"] = "60GiB" // it only takes what is really used
		vm["containerd"] = map[string]any{"system": false, "user": false}
		vm["portForwards"] = []any{map[string]any{"guestIP": "0.0.0.0", "proto": "any", "ignore": true}} // nothing in there is for the outside
		vm["ssh"] = map[string]any{"loadDotSSHPubKeys": false}
		vm["mounts"] = M
		y, _ := json.MarshalIndent(vm, "", " ") // JSON is YAML, too
		f := filepath.Join(builderHome, "vm.yaml")
		if e := os.WriteFile(f, y, 0o644); e != nil {
			return nil, e
		}
		status("Preparing the small Linux for building (only once, a few minutes) ...")
		if e := m.run("--tty=false", "create", "--name="+vmName, f); e != nil {
			m.run("--tty=false", "delete", "--force", vmName)
			return nil, m.failed(e)
		}
	} else {
		status("Starting the small Linux for building ...")
		if b, _ := m.cmd("list", "--format={{.Status}}", vmName).Output(); strings.TrimSpace(string(b)) != "Stopped" { // left by a program that was cut off
			m.stop()
		}
		if e := m.run("--tty=false", "edit", vmName, "--set", ".mounts = "+string(mounts)); e != nil {
			return nil, m.failed(e)
		}
	}
	if e := m.run("--tty=false", "start", "--timeout=30m", vmName); e != nil {
		return m, m.failed(e)
	}
	return m, nil
}
func (m *VM) failed(e error) error {
	if h := halted(); h != nil {
		return h
	}
	say(e.Error())
	return Stop("The small Linux for building did not start. Press the button to try again. If it stays like this, restart the computer, or delete the folder KH2FM-Builder/lima in your home folder: then it is made anew.")
}
func (m *VM) stop() {
	say("> Closing the small Linux ...")
	if m.cmd("stop", vmName).Run() != nil {
		m.cmd("stop", "--force", vmName).Run()
	}
}

// inside: a command as root in the small Linux, in the folder with the Ubuntu for PCs
func (m *VM) inside(a ...string) *exec.Cmd {
	x := []string{"--tty=false", "shell", "--workdir=/", vmName, "sudo", "env", "KH2_ONLY=" + os.Getenv("KH2_ONLY"), "bash"}
	for i, p := range m.places {
		if p.path == code {
			x = append(x, fmt.Sprintf("/mnt/kh2-%d/guest.sh", i))
		}
	}
	for _, p := range m.places {
		x = append(x, p.path)
	}
	return m.cmd(append(append(x, "--"), a...)...)
}
func (m *VM) finishedBefore() bool {
	return m.cmd("--tty=false", "shell", "--workdir=/", vmName, "sudo", "test", "-e", "/kh2root/root/kh2fm-build/done/models").Run() == nil
}
func (m *VM) command(v map[string]string) *exec.Cmd {
	return m.inside("bash", filepath.Join(code, "make_cia.sh"))
}

// macReady: macOS new enough, and Rosetta there
func macReady(apple bool) error {
	b, _ := exec.Command("/usr/bin/sw_vers", "-productVersion").Output()
	n := 0
	fmt.Sscanf(string(b), "%d", &n)
	if n < 13 {
		return Stop("This macOS is too old (" + strings.TrimSpace(string(b)) + "). Version 13 (Ventura) or newer is needed.")
	}
	if !apple || exec.Command("/usr/bin/arch", "-x86_64", "/usr/bin/true").Run() == nil {
		return nil
	}
	if !ask("This Mac has an Apple chip. Apple's Rosetta is needed, so that it can run the compilers, and it is not installed yet.\n\nInstall it now? With Yes you accept Apple's licence for it (https://www.apple.com/legal/sla/).") {
		return Stop("Rosetta is needed. Press the button when you want to install it.")
	}
	status("Installing Apple's Rosetta ...")
	if e := lines(exec.Command("/usr/sbin/softwareupdate", "--install-rosetta", "--agree-to-license"), say); e != nil {
		say(e.Error())
		return Stop("Rosetta could not be installed. Open the app Terminal, enter this line, then press the button again:\nsoftwareupdate --install-rosetta")
	}
	return nil
}

func untar(b []byte, to string) error {
	g, e := gzip.NewReader(bytes.NewReader(b))
	if e != nil {
		return e
	}
	for t := tar.NewReader(g); ; {
		h, e := t.Next()
		if e == io.EOF {
			return nil
		}
		if e != nil {
			return e
		}
		if !filepath.IsLocal(h.Name) {
			return fmt.Errorf("strange name: %s", h.Name)
		}
		o := filepath.Join(to, h.Name)
		switch h.Typeflag {
		case tar.TypeDir:
			e = os.MkdirAll(o, 0o755)
		case tar.TypeSymlink:
			os.MkdirAll(filepath.Dir(o), 0o755)
			e = os.Symlink(h.Linkname, o)
		case tar.TypeReg:
			os.MkdirAll(filepath.Dir(o), 0o755)
			var f *os.File
			if f, e = os.OpenFile(o, os.O_CREATE|os.O_WRONLY|os.O_TRUNC, os.FileMode(h.Mode&0o755)); e == nil {
				_, e = io.Copy(f, t)
				f.Close()
			}
		}
		if e != nil {
			return e
		}
	}
}
