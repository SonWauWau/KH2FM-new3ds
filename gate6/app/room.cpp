/* Draws what the game sends to the PS2's vector unit, with the converted models (gate6/pack6.py) and the translator (gate6/lists.h).
 * One step: the game sends a list -> core 2 waits for its turn (30 a second), translates it, lets the game go on, gives the chip its commands. The game calculates the next step meanwhile.
 * Left out: characters' shadows, everything that goes straight to the PS2's graphics chip (effects, status display, text) */
#include "room.h"
#include <citro3d.h>
#include <malloc.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>
#include "../lists.h"
#include "list_shbin.h"
#include "bone_shbin.h"
using namespace lists;
extern void (*gfx_hook)(int c, u32 chcr, u32 madr, u32 qwc, u32 tadr); const u8* gfx_mem(u32 a); extern long frames;      /* gate4/hw.cpp, kernel.cpp */
std::vector<Shown> shown; volatile int room_state = 0; u64 room_waited = 0; u32 room_models = 0, room_kb = 0; char room_error[64];
#ifdef STEER
std::vector<Check> room_checks; u32 room_chain = 2166136261u, room_steps = 0, room_missing = 0, room_extra = 0;
#endif
static bool emu_like; static volatile bool g_wait = false; static LightEvent e_list, e_read, e_idle;
static float ms(u64 t) { return (float)((double)t / CPU_TICKS_PER_MSEC); }
static u32 refresh(void) { return C3D_FrameCounter(0); }
/* ---- models */
struct Look { std::vector<C3D_Tex> tex; std::vector<s16> alpha; };      /* alpha: the corners' own one, if it is the same for the whole draw; else -1 */
static std::vector<const Model*> models; static std::vector<Look*> looks; static Translator* tr;
static bool load(const char* name)
{
    char fn[80]; snprintf(fn, sizeof(fn), "romfs:/m/%s.k6", name); FILE* f = fopen(fn, "rb"); if (!f) { snprintf(room_error, sizeof(room_error), "missing: %s", name); return false; } fseek(f, 0, SEEK_END); const u32 n = ftell(f); rewind(f);
    u8* b = (u8*)linearMemAlign(n, 0x80); Model* m = new Model; if (!b || fread(b, 1, n, f) != n || !m->use(b)) { snprintf(room_error, sizeof(room_error), "cannot read %s", name); fclose(f); return false; } fclose(f); m->name = name; room_kb += n >> 10; room_models++;
    Look* l = new Look; l->tex.resize(m->ntex); static const u8 bpp[] = {32, 24, 16, 16, 16, 16, 16, 8, 8, 8, 4, 4, 4, 8};
    for (u32 i = 0; i < m->ntex; i++) { const Tex& r = m->tex[i]; C3D_Tex* t = &l->tex[i]; memset(t, 0, sizeof(*t)); t->data = (void*)(m->td + r.at); t->fmt = (GPU_TEXCOLOR)r.format; t->size = (u32)r.w * r.h * bpp[r.format] / 8; t->width = r.w; t->height = r.h; t->param = GPU_TEXTURE_MODE(GPU_TEX_2D) | (r.format == GPU_ETC1 ? GPU_TEXTURE_ETC1_PARAM : 0); t->maxLevel = r.levels;
        C3D_TexSetFilter(t, GPU_LINEAR, GPU_LINEAR); C3D_TexSetFilterMipmap(t, GPU_NEAREST); C3D_TexSetLodBias(t, -1);      /* one size sharper: nearest to the PS2, which has only the largest (measured, GATES.md) */
        C3D_TexSetWrap(t, r.ru ? GPU_REPEAT : GPU_CLAMP_TO_EDGE, r.rv ? GPU_REPEAT : GPU_CLAMP_TO_EDGE); }
    for (u32 i = 0; i < m->ndraw; i++) { const Vertex* v = (const Vertex*)(m->vb + m->draw[i].vb); int a = v[0].c[3]; for (u32 k = 1; k < m->draw[i].nv && a >= 0; k++) if (v[k].c[3] != a) a = -1; l->alpha.push_back(a); }
    if (m->kind == 3 && m->bones) for (u32 i = 0; i < m->ndraw; i++) { Vertex* v = (Vertex*)(m->vb + m->draw[i].vb); for (u32 k = 0; k < m->draw[i].nv; k++) v[k].p[3] *= 3; }      /* the shader wants the bone's first row, not its number */
    GSPGPU_FlushDataCache(b, n); models.push_back(m); looks.push_back(l); tr->add(m); return true;
}
/* ---- drawing */
struct Prog { DVLB_s* b; shaderProgram_s p; int mvp, grid, uvx, tint, fog, sel, bones; }; static Prog pr[2]; static C3D_AttrInfo attr; static C3D_RenderTarget* top;
static void prog(Prog* p, const u8* bin, u32 n)
{
    p->b = DVLB_ParseFile((u32*)bin, n); shaderProgramInit(&p->p); shaderProgramSetVsh(&p->p, &p->b->DVLE[0]); shaderInstance_s* v = p->p.vertexShader; auto at = [&](const char* s) { return (int)shaderInstanceGetUniformLocation(v, s); };
    p->mvp = at("mvp"); p->grid = at("grid"); p->uvx = at("uvx"); p->tint = at("tint"); p->fog = at("fog"); p->sel = at("sel"); p->bones = at("bones");
}
static void set4(int loc, float x, float y, float z, float w) { C3D_FVUnifSet(GPU_VERTEX_SHADER, loc, x, y, z, w); }
enum { WIDTH = 512, HEIGHT = 416 }; static const float NEAR = 8;      /* nothing nearer than that is drawn */
/* PS2: x / w and y / w are points of a 4096 x 4096 field, the picture begins at xyoffset; z / w grows towards the viewer, 2^24 is the largest.  3DS: -1 to 1, the picture lies on its side; z / w from -1 (near) to 0 */
static void camera(const Block& b, const State& s, C3D_Mtx* o)
{
    const float ox = (s.xyoffset & 0xFFFF) / 16.f - .5f, oy = (s.xyoffset >> 32 & 0xFFFF) / 16.f - .5f; const float* m = b.m; float r[4][4];
    for (int i = 0; i < 4; i++) { const float x = m[i * 4], y = m[i * 4 + 1], z = m[i * 4 + 2], w = m[i * 4 + 3]; r[0][i] = w - (y - oy * w) * (2 / (float)HEIGHT); r[1][i] = w - (x - ox * w) * (2 / (float)WIDTH); r[2][i] = -z * (NEAR / 16777216.f); r[3][i] = w; }
    for (int k = 0; k < 4; k++) o->r[k] = FVec4_New(r[k][0], r[k][1], r[k][2], r[k][3]);
}
static u32 st_draws, st_tris; static int g_dump = 0;
static void settings(const State& s, bool own_alpha)      /* own_alpha: the corners' alpha is needed (mixed with the background and not the same everywhere), so the fog is one value for the whole draw */
{
    static const GPU_TESTFUNC T[8] = {GPU_NEVER, GPU_ALWAYS, GPU_LESS, GPU_LEQUAL, GPU_EQUAL, GPU_GEQUAL, GPU_GREATER, GPU_NOTEQUAL}, Z[4] = {GPU_NEVER, GPU_ALWAYS, GPU_GEQUAL, GPU_GREATER}; const u32 al = s.alpha & 0xFF;
    C3D_AlphaTest(s.test & 1, T[s.test >> 1 & 7], std::min<u32>(255, (s.test >> 4 & 0xFF) * 255 / 128)); C3D_DepthTest(true, Z[s.test >> 17 & 3], s.zbuf >> 32 & 1 ? GPU_WRITE_COLOR : GPU_WRITE_ALL);
    if (al == 0x44) C3D_AlphaBlend(GPU_BLEND_ADD, GPU_BLEND_ADD, GPU_SRC_ALPHA, GPU_ONE_MINUS_SRC_ALPHA, GPU_ONE, GPU_ONE); else if (al == 0x48) C3D_AlphaBlend(GPU_BLEND_ADD, GPU_BLEND_ADD, GPU_SRC_ALPHA, GPU_ONE, GPU_ONE, GPU_ONE); else if (al == 0x42) C3D_AlphaBlend(GPU_BLEND_REVERSE_SUBTRACT, GPU_BLEND_ADD, GPU_SRC_ALPHA, GPU_ONE, GPU_ONE, GPU_ONE); else C3D_AlphaBlend(GPU_BLEND_ADD, GPU_BLEND_ADD, GPU_ONE, GPU_ZERO, GPU_ONE, GPU_ZERO);
    C3D_TexEnv* e = C3D_GetTexEnv(0); C3D_TexEnvInit(e); C3D_TexEnvSrc(e, C3D_RGB, GPU_TEXTURE0, GPU_PRIMARY_COLOR, GPU_PRIMARY_COLOR); C3D_TexEnvSrc(e, C3D_Alpha, GPU_TEXTURE0, own_alpha ? GPU_PRIMARY_COLOR : GPU_CONSTANT, GPU_PRIMARY_COLOR); C3D_TexEnvFunc(e, C3D_Both, GPU_MODULATE); C3D_TexEnvScale(e, C3D_Both, GPU_TEVSCALE_2);      /* 0x80 is "1" on the PS2 */
    e = C3D_GetTexEnv(1); C3D_TexEnvInit(e); C3D_TexEnvSrc(e, C3D_RGB, GPU_PREVIOUS, GPU_CONSTANT, own_alpha ? GPU_CONSTANT : GPU_PRIMARY_COLOR); C3D_TexEnvOpRgb(e, GPU_TEVOP_RGB_SRC_COLOR, GPU_TEVOP_RGB_SRC_COLOR, GPU_TEVOP_RGB_SRC_ALPHA); C3D_TexEnvFunc(e, C3D_RGB, GPU_INTERPOLATE);
}
static void constants(u32 alpha, u32 fog) { static u32 a, f; C3D_TexEnv* e = C3D_GetTexEnv(0); if (e->color != (a = alpha << 24)) C3D_TexEnvColor(e, a); e = C3D_GetTexEnv(1); if (e->color != (f = fog)) C3D_TexEnvColor(e, f); }
static void draw(const Picture& p)
{
    C3D_RenderTargetClear(top, C3D_CLEAR_ALL, 0x000000FF, 0); C3D_FrameDrawOn(top); C3D_SetViewport(0, 40, 240, 320); int block = -1, state = -1, kind = -1, cull = -1, own = -1; const C3D_Tex* tex = NULL; st_draws = st_tris = 0; C3D_Mtx m; Prog* q = NULL;
    for (auto& c : p.calls)
    {
        const Draw& d = c.m->draw[c.draw]; u32 im = 0; while (models[im] != c.m) im++; Look& l = *looks[im]; const State& s = p.states[c.state]; const Block& b = p.blocks[c.block]; const bool solid = (s.alpha & 0xFF) != 0x44 && (s.alpha & 0xFF) != 0x48 && (s.alpha & 0xFF) != 0x42; const int va = l.alpha[c.draw]; const bool oa = va < 0 && !solid;
        const int k = c.m->kind == 3 && c.m->bones; if (k != kind) { kind = k; q = &pr[k]; C3D_BindProgram(&q->p); C3D_SetAttrInfo(&attr); block = -1; own = -1; }
        if (c.state != state || oa != own) { if (state < 0 || p.states[state].xyoffset != s.xyoffset) block = -1; settings(s, oa); state = c.state; own = oa; set4(q->sel, oa, !oa, 0, 0); }
        if (c.block != block) { block = c.block; camera(b, s, &m); C3D_FVUnifMtx4x4(GPU_VERTEX_SHADER, q->mvp, &m); set4(q->tint, b.tint[0] / 32640.f, b.tint[1] / 32640.f, b.tint[2] / 32640.f, b.tint[3] / 32640.f); set4(q->fog, b.fog[0] / 255, b.fog[1] / 255, b.fog[2] / 255, b.fog[3] / 255); }
        u32 fog = s.fogcol & 0xFFFFFF, alpha = 0; if (oa) { const float w = d.grid[0] * b.m[3] + d.grid[1] * b.m[7] + d.grid[2] * b.m[11] + b.m[15]; fog |= (u32)std::max(0.f, std::min(255.f, std::max(b.fog[2], std::min(b.fog[3], b.fog[0] * w + b.fog[1])))) << 24; } else alpha = std::min<u32>(255, (va < 0 ? 128 : va) * b.tint[3] / 128); constants(alpha, fog);
        if (d.cull != cull) { cull = d.cull; C3D_CullFace(cull ? GPU_CULL_BACK_CCW : GPU_CULL_NONE); }
        C3D_Tex* t = &l.tex[d.tex]; if (t != tex) { C3D_TexBind(0, t); tex = t; }
        set4(q->grid, d.grid[0], d.grid[1], d.grid[2], d.grid[3]); set4(q->uvx, d.uv[0], d.uv[1], d.uv[2] + c.du * d.uv[0], d.uv[3] + c.dv * d.uv[1]);
        if (k) { C3D_FVec* o = C3D_FVUnifWritePtr(GPU_VERTEX_SHADER, q->bones, d.nbones * 3); for (int i = 0; i < d.nbones; i++) { const float* B = &p.bone[(c.bones + d.bone[i]) * 16]; for (int r = 0; r < 3; r++) *o++ = FVec4_New(B[r], B[4 + r], B[8 + r], B[12 + r]); } }
        C3D_BufInfo bi; BufInfo_Init(&bi); BufInfo_Add(&bi, c.m->vb + d.vb, 16, 3, 0x210); C3D_SetBufInfo(&bi); C3D_DrawElements(GPU_TRIANGLES, c.count, C3D_UNSIGNED_SHORT, c.m->ib + c.first); st_draws++; st_tris += c.count / 3;
    }
}
static void frame(const Picture& p, Shown* rec)
{
    static u32 before = ~0u; if (p.calls.empty()) return;      /* never an empty picture: that can stop the chip */
    g_wait = true; C3D_FrameBegin(0); g_wait = false; if (before < shown.size()) shown[before].gpu = C3D_GetDrawingTime(); before = rec ? rec - shown.data() : ~0u;
    u32 *c0 = NULL, *c1 = NULL, cz, co = 0; if (g_dump) { GPUCMD_GetBuffer(&c0, &cz, &co); c0 += co; } const u64 t = svcGetSystemTick(); draw(p); if (g_dump) GPUCMD_GetBuffer(&c1, &cz, &co);
    C3D_FrameEnd(GX_CMDLIST_FLUSH); if (rec) { rec->build = ms(svcGetSystemTick() - t); rec->draws = st_draws; rec->tris = st_tris; }
    if (g_dump) { char fn[48]; snprintf(fn, sizeof(fn), FOLDER "cmd_%d.bin", g_dump); g_dump = 0; if (FILE* f = fopen(fn, "wb")) { fwrite(c0, 4, c1 + co - c0, f); fclose(f); } }
}
static void bmp(u32 picture)      /* emulator only: the owner's card needs seconds for every new 32 KB */
{
    u16 w, h; const u8* fb = gfxGetFramebuffer(GFX_TOP, GFX_LEFT, &w, &h); GSPGPU_InvalidateDataCache(fb, w * h * 3); char fn[64]; snprintf(fn, sizeof(fn), FOLDER "pic_%lu.bmp", (unsigned long)picture); FILE* f = fopen(fn, "wb"); if (!f) return; const u32 row = 3 * h, size = 54 + row * 240; u8 hd[54] = {'B', 'M'};
    auto p32 = [&](int o, u32 v) { memcpy(hd + o, &v, 4); }; p32(2, size); p32(10, 54); p32(14, 40); p32(18, h); p32(22, 240); hd[26] = 1; hd[28] = 24; static u8 line[1200]; fwrite(hd, 1, 54, f); for (int y = 0; y < 240; y++) { for (int x = 0; x < h; x++) memcpy(line + 3 * x, fb + (x * 240 + y) * 3, 3); fwrite(line, 1, row, f); } fclose(f);
}
/* ---- the two sides */
static struct Job { u32 picture, chcr, madr, qwc, tadr; } job; static Settings sent, given; static volatile bool work = false, g_read = false; static Picture pic; static std::vector<u32> shots; static u32 last_refresh = 0;
static void hook(int c, u32 chcr, u32 madr, u32 qwc, u32 tadr)      /* the game's thread */
{
    if (c == 2) { Chain ch(gfx_mem, chcr, madr, qwc, tadr); Piece p; while (ch(p)) sent.feed(p.data, p.qwc); if (frames < SHOW_FROM && !work) { for (auto& s : sent.s) tr->set(s.r, s.v); sent.s.clear(); } return; }
    const u64 t = svcGetSystemTick(); if (work) { LightEvent_Wait(&e_read); work = false; }      /* the list before is read; now the game may write over it */
    room_waited += svcGetSystemTick() - t;
    static long main_f = -1; if (frames == main_f && frames >= SHOW_FROM) {      /* one list is the picture, the first one; more in the same picture are effects (smoke, left out). Read the picture's list to the end first */
#ifdef STEER
        room_extra++;
#endif
        return; } main_f = frames;
    if (frames < SHOW_FROM || frames > SHOW_TO) { for (auto& s : sent.s) tr->set(s.r, s.v); sent.s.clear(); return; }
    given.s.swap(sent.s); sent.s.clear(); job = {(u32)frames, chcr, madr, qwc, tadr}; work = true; g_read = false; LightEvent_Signal(&e_list);
}
static void room_main(void*)
{
    C3D_Init(6 << 20); top = C3D_RenderTargetCreate(240, 400, GPU_RB_RGBA8, GPU_RB_DEPTH24_STENCIL8); if (top) C3D_RenderTargetSetOutput(top, GFX_TOP, GFX_LEFT, GX_TRANSFER_IN_FORMAT(GX_TRANSFER_FMT_RGBA8) | GX_TRANSFER_OUT_FORMAT(GX_TRANSFER_FMT_RGB8));
    prog(&pr[0], list_shbin, list_shbin_size); prog(&pr[1], bone_shbin, bone_shbin_size); AttrInfo_Init(&attr); AttrInfo_AddLoader(&attr, 0, GPU_SHORT, 4); AttrInfo_AddLoader(&attr, 1, GPU_SHORT, 2); AttrInfo_AddLoader(&attr, 2, GPU_UNSIGNED_BYTE, 4);
    tr = new Translator(gfx_mem); bool ok = top != NULL; FILE* f = fopen("romfs:/m/models.txt", "r"); char n[64]; if (!f) { strcpy(room_error, "missing: models.txt"); ok = false; } while (ok && fscanf(f, "%63s", n) == 1) ok = load(n); if (f) fclose(f);
    if (emu_like) if (FILE* s = fopen("romfs:/shots.txt", "r")) { u32 v; while (fscanf(s, "%lu", (unsigned long*)&v) == 1) shots.push_back(v); fclose(s); }
    shown.reserve(STEPS + 8);
#ifdef STEER
    room_checks.reserve(1024); if (emu_like) if (FILE* s = fopen(FOLDER "shots.txt", "r")) { u32 v; shots.clear(); while (fscanf(s, "%lu", (unsigned long*)&v) == 1) shots.push_back(v); fclose(s); }
#endif
     if (!ok) { room_state = 2; return; } gfx_hook = hook; room_state = 1;
    for (;;)
    {
        LightEvent_Wait(&e_list); while (refresh() - last_refresh < 2) gspWaitForVBlank(); const u32 now = refresh(); Shown r = {}; r.picture = job.picture; r.gap = !last_refresh ? 2 : std::min<u32>(999, now - last_refresh); last_refresh = now;
        const u64 t0 = svcGetSystemTick(); for (auto& s : given.s) tr->set(s.r, s.v); tr->run_list(Chain(gfx_mem, job.chcr, job.madr, job.qwc, job.tadr), pic); const u64 t1 = svcGetSystemTick(); 
        r.number = number(pic, models); const u64 t2 = svcGetSystemTick(); r.list = ms(t1 - t0); r.check = ms(t2 - t1); r.bad = pic.unknown + pic.missing_bones; Shown* rec = NULL; if (shown.size() < STEPS) { shown.push_back(r); rec = &shown.back(); } const u32 p = r.picture;
#ifdef STEER
        room_chain = (room_chain ^ r.number) * 16777619u; if (++room_steps % 128 == 0 && room_checks.size() < room_checks.capacity()) room_checks.push_back({p, room_chain}); room_missing += r.bad != 0;
#endif
        g_read = true; LightEvent_Signal(&e_read);
#ifdef PLANT      /* faults on purpose: does the comparison of the pictures notice? */
        for (auto& c : pic.calls) if (c.m->kind == 3 && PLANT == 2) { pic.bone[(c.bones + c.m->draw[c.draw].bone[4]) * 16 + 13] += 30; break; } if (PLANT == 3) pic.calls.erase(pic.calls.begin() + pic.calls.size() / 2);
#endif
        bool shot = false; for (u32 s : shots) shot |= s == p; if (shot) g_dump = p; frame(pic, rec);
        if (shot) { for (int i = 0; i < 4; i++) { frame(pic, NULL); C3D_FrameSync(); } C3D_FrameSync(); C3D_FrameSync(); bmp(p); last_refresh = refresh() - 2; }
        if (p >= SHOW_TO) { frame(pic, NULL); C3D_FrameSync(); C3D_FrameSync(); LightEvent_Signal(&e_idle); }
    }
}
bool room_start(bool emulator) { emu_like = emulator; LightEvent_Init(&e_list, RESET_ONESHOT); LightEvent_Init(&e_read, RESET_ONESHOT); LightEvent_Init(&e_idle, RESET_STICKY); return threadCreate(room_main, NULL, 256 << 10, 0x28, 2, true) != NULL; }
#ifdef STEER
void room_end(void) { for (int i = 0; i < 30 && work && !g_read; i++) svcSleepThread(100000000); svcSleepThread(100000000); }      /* the last list is read */
#else
void room_end(void) { LightEvent_WaitTimeout(&e_idle, 3000000000LL); }
#endif
bool room_chip(void) { return g_wait; }
float room_free(void) { return linearSpaceFree() / 1048576.0f; }
