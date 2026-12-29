/* Runs the owner's disc image in the emulator Play! without a window, as a second opinion for Gate 4. Same variables as gate4/run.sh:
 * KEYS=file ("picture buttons lx ly length" per line), PEEK="341708+70:3" (prints words that changed), DUMP="2000 9000" (the 32 MB, to $PLAYDATA/ram_PICTURE).
 * SAVE=picture writes a save state to $PLAYDATA/state_PICTURE; LOAD=picture goes on from it.
 * usage: kh2play DISC.iso PICTURES [-v]. The image is only read. Settings and memory cards of the emulator: $PLAYDATA */
#include "PS2VM.h"
#include "PS2VM_Preferences.h"
#include "AppConfig.h"
#include "gs/GSH_Null.h"
#include <atomic>
#include <set>
#include <cstring>
#include <cstdio>
#include <cstdlib>
typedef uint32_t u32; typedef uint8_t u8; typedef uint64_t u64;
#include "../../gate6/softgs.h"
static CGSH_Soft* soft; static long show0 = 0, show1 = 0;      /* SHOW="from to": draws these pictures (softgs.h) and writes the finished one (frame buffer 0) of each to $PLAYDATA/show_PICTURE.ppm. GSLOG=file: everything the chip gets */
fs::path CAppConfig::GetBasePath() const { return fs::path(getenv("PLAYDATA")); }
static long frames = 0, last = 0; static std::atomic<bool> over{false}; static bool verbose;
struct Step { long frame; u32 buttons; int lx, ly, len; }; static std::vector<Step> script;
struct Pad : CPadHandler
{
    void Update(u8* ram) override
    {
        static const u32 bit[] = {0, 0, 0, 0, 0x10, 0x40, 0x80, 0x20, 1, 8, 0x8000, 0x1000, 0x2000, 0x4000, 0x400, 0x100, 2, 0x800, 0x200, 4};      /* in the order of CControllerInfo::BUTTON */
        u32 b = 0; int lx = 128, ly = 128; for (auto& s : script) if (frames >= s.frame && frames < s.frame + s.len) { b = s.buttons; lx = s.lx; ly = s.ly; }
        for (auto& i : m_interfaces) for (int k = 0; k < PS2::CControllerInfo::MAX_BUTTONS; k++)
        {
            const auto n = (PS2::CControllerInfo::BUTTON)k; if (PS2::CControllerInfo::IsAxis(n)) i->SetAxisState(0, n, k == 0 ? lx : k == 1 ? ly : 128, ram); else i->SetButtonState(0, n, b & bit[k], ram);
        }
    }
};
static u32 word(const u8* ram, u32 a) { u32 v; memcpy(&v, ram + (a & 0x1FFFFFC), 4); return v; }
static void peek(const u8* ram)
{
    struct W { u32 a; int off, n; }; static std::vector<W> w; static std::vector<std::vector<u32>> old; static bool first = true;
    if (first) { first = false; if (const char* e = getenv("PEEK")) { unsigned a, o; int n, l; for (;;) { if (sscanf(e, " %x+%x:%d%n", &a, &o, &n, &l) == 3) w.push_back({a, (int)o, n}); else if (sscanf(e, " %x:%d%n", &a, &n, &l) == 2) w.push_back({a, -1, n}); else break; e += l; } } old.resize(w.size()); }
    for (size_t i = 0; i < w.size(); i++) { u32 a = w[i].a; if (w[i].off >= 0) { a = word(ram, a); a = a ? a + w[i].off : 0; } std::vector<u32> v; if (a) for (int k = 0; k < w[i].n; k++) v.push_back(word(ram, a + 4 * k)); if (v != old[i]) { old[i] = v; printf("picture %ld, %x:", frames, w[i].a); for (u32 x : v) printf(" %08x", x); puts(""); } }
}
static void dump(const u8* ram)
{
    static std::set<long> at; static bool first = true; if (first) { first = false; if (const char* e = getenv("DUMP")) { long v; int l; while (sscanf(e, " %ld%n", &v, &l) == 1) { at.insert(v); e += l; } } }
    if (at.count(frames)) { const std::string n = std::string(getenv("PLAYDATA")) + "/ram_" + std::to_string(frames); if (FILE* f = fopen(n.c_str(), "wb")) { fwrite(ram, 1, 0x2000000, f); fclose(f); printf("picture %ld: memory written\n", frames); } }
}
int main(int c, char** v)
{
    if (c < 3 || !getenv("PLAYDATA")) { fprintf(stderr, "PLAYDATA=folder kh2play DISC.iso PICTURES [-v]\n"); return 2; }
    setvbuf(stdout, 0, _IOLBF, 0); last = atol(v[2]); verbose = c > 3;
    if (const char* s = getenv("KEYS")) if (FILE* f = fopen(s, "r")) { char l[200]; while (fgets(l, sizeof(l), f)) { Step t; unsigned x; if (sscanf(l, "%ld %x %d %d %d", &t.frame, &x, &t.lx, &t.ly, &t.len) == 5) { t.buttons = x; script.push_back(t); } } fclose(f); }
    const long save = getenv("SAVE") ? atol(getenv("SAVE")) : 0, load = getenv("LOAD") ? atol(getenv("LOAD")) : 0; auto state = [](long n) { return fs::path(getenv("PLAYDATA")) / ("state_" + std::to_string(n)); };
    CPS2VM vm; auto& cfg = CAppConfig::GetInstance(); vm.Initialize(); cfg.SetPreferencePath(PREF_PS2_CDROM0_PATH, fs::path(v[1])); cfg.SetPreferenceBoolean(PREF_PS2_LIMIT_FRAMERATE, false); vm.ReloadFrameRateLimit();
    if (const char* e = getenv("SHOW")) sscanf(e, "%ld %ld", &show0, &show1); if (show1) vm.CreateGSHandler([] { soft = new CGSH_Soft; soft->on = false; return soft; }); else vm.CreateGSHandler(CGSH_Null::GetFactoryFunction()); vm.CreatePadHandler([] { return new Pad; });
    auto conn = vm.OnNewFrame.Connect([&] { if (over) return; frames++; const u8* ram = vm.m_ee->m_ram;
        if (soft) { if (frames >= show0 - 4 && frames <= show1 + 1) soft->Finish(true); if (soft->on && frames >= show0) { std::vector<u8> o; soft->copy_out(0x01080000, 512, 448, o); char n[300]; snprintf(n, sizeof(n), "%s/show_%ld.ppm", getenv("PLAYDATA"), frames); if (FILE* f = fopen(n, "wb")) { fprintf(f, "P6\n512 448\n255\n"); fwrite(o.data(), 1, o.size(), f); fclose(f); } } if (soft->on && verbose) for (auto& [fr, k] : soft->used) printf("picture %ld: frame buffer %x width %d format %x: %llu primitives, %llu pixels\n", frames, fr & 0x1FF, (fr >> 16 & 63) * 64, fr >> 24 & 63, (unsigned long long)k.draws, (unsigned long long)k.pixels); soft->used.clear(); soft->on = frames >= show0 - 4 && frames < show1; if (getenv("TRACE")) { soft->trace_end(); if (frames >= atol(getenv("TRACE"))) { soft->trace = true; printf("--- after picture %ld\n", frames); } } if (const char* l = getenv("GSLOG")) { if (!soft->log && frames == show0) soft->log = fopen(l, "wb"); if (soft->log && frames > show0) { const u32 k = frames; fputc(0xFE, soft->log); fwrite(&k, 4, 1, soft->log); } if (soft->log && frames >= show1) { fclose(soft->log); soft->log = nullptr; } } }
        peek(ram); dump(ram); if (verbose && frames % 1000 == 0) printf("picture %ld\n", frames); if (save && frames == save) vm.SaveState(state(save)); if (frames >= last) over = true; });      /* saved by the emulator's own thread before the next picture */
    vm.Pause(); vm.Reset(); try { vm.m_ee->m_os->BootFromCDROM(); } catch (const std::exception& e) { printf("STOP: %s\n", e.what()); fflush(stdout); _Exit(1); }
    printf("started: %s\n", vm.m_ee->m_os->GetExecutableName()); if (load) { if (!vm.LoadState(state(load)).get()) { puts("STOP: cannot load"); fflush(stdout); _Exit(1); } frames = load; } vm.Resume();
    while (!over) std::this_thread::sleep_for(std::chrono::milliseconds(20));
    printf("%ld pictures, end of this run\n", frames); fflush(stdout); _Exit(0);
}
