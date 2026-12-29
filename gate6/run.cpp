/* Draws recorded lists (gate4/kh2pc with GFX=...) as a PS2 would: the emulator's DMA, vector unit and GIF, then softgs.h. usage: kh2gfx gfx.bin OUTFOLDER
 * After every picture: every frame buffer that was drawn into, as OUT/PICTURE_ADDRESS.ppm */
#include "PS2VM.h"
#include "PS2VM_Preferences.h"
#include "AppConfig.h"
#include "ee/Vif.h"
#include <map>
#include <vector>
typedef uint32_t u32; typedef uint8_t u8; typedef uint64_t u64;
#include "softgs.h"
fs::path CAppConfig::GetBasePath() const { return fs::path(getenv("HOME")) / "kh2-3ds/build/gfx/data"; }
struct Kept { u32 n, w, h; std::vector<u8> d; }; static std::map<u32, Kept> kept;      /* pictures the game has read back into its memory */
static std::string out;
static void save(CGSH_Soft* gs, long pic)
{
    for (auto& [f, n] : gs->used) { const int w = (f >> 16 & 63) * 64, h = 512; std::vector<u8> o; gs->copy_out(f, w, h, o); char fn[300]; snprintf(fn, sizeof(fn), "%s/%ld_%x.ppm", out.c_str(), pic, f & 0x1FF); if (FILE* p = fopen(fn, "wb")) { fprintf(p, "P6\n%d %d\n255\n", w, h); fwrite(o.data(), 1, o.size(), p); fclose(p); } printf("picture %ld: frame buffer %x width %d format %x: %llu primitives, %llu pixels\n", pic, f & 0x1FF, w, f >> 24 & 63, (unsigned long long)n.draws, (unsigned long long)n.pixels); }
    gs->used.clear();
}
int main(int c, char** v)
{
    if (c < 3) return 2; out = v[2]; setvbuf(stdout, 0, _IOLBF, 0); FILE* f = fopen(v[1], "rb"); if (!f) return 2; CPS2VM vm; vm.Initialize(); static CGSH_Soft* gs; vm.CreateGSHandler([] { return gs = new CGSH_Soft; }); vm.Pause(); vm.Reset(); auto& ee = *vm.m_ee; auto& dma = ee.m_dmac; dma.SetRegister(CDMAC::D_CTRL, 1);
    if (const char* l = getenv("GSLOG")) gs->log = fopen(l, "wb");
    u32 h[8]; long pic = -1; const u32 AT = 0x100000; while (fread(h, 4, 8, f) == 8) {
        if (getenv("TRACE")) gs->trace = (long)h[1] >= atol(getenv("TRACE"));
        if (h[0] != 0x31584647) { puts("not a recording"); return 1; } if (pic >= 0 && pic != (long)h[1]) { gs->Finish(true); save(gs, pic); } pic = h[1]; u32 o = AT, n = 0; u8* ram = ee.m_ram; const bool chain = (h[3] >> 2 & 3) == 1; int k = 0;
        for (;;) { u32 p[6]; if (fread(p, 4, 6, f) != 6) return 1; if (p[5] == ~0u) break; if (o + 16 * (p[5] + 2) > PS2::EE_RAM_SIZE) { puts("too long"); return 1; } u32 t[4] = {(p[1] | p[2] | p[3] | p[4] ? p[5] : p[5]) | 1u << 28, 0, p[3], p[4]}; memcpy(ram + o, t, 16); o += 16; if (p[5] && fread(ram + o, 16, p[5], f) != p[5]) return 1; for (auto& [at, q] : kept) { const u32 A = p[0] & 0x1FFFFFF, n = 16 * p[5]; if (h[2] == 2 && A >= at && A + n <= at + q.d.size()) memcpy(ram + o, &q.d[A - at], n); } o += 16 * p[5]; k++; }
        if (h[2] == 15) { gs->Finish(true); Kept& q = kept[h[4]]; q.n = h[3] == 1 ? 3 : 4; q.w = h[5] & 0xFFFF; q.h = h[5] >> 16; q.d.clear(); for (u32 y = 0; y < q.h; y++) for (u32 x = 0; x < q.w; x++) { const u32 p = gs->pixel(h[6] * 256, 8, h[3], x, y); q.d.insert(q.d.end(), (const u8*)&p, (const u8*)&p + q.n); } printf("picture %ld: the game keeps %u x %u from %x\n", pic, q.w, q.h, h[6]); continue; }
        const u32 e[4] = {7u << 28, 0, 0, 0}; memcpy(ram + o, e, 16); const u32 base = h[2] == 1 ? 0x10009000 : h[2] == 2 ? 0x1000A000 : 0x10008000; (void)chain; (void)n;
        static long scene_of = -1; const bool scene = h[2] == 1 && getenv("SCENE") && scene_of != pic; if (h[2] == 1) scene_of = pic;      /* only the first list of a picture: the others are effects */
        if (scene) { char fn[300]; snprintf(fn, sizeof(fn), "%s/%ld_scene.tri", out.c_str(), pic); gs->Finish(true); gs->geo = fopen(fn, "wb"); }
        dma.SetRegister(base + 0x20, 0); dma.SetRegister(base + 0x30, AT); dma.SetRegister(base, 0x105 | (h[3] & 0x40)); long loops = 0; while (dma.GetRegister(base) & 0x100) { ee.m_vpu1->Execute(10000); if (h[2] == 1) dma.ResumeDMA1(); else if (h[2] == 2) dma.ResumeDMA2(); else dma.ResumeDMA0(); if (++loops > 20000) { printf("picture %ld channel %u: does not end, left out\n", pic, h[2]); dma.SetRegister(base, 0); ee.m_vpu1->Reset(); break; } } for (int i = 0; i < 200 && ee.m_vpu1->IsVuRunning(); i++) ee.m_vpu1->Execute(10000);
        gs->ProcessWriteBuffer(nullptr); if (scene) { gs->Finish(true); if (gs->geo) { fclose(gs->geo); gs->geo = nullptr; } std::vector<u8> o; gs->copy_out(0x010800D8, 512, 416, o); char fn[300]; snprintf(fn, sizeof(fn), "%s/%ld_scene.ppm", out.c_str(), pic); if (FILE* p = fopen(fn, "wb")) { fprintf(p, "P6\n512 416\n255\n"); fwrite(o.data(), 1, o.size(), p); fclose(p); } snprintf(fn, sizeof(fn), "%s/%ld_scene.raw", out.c_str(), pic); if (FILE* p = fopen(fn, "wb")) { for (int k = 0; k < 2; k++) for (int y = 0; y < 416; y++) for (int x = 0; x < 512; x++) { const u32 q = gs->pixel((k ? 0x70 : 0xD8) * 8192, 8, k ? 0x31 : 0, x, y); fwrite(&q, 4, 1, p); } fclose(p); } }      /* .raw: colour with alpha, then the depths. SCENE=1: right after the 3D list, without effects, glow and status display */
        if (getenv("STATE")) { gs->Finish(true); gs->trace_end(); printf("picture %ld channel %u: %ld loops, %llu primitives so far, VIF1 %08x GIF %08x\n", pic, h[2], loops, (unsigned long long)gs->tris, ee.m_vpu1->GetVif().GetRegister(CVif::VIF1_STAT), ee.m_gif.GetRegister(CGIF::GIF_STAT)); }
    }
    gs->Finish(true); save(gs, pic); printf("%llu primitives, %llu pixels\n", (unsigned long long)gs->tris, (unsigned long long)gs->pixels); if (gs->log) fclose(gs->log); fflush(stdout); _Exit(0);
}
