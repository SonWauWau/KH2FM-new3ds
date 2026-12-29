/* Draws everything the game sends, for the steered app. From ../app/room.cpp (step 7, stays as it was tested). New here: layer.h (windows, letters, status display, effects, glow, kept pictures) and pictures without a 3D list.
 * One step: the game sends the list of the models at its start -> core 2 translates it. Windows and effects of the same picture come until the game's step is over -> then core 2 draws all of it. The game is at most one step ahead */
#include "stage.h"
#include <array>
#include <citro3d.h>
#include <malloc.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>
#include "../lists.h"
#include "../flat.h"
#include "all_shbin.h"
using namespace lists;
extern void (*gfx_hook)(int c, u32 chcr, u32 madr, u32 qwc, u32 tadr); extern void (*gfx_sun)(int x, int y, int w, int h, u32 z, u32* seen); extern u32 sun_questions; const u8* gfx_mem(u32 a); extern long frames;      /* gate4/hw.cpp, kernel.cpp */
std::vector<Shown> shown; volatile int room_state = 0; u64 room_waited = 0, room_copying = 0; u32 room_models = 0, room_kb = 0; char room_error[64];
std::vector<Check> room_checks; u32 room_chain = 2166136261u, room_steps = 0, room_missing = 0, room_lists = 0;
static bool emu_like; static volatile bool g_wait = false;
static u64 t_part[6]; static u32 n_part; static const char* const PART[6] = {"before the models", "after them", "tidying", "waiting for the chip", "shadow bodies", "drawing it"};
static float ms(u64 t) { return (float)((double)t / CPU_TICKS_PER_MSEC); }
static u32 refresh(void) { return C3D_FrameCounter(0); }
/* ---- models */
struct Look { std::vector<C3D_Tex> tex; std::vector<s16> alpha; std::vector<u8> bright, hot; std::vector<s16> face; std::vector<u8*> plain; };      /* alpha: the corners' own one, if it is the same for the whole draw; else -1. bright: some corners have more than 0x80 = glow; hot: textures with such spots. face: the picture of eyes / mouth that is in the texture now, -1 = the texture's own; plain: that one, kept */
static std::vector<const Model*> models; static std::vector<Look*> looks; static Translator* tr;
static bool load(const char* name)
{
    char fn[80]; snprintf(fn, sizeof(fn), "romfs:/m/%s.k6", name); FILE* f = fopen(fn, "rb"); if (!f) { snprintf(room_error, sizeof(room_error), "missing: %s", name); return false; } fseek(f, 0, SEEK_END); const u32 n = ftell(f); rewind(f);
    u8* b = (u8*)linearMemAlign(n, 0x80); Model* m = new Model; if (!b || fread(b, 1, n, f) != n || !m->use(b)) { snprintf(room_error, sizeof(room_error), "cannot read %s", name); fclose(f); return false; } fclose(f); m->name = name; room_kb += n >> 10; room_models++;
    Look* l = new Look; l->tex.resize(m->ntex); static const u8 bpp[] = {32, 24, 16, 16, 16, 16, 16, 8, 8, 8, 4, 4, 4, 8};
    for (u32 i = 0; i < m->ntex; i++) { const Tex& r = m->tex[i]; C3D_Tex* t = &l->tex[i]; memset(t, 0, sizeof(*t)); t->data = (void*)(m->td + r.at); t->fmt = (GPU_TEXCOLOR)r.format; t->size = (u32)r.w * r.h * bpp[r.format] / 8; t->width = r.w; t->height = r.h; t->param = GPU_TEXTURE_MODE(GPU_TEX_2D) | (r.format == GPU_ETC1 ? GPU_TEXTURE_ETC1_PARAM : 0); t->maxLevel = r.levels;
        C3D_TexSetFilter(t, GPU_LINEAR, GPU_LINEAR); C3D_TexSetFilterMipmap(t, GPU_NEAREST); C3D_TexSetLodBias(t, -1);      /* one size sharper: nearest to the PS2, which has only the largest (measured, GATES.md) */
        C3D_TexSetWrap(t, r.ru ? GPU_REPEAT : GPU_CLAMP_TO_EDGE, r.rv & 1 ? GPU_REPEAT : GPU_CLAMP_TO_EDGE); }
    for (u32 i = 0; i < m->ntex; i++) l->hot.push_back(m->tex[i].rv >> 1 & 1);
    for (u32 i = 0; i < m->ndraw; i++) { const u8* v = m->vb + m->draw[i].vb + 15; const u32 st = m->draw[i].scroll == SOFT ? 24 : 16; const u8* const c = v - 3; int a = c[3], most = 0; for (u32 k = 0; k < m->draw[i].nv; k++) { const int x = c[k * st + 3]; most = std::max(most, x); if (x != a) a = -1; } l->alpha.push_back(a); l->bright.push_back(most > 0x80); }
    for (u32 i = 0; i < m->nface; i++) { const FaceSet& f = m->face[i]; u32 n = 0; for (u32 k = 0; k < f.pieces; k++) n += m->piece[f.first + k].size; u8* q = (u8*)malloc(n); if (!q) return false; l->plain.push_back(q); l->face.push_back(-1); for (u32 k = 0; k < f.pieces; k++) { const FacePiece& x = m->piece[f.first + k]; memcpy(q, m->td + x.at, x.size); q += x.size; } }
    if (m->kind == 3 && m->bones) for (u32 i = 0; i < m->ndraw; i++) { if (m->draw[i].scroll == SOFT) continue; Vertex* v = (Vertex*)(m->vb + m->draw[i].vb); for (u32 k = 0; k < m->draw[i].nv; k++) v[k].p[3] *= 3; }      /* the shader wants the bone's first row, not its number */
    GSPGPU_FlushDataCache(b, n); models.push_back(m); looks.push_back(l); tr->add(m); return true;
}
/* ---- drawing */
struct Prog { shaderProgram_s p; int mvp, grid, uvx, tint, fog, sel, bones, sh; }; enum { LIST, BONE, JOINT, SHADE, FLAT, PROGS }; static DVLB_s* shaders; static Prog pr[PROGS]; static C3D_AttrInfo attr, attr_soft;      /* one file with all programs: changing between them is only a few words for the chip */
static void progs(void)
{
    shaders = DVLB_ParseFile((u32*)all_shbin, all_shbin_size); for (int i = 0; i < PROGS; i++) { Prog* p = &pr[i]; shaderProgramInit(&p->p); shaderProgramSetVsh(&p->p, &shaders->DVLE[i]); auto at = [&](const char* s) { return (int)shaderInstanceGetUniformLocation(p->p.vertexShader, s); }; p->mvp = at("mvp"); p->grid = at("grid"); p->uvx = at("uvx"); p->tint = at("tint"); p->fog = at("fog"); p->sel = at("sel"); p->bones = at("bones"); p->sh = at("sh"); }
    AttrInfo_Init(&attr); AttrInfo_AddLoader(&attr, 0, GPU_SHORT, 4); AttrInfo_AddLoader(&attr, 1, GPU_SHORT, 2); AttrInfo_AddLoader(&attr, 2, GPU_UNSIGNED_BYTE, 4); attr_soft = attr; AttrInfo_AddLoader(&attr_soft, 3, GPU_UNSIGNED_BYTE, 4); AttrInfo_AddLoader(&attr_soft, 4, GPU_UNSIGNED_BYTE, 4);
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
#include "layer.h"
#include "shades.h"
/* own_alpha: the corners' alpha is needed (mixed with the background, or glowing, and not the same everywhere), so the fog is one value for the whole draw. glows: 0 no; 1 the texture has bright spots (its 0x80 is stored as 119, more as 255); 2 the corners are bright. Then the picture gets the alpha as it is, else half of it (255 = "1" = 0x80) */
static void settings(const State& s, bool own_alpha, int glows)
{
    static const GPU_TESTFUNC T[8] = {GPU_NEVER, GPU_ALWAYS, GPU_LESS, GPU_LEQUAL, GPU_EQUAL, GPU_GEQUAL, GPU_GREATER, GPU_NOTEQUAL}, Z[4] = {GPU_NEVER, GPU_ALWAYS, GPU_GEQUAL, GPU_GREATER}; const u32 al = s.alpha & 0xFF, ref = s.test >> 4 & 0xFF; const GPU_BLENDFACTOR A = glows ? GPU_ONE : GPU_CONSTANT_ALPHA;
    C3D_AlphaTest(s.test & 1, T[s.test >> 1 & 7], glows == 1 ? ref * 119 / 128 : glows ? ref : std::min<u32>(255, ref * 255 / 128)); C3D_DepthTest(true, Z[s.test >> 17 & 3], (GPU_WRITEMASK)(((s.frame >> 32 & 0xFFFFFF) == 0xFFFFFF ? 0 : 7) | (s.frame >> 56 == 0xFF ? 0 : 8) | (s.zbuf >> 32 & 1 ? 0 : 16)));      /* the clouds leave the alpha of the glowing sky alone */
    if (al == 0x44 || al == 0x48 || al == 0x42) blend(al == 0x42 ? GPU_BLEND_REVERSE_SUBTRACT : GPU_BLEND_ADD, GPU_SRC_ALPHA, al == 0x44 ? GPU_ONE_MINUS_SRC_ALPHA : GPU_ONE, A, GPU_ZERO); else blend(GPU_BLEND_ADD, GPU_ONE, GPU_ZERO, A, GPU_ZERO);
    C3D_TexEnv* e = C3D_GetTexEnv(0); C3D_TexEnvInit(e); C3D_TexEnvSrc(e, C3D_RGB, GPU_TEXTURE0, GPU_PRIMARY_COLOR, GPU_PRIMARY_COLOR); C3D_TexEnvSrc(e, C3D_Alpha, GPU_TEXTURE0, own_alpha ? GPU_PRIMARY_COLOR : GPU_CONSTANT, GPU_PRIMARY_COLOR); C3D_TexEnvFunc(e, C3D_Both, GPU_MODULATE); C3D_TexEnvScale(e, C3D_RGB, GPU_TEVSCALE_2); C3D_TexEnvScale(e, C3D_Alpha, glows == 2 ? GPU_TEVSCALE_1 : GPU_TEVSCALE_2);      /* 0x80 is "1" on the PS2 */
    e = C3D_GetTexEnv(1); C3D_TexEnvInit(e); C3D_TexEnvSrc(e, C3D_RGB, GPU_PREVIOUS, GPU_CONSTANT, own_alpha ? GPU_CONSTANT : GPU_PRIMARY_COLOR); C3D_TexEnvOpRgb(e, GPU_TEVOP_RGB_SRC_COLOR, GPU_TEVOP_RGB_SRC_COLOR, GPU_TEVOP_RGB_SRC_ALPHA); C3D_TexEnvFunc(e, C3D_RGB, GPU_INTERPOLATE);
}
static void constants(u32 alpha, u32 fog) { static u32 a, f; C3D_TexEnv* e = C3D_GetTexEnv(0); if (e->color != (a = alpha << 24)) C3D_TexEnvColor(e, a); e = C3D_GetTexEnv(1); if (e->color != (f = fog)) C3D_TexEnvColor(e, f); }
static u32 index_of(const Model* m) { u32 i = 0; while (models[i] != m) i++; return i; }
static void corners_of(const Model* m, const Draw& d) { C3D_BufInfo bi; BufInfo_Init(&bi); if (d.scroll == SOFT) BufInfo_Add(&bi, m->vb + d.vb, 24, 5, 0x43210); else BufInfo_Add(&bi, m->vb + d.vb, 16, 3, 0x210); C3D_SetBufInfo(&bi); }
static void bones_of(const Picture& p, const Call& c, const Draw& d, const Prog* q)
{
    C3D_FVec* o = C3D_FVUnifWritePtr(GPU_VERTEX_SHADER, q->bones, d.nbones * 3);
    for (int i = 0; i < d.nbones; i++)
    {
        const float* B = &p.bone[(c.bones + d.bone[i]) * 16]; if (d.scroll != SOFT) { for (int r = 0; r < 3; r++) *o++ = FVec4_New(B[r], B[4 + r], B[8 + r], B[12 + r]); continue; }
        const float* I = c.m->inv + d.bone[i] * 12; for (int r = 0; r < 3; r++) { float v[4]; for (int k = 0; k < 4; k++) v[k] = I[k * 3] * B[r] + I[k * 3 + 1] * B[4 + r] + I[k * 3 + 2] * B[8 + r]; *o++ = FVec4_New(v[0], v[1], v[2], v[3] + B[12 + r]); }
    }
}
static void draw(const Picture& p)
{
    C3D_FrameDrawOn(scene); C3D_SetViewport(0, 0, 240, 320); C3D_BlendingColor(0x80000000u); C3D_SetScissor(GPU_SCISSOR_DISABLE, 0, 0, 0, 0); int block = -1, state = -1, kind = -1, cull = -1, mode = -1; const C3D_Tex* tex = NULL; C3D_Mtx m; Prog* q = NULL; size_t ground = 0;
    auto grounds = [&](u32 upto) { const size_t a = ground; while (ground < p.ground.size() && p.ground[ground].before <= upto) ground++; if (ground > a) { shades_on(p, a, ground); block = state = kind = cull = -1; tex = NULL; } };
    for (u32 n = 0; n < p.calls.size(); n++)
    {
        grounds(n); const Call& c = p.calls[n]; const Draw& d = c.m->draw[c.draw]; Look& l = *looks[index_of(c.m)]; const State& s = p.states[c.state]; const Block& b = p.blocks[c.block]; const u32 al = s.alpha & 0xFF; const bool solid = al != 0x44 && al != 0x48 && al != 0x42; const int va = l.alpha[c.draw], glows = l.hot[d.tex] ? 1 : l.bright[c.draw] && solid ? 2 : 0; const bool oa = va < 0 && (!solid || glows == 2);
        const int k = c.m->kind == 3 && c.m->bones ? d.scroll == SOFT ? JOINT : BONE : LIST; if (k != kind) { kind = k; q = &pr[k]; C3D_BindProgram(&q->p); C3D_SetAttrInfo(k == JOINT ? &attr_soft : &attr); block = -1; mode = -1; }
        if (c.state != state || (oa | glows << 1) != mode) { if (state < 0 || p.states[state].xyoffset != s.xyoffset) block = -1; settings(s, oa, glows); state = c.state; mode = oa | glows << 1; set4(q->sel, oa, !oa, 0, 0); }
        if (c.block != block) { block = c.block; camera(b, s, &m); C3D_FVUnifMtx4x4(GPU_VERTEX_SHADER, q->mvp, &m); set4(q->tint, b.tint[0] / 32640.f, b.tint[1] / 32640.f, b.tint[2] / 32640.f, b.tint[3] / 32640.f); set4(q->fog, b.fog[0] / 255, b.fog[1] / 255, b.fog[2] / 255, b.fog[3] / 255); }
        u32 fog = s.fogcol & 0xFFFFFF, alpha = 0; if (oa) { const float w = d.grid[0] * b.m[3] + d.grid[1] * b.m[7] + d.grid[2] * b.m[11] + b.m[15]; fog |= (u32)std::max(0.f, std::min(255.f, std::max(b.fog[2], std::min(b.fog[3], b.fog[0] * w + b.fog[1])))) << 24; } else alpha = std::min<u32>(255, (va < 0 ? 128 : va) * b.tint[3] / 128); constants(alpha, fog);
        if (d.cull != cull) { cull = d.cull; C3D_CullFace(cull ? GPU_CULL_BACK_CCW : GPU_CULL_NONE); }
        C3D_Tex* t = &l.tex[d.tex]; if (t != tex) { C3D_TexBind(0, t); tex = t; }
        set4(q->grid, d.grid[0], d.grid[1], d.grid[2], d.grid[3]); set4(q->uvx, d.uv[0], d.uv[1], d.uv[2] + c.du * d.uv[0], d.uv[3] + c.dv * d.uv[1]); if (k != LIST) bones_of(p, c, d, q);
        corners_of(c.m, d); C3D_DrawElements(GPU_TRIANGLES, c.count, C3D_UNSIGNED_SHORT, c.m->ib + c.first); st_draws++; st_tris += c.count / 3;
    }
    grounds(~0u);
}
/* eyes and mouths: the pieces of the textures that are not as in this picture. Only between two pictures, when the chip is done */
static void faces(const Picture& p)
{
    for (u32 i = 0; i < models.size(); i++)
    {
        const Model& m = *models[i]; if (!m.nface) continue; bool there = false; for (auto& c : p.calls) if (c.m == &m) { there = true; break; } if (!there) continue;
        for (u32 k = 0; k < m.nface; k++)
        {
            int want = -1; for (auto& x : p.looks) if (x.m == &m && x.face == k) want = x.picture; if (want == looks[i]->face[k]) continue; looks[i]->face[k] = want; const FaceSet& f = m.face[k]; const u8* q = looks[i]->plain[k]; const u16* ix = m.face_index + f.index + std::max(0, want) * f.pieces; u32 lo = ~0u, hi = 0;
            for (u32 n = 0; n < f.pieces; n++) { const FacePiece& x = m.piece[f.first + n]; memcpy(const_cast<u8*>(m.td) + x.at, want < 0 ? q : m.face_data + ix[n] * 32, x.size); q += x.size; lo = std::min(lo, x.at); hi = std::max(hi, x.at + x.size); }
            if (hi > lo) GSPGPU_FlushDataCache(m.td + lo, hi - lo);
        }
    }
}
/* The sun: the game asks for the depth around it every few steps. It asks when the models of a picture are drawn and its windows and effects are not (those write depth, too): the graphics chip makes the copy between the two. An answer is one or two steps old */
static struct Sun { int x, y, w, h; long picture; } sun_ask, sun_way, sun_have = {0, 0, 0, 0, -1000}; static volatile bool sun_new = false; static bool sun_moving = false; static u32* sun_mem; static u32 sun_z[256]; static LightLock sun_lock; u32 sun_asked = 0, sun_seen = 0; enum { SUN_ROWS = 5 };
static void sun_spot(const Sun& s, int i, int* px, int* py) { const int x = std::min(511, s.x + i % s.w), y = std::min(415, s.y + i / s.w); *px = (int)(240 - (y + .5f) * 240 / 416); *py = 511 - (int)(320 - (x + .5f) * 320 / 512); }      /* the picture lies on its side, the lines in memory run from top to bottom */
static void sun_answer(int x, int y, int w, int h, u32 z, u32* seen)
{
    LightLock_Lock(&sun_lock); if (frames - sun_have.picture < 60) for (int i = 0; i < w * h; i++) if (sun_z[(i / w) * sun_have.h / h * sun_have.w + (i % w) * sun_have.w / w] < z) { seen[i >> 5] |= 1u << (i & 31); sun_seen++; }
    sun_asked += w * h; sun_ask = {x, y, w, h, frames}; sun_new = true; LightLock_Unlock(&sun_lock);
}
static void sun_fetch(void)      /* directly after C3D_FrameBegin: the chip is done with the picture before */
{
    if (sun_moving) { sun_moving = false; GSPGPU_InvalidateDataCache(sun_mem, SUN_ROWS * 1024); int bx, by; sun_spot(sun_way, 0, &bx, &by); int ex, ey; sun_spot(sun_way, sun_way.w * sun_way.h - 1, &ex, &ey); bx = std::min(ex >> 3, 28); by >>= 3; LightLock_Lock(&sun_lock);
        for (int i = 0; i < sun_way.w * sun_way.h; i++) { int px, py; sun_spot(sun_way, i, &px, &py); static const u8 M[8] = {0, 1, 4, 5, 16, 17, 20, 21}; const int tx = std::min((px >> 3) - bx, 3), ty = std::min((py >> 3) - by, SUN_ROWS - 1); sun_z[i] = (sun_mem[ty * 256 + tx * 64 + M[px & 7] + 2 * M[py & 7]] & 0xFFFFFF) / 8; } sun_have = sun_way; LightLock_Unlock(&sun_lock); }
}
static void sun_order(void)      /* between the models and the layer */
{
    if (sun_new && !sun_moving) { LightLock_Lock(&sun_lock); sun_way = sun_ask; sun_new = false; LightLock_Unlock(&sun_lock); int bx, by, ex, ey; sun_spot(sun_way, 0, &bx, &by); sun_spot(sun_way, sun_way.w * sun_way.h - 1, &ex, &ey); const int tx = std::min(ex >> 3, 28), ty = by >> 3, rows = std::min<int>(SUN_ROWS, 64 - ty);
        GSPGPU_FlushDataCache(sun_mem, SUN_ROWS * 1024); C3D_SyncTextureCopy((u32*)scenes[0]->frameBuf.depthBuf + ty * 2048 + tx * 64, GX_BUFFER_DIM(1024 >> 4, (8192 - 1024) >> 4), sun_mem, GX_BUFFER_DIM(1024 >> 4, 0), rows * 1024, 8); sun_moving = true; }
}
static void frame(const Picture* p, Shown* rec, bool again = false)      /* p: the models, NULL for a picture without */
{
    static u32 before = ~0u; if ((!p || p->calls.empty()) && out.b.empty()) return;      /* never an empty picture: that can stop the chip */
    g_wait = true; const u64 t_ = svcGetSystemTick(); C3D_FrameBegin(0); t_part[3] += svcGetSystemTick() - t_; g_wait = false; sun_fetch(); if (p) faces(*p); if (before < shown.size()) shown[before].gpu = C3D_GetDrawingTime(); before = rec ? rec - shown.data() : ~0u; if (!again) next_scene();
    C3D_RenderTargetClear(top, C3D_CLEAR_COLOR, 0x000000FF, 0); C3D_RenderTargetClear(glow_[0], C3D_CLEAR_COLOR, 0, 0); C3D_RenderTargetClear(scene, C3D_CLEAR_ALL, 0x00000080, 0);
    u32 *c0 = NULL, *c1 = NULL, cz, co = 0; if (g_dump) { GPUCMD_GetBuffer(&c0, &cz, &co); c0 += co; } const u64 t = svcGetSystemTick(); layer_begin(); st_draws = st_tris = 0; if (p) { shades_make(*p); t_part[4] += svcGetSystemTick() - t; draw(*p); if (!p->calls.empty()) sun_order(); } const u64 t1 = svcGetSystemTick(); layer_draw(); t_part[5] += svcGetSystemTick() - t1; if (g_dump) GPUCMD_GetBuffer(&c1, &cz, &co);
    C3D_FrameEnd(GX_CMDLIST_FLUSH); if (rec) { rec->build = ms(t1 - t); rec->flat += ms(svcGetSystemTick() - t1); rec->draws = st_draws + fl_draws; rec->tris = st_tris + out.v.size() / 3; }
    if (g_dump) { char fn[48]; snprintf(fn, sizeof(fn), FOLDER "cmd_%d.bin", g_dump); g_dump = 0; if (FILE* f = fopen(fn, "wb")) { fwrite(c0, 4, c1 + co - c0, f); fclose(f); } }
}
static void bmp(u32 picture)      /* emulator only: the owner's card needs seconds for every new 32 KB */
{
    u16 w, h; const u8* fb = gfxGetFramebuffer(GFX_TOP, GFX_LEFT, &w, &h); GSPGPU_InvalidateDataCache(fb, w * h * 3); char fn[64]; snprintf(fn, sizeof(fn), FOLDER "pic_%lu.bmp", (unsigned long)picture); FILE* f = fopen(fn, "wb"); if (!f) return; const u32 row = 3 * h, size = 54 + row * 240; u8 hd[54] = {'B', 'M'};
    auto p32 = [&](int o, u32 v) { memcpy(hd + o, &v, 4); }; p32(2, size); p32(10, 54); p32(14, 40); p32(18, h); p32(22, 240); hd[26] = 1; hd[28] = 24; static u8 line[1200]; fwrite(hd, 1, 54, f); for (int y = 0; y < 240; y++) { for (int x = 0; x < h; x++) memcpy(line + 3 * x, fb + (x * 240 + y) * 3, 3); fwrite(line, 1, row, f); } fclose(f);
}
/* ---- the two sides. Two pictures in turn: the game fills one, core 2 draws the other */
struct Side { flat::Feed feed; Settings given; u32 chcr, madr, qwc, tadr; volatile bool listed = false, closed = false; }; static Side side[2]; static int cur = 0; static Settings sent; static Picture pic; static std::vector<u32> shots; static u32 last_refresh = 0; static long now_ = -1;
static LightEvent e_work, e_back;      /* for core 2: something new; for the game: something is done */
static void wait_back(volatile bool& until_false) { const u64 t = svcGetSystemTick(); while (until_false) LightEvent_Wait(&e_back); room_waited += svcGetSystemTick() - t; }
static void blind(flat::Feed& f) { fl->blind = true; out.clear(); fl->run(f, out); out.clear(); if (pool.bytes > pool.limit) pool.tidy(*fl); pool.now++; fl->blind = false; }
struct Truncate { u32 old; Truncate() { asm volatile("vmrs %0, fpscr" : "=r"(old)); asm volatile("vmsr fpscr, %0" :: "r"(0x03C00000)); } ~Truncate() { asm volatile("vmsr fpscr, %0" :: "r"(old)); } };      /* effects: numbers are cut towards zero, as on the PS2 (the game's thread does that all the time) */
static void next_picture(void)      /* the first thing of a new picture has come: the one before is complete */
{
    Side& s = side[cur]; if (!s.feed.w.empty() || s.feed.has_main) { if (now_ < SHOW_FROM) { blind(s.feed); s.feed.clear(); } else { s.closed = true; LightEvent_Signal(&e_work); cur ^= 1; wait_back(side[cur].closed); } } now_ = frames; side[cur].feed.picture = frames; intake.to = &side[cur].feed;
}
static void hook(int c, u32 chcr, u32 madr, u32 qwc, u32 tadr)      /* the game's thread */
{
    const u64 t = svcGetSystemTick(), w = room_waited; static long main_f = -1; if (frames != now_) next_picture(); Side& s = side[cur]; const bool show = frames >= SHOW_FROM;
    if (c == 15) intake.keep(madr, qwc & 0xFFFF, qwc >> 16, chcr);
    else if (c == 12) { LightLock_Lock(&pool_lock); intake.gif(madr, gfx_mem(madr), qwc); LightLock_Unlock(&pool_lock); }
    else if (c == 2) { Chain ch(gfx_mem, chcr, madr, qwc, tadr); Piece p; LightLock_Lock(&pool_lock); while (ch(p)) { sent.feed(p.data, p.qwc); intake.gif(p.addr, p.data, p.qwc); } LightLock_Unlock(&pool_lock); if (!show || sent.s.size() > 2000) { static u64 v[256]; static bool has[256]; memset(has, 0, sizeof(has)); for (auto& o : sent.s) v[o.r] = o.v, has[o.r] = true; sent.s.clear(); for (u32 i = 0; i < 256; i++) if (has[i]) { if (show) sent.s.push_back({(u8)i, v[i]}); else tr->set(i, v[i]); } } }
    else if (c == 1 && frames != main_f)      /* the picture's models: the first list of the vector unit. More in the same picture are effects */
    {
        main_f = frames; wait_back(side[cur ^ 1].listed);      /* the list before is read; now the game may write over it */
        s.feed.models(); if (show) { s.given.s.swap(sent.s); sent.s.clear(); s.chcr = chcr; s.madr = madr; s.qwc = qwc; s.tadr = tadr; s.listed = true; LightEvent_Signal(&e_work); }
    }
    else if (c == 1 && show) { Chain ch(gfx_mem, chcr, madr, qwc, tadr); Piece p; intake.list(); room_lists++; while (ch(p)) { if (chcr & 0x40) intake.vif(p.tag + 2, 8); intake.vif(p.data, p.qwc * 16); } }
    room_copying += svcGetSystemTick() - t - (room_waited - w);
}
volatile u32 room_drawn = 0; u64 w60[6]; u32 n60 = 0; static u64 w60_t; static void w60_part(int k) { const u64 t = svcGetSystemTick(); if (rate_sixty && w60_t) w60[k] += t - w60_t; w60_t = t; } u64 room_busy = 0; u32 room_refresh(void) { return refresh(); }
static void room_main(void*)
{
    C3D_Init(6 << 20); progs(); const bool targets = layer_start() && shades_start(); 
    if (targets) for (C3D_RenderTarget* r : {kept_, copy_, glow_[1], scenes[0], scenes[1]}) C3D_RenderTargetClear(r, C3D_CLEAR_COLOR, 0x00000080, 0); else strcpy(room_error, "no graphics memory");
    tr = new Translator(gfx_mem); bool ok = targets; FILE* f = fopen("romfs:/m/models.txt", "r"); char n[64]; if (!f) { strcpy(room_error, "missing: models.txt"); ok = false; } while (ok && fscanf(f, "%63s", n) == 1) ok = load(n); if (f) fclose(f);
    shown.reserve(STEPS + 8); room_checks.reserve(1024); if (emu_like) if (FILE* s = fopen(FOLDER "shots.txt", "r")) { u32 v; while (fscanf(s, "%lu", (unsigned long*)&v) == 1) shots.push_back(v); fclose(s); }
    if (!ok) { room_state = 2; return; } LightLock_Init(&sun_lock); sun_mem = (u32*)linearMemAlign(SUN_ROWS * 1024, 128); if (sun_mem) gfx_sun = sun_answer; intake.to = &side[0].feed; gfx_hook = hook; room_state = 1; u32 before = 0;
    for (int i = 0;; i ^= 1)
    {
        Side& s = side[i]; Shown r = {}; bool main = false; w60_part(5); while (!s.listed && !s.closed) LightEvent_Wait(&e_work); w60_part(0);
        if (s.listed) { const u64 t = svcGetSystemTick(); for (auto& o : s.given.s) tr->set(o.r, o.v); tr->run_list(Chain(gfx_mem, s.chcr, s.madr, s.qwc, s.tadr), pic); r.list = ms(svcGetSystemTick() - t); main = true; s.listed = false; LightEvent_Signal(&e_back); }
        w60_part(1); while (!s.closed) LightEvent_Wait(&e_work); w60_part(2); const u32 p = r.picture = s.feed.picture; u64 t = svcGetSystemTick(); fl->picture = p; out.clear(); u64 a = svcGetSystemTick(), b; auto part = [&](int k) { b = svcGetSystemTick(); t_part[k] += b - a; a = b; }; n_part++; { Truncate cut; fl->run(s.feed, out, 0, main ? s.feed.main : ~0u); part(0); if (main) { out.clear(); fl->adopt(tr->regs()); fl->run(s.feed, out, s.feed.main); } part(1); }
        if (pool.bytes > pool.limit) { LightLock_Lock(&pool_lock); pool.tidy(*fl); LightLock_Unlock(&pool_lock); } pool.now++; s.feed.clear(); s.closed = false; LightEvent_Signal(&e_back); part(2); r.flat = ms(svcGetSystemTick() - t); if (!main && out.b.empty()) continue;
        t = svcGetSystemTick(); r.sixty = rate_sixty; if (!r.sixty) { if (main) r.number = number(pic, models); r.flats = flat::number(out, *fl); } r.check = ms(svcGetSystemTick() - t); r.bad = main ? pic.unknown + pic.missing_bones : 0; room_busy += (u64)((r.list + r.flat) * CPU_TICKS_PER_MSEC);
        const u32 want = std::min<u32>(2, std::max<u32>(1, p - before)); before = p; w60_part(3); n60 += rate_sixty;
        static bool on = false; static u32 p0 = 0, r0 = 0; if (r.sixty)      /* 60: every picture has its place on the real clock. After a slow one the next comes as soon as it is ready, otherwise nothing would ever be caught up */
        {
            long late = (long)(refresh() - r0) - (long)(p - p0); if (!on || late < -6 || late > 8) { p0 = p; r0 = refresh() + 1; late = 0; } rate_behind = late >= 2;      /* two refreshes late: the game's next steps take two, so it keeps its speed */
            while ((long)(refresh() - r0) < (long)(p - p0) || refresh() == last_refresh) gspWaitForVBlank();
        }
        else while (refresh() - last_refresh < want) gspWaitForVBlank();
        if (!r.sixty) rate_behind = false; on = r.sixty; w60_part(4); const u32 now = refresh(); r.gap = !last_refresh ? want : std::min<u32>(999, now - last_refresh); last_refresh = now;
        Shown* rec = NULL; if (shown.size() < STEPS) { shown.push_back(r); rec = &shown.back(); } room_chain = ((room_chain ^ r.number) * 16777619u ^ r.flats) * 16777619u; if (++room_steps % 128 == 0 && room_checks.size() < room_checks.capacity()) room_checks.push_back({p, room_chain}); room_missing += r.bad != 0;
        bool shot = false; for (u32 k : shots) shot |= k == p; if (shot) { g_dump = p; sun_new = true; } { const u64 f0 = svcGetSystemTick(), w0 = t_part[3]; frame(main ? &pic : NULL, rec); room_busy += svcGetSystemTick() - f0 - (t_part[3] - w0); room_drawn = room_drawn + 1; }
        if (shot) { char fn[64]; snprintf(fn, sizeof(fn), FOLDER "flat_%lu.bin", (unsigned long)p); if (FILE* q = fopen(fn, "wb")) { const u32 n[2] = {(u32)out.b.size(), (u32)out.v.size()}; fwrite(n, 4, 2, q); fwrite(out.b.data(), sizeof(flat::Batch), n[0], q); fwrite(out.v.data(), sizeof(flat::Corner), n[1], q); for (auto& b : out.b) { const u32 v = b.tex >= 0 ? fl->tex[b.tex]->sum : 0; fwrite(&v, 4, 1, q); } fclose(q); } }
        if (shot) { for (int k = 0; k < 4; k++) { frame(main ? &pic : NULL, NULL, true); C3D_FrameSync(); } C3D_FrameSync(); C3D_FrameSync(); bmp(p); last_refresh = refresh() - 2;
            char fn[64]; snprintf(fn, sizeof(fn), FOLDER "sun_%lu.bin", (unsigned long)p); if (FILE* q = fopen(fn, "wb")) { LightLock_Lock(&sun_lock); const u32 n[5] = {(u32)sun_have.x, (u32)sun_have.y, (u32)sun_have.w, (u32)sun_have.h, (u32)sun_have.picture}; fwrite(n, 4, 5, q); fwrite(sun_z, 4, 256, q); LightLock_Unlock(&sun_lock); fclose(q); } }      /* for gate6/walk/sun.py */
    }
}
bool room_start(bool emulator) { emu_like = emulator; LightEvent_Init(&e_work, RESET_ONESHOT); LightEvent_Init(&e_back, RESET_ONESHOT); LightLock_Init(&pool_lock); return threadCreate(room_main, NULL, 256 << 10, 0x28, 2, true) != NULL; }
void room_end(void) { for (int i = 0; i < 30 && (side[0].closed || side[1].closed || side[cur].listed); i++) svcSleepThread(100000000); svcSleepThread(100000000); }      /* the last list is read */
void room_report(char* to, u32 size)
{
    static const char* const N[] = {"unknown buffer", "no picture", "format", "copy", "setting", "vector unit"}; int n = snprintf(to, size, "Windows and effects: %lu textures made, %.1f MB kept; %lu pictures copied, %.1f MB kept; corners left out %lu\n", (unsigned long)fl->decoded, fl->tex_bytes / 1048576.0, (unsigned long)pool.all.size() - 1, pool.bytes / 1048576.0, (unsigned long)fl_lost);
    n += snprintf(to + n, size - n, "Core 2, ms for each picture:"); for (int i = 0; i < 6; i++) n += snprintf(to + n, size - n, " %s %.2f%s", PART[i], ms(t_part[i]) / std::max<u32>(1, n_part), i < 5 ? "," : ""); n += snprintf(to + n, size - n, "\nVector programs: %lu run, %lu left out (unseen), %lu steps each; shadows without a place %lu; sun: %u questions, %lu points, %lu of them free\n", (unsigned long)fl->vu.runs, (unsigned long)fl->vu.left_out, (unsigned long)(fl->vu.steps / std::max<u32>(1, fl->vu.runs)), (unsigned long)shades_lost, (unsigned)sun_questions, (unsigned long)sun_asked, (unsigned long)sun_seen);
    if (n60) { static const char* const W[6] = {"waiting for a list", "reading it", "waiting for the end of the step", "windows", "waiting for the clock", "drawing"}; n += snprintf(to + n, size - n, "60 mode, core 2, ms for each picture:"); for (int i = 0; i < 6; i++) n += snprintf(to + n, size - n, " %s %.2f%s", W[i], ms(w60[i]) / n60, i < 5 ? "," : "\n"); }
    for (int i = 0; i < flat::Flat::M_KINDS; i++) if (fl->miss[i] && n < (int)size - 80) n += snprintf(to + n, size - n, "NOT KNOWN: %s %lu, first in picture %lu (%lx)\n", N[i], (unsigned long)fl->miss[i], (unsigned long)fl->miss_at[i][0], (unsigned long)fl->miss_at[i][1]);
}
bool room_chip(void) { return g_wait; }
float room_free(void) { return linearSpaceFree() / 1048576.0f; }
