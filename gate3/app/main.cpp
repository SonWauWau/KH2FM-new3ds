/* Gate 3: can the New 2DS XL draw KH2 at 30 pictures per second? Real rooms, Sora, party and enemies from the owner's disc.
 * The rule is in GATES.md (written before the first measurement). Core 2 draws, core 0 is kept busy with a stand-in for the game.
 * Results: screen, sdmc:/kh2gate3/result.txt, frames.csv (every measured frame), pic_*.bmp */
#include <3ds.h>
#include <citro3d.h>
#include <malloc.h>
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <algorithm>
#include "room_shbin.h"
#include "skin_shbin.h"
#include "recv_shbin.h"
u32 __ctru_heap_size = 24u << 20, __ctru_linear_heap_size = 40u << 20;
enum { OPAQUE, CUTOUT, BLEND, ADD, SUB }; enum { ROOM, SKY, BODY, SHADOW };
struct Draw { u8 kind, pass; u16 tex; u8 cull, prio; u16 nbones; u32 vo, nv, io, ni; float grid[4], uvx[4], scroll[2], bmin[3], bmax[3]; u16 bones[24]; };
static_assert(sizeof(Draw) == 136, "layout");
struct Spot { float pos[3]; u32 n; float dist[240]; float place[40][4]; };
struct Head { u32 magic, ntex, texo, ndraw, drawo, vbs, vbo, ibs, ibo, tds, tdo, nspot, spoto, nbones, mato, nclip, clipo; float radius, height; u32 tris; };
struct TexRow { u16 w, h; u8 fmt, lv, ru, rv; u32 off, size; };
struct Pack { u8* mem; const Head* h; const Draw* d; const u8* vb; const u16* ib; C3D_Tex* tex; const Spot* spot; const float* mat; const u32* clip; float (*mid)[3]; float (*ext)[3]; };
struct Cfg { int enemies = 3, party = 1, shadows = 1, hud = 1, fx = 2, room = 1, sky = 1, trans = 1, split = 1, nocull = 0, mip = 1, tri = 0, low = 0, wide = 0, formation = 0; };
struct Rec { float gpu, cpu; u16 draws, chars; u32 tris, verts; u8 room, spot; u16 ang; };
struct Inst { const Pack* p; u32 clip; int phase; float x, y, z, rot; bool seen; float lx[4], ly[4]; C3D_Mtx w; };
static const char* const ROOMS[] = {"tt07", "tt08", "hb09", "hb27", "al05"};
static const char* const RNAME[] = {"Tram Common", "Station Plaza", "HB Borough", "hb27 (big)", "al05 (biggest)"};
static const char* const ENAME[] = {"M_EX990", "M_EX420", "M_EX710", "M_EX020", "M_EX520", "M_EX010"};
enum { NROOM = 5, NENEMY = 6, MAXI = 64, TILES = 16 };
static FILE* out; static volatile int g_load = 1, g_quit = 0, g_done = 0, g_pause = 0; static volatile u32 g_chunks = 0; static volatile u32 g_keys = 0, g_held = 0; static volatile s16 g_cx = 0, g_cy = 0;
static volatile bool g_wait = false; static bool emu_like = false; static char g_last[96];
static void both(const char* f, ...) { va_list a; va_start(a, f); vsnprintf(g_last, sizeof(g_last), f, a); va_end(a); va_start(a, f); vprintf(f, a); va_end(a); if (out) { va_start(a, f); vfprintf(out, f, a); va_end(a); fflush(out); } gfxFlushBuffers(); }
static void file(const char* f, ...) { if (!out) return; va_list a; va_start(a, f); vfprintf(out, f, a); va_end(a); }
/* what is being tried goes to the card first. If the graphics chip stops, the next start leaves that out and goes on (steps.txt) */
static char g_bad[32][12], g_open[12]; static int g_nbad = 0; static bool g_again = false; static const char* const STEPS = "sdmc:/kh2gate3/steps.txt";
static void step_note(const char* w, const char* k) { if (FILE* f = fopen(STEPS, "a")) { fprintf(f, "%s %s\n", w, k); fclose(f); } }
static bool froze(const char* k) { for (int i = 0; i < g_nbad; i++) if (!strcmp(g_bad[i], k)) return true; return false; }
static void steps_read(void)
{
    char l[64], w[12], k[12], open[12] = ""; bool mine = false; if (FILE* f = fopen(STEPS, "r")) {
        while (fgets(l, sizeof(l), f)) { w[0] = k[0] = 0; sscanf(l, "%11s %11s", w, k); if (!strcmp(w, "build")) mine = !strcmp(k, BUILD_ID); if (!mine) continue; if (!strcmp(w, "try")) { strcpy(open, k); g_again = true; } if (!strcmp(w, "ok")) open[0] = 0; if (!strcmp(w, "bad") && g_nbad < 31) { strcpy(g_bad[g_nbad++], k); g_again = true; } if (!strcmp(w, "done")) { g_nbad = 0; open[0] = 0; g_again = false; } }
        fclose(f); }
    if (open[0] && !froze(open)) strcpy(g_bad[g_nbad++], open);
    remove(STEPS); if (!g_again) { remove("sdmc:/kh2gate3/frames.csv"); } step_note("build", BUILD_ID); for (int i = 0; i < g_nbad; i++) step_note("bad", g_bad[i]);
}
static bool step(const char* k)      /* the one before went well; false: this one froze an earlier start */
{
    if (g_open[0]) { step_note("ok", g_open); g_open[0] = 0; } if (!k) return true;
    if (froze(k)) { both("%s: left out, it froze before\n", k); return false; }
    strcpy(g_open, k); step_note("try", k);
#ifdef FAKE_STOP
    if (!strcmp(k, FAKE_STOP)) { g_wait = true; for (;;) svcSleepThread(1000000000); }
#endif
    return true;
}
static float ms(u64 t) { return (float)((double)t / CPU_TICKS_PER_MSEC); }

/* ---- the stand-in for the game on core 0: about the mix of translated code: many small reads and writes over 4 MB, whole and real numbers, jumps */
static u32* work; enum { WORDS = 1 << 20 };
static float g_f[16]; static volatile float sink;
static void chunk(int kind)
{
    static u32 s = 1; u32 x = s;
    if (kind == 2) { static u32 at = 0; memcpy(work + at, work + (WORDS / 2) + at, 64 << 10); at = (at + 16384) % (WORDS / 2); g_chunks = g_chunks + 1; return; }      /* heaviest: copies without a break */
    for (int i = 0; i < 4000; i++) {
        x = x * 1664525u + 1013904223u; u32* p = work + ((x >> 12) & (WORDS - 1) & ~7u); u32 v = p[0] + p[1]; if (v & 16) p[2] = v ^ x; else p[3] += v >> 3;
        const int k = i & 15; g_f[k] = g_f[k] * 0.999f + g_f[(k + 5) & 15] * 0.001f + (float)(v & 7);
        for (int j = 0; j < 6; j++) v = (v << 5) - v + p[j & 7];
        p[4] = v;
    }
    s = x; sink = g_f[3]; g_chunks = g_chunks + 1;
}

/* ---- files */
static C3D_Tex atlas, shade[TILES]; static C3D_RenderTarget *top, *topw, *shadow_rt, *shade_rt[TILES];      /* shade: 16 pictures of 128 x 128 that lie in the memory of one of 512 x 512, so one fill clears them all */
static bool load(Pack* p, const char* name)
{
    char fn[64]; snprintf(fn, sizeof(fn), "romfs:/%s.pk", name); FILE* f = fopen(fn, "rb"); if (!f) { both("missing %s\n", fn); return false; }
    fseek(f, 0, SEEK_END); const u32 n = ftell(f); fseek(f, 0, SEEK_SET); memset(p, 0, sizeof(*p)); p->mem = (u8*)linearMemAlign(n, 0x80); if (!p->mem) { both("no memory for %s (%lu KB)\n", name, (unsigned long)(n >> 10)); fclose(f); return false; }
    const bool ok = fread(p->mem, 1, n, f) == n; fclose(f); if (!ok) return false;
    const Head* h = p->h = (const Head*)p->mem; p->d = (const Draw*)(p->mem + h->drawo); p->vb = p->mem + h->vbo; p->ib = (const u16*)(p->mem + h->ibo); p->spot = (const Spot*)(p->mem + h->spoto); p->mat = (const float*)(p->mem + h->mato); p->clip = (const u32*)(p->mem + h->clipo);
    p->tex = (C3D_Tex*)calloc(h->ntex + 1, sizeof(C3D_Tex)); const TexRow* r = (const TexRow*)(p->mem + h->texo); static const u8 bpp[] = {32, 24, 16, 16, 16, 16, 16, 8, 8, 8, 4, 4, 4, 8};
    for (u32 i = 0; i < h->ntex; i++) {
        C3D_Tex* t = &p->tex[i]; t->data = p->mem + h->tdo + r[i].off; t->fmt = (GPU_TEXCOLOR)r[i].fmt; t->size = (u32)r[i].w * r[i].h * bpp[r[i].fmt] / 8; t->width = r[i].w; t->height = r[i].h; t->param = GPU_TEXTURE_MODE(GPU_TEX_2D) | (r[i].fmt == GPU_ETC1 ? GPU_TEXTURE_ETC1_PARAM : 0); t->maxLevel = r[i].lv;
        C3D_TexSetFilter(t, GPU_LINEAR, GPU_LINEAR); C3D_TexSetFilterMipmap(t, GPU_NEAREST); C3D_TexSetWrap(t, r[i].ru ? GPU_REPEAT : GPU_CLAMP_TO_EDGE, r[i].rv ? GPU_REPEAT : GPU_CLAMP_TO_EDGE);
    }
    p->mid = (float(*)[3])malloc(12 * h->ndraw + 12); p->ext = (float(*)[3])malloc(12 * h->ndraw + 12);
    for (u32 i = 0; i < h->ndraw; i++) for (int k = 0; k < 3; k++) { p->mid[i][k] = (p->d[i].bmin[k] + p->d[i].bmax[k]) / 2; p->ext[i][k] = (p->d[i].bmax[k] - p->d[i].bmin[k]) / 2; }
    GSPGPU_FlushDataCache(p->mem, n); return true;
}
static void unload(Pack* p) { if (p->mem) { linearFree(p->mem); free(p->tex); free(p->mid); free(p->ext); } memset(p, 0, sizeof(*p)); }

/* ---- drawing */
struct Prog { DVLB_s* b; shaderProgram_s p; int mvp, grid, uvx, bones, sh; };
static Prog pr_room, pr_skin, pr_recv; static C3D_AttrInfo attr;
static void prog(Prog* p, const u8* bin, u32 n)
{
    p->b = DVLB_ParseFile((u32*)bin, n); shaderProgramInit(&p->p); shaderProgramSetVsh(&p->p, &p->b->DVLE[0]); shaderInstance_s* v = p->p.vertexShader;
    p->mvp = shaderInstanceGetUniformLocation(v, "mvp"); p->grid = shaderInstanceGetUniformLocation(v, "grid"); p->uvx = shaderInstanceGetUniformLocation(v, "uvx"); p->bones = shaderInstanceGetUniformLocation(v, "bones"); p->sh = shaderInstanceGetUniformLocation(v, "sh");
}
static Pack room, hud, sora, donald, goofy, enemy[NENEMY]; static int room_no = -1; static Inst inst[MAXI]; static int ninst; static u32 tick; static Rec* pend; static Rec dummy;
struct Vtx { s16 p[4], u[2]; u8 c[4]; }; static Vtx* quads; static u16* qidx; enum { HUDQ = 84 };
static u32 st_draws, st_tris, st_verts;
static int last_cull, last_tex; static const Pack* last_pack;
static void set4(int loc, const float* v) { C3D_FVUnifSet(GPU_VERTEX_SHADER, loc, v[0], v[1], v[2], v[3]); }
static void buffer(const void* v) { C3D_BufInfo b; BufInfo_Init(&b); BufInfo_Add(&b, v, 16, 3, 0x210); C3D_SetBufInfo(&b); }
static void bind(Prog* p, const C3D_Mtx* m) { C3D_BindProgram(&p->p); C3D_SetAttrInfo(&attr); C3D_FVUnifMtx4x4(GPU_VERTEX_SHADER, p->mvp, m); last_cull = last_tex = -1; last_pack = NULL; }
static void cull(int c) { if (c != last_cull) { C3D_CullFace(c ? GPU_CULL_BACK_CCW : GPU_CULL_NONE); last_cull = c; } }
static void texture(const Pack* p, int t, const Cfg& c)
{
    if (t == last_tex && p == last_pack) return;
    C3D_Tex* x = &p->tex[t]; const u8 lv = x->maxLevel; if (!c.mip) x->maxLevel = 0;
    C3D_TexSetFilterMipmap(x, c.tri ? GPU_LINEAR : GPU_NEAREST); C3D_TexBind(0, x); x->maxLevel = lv; last_tex = t; last_pack = p;
}
static void elements(const Pack* p, const Draw* d, int split)
{
    const u32 step = split > 1 ? std::max<u32>(3, (d->ni / 3 + split - 1) / split * 3) : d->ni;
    for (u32 k = 0; k < d->ni; k += step) { C3D_DrawElements(GPU_TRIANGLES, std::min(step, d->ni - k), C3D_UNSIGNED_SHORT, p->ib + d->io + k); st_draws++; }
    st_tris += d->ni / 3; st_verts += d->nv;
}
static void tev_normal(void)
{
    C3D_TexEnv* e = C3D_GetTexEnv(0); C3D_TexEnvInit(e); C3D_TexEnvSrc(e, C3D_Both, GPU_TEXTURE0, GPU_PRIMARY_COLOR, GPU_PRIMARY_COLOR); C3D_TexEnvFunc(e, C3D_Both, GPU_MODULATE); C3D_TexEnvScale(e, C3D_Both, GPU_TEVSCALE_2);      /* 0x80 is "1" on the PS2 */
    C3D_TexEnvInit(C3D_GetTexEnv(1));
}
static void mode(int pass)
{
    const bool solid = pass <= CUTOUT; C3D_AlphaTest(pass == CUTOUT, GPU_GREATER, 0x50); C3D_DepthTest(true, GPU_GEQUAL, solid ? GPU_WRITE_ALL : GPU_WRITE_COLOR);
    if (solid) C3D_AlphaBlend(GPU_BLEND_ADD, GPU_BLEND_ADD, GPU_ONE, GPU_ZERO, GPU_ONE, GPU_ZERO);
    else C3D_AlphaBlend(pass == SUB ? GPU_BLEND_REVERSE_SUBTRACT : GPU_BLEND_ADD, GPU_BLEND_ADD, GPU_SRC_ALPHA, pass == BLEND ? GPU_ONE_MINUS_SRC_ALPHA : GPU_ONE, GPU_ONE, GPU_ONE);
}
struct Plane { float x, y, z, w; };
static void planes(const C3D_Mtx& m, Plane* p)
{
    const C3D_FVec* r = m.r; const float s[5][2] = {{1, 0}, {-1, 0}, {1, 1}, {-1, 1}, {1, 2}};
    for (int i = 0; i < 5; i++) { const C3D_FVec& q = r[(int)s[i][1]]; p[i] = {r[3].x + s[i][0] * q.x, r[3].y + s[i][0] * q.y, r[3].z + s[i][0] * q.z, r[3].w + s[i][0] * q.w}; }
}
static bool inside(const Plane* p, const float* c, const float* e) { for (int i = 0; i < 5; i++) if (p[i].x * c[0] + p[i].y * c[1] + p[i].z * c[2] + p[i].w + fabsf(p[i].x) * e[0] + fabsf(p[i].y) * e[1] + fabsf(p[i].z) * e[2] < 0) return false; return true; }
static u16 vis[4096]; static u32 nvis;
static void room_pass(const Pack* p, int kind, int pass, const Plane* pl, const Cfg& c)
{
    for (u32 i = 0; i < p->h->ndraw; i++) {
        const Draw* d = &p->d[i]; if (d->kind != kind || (kind == ROOM && d->pass != pass)) continue;
        if (kind == ROOM && !c.nocull && !inside(pl, p->mid[i], p->ext[i])) continue;
        if (kind == ROOM && pass <= CUTOUT) vis[nvis++] = i;
        if (kind == SKY) mode(d->pass <= CUTOUT ? OPAQUE : d->pass), C3D_DepthTest(false, GPU_ALWAYS, GPU_WRITE_COLOR);
        cull(d->cull); texture(p, d->tex, c); set4(pr_room.grid, d->grid); const float t = (float)(tick % 3600), u[4] = {d->uvx[0], d->uvx[1], d->uvx[2] + d->scroll[0] * t, d->uvx[3] + d->scroll[1] * t}; set4(pr_room.uvx, u); buffer(p->vb + d->vo); elements(p, d, c.split);
    }
}
static void character(const Inst& in, int kind, int pass, const Cfg& c)
{
    const Pack* p = in.p; const u32* cl = p->clip + 2 * in.clip; const float* m = p->mat + (cl[0] + (tick + in.phase) % cl[1]) * p->h->nbones * 12;
    for (u32 i = 0; i < p->h->ndraw; i++) {
        const Draw* d = &p->d[i]; if (d->kind != kind || (pass >= 0 && d->pass != pass)) continue;
        if (pass >= 0) { cull(d->cull); texture(p, d->tex, c); set4(pr_skin.uvx, d->uvx); }
        set4(pr_skin.grid, d->grid); C3D_FVec* b = C3D_FVUnifWritePtr(GPU_VERTEX_SHADER, pr_skin.bones, d->nbones * 3); for (int k = 0; k < d->nbones; k++) memcpy(b + 3 * k, m + 12 * d->bones[k], 48);
        buffer(p->vb + d->vo); elements(p, d, 1);
    }
}
static const float LX[3] = {0.9701f, 0.2425f, 0}, LY[3] = {-0.0466f, 0.1865f, 0.9813f};      /* the light comes from above, a little from the side: L = LX x LY */
static bool has_shadow(const Pack* p) { for (u32 i = 0; i < p->h->ndraw; i++) if (p->d[i].kind == SHADOW) return true; return false; }
static int g_dump = 0;      /* emulator only: the commands of some pictures for cmdcheck.py, cmd1.bin ... */
static void frame(const Cfg& c, const float* eye, const float* at, Rec* rec)
{
    g_wait = true; C3D_FrameBegin(0); g_wait = false; if (pend) pend->gpu = C3D_GetDrawingTime(); pend = rec ? rec : &dummy;
    u32 *cb0 = NULL, *cb1 = NULL, cz, co = 0; if (g_dump) { GPUCMD_GetBuffer(&cb0, &cz, &co); cb0 += co; }
    const u64 t0 = svcGetSystemTick(); st_draws = st_tris = st_verts = nvis = 0;
    C3D_RenderTarget* rt = c.wide ? topw : top; C3D_Mtx pj, vw, vp, sk, tmp; const float reach = room_no == 4 ? 600000.f : room_no == 3 ? 160000.f : 90000.f;
    Mtx_PerspTilt(&pj, 1.02f, 400.f / 240.f, room_no == 4 ? 80.f : 25.f, reach, false); Mtx_LookAt(&vw, FVec3_New(eye[0], eye[1], eye[2]), FVec3_New(at[0], at[1], at[2]), FVec3_New(0, 1, 0), false); Mtx_Multiply(&vp, &pj, &vw);
    C3D_Mtx vr = vw; vr.r[0].w = vr.r[1].w = vr.r[2].w = 0; const float ss = reach * 0.2f / 1000000.f; (void)ss; C3D_Mtx ps; Mtx_PerspTilt(&ps, 1.02f, 400.f / 240.f, 100.f, 20000000.f, false); Mtx_Multiply(&sk, &ps, &vr);
    Plane pl[5]; planes(vp, pl); int seen = 0;
    for (int i = 0; i < ninst; i++) {
        Inst& n = inst[i]; const float r = std::min(n.p->h->radius, 260.f), m[3] = {n.x, n.y + n.p->h->height / 2, n.z}, e[3] = {r, n.p->h->height / 2 + 20, r}; n.seen = inside(pl, m, e); if (!n.seen) continue;
        seen++; Mtx_Identity(&n.w); const float s = sinf(n.rot), k = cosf(n.rot); n.w.r[0] = FVec4_New(k, 0, s, n.x); n.w.r[1] = FVec4_New(0, 1, 0, n.y); n.w.r[2] = FVec4_New(-s, 0, k, n.z);
        const float sr = std::min(std::max(n.p->h->radius, 70.f), 170.f) * 1.15f, q[3] = {n.x, n.y + 60, n.z}; for (int j = 0; j < 3; j++) { n.lx[j] = LX[j] / sr; n.ly[j] = LY[j] / sr; }
        n.lx[3] = -(n.lx[0] * q[0] + n.lx[1] * q[1] + n.lx[2] * q[2]); n.ly[3] = -(n.ly[0] * q[0] + n.ly[1] * q[1] + n.ly[2] * q[2]);
    }
    if ((c.shadows & 1) && seen) {              /* every character's shadow into its own field of one picture */
        C3D_RenderTargetClear(shadow_rt, C3D_CLEAR_COLOR, 0, 0); C3D_TexEnv* e = C3D_GetTexEnv(0); C3D_TexEnvInit(e); C3D_TexEnvSrc(e, C3D_Both, GPU_CONSTANT, GPU_CONSTANT, GPU_CONSTANT); C3D_TexEnvFunc(e, C3D_Both, GPU_REPLACE); C3D_TexEnvColor(e, 0xFF000000); C3D_TexEnvInit(C3D_GetTexEnv(1));
        C3D_DepthTest(false, GPU_ALWAYS, GPU_WRITE_COLOR); C3D_AlphaTest(false, GPU_ALWAYS, 0); C3D_AlphaBlend(GPU_BLEND_ADD, GPU_BLEND_ADD, GPU_ONE, GPU_ZERO, GPU_ONE, GPU_ZERO); bool first = true; int t = 0;
        for (int i = 0; i < ninst && t < TILES; i++) if (inst[i].seen) {
            C3D_FrameDrawOn(shade_rt[t]); C3D_SetViewport(2, 2, 124, 124); C3D_Mtx l; memset(&l, 0, sizeof(l)); l.r[0] = FVec4_New(inst[i].lx[0], inst[i].lx[1], inst[i].lx[2], inst[i].lx[3]); l.r[1] = FVec4_New(inst[i].ly[0], inst[i].ly[1], inst[i].ly[2], inst[i].ly[3]); l.r[2].w = -0.5f; l.r[3].w = 1; Mtx_Multiply(&tmp, &l, &inst[i].w);
            if (first) { bind(&pr_skin, &tmp); C3D_CullFace(GPU_CULL_NONE); first = false; } else C3D_FVUnifMtx4x4(GPU_VERTEX_SHADER, pr_skin.mvp, &tmp);
            character(inst[i], has_shadow(inst[i].p) ? SHADOW : BODY, -1, c); t++;
        }
    }
    C3D_RenderTargetClear(rt, C3D_CLEAR_ALL, 0x203040FF, 0); C3D_FrameDrawOn(rt); if (c.low) C3D_SetViewport(0, 0, 120, 200); tev_normal(); bind(&pr_room, &sk);
    if (c.sky) for (int pass = 0; pass < 1; pass++) room_pass(&room, SKY, 0, pl, c);
    C3D_FVUnifMtx4x4(GPU_VERTEX_SHADER, pr_room.mvp, &vp); if (c.room) for (int p = OPAQUE; p <= CUTOUT; p++) { mode(p); room_pass(&room, ROOM, p, pl, c); }
    if (c.shadows == 1 && seen && nvis) {
        bind(&pr_recv, &vp); C3D_TexEnv* e = C3D_GetTexEnv(0); C3D_TexEnvInit(e); C3D_TexEnvSrc(e, C3D_RGB, GPU_CONSTANT, GPU_CONSTANT, GPU_CONSTANT); C3D_TexEnvSrc(e, C3D_Alpha, GPU_TEXTURE0, GPU_CONSTANT, GPU_CONSTANT); C3D_TexEnvFunc(e, C3D_RGB, GPU_REPLACE); C3D_TexEnvFunc(e, C3D_Alpha, GPU_MODULATE); C3D_TexEnvColor(e, 0x80000000); C3D_TexEnvInit(C3D_GetTexEnv(1));
        mode(BLEND); int t = 0;
        for (int i = 0; i < ninst && t < TILES; i++) if (inst[i].seen) {
            const Inst& n = inst[i]; const float q = 62 / 128.f; C3D_TexBind(0, &shade[t]); C3D_FVUnifSet(GPU_VERTEX_SHADER, pr_recv.sh, n.lx[0] * q, n.lx[1] * q, n.lx[2] * q, n.lx[3] * q + 0.5f); C3D_FVUnifSet(GPU_VERTEX_SHADER, pr_recv.sh + 1, n.ly[0] * q, n.ly[1] * q, n.ly[2] * q, n.ly[3] * q + 0.5f);
            t++; const float sr = std::min(std::max(n.p->h->radius, 70.f), 170.f) * 1.15f, b[3] = {n.x, n.y - 60, n.z}, x[3] = {sr, 90, sr};
            for (u32 j = 0; j < nvis; j++) { const u32 k = vis[j]; if (fabsf(room.mid[k][0] - b[0]) > room.ext[k][0] + x[0] || fabsf(room.mid[k][2] - b[2]) > room.ext[k][2] + x[2] || fabsf(room.mid[k][1] - b[1]) > room.ext[k][1] + x[1]) continue; const Draw* d = &room.d[k]; cull(d->cull); set4(pr_recv.grid, d->grid); buffer(room.vb + d->vo); elements(&room, d, 1); }
        }
        tev_normal();      /* only texture unit 0 is used; never C3D_TexBind(1, NULL): citro3d reads the texture it gets for units 1 and 2, so NULL crashes (2DS, 2026-12-26) */
    }
    if (c.shadows == 2 && seen) {      /* the second way, if the first stops the chip */
        C3D_TexEnv* e = C3D_GetTexEnv(0); C3D_TexEnvInit(e); C3D_TexEnvSrc(e, C3D_Both, GPU_CONSTANT, GPU_CONSTANT, GPU_CONSTANT); C3D_TexEnvFunc(e, C3D_Both, GPU_REPLACE); C3D_TexEnvColor(e, 0x80000000); C3D_TexEnvInit(C3D_GetTexEnv(1)); mode(BLEND); C3D_StencilTest(true, GPU_EQUAL, 0, 0xFF, 0xFF); C3D_StencilOp(GPU_STENCIL_KEEP, GPU_STENCIL_KEEP, GPU_STENCIL_INCR); bool first = true;
        for (int i = 0; i < ninst; i++) if (inst[i].seen) { C3D_Mtx f; Mtx_Identity(&f); const float g = inst[i].y; f.r[0] = FVec4_New(1, 0.25f, 0, -0.25f * g); f.r[1] = FVec4_New(0, 0, 0, g + 2); f.r[2] = FVec4_New(0, 0.19f, 1, -0.19f * g); C3D_Mtx a; Mtx_Multiply(&a, &f, &inst[i].w); Mtx_Multiply(&tmp, &vp, &a); if (first) { bind(&pr_skin, &tmp); C3D_CullFace(GPU_CULL_NONE); first = false; } else C3D_FVUnifMtx4x4(GPU_VERTEX_SHADER, pr_skin.mvp, &tmp); character(inst[i], has_shadow(inst[i].p) ? SHADOW : BODY, -1, c); }
        C3D_StencilTest(false, GPU_ALWAYS, 0, 0xFF, 0); tev_normal();
    }
    if (seen) { bool first = true; for (int p = OPAQUE; p <= BLEND; p++) { mode(p); for (int i = 0; i < ninst; i++) if (inst[i].seen) { Mtx_Multiply(&tmp, &vp, &inst[i].w); if (first) { bind(&pr_skin, &tmp); first = false; } else C3D_FVUnifMtx4x4(GPU_VERTEX_SHADER, pr_skin.mvp, &tmp); character(inst[i], BODY, p, c); } } }
    if (c.trans && c.room) { bind(&pr_room, &vp); for (int p = BLEND; p <= SUB; p++) { mode(p); room_pass(&room, ROOM, p, pl, c); } }
    if (c.fx || c.hud) {
        C3D_Mtx o; Mtx_OrthoTilt(&o, 0, 400, 240, 0, 0, 1, true); bind(&pr_room, &o); cull(0); buffer(quads); const float g[4] = {0, 0, 0, 1}, u[4] = {1 / 4096.f, -1 / 4096.f, 0, 1}; set4(pr_room.grid, g); set4(pr_room.uvx, u);
        for (int i = 0; i < c.fx; i++) { mode(i & 1 ? BLEND : ADD); C3D_DepthTest(false, GPU_ALWAYS, GPU_WRITE_COLOR); texture(&hud, 4 + (i & 1), c); C3D_DrawElements(GPU_TRIANGLES, 6, C3D_UNSIGNED_SHORT, qidx); st_draws++; st_tris += 2; st_verts += 4; }
        if (c.hud) { mode(BLEND); C3D_DepthTest(false, GPU_ALWAYS, GPU_WRITE_COLOR); for (int i = 0; i < 6; i++) { texture(&hud, i & 1, c); C3D_DrawElements(GPU_TRIANGLES, HUDQ, C3D_UNSIGNED_SHORT, qidx + 6 + i * HUDQ); st_draws++; st_tris += HUDQ / 3; st_verts += HUDQ / 6 * 4; } }
    }
    if (g_dump) GPUCMD_GetBuffer(&cb1, &cz, &co);
    C3D_FrameEnd(GX_CMDLIST_FLUSH); const u64 t1 = svcGetSystemTick();
    if (rec) { rec->cpu = ms(t1 - t0); rec->draws = st_draws; rec->tris = st_tris; rec->verts = st_verts; rec->chars = seen; rec->room = room_no; }
    if (g_dump) { char fn[40]; snprintf(fn, sizeof(fn), "sdmc:/kh2gate3/cmd%d.bin", g_dump); g_dump = 0; if (FILE* f = fopen(fn, "wb")) { fwrite(cb0, 4, cb1 + co - cb0, f); fclose(f); } }
    tick++;
}
static void put(const Pack* p, u32 clip, int phase, float x, float y, float z, float rot) { if (ninst < MAXI && p->mem) { Inst& n = inst[ninst++]; n.p = p; n.clip = std::min(clip, p->h->nclip - 1); n.phase = phase; n.x = x; n.y = y; n.z = z; n.rot = rot; } }
static void camera(const Spot& s, float ang, float* eye, float* at)
{
    const float d[3] = {sinf(ang), .28f, cosf(ang)}, l = sqrtf(1 + .28f * .28f), r = s.dist[((int)(ang * 240 / 6.2831853f + 0.5f) % 240 + 240) % 240]; at[0] = s.pos[0]; at[1] = s.pos[1] + 110; at[2] = s.pos[2]; for (int k = 0; k < 3; k++) eye[k] = at[k] + d[k] / l * r;
}
static void scene(const Cfg& c, const Spot& s, float ang)      /* who stands where */
{
    ninst = 0; int k = 0; if (c.party) { put(&sora, 1, 0, s.pos[0], s.pos[1], s.pos[2], c.formation ? ang + 3.1416f : 0.6f); for (const Pack* p : {&donald, &goofy}) { const float* q = s.place[k++]; put(p, k & 1, 11 * k, q[0], q[1], q[2], q[3]); } }
    for (int i = 0; i < c.enemies; i++) {
        const Pack* p = &enemy[i % NENEMY];
        if (!c.formation && k < (int)s.n) { const float* q = s.place[k++]; put(p, i / NENEMY, 17 * i, q[0], q[1], q[2], q[3]); }
        else { const float f = 90.f + 115 * (i / 7), r = (i % 7 - 3) * 110.f, sa = sinf(ang), ca = cosf(ang); put(p, i / NENEMY, 17 * i, s.pos[0] - sa * f + ca * r, s.pos[1], s.pos[2] - ca * f - sa * r, ang); }
    }
}
static void rest(void) { Cfg c; c.enemies = c.party = c.shadows = c.room = c.sky = c.trans = c.hud = 0; c.fx = 1; const float e[3] = {0, 0, 0}, a[3] = {0, 0, 1}; ninst = 0; frame(c, e, a, NULL); frame(c, e, a, NULL); }      /* two small pictures that use nothing of the room, never an empty one: an empty frame can stop the chip */
static bool open_room(int n) { if (n == room_no) return true; if (room_no >= 0) rest(); unload(&room); room_no = -1; if (!load(&room, ROOMS[n])) return false; room_no = n; return true; }

/* ---- measuring */
struct Sum { float p95, mean, max, gpu, cpu, gp95, cp95, serial95; int n; u32 draws, tris, verts; float game; };
static float pct(float* v, int n, float q) { std::sort(v, v + n); return v[std::min(n - 1, (int)(q * n))]; }
static Sum sum(const Rec* r, int n)
{
    static float v[8192]; Sum s = {}; s.n = n; if (!n) return s; double a = 0, g = 0, c = 0, d = 0, t = 0, x = 0; for (int i = 0; i < n; i++) { v[i] = std::max(r[i].gpu, r[i].cpu); a += v[i]; s.max = std::max(s.max, v[i]); g += r[i].gpu; c += r[i].cpu; d += r[i].draws; t += r[i].tris; x += r[i].verts; }
    s.p95 = pct(v, n, .95f); s.mean = a / n; s.gpu = g / n; s.cpu = c / n; s.draws = d / n; s.tris = t / n; s.verts = x / n; for (int i = 0; i < n; i++) v[i] = r[i].gpu; s.gp95 = pct(v, n, .95f); for (int i = 0; i < n; i++) v[i] = r[i].cpu; s.cp95 = pct(v, n, .95f); for (int i = 0; i < n; i++) v[i] = r[i].cpu + r[i].gpu; s.serial95 = pct(v, n, .95f); return s;
}
static Rec* recs; static int nrec; enum { MAXREC = 24000 };
static bool valid = false; static float alone = 0; static bool stop(void) { return g_quit; }
static int turn(const Cfg& c, int times)      /* at every place once around, in small steps */
{
    const int a = nrec; float eye[3], at[3]; for (int t = 0; t < times; t++) for (u32 s = 0; s < room.h->nspot; s++) for (int k = 0; k < 240 && !stop(); k++) {
        if (nrec >= MAXREC) return nrec - a; const float an = k * 6.2831853f / 240; scene(c, room.spot[s], an); camera(room.spot[s], an, eye, at); Rec* r = &recs[nrec++]; r->spot = s; r->ang = k; frame(c, eye, at, r);
    }
    if (!stop()) frame(c, eye, at, NULL); return nrec - a;
}
static Sum still(const Cfg& c, int spot, int ang, int n = 50)      /* one view, only the characters move */
{
    static Rec r[128]; float eye[3], at[3]; const float an = ang * 6.2831853f / 240; scene(c, room.spot[spot], an); camera(room.spot[spot], an, eye, at); u32 c0 = 0; u64 t0 = 0; float g = 0; for (int i = 0; i < n + 6 && !stop(); i++) { if (i == 5) { c0 = g_chunks; t0 = svcGetSystemTick(); } if (i == n + 5) g = (g_chunks - c0) / (ms(svcGetSystemTick() - t0) / 1000); frame(c, eye, at, i < 5 || i == n + 5 ? NULL : &r[i - 5]); } Sum s = sum(r, n); s.game = alone > 0 && g_load == 1 ? 100 * g / alone : 0; return s;
}
static void bmp(const char* name)      /* emulator only: on the owner's card every new 32 KB take 4 to 7 s */
{
    if (!emu_like) return;
    u16 w, h; const u8* fb = gfxGetFramebuffer(GFX_TOP, GFX_LEFT, &w, &h); GSPGPU_InvalidateDataCache(fb, w * h * 3); char fn[80]; snprintf(fn, sizeof(fn), "sdmc:/kh2gate3/pic_%s.bmp", name); FILE* f = fopen(fn, "wb"); if (!f) return; const int W = h; const u32 row = 3 * W, size = 54 + row * 240; u8 hd[54] = {'B', 'M'};
    auto p32 = [&](int o, u32 v) { memcpy(hd + o, &v, 4); }; p32(2, size); p32(10, 54); p32(14, 40); p32(18, W); p32(22, 240); hd[26] = 1; hd[28] = 24; static u8 line[2400]; fwrite(hd, 1, 54, f);
    for (int y = 0; y < 240; y++) { for (int x = 0; x < W; x++) memcpy(line + 3 * x, fb + (x * 240 + y) * 3, 3); fwrite(line, 1, row, f); } fclose(f);
}
static void picture(const Cfg& c, int spot, int ang, const char* name) { float eye[3], at[3]; const float an = ang * 6.2831853f / 240; scene(c, room.spot[spot], an); camera(room.spot[spot], an, eye, at); for (int i = 0; i < 4; i++) { frame(c, eye, at, NULL); tick--; C3D_FrameSync(); } C3D_FrameSync(); C3D_FrameSync(); bmp(name); }
static void row(const char* n, const Sum& s, const Sum* base = NULL) { if (base) both("%-19s%5.1f %4.1f %+5.1f\n", n, s.gpu, s.cpu, s.gpu - base->gpu); else both("%-19s%5.1f %4.1f\n", n, s.gpu, s.cpu); file("    (%lu draws, %lu triangles, %lu corners; largest %.2f; game keeps %.0f %%)\n", (unsigned long)s.draws, (unsigned long)s.tris, (unsigned long)s.verts, s.max, s.game); }
static Cfg base; static char left[64];
static bool first_pictures(void)
{
    static const char* const k[] = {"flat", "room", "sky", "glass", "figures", "shadowmap", "shadows", "flatshadow", "display"}; Cfg c; c.enemies = c.party = c.shadows = c.hud = c.room = c.sky = c.trans = 0; both("\n0. First pictures:");
    for (int i = 0; i < 9; i++) {
        if ((i == 5 || i == 6) && !c.party) continue; if (i == 6 && froze("shadowmap")) continue; if (i == 7 && (c.shadows == 1 || !c.party)) continue;      /* the flat way only if the real one froze */
        if (froze(k[i])) { both(" NO-%s", k[i]); if (i != 5 && i != 6) snprintf(left + strlen(left), sizeof(left) - strlen(left), " %s", k[i]); if (i < 2) { both("\nNothing works without that.\n"); return false; } if (i == 5) c.shadows = 0; continue; }
        if (i == 1) c.room = 1; if (i == 2) c.sky = 1; if (i == 3) c.trans = 1; if (i == 4) { c.enemies = 3; c.party = 1; } if (i == 5) c.shadows = 3; if (i == 6) c.shadows = 1; if (i == 7) c.shadows = 2; if (i == 8) c.hud = 1;
        step(k[i]); still(c, 0, 0, 20); if (stop()) return false; both(" %s", k[i]); if (i == 5) c.shadows = 0;
    }
    step(NULL); both("\n"); base = c; if (left[0]) valid = false; return true;
}
static void autotest(void)
{
    static Sum rs[NROOM]; u32 ch0; if (!open_room(0) || !first_pictures()) return; const Cfg R = base; both("\n1. The gate: Tram Common\n"); float v = -1; int n = 0, bs = 0, ba = 0;
    if (step("gate")) { { g_load = 1; ch0 = g_chunks; const u64 t = svcGetSystemTick(); while (ms(svcGetSystemTick() - t) < 2000) svcSleepThread(10000000); } alone = (g_chunks - ch0) / 2.0f;
    u32 c0 = g_chunks; u64 t0 = svcGetSystemTick(); n = turn(R, 2); const float with = (g_chunks - c0) / (ms(svcGetSystemTick() - t0) / 1000); if (stop()) return; rs[0] = sum(recs, n);
    const Sum half1 = sum(recs, n / 2), half2 = sum(recs + n / 2, n - n / 2); v = rs[0].p95;
    both("95%% of frames under %.1f ms\n(first round %.1f, second %.1f)\n", v, half1.p95, half2.p95); both("GPU 95%%: %.1f   CPU 95%%: %.1f ms\n", rs[0].gp95, rs[0].cp95); both("mean %.1f, worst %.1f ms\n", rs[0].mean, rs[0].max);
    file("mean per frame: GPU %.2f CPU %.2f ms, %lu draws, %lu triangles, %lu corners; CPU and GPU one after the other 95 %%: %.1f ms\n", rs[0].gpu, rs[0].cpu, (unsigned long)rs[0].draws, (unsigned long)rs[0].tris, (unsigned long)rs[0].verts, rs[0].serial95);
    for (u32 s = 0; s < room.h->nspot; s++) { static Rec q[1000]; int m = 0; for (int i = 0; i < n; i++) if (recs[i].spot == s && m < 1000) q[m++] = recs[i]; const Sum z = sum(q, m); file("  place %lu: 95 %% %.1f, mean GPU %.1f CPU %.1f, %lu draws, %lu triangles\n", (unsigned long)s, z.p95, z.gpu, z.cpu, (unsigned long)z.draws, (unsigned long)z.tris); }
    both("game stand-in keeps %.0f%% speed\n", 100 * with / alone);
    if (left[0]) both("no verdict, left out:%s\n", left); if (valid) both(v <= 28 ? "GATE 3: GO (28 ms or less)\n" : v <= 40 ? "GATE 3: REWORK (28 to 40 ms)\n" : "GATE 3: TOO SLOW (over 40 ms)\n");
    /* the view that is as heavy as the 95 % value: everything below is tried there */
    float bd = 1e9; for (int i = 2; i < n / 2 - 2; i++) { float g = 0; for (int j = -2; j <= 2; j++) g += recs[i + j].gpu / 5; const float d = fabsf(g - rs[0].gp95); if (d < bd) { bd = d; bs = recs[i].spot; ba = recs[i].ang; } }
    } else valid = false;
    picture(R, bs, ba, "tt07_heavy"); if (emu_like) { Cfg d = R; g_dump = 1; still(d, bs, ba, 2); d.shadows = 2; g_dump = 2; still(d, bs, ba, 2); picture(d, 0, 60, "flatshadow"); d = R; d.formation = 1; d.enemies = 60; d.fx = 32; d.split = 4; g_dump = 3; still(d, bs, ba, 2); } picture(R, 0, 60, "tt07_start");
    both("\n2. What costs what (ms)\n%-19s  GPU  CPU\n", "heavy view"); file("place %d, direction %d of 240\n", bs, ba); const Sum b = still(R, bs, ba); row("everything", b); Cfg c;
    c = R; c.enemies = 0; c.party = 0; c.shadows = 0; row("no characters", still(c, bs, ba), &b); c = R; c.shadows = 0; row("no shadows", still(c, bs, ba), &b); c = R; c.fx = 0; row("no effect layers", still(c, bs, ba), &b); c = R; c.hud = 0; row("no status display", still(c, bs, ba), &b);
    c = R; c.sky = 0; row("no sky", still(c, bs, ba), &b); c = R; c.trans = 0; row("no glass etc.", still(c, bs, ba), &b); c = R; c.room = 0; row("no room", still(c, bs, ba), &b); c = R; c.low = 1; const Sum lo = still(c, bs, ba); row("1/4 of the pixels", lo, &b);
    c = R; c.nocull = 1; if (step("whole")) row("whole room sent", still(c, bs, ba), &b); c = R; c.mip = 0; if (step("mip")) row("no small textures", still(c, bs, ba), &b); c = R; c.tri = 1; if (step("smooth")) row("smoother textures", still(c, bs, ba), &b); if (stop()) return;
    if (step("split")) { c = R; c.split = 2; row("2x draw calls", still(c, bs, ba), &b); c.split = 4; row("4x draw calls", still(c, bs, ba), &b); } step(NULL); g_load = 0; row("core 0 idle", still(R, bs, ba), &b); g_load = 2; svcSleepThread(50000000); row("core 0 copies", still(R, bs, ba), &b); g_load = 1;
    both("pixels are %.0f%% of the GPU time\n", b.gpu > 0 ? 100 * (b.gpu - lo.gpu) / b.gpu / 0.75f : 0.f);
    both("\n3. How much more until it breaks\nenemies     GPU  CPU ms\n"); int le28 = -1, le33 = -1; c = R; c.formation = 1; if (step("enemies")) for (int e : {0, 3, 6, 9, 12, 16, 20, 26, 32, 40, 50, 60}) { c.enemies = e; const Sum s = still(c, bs, ba, 40); if (stop()) return; both("%3d       %5.1f %4.1f\n", e, s.gpu, s.cpu); file("    (%lu draws, %lu triangles)\n", (unsigned long)s.draws, (unsigned long)s.tris); const float m = std::max(s.gpu, s.cpu); if (m <= 28) le28 = e; if (m <= 33.3f) le33 = e; if (e == 9) picture(c, bs, ba, "tt07_9enemies"); if (e == 32) picture(c, bs, ba, "tt07_32enemies"); if (m > 50) break; }
    both("full-screen effects\n"); int lf28 = -1, lf33 = -1; c = R; if (step("effects")) for (int f : {0, 2, 4, 6, 8, 10, 12, 16, 20, 24, 32}) { c.fx = f; const Sum s = still(c, bs, ba, 40); if (stop()) return; both("%3d       %5.1f %4.1f\n", f, s.gpu, s.cpu); const float m = std::max(s.gpu, s.cpu); if (m <= 28) lf28 = f; if (m <= 33.3f) lf33 = f; if (m > 50) break; }
    both("\n4. Other rooms (95%% / worst)\n"); for (int r = 1; r < NROOM; r++) { if (!step(ROOMS[r]) || !open_room(r)) continue; still(R, 0, 0, 10); const int a = nrec; const int m = turn(R, 1); if (stop()) return; rs[r] = sum(recs + a, m); both("%-15s%5.1f %5.1f\n", RNAME[r], rs[r].p95, rs[r].max); file("    (GPU %.1f CPU %.1f mean, 95 %% %.1f %.1f; %lu draws, %lu triangles; textures %lu KB)\n", rs[r].gpu, rs[r].cpu, rs[r].gp95, rs[r].cp95, (unsigned long)rs[r].draws, (unsigned long)rs[r].tris, (unsigned long)(room.h->tds >> 10)); picture(R, 0, 40, ROOMS[r]); if (emu_like && r == 4) { g_dump = 4; still(R, 0, 40, 2); } }
    if (!open_room(0)) return; c = R; c.enemies = 9; c.fx = 6; if (step("fight")) { still(c, 0, 0, 10); const int a = nrec; const int m = turn(c, 1); if (stop()) return; const Sum s = sum(recs + a, m); both("big fight (9, 6 fx)%5.1f %5.1f\n", s.p95, s.max); file("    (GPU %.1f CPU %.1f mean)\n", s.gpu, s.cpu); }
    both("\n5. Real 30 pictures per second\n"); if (step("pace")) { float eye[3], at[3]; int late = 0, nf = 0; C3D_FrameRate(30); u64 last = 0; float worst = 0; for (u32 s = 0; s < room.h->nspot; s++) for (int k = 0; k < 240 && !stop(); k += 2) { const float an = k * 6.2831853f / 240; scene(R, room.spot[s], an); camera(room.spot[s], an, eye, at); C3D_FrameSync(); const u64 now = svcGetSystemTick(); if (last) { const float d = ms(now - last); nf++; if (d > 41) late++; worst = std::max(worst, d); } last = now; frame(R, eye, at, NULL); } C3D_FrameRate(60); both("late pictures: %d of %d\nlongest gap %.1f ms\n", late, nf, worst); }
    both("\nLimits in the heavy view\nenemies: %d%s (28 ms) %d%s (33 ms)\neffects: %d%s (28 ms) %d%s (33 ms)\n", le28, le28 == 60 ? "+" : "", le33, le33 == 60 ? "+" : "", lf28, lf28 == 32 ? "+" : "", lf33, lf33 == 32 ? "+" : "");
    file("last test: 800 pixels wide\n"); fflush(out); if (step("wide")) { gfxSetWide(true); C3D_RenderTargetDetachOutput(top); C3D_RenderTargetSetOutput(topw, GFX_TOP, GFX_LEFT, GX_TRANSFER_FLIP_VERT(0) | GX_TRANSFER_OUT_TILED(0) | GX_TRANSFER_RAW_COPY(0) | GX_TRANSFER_IN_FORMAT(GX_TRANSFER_FMT_RGBA8) | GX_TRANSFER_OUT_FORMAT(GX_TRANSFER_FMT_RGB8) | GX_TRANSFER_SCALING(GX_TRANSFER_SCALE_NO)); c = R; c.wide = 1; row("800 pixels wide", still(c, bs, ba), &b); if (emu_like) { g_dump = 5; still(c, bs, ba, 2); picture(c, bs, ba, "wide"); } }
    both("\nTHE NUMBER: %.1f ms  %s\n", v, !valid ? "(does not count here)" : v <= 28 ? "GO" : v <= 40 ? "REWORK" : "TOO SLOW"); both("Finished%s\n", emu_like ? " (emulator: times mean nothing)" : "."); step(NULL); step_note("done", ""); g_done = 1;
    both("Saving frame times (up to 30 s)..."); if (FILE* f = fopen("sdmc:/kh2gate3/frames.bin", "wb")) { static u16 b[MAXREC][4]; for (int i = 0; i < nrec; i++) { b[i][0] = recs[i].room << 12 | recs[i].spot << 8 | recs[i].ang; b[i][1] = (u16)(recs[i].gpu * 100); b[i][2] = (u16)(recs[i].cpu * 100); b[i][3] = recs[i].draws; } fwrite(b, 8, nrec, f); fclose(f); } both(" done\n");
}
static void explore(void)      /* after the test: walk around with live numbers */
{
    Cfg c = base; gfxSetWide(false); C3D_RenderTargetDetachOutput(topw); C3D_RenderTargetSetOutput(top, GFX_TOP, GFX_LEFT, GX_TRANSFER_IN_FORMAT(GX_TRANSFER_FMT_RGBA8) | GX_TRANSFER_OUT_FORMAT(GX_TRANSFER_FMT_RGB8)); static Rec r[2]; int s = 0, n = 0; float a = 0, pitch = .28f, dist = 480;
    printf("\nLook around: stick turns, up/down\nzoom, A next room, B next place,\nX/Y enemies, L/R effects, START ends\n"); gfxFlushBuffers();
    while (!stop()) {
        if (emu_like && n == 60) g_keys = KEY_A | KEY_X; if (emu_like && n == 120) g_quit = 1;
        const u32 k = g_keys; g_keys = 0; if (k & KEY_A) { if (!open_room((room_no + 1) % NROOM)) return; s = 0; } if (k & KEY_B) s = (s + 1) % room.h->nspot; if (k & KEY_X) c.enemies = std::min(c.enemies + 3, 60); if (k & KEY_Y) c.enemies = std::max(c.enemies - 3, 0); if (k & KEY_R) c.fx = std::min(c.fx + 1, 32); if (k & KEY_L) c.fx = std::max(c.fx - 1, 0);
        if (abs(g_cx) > 20) a += g_cx * 0.0003f; if (abs(g_cy) > 20) dist = std::min(std::max(dist - g_cy * 0.08f, 120.f), 2000.f); if (a < 0) a += 6.2831853f; if (a > 6.2831853f) a -= 6.2831853f;
        float eye[3], at[3]; scene(c, room.spot[s], a); camera(room.spot[s], a, eye, at); if (dist != 480) { const float d[3] = {sinf(a), pitch, cosf(a)}; for (int i = 0; i < 3; i++) eye[i] = at[i] + d[i] * dist; } C3D_FrameRate(30); C3D_FrameSync(); frame(c, eye, at, &r[n & 1]); n++;
        if (n % 15 == 0) { printf("\r%s %d: GPU %4.1f CPU %3.1f e%d f%d  ", ROOMS[room_no], s, r[n & 1].gpu, r[n & 1].cpu, c.enemies, c.fx); gfxFlushBuffers(); }
    }
}
static void make_quads(void)
{
    quads = (Vtx*)linearMemAlign(sizeof(Vtx) * 512, 0x80); qidx = (u16*)linearMemAlign(2 * 1024, 0x80); int nq = 0; auto q = [&](int x, int y, int w, int h, float u0, float v0, float u1, float v1, u8 al) { Vtx* v = quads + 4 * nq; for (int i = 0; i < 4; i++) { v[i].p[0] = x + (i & 1 ? w : 0); v[i].p[1] = y + (i & 2 ? h : 0); v[i].p[2] = 0; v[i].p[3] = 1; v[i].u[0] = (s16)((i & 1 ? u1 : u0) * 4096); v[i].u[1] = (s16)((i & 2 ? v1 : v0) * 4096); v[i].c[0] = v[i].c[1] = v[i].c[2] = 128; v[i].c[3] = al; } static const u8 o[] = {0, 1, 2, 2, 1, 3}; for (int i = 0; i < 6; i++) qidx[6 * nq + i] = 4 * nq + o[i]; nq++; };
    q(0, 0, 400, 240, 0, 0, 1, 1, 40);      /* effect layer */
    /* the status display: 42 letters and 42 pieces of the game's own pictures (from x, y, w, h -> to x, y, w, h) */
    static const s16 pc[14][8] = {{168,170,88,62,310,176,88,62}, {48,62,42,42,350,140,42,42}, {0,62,46,42,306,140,44,40}, {0,36,104,24,206,214,104,24}, {58,128,72,40,238,176,66,36}, {58,128,72,40,238,140,66,36}, {168,170,88,62,250,178,40,30}, {168,170,88,62,250,142,40,30}, {0,128,56,40,6,160,96,19}, {0,128,56,40,6,179,96,19}, {0,128,56,40,6,198,96,19}, {0,128,56,40,6,217,96,19}, {186,96,34,36,100,176,26,28}, {155,40,30,20,206,196,30,18}};
    static const s16 at[6][2] = {{14, 163}, {0, 0}, {14, 182}, {0, 0}, {14, 201}, {0, 0}};
    for (int g = 0; g < 6; g++) for (int i = 0; i < HUDQ / 6; i++) {
        if (!(g & 1)) q(at[g][0] + i * 6, at[g][1], 6, 12, (i * 3 + g) % 5 * 17 / 256.f, 95 / 128.f, ((i * 3 + g) % 5 + 1) * 17 / 256.f, 111 / 128.f, 128);
        else { const s16* p = pc[i]; const float k = g == 1 ? 1 : 0.5f; const int ox = g == 1 ? 0 : g == 3 ? 200 : 0, oy = g == 1 ? 0 : -65; if (g == 1) q(p[4], p[5], p[6], p[7], p[0] / 256.f, p[1] / 256.f, (p[0] + p[2]) / 256.f, (p[1] + p[3]) / 256.f, 128); else q((i % 7) * 13 + ox + (g == 5 ? 6 : 100), 72 + oy + (i / 7) * 13, (int)(24 * k), 12, p[0] / 256.f, p[1] / 256.f, (p[0] + p[2]) / 256.f, (p[1] + p[3]) / 256.f, 90); }
    }
    GSPGPU_FlushDataCache(quads, sizeof(Vtx) * 512); GSPGPU_FlushDataCache(qidx, 2048);
}
static void render_main(void*)
{
    C3D_Init(6 << 20); top = C3D_RenderTargetCreate(240, 400, GPU_RB_RGBA8, GPU_RB_DEPTH24_STENCIL8); topw = C3D_RenderTargetCreate(240, 800, GPU_RB_RGBA8, GPU_RB_DEPTH24_STENCIL8); C3D_RenderTargetSetOutput(top, GFX_TOP, GFX_LEFT, GX_TRANSFER_IN_FORMAT(GX_TRANSFER_FMT_RGBA8) | GX_TRANSFER_OUT_FORMAT(GX_TRANSFER_FMT_RGB8));
    bool ok = top && topw && C3D_TexInitVRAM(&atlas, 512, 512, GPU_RGBA8); if (ok) { C3D_TexSetFilter(&atlas, GPU_LINEAR, GPU_LINEAR); C3D_TexSetWrap(&atlas, GPU_CLAMP_TO_EDGE, GPU_CLAMP_TO_EDGE); shadow_rt = C3D_RenderTargetCreateFromTex(&atlas, GPU_TEXFACE_2D, 0, -1); ok = shadow_rt != NULL; }
    for (int i = 0; ok && i < TILES; i++) { C3D_Tex* t = &shade[i]; *t = atlas; t->data = (u8*)atlas.data + i * 0x10000; t->size = 0x10000; t->width = t->height = 128; C3D_TexSetWrap(t, GPU_CLAMP_TO_EDGE, GPU_CLAMP_TO_EDGE); shade_rt[i] = C3D_RenderTargetCreateFromTex(t, GPU_TEXFACE_2D, 0, -1); ok = shade_rt[i] != NULL; }
    prog(&pr_room, room_shbin, room_shbin_size); prog(&pr_skin, skin_shbin, skin_shbin_size); prog(&pr_recv, recv_shbin, recv_shbin_size); AttrInfo_Init(&attr); AttrInfo_AddLoader(&attr, 0, GPU_SHORT, 4); AttrInfo_AddLoader(&attr, 1, GPU_SHORT, 2); AttrInfo_AddLoader(&attr, 2, GPU_UNSIGNED_BYTE, 4); make_quads(); recs = (Rec*)calloc(MAXREC, sizeof(Rec));
    ok = ok && recs && load(&hud, "hud") && load(&sora, "P_EX100") && load(&donald, "P_EX020") && load(&goofy, "P_EX030"); for (int i = 0; ok && i < NENEMY; i++) ok = load(&enemy[i], ENAME[i]);
    both("files read, %.1f MB graphics memory free\n", linearSpaceFree() / 1048576.0); if (!ok) both("NOT VALID: setup failed\n"); else { autotest(); if (!stop()) explore(); }
    step(NULL); C3D_FrameSync(); C3D_FrameSync(); C3D_Fini(); g_quit = 2;
}
int main(void)
{
    gfxInitDefault(); consoleInit(GFX_BOTTOM, NULL); osSetSpeedupEnable(true); mkdir("sdmc:/kh2gate3", 0777); steps_read(); if (!g_again) { remove("sdmc:/kh2gate3/result_old.txt"); rename("sdmc:/kh2gate3/result.txt", "sdmc:/kh2gate3/result_old.txt"); } out = fopen("sdmc:/kh2gate3/result.txt", g_again ? "a" : "w"); if (g_again) both("\n--- started again ---\n");
    bool n3 = false; APT_CheckNew3DS(&n3); u8 model = 0xFF; cfguInit(); CFGU_GetSystemModel(&model); cfguExit(); both("KH2 Gate 3 drawing test\nbuild " BUILD_ID "\n");
    float lp[2]; for (int i = 0; i < 2; i++) { osSetSpeedupEnable(i); svcSleepThread(30000000); lp[i] = 1e9f; for (int k = 0; k < 4; k++) { const u64 t = svcGetSystemTick(); u32 n = 600000; asm volatile("1: subs %0, %0, #1\n bne 1b" : "+r"(n) :: "cc"); lp[i] = std::min(lp[i], ms(svcGetSystemTick() - t)); } } const float clock = lp[0] / lp[1]; s64 e = 0; emu_like = R_SUCCEEDED(svcGetSystemInfo(&e, 0x20000, 0)) && e; both("New: %s model %d, fast clock x%.2f%s\n", n3 ? "yes" : "NO", model, clock, emu_like ? ", emulator" : ""); valid = n3 && !emu_like && clock > 2.8f; if (!valid && !emu_like) both("NOT VALID as a result: needs a New 2DS/3DS at full speed\n"); aptSetHomeAllowed(false); aptSetSleepAllowed(false);
    work = (u32*)malloc(WORDS * 4); if (work) for (int i = 0; i < WORDS; i++) work[i] = i * 2654435761u; const Result rr = romfsInit(); Thread th = NULL;
    if (!work || R_FAILED(rr)) both("NOT VALID: %s\n", work ? "no romfs" : "no memory"); else { th = threadCreate(render_main, NULL, 256 << 10, 0x28, 2, false); if (!th) both("NOT VALID: no thread on core 2\n"); }
    u64 last = 0, moved = svcGetSystemTick(); u32 seen = 0; bool told = false; while (g_quit < 2) {
        const u64 now = svcGetSystemTick(); if (tick != seen) { seen = tick; moved = now; } else if (th && !told && !g_done && ms(now - moved) > (g_wait ? 8000 : 180000)) { told = true; char l[96]; memcpy(l, g_last, sizeof(l)); l[95] = 0; both(g_wait ? "\nSTOPPED: the graphics chip hangs.\n" : "\nSTOPPED: nothing for 3 minutes.\n"); both("It was trying: %s\nHold POWER to switch off, then start\nthe app again: it goes on without that.\n", g_open[0] ? g_open : l); } if (now - last > (u64)(CPU_TICKS_PER_MSEC * 15)) { last = now; if (!aptMainLoop()) { if (!g_quit) g_quit = 1; if (!th) break; } hidScanInput(); g_keys |= hidKeysDown(); circlePosition cp; hidCircleRead(&cp); g_cx = cp.dx; g_cy = cp.dy; if (hidKeysDown() & KEY_START) { if (!th) break; if (!g_quit) g_quit = 1; } svcSleepThread(200000); }
        if (g_load && th) chunk(g_load); else svcSleepThread(2000000);
    }
    if (th) { threadJoin(th, U64_MAX); threadFree(th); } if (out) { fprintf(out, "closed\n"); fclose(out); } romfsExit(); gfxExit(); return 0;
}
