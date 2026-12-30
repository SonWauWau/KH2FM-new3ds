/* The memory card in slot 1 is the folder build/gate4/card. Every call answers later: sceMcSync tells the result */
#include "os.h"
#include <memory>
#include <algorithm>
#include <sys/stat.h>
#include <dirent.h>
#include <unistd.h>
#include <fcntl.h>
static int cmd = 0, result = 0; static u64 when = 0; static bool fresh = true; static int next = 0;
#ifdef __3DS__
const char* card_folder = "sdmc:/kh2gate5/card"; static std::string root(void) { return card_folder; }
#else
static std::string root(void) { return std::string(getenv("CARD") ? getenv("CARD") : (std::string(getenv("HOME")) + "/kh2-3ds/build/gate4/card").c_str()); }
#endif
/* where the game stands on the card: "/" or "/NAME" */
static std::string here = "/";
static bool full(u32 a, std::string& s) { s = text(a); if (s.find("..") != s.npos) return false; if (s.empty() || s[0] != '/') s = here + (here.back() == '/' ? "" : "/") + s; while (s.size() > 1 && s.back() == '/') s.pop_back(); return true; }
static bool path(u32 a, std::string& o) { std::string s; if (!full(a, s)) return false; o = root() + s; return true; }
/* Writing safely and fast. A file is kept in memory while the game has it open; what it wrote goes to the card when it closes it, and only if something changed.
   The new contents go into the spare file NAME.spr, which has the right size already (it is the save from the time before): so no room has to be looked for on the card, which takes seconds on a large one. A complete spare becomes NAME.ok, the old file the next spare, and NAME.ok becomes NAME.
   So an old save is there until the new one is complete. The first time there is no old file: NAME.new instead of the spare. mend(): after a cut-off, finish what was complete and drop what was not */
struct File { std::vector<u8> b; size_t at; std::string to; bool changed; }; static std::map<int, File> fd;
static bool ends(const std::string& s, const char* e) { const size_t n = strlen(e); return s.size() > n && !s.compare(s.size() - n, n, e); }
static bool is(const std::string& p) { struct stat st; return !stat(p.c_str(), &st); }
static bool finish(const std::string& to) { if (is(to)) { remove((to + ".spr").c_str()); if (rename(to.c_str(), (to + ".spr").c_str())) return false; } return !rename((to + ".ok").c_str(), to.c_str()); }
static void mend(const std::string& d, int deep)
{
    std::vector<std::string> v; if (DIR* D = opendir(d.c_str())) { while (dirent* e = readdir(D)) if (e->d_name[0] != '.') v.push_back(d + "/" + e->d_name); closedir(D); }
    for (auto& s : v) { struct stat st; if (stat(s.c_str(), &st)) continue; if (S_ISDIR(st.st_mode)) { if (deep < 1) mend(s, deep + 1); } else if (ends(s, ".ok")) { note("card: %s finished now", s.c_str()); if (!finish(s.substr(0, s.size() - 3))) note("card: %s cannot be renamed", s.c_str()); } else if (ends(s, ".new")) { note("card: %s was cut off, dropped", s.c_str()); remove(s.c_str()); } }
}
static bool get(const std::string& p, std::vector<u8>& b) { FILE* f = fopen(p.c_str(), "rb"); if (!f) return false; fseek(f, 0, SEEK_END); const long n = ftell(f); rewind(f); b.resize(n > 0 ? n : 0); const bool ok = n >= 0 && fread(b.data(), 1, b.size(), f) == b.size(); fclose(f); return ok; }
static int put(const std::string& to, const std::vector<u8>& b)      /* 0 or an error of the card */
{
    const bool old = is(to); const std::string n = to + (old ? ".spr" : ".new"); struct stat st; const bool fits = old && !stat(n.c_str(), &st) && (size_t)st.st_size == b.size();
    const int f = open(n.c_str(), fits ? O_RDWR : O_RDWR | O_CREAT | O_TRUNC, 0666); if (f < 0) return -5; size_t k = 0; while (k < b.size()) { const ssize_t w = write(f, b.data() + k, b.size() - k); if (w <= 0) break; k += w; }
    if (close(f) || k != b.size()) { if (!old) remove(n.c_str()); return -5; } if (rename(n.c_str(), (to + ".ok").c_str())) return -5; return finish(to) ? 0 : -5;
}
/* The work at the card is done beside the game (on the 3DS by a thread of its own): sceMcSync says "not yet" until it is over. f: the work, touches only the card and its own data; then: what the game sees of it, on the game's side */
static std::function<int()> job; static std::function<void(int&)> then; static bool pending = false; static int got = 0;
#ifdef __3DS__
#include <3ds.h>
bool card_beside = false; float card_took = 0, card_longest = 0; static LightEvent c_go, c_done; static bool c_there = false; static Thread c_th = NULL; static volatile bool c_leave = false; long card_wrote = -1000000;      /* the picture in which the game wrote last */
/* the library has one place for the names of files, for all threads: who opens a file while the game runs, does it behind this door */
static struct Door { LightLock l; Door() { LightLock_Init(&l); } } door; void card_door(bool in) { if (in) LightLock_Lock(&door.l); else LightLock_Unlock(&door.l); }
static void c_thread(void*) { for (;;) { LightEvent_Wait(&c_go); if (c_leave) return; const u64 t = svcGetSystemTick(); card_door(true); got = job(); card_door(false); const float m = (svcGetSystemTick() - t) / CPU_TICKS_PER_MSEC; card_took += m; card_longest = std::max(card_longest, m); LightEvent_Signal(&c_done); } }
static bool beside(void) { static bool tried = false; if (card_beside && !tried) { tried = true; LightEvent_Init(&c_go, RESET_ONESHOT); LightEvent_Init(&c_done, RESET_STICKY); LightEvent_Signal(&c_done); c_there = (c_th = threadCreate(c_thread, NULL, 32 << 10, 0x2D, 0, false)) != NULL; } return c_there; }
void card_rest(void) { if (c_there) LightEvent_Wait(&c_done); }      /* before the app ends */
bool card_stop(void) { if (!c_there) return true; if (LightEvent_WaitTimeout(&c_done, 60000000000ll)) return false; c_leave = true; LightEvent_Signal(&c_go); if (R_FAILED(threadJoin(c_th, 2000000000ull))) return false; threadFree(c_th); c_there = false; return true; }      /* what is being written is finished first */
bool card_works(void) { return c_there && !LightEvent_TryWait(&c_done); }      /* the card is being read or written right now */
static bool over(void) { return LightEvent_TryWait(&c_done); } static void start(void) { LightEvent_Clear(&c_done); LightEvent_Signal(&c_go); }
#else
static bool beside(void) { return false; } static void card_rest(void) {} static bool over(void) { return true; } static void start(void) {}
#endif
#ifdef __3DS__
static void card_mark(void) { card_wrote = frames; }
#else
static void card_mark(void) {}
#endif
static void settle(void) { if (!pending) return; card_rest(); pending = false; result = got; then(result); }
static void work(int c, std::function<int()> f, std::function<void(int&)> t) { cmd = c; when = now + 600000; job = std::move(f); then = std::move(t); if (beside()) pending = true, start(); else { result = job(); then(result); } ret(0); }
static void go(int c, int r) { cmd = c; result = r; when = now + 600000; ret(0); }
static bool match(const char* p, const char* s) { if (*p == '*') { for (;; s++) { if (match(p + 1, s)) return true; if (!*s) return false; } } if (*p == '?') return *s && match(p + 1, s + 1); return *p == *s && (!*p || match(p + 1, s + 1)); }
bool card_call(const std::string& n)
{
    if (n == "sceMcInit") { mkdir(root().c_str(), 0777); mend(root(), 0); here = "/"; note("memory card: %s", root().c_str()); ret(0); return true; }
    if (n == "sceMcGetSlotMax") { ret(1); return true; } if (n == "sceMcEnd" || n == "sceMcChangeThreadPriority") { ret(0); return true; }
    if (n == "sceMcSync") { if (!cmd) { ret(-1); return true; } if (now < when || (pending && !over())) { if (A0 & 1) { ret(0); return true; } wait_until([] { return now >= when; }); } settle(); if (A1) M32(A1) = cmd; if (A2) M32(A2) = result; cmd = 0; ret(1); return true; }
    if (n.compare(0, 5, "sceMc")) return false;
    settle(); const u32 a0 = A0, a1 = A1, a2 = A2, a3 = A3, a4 = A4, a5 = A5; std::string p; const bool there = a0 == 0; at(now + 600000, [] {});
    if (verbose > 1) note("%s(%x %x %x %x)", n.c_str(), a0, a1, a2, a3);
    if (n == "sceMcGetInfo") { if (a2) M32(a2) = there ? 2 : 0; if (a3) M32(a3) = there ? 7000 : 0; if (a4) M32(a4) = there; go(1, there ? (fresh ? -1 : 0) : -10); if (there) fresh = false; }
    else if (n == "sceMcOpen")
    {
        if (!there || !path(a2, p)) return go(2, -10), true; const bool wr = a3 & 2, make = a3 & 0x200; auto o = std::make_shared<File>(); o->at = 0; o->changed = false; if (wr) o->to = p;
        work(2, [=] { struct stat st; if (stat(p.c_str(), &st)) return !make ? -4 : put(p, o->b); if (S_ISDIR(st.st_mode)) return -2; return get(p, o->b) ? 0 : -5; }, [=](int& r) { note("card: open %s for %s: %s", p.c_str() + root().size(), wr ? "writing" : "reading", !r ? "yes" : r == -2 ? "is a folder" : r == -5 ? "FAILED" : "not there"); if (r) { r = r == -5 ? -5 : -4; return; } fd[next] = std::move(*o); r = next++; });
    }
    else if (n == "sceMcClose")
    {
        auto f = fd.find(a0); if (f == fd.end()) return go(3, -4), true; if (!f->second.changed) { fd.erase(f); return go(3, 0), true; } card_mark(); auto o = std::make_shared<File>(std::move(f->second)); fd.erase(f);
        work(3, [=] { std::vector<u8> was; return get(o->to, was) && was == o->b ? 0 : put(o->to, o->b); }, [=](int& r) { if (r) note("card: %s NOT WRITTEN", o->to.c_str()); });
    }
    else if (n == "sceMcSeek") { auto f = fd.find(a0); if (f == fd.end()) go(4, -4); else { File& x = f->second; const int64_t t = (int64_t)(s32)a1 + (a2 == 1 ? (int64_t)x.at : a2 == 2 ? (int64_t)x.b.size() : 0); if (t >= 0) x.at = (size_t)t; go(4, (int)x.at); } }
    else if (n == "sceMcRead") { auto f = fd.find(a0); if (f == fd.end()) go(5, -4); else { File& x = f->second; const u32 k = x.at < x.b.size() ? (u32)std::min<size_t>(a2, x.b.size() - x.at) : 0; memcpy(RAM + (a1 & 0x1FFFFFF), x.b.data() + x.at, k); x.at += k; go(5, k); } }
    else if (n == "sceMcWrite") { auto f = fd.find(a0); if (f == fd.end() || f->second.to.empty() || f->second.at + a2 > 0x800000) go(6, -4); else { card_mark(); File& x = f->second; if (x.at + a2 > x.b.size()) x.b.resize(x.at + a2); memcpy(x.b.data() + x.at, RAM + (a1 & 0x1FFFFFF), a2); x.at += a2; x.changed = true; go(6, a2); } }
    else if (n == "sceMcFlush") go(10, 0);
    else if (n == "sceMcMkdir") { if (!there || !path(a2, p)) return go(11, -10), true; work(11, [=] { return mkdir(p.c_str(), 0777) ? -4 : 0; }, [](int&) {}); }
    else if (n == "sceMcChdir")
    {
        if (a3) { u32 k = 0; for (char c : here) M8(a3 + k++) = c; M8(a3 + k) = 0; } std::string s; if (!there || !full(a2, s)) return go(12, -10), true;
        work(12, [=] { struct stat st; return !stat((root() + s).c_str(), &st) && S_ISDIR(st.st_mode) ? 0 : -4; }, [=](int& r) { note("card: go to %s: %s", s.c_str(), !r ? "yes" : "not there"); if (!r) here = s; });
    }
    else if (n == "sceMcGetDir")
    {
        if (!there || !path(a2, p)) return go(13, -10), true; const size_t sl = p.rfind('/'); const std::string d = p.substr(0, sl), pat = p.substr(sl + 1); note("card: list %s", text(a2).c_str()); auto o = std::make_shared<std::vector<u8>>();
        work(13, [=] {      /* as on the PS2: . and .. first (the 3DS does not name them), then the names in order. The game counts on it: it passes over the first two without clearing their places */
            struct stat st; std::vector<std::string> v; DIR* D = opendir(d.c_str()); if (!D) return -4; while (dirent* e = readdir(D)) { const std::string x = e->d_name; if (x != "." && x != ".." && x.size() < 32 && !ends(x, ".new") && !ends(x, ".ok") && !ends(x, ".spr")) v.push_back(x); } closedir(D); std::sort(v.begin(), v.end()); if (d.size() > root().size()) v.insert(v.begin(), {".", ".."});
            int k = 0; for (auto& x : v) if (k < (int)a4 && match(pat.c_str(), x.c_str())) { const bool dot = x[0] == '.' && (x.size() == 1 || x == ".."); if (!dot && stat((d + "/" + x).c_str(), &st)) continue; const bool dir = dot || S_ISDIR(st.st_mode); o->resize(64 * ++k); u8* t = o->data() + 64 * (k - 1); const u32 z = dir ? 0 : st.st_size; const u16 m = dir ? 0x8427 : 0x8497; memcpy(t + 16, &z, 4); memcpy(t + 20, &m, 2); strcpy((char*)t + 32, x.c_str()); } return k; },
            [=](int&) { for (size_t i = 0; i < o->size(); i += 64) memcpy(RAM + ((a5 + i) & 0x1FFFFFF), o->data() + i, 64); });
    }
    else if (n == "sceMcSetFileInfo") go(14, 0); else if (n == "sceMcDelete") { note("card: delete %s", text(a2).c_str()); if (!there || !path(a2, p)) return go(15, -10), true; work(15, [=] { remove((p + ".spr").c_str()); return remove(p.c_str()) ? -4 : 0; }, [](int&) {}); }
    else if (n == "sceMcFormat") go(16, 0); else if (n == "sceMcUnformat") go(17, 0); else if (n == "sceMcGetEntSpace") go(18, 100);
    else if (n == "sceMcRename") { std::string q; if (!there || !path(a2, p) || !path(a3, q)) return go(19, -10), true; work(19, [=] { remove((p + ".spr").c_str()); return rename(p.c_str(), q.c_str()) ? -4 : 0; }, [](int&) {}); } else return false;
    return true;
}
