/* Draws everything the game sends. From gate6/walk/stage.cpp (steps 8 to 15, stays as it was tested). New here: the models of the whole game, fetched from the SD card when the game reads their file, and thrown out when memory is short.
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
#include "../gate6/lists.h"
#include "../gate6/flat.h"
#include "../gate6/strange.h"
#include "store.h"
#include "all_shbin.h"
using namespace lists;
extern void (*gfx_hook)(int c, u32 chcr, u32 madr, u32 qwc, u32 tadr); extern void (*gfx_sun)(int x, int y, int w, int h, u32 z, u32* seen); extern u32 sun_questions; u32 game_from(void); extern void (*disc_hook)(u32 lsn, u32 n); const u8* gfx_mem(u32 a); extern long frames;      /* gate4/hw.cpp, kernel.cpp */
std::vector<Shown> shown; volatile int room_state = 0; u64 room_waited = 0, room_copying = 0; u32 room_models = 0, room_kb = 0; char room_error[64];
std::vector<Check> room_checks; u32 room_chain = 2166136261u, room_steps = 0, room_missing = 0, room_lists = 0;
static bool emu_like, numbers; static volatile bool g_wait = false;
static u64 t_part[6]; static u32 n_part; static const char* const PART[6] = {"before the models", "after them", "tidying", "waiting for the chip", "shadow bodies", "drawing it"};
static float ms(u64 t) { return (float)((double)t / CPU_TICKS_PER_MSEC); }
static u32 refresh(void) { return C3D_FrameCounter(0); }
/* ---- models */
struct Look { std::vector<C3D_Tex> tex; std::vector<s16> alpha; std::vector<u8> bright, hot; std::vector<s16> face; std::vector<u8*> plain; bool grey = false; };      /* alpha: the corners' own one, if it is the same for the whole draw; else -1. bright: some corners have more than 0x80 = glow; hot: textures with such spots. face: the picture of eyes / mouth that is in the texture now, -1 = the texture's own; plain: that one, kept */
static std::vector<const Model*> models; static std::vector<Look*> looks; static Translator* tr;
/* The memory for the chip is shared by both cores (textures of the general layer on core 2, models on core 0), and libctru does not lock it */
static LightLock mem_lock; static void* chip_alloc(u32 n) { LightLock_Lock(&mem_lock); void* p = linearMemAlign(n, 0x80); LightLock_Unlock(&mem_lock); return p; } static void chip_free(void* p) { LightLock_Lock(&mem_lock); linearFree(p); LightLock_Unlock(&mem_lock); } static u32 chip_space(void) { LightLock_Lock(&mem_lock); const u32 n = linearSpaceFree(); LightLock_Unlock(&mem_lock); return n; }
/* the copies of the game's pictures (flat.h, Pool): the large ones beside the textures, as long as there is room */
static void* picture_take(size_t n) { void* p = n >= 1024 && chip_space() > (6u << 20) ? chip_alloc(n) : NULL; return p ? p : malloc(n); }
static void picture_give(void* p) { if ((u32)p < 0x10000000u) free(p); else chip_free(p); }      /* the heap ends at 0x09C00000 */
/* Models come from sdmc:/kh2/models.bin. The game's thread fetches them (the game waits for the disc then anyway) and hands them over with the next list; core 2 throws out the ones that were not drawn for the longest time */
struct Kept { Model m; Look l; u8* block = nullptr; u32 size = 0, used = 0; bool known = false, here = false; }; static Store store; static std::vector<Kept*> kept; static Handle pack_file;
struct Arrival { u32 id; u8* block; }; static std::vector<Arrival> arrived; static LightLock wish_lock; static std::vector<u32> wishes; static std::vector<u8> asked;      /* wishes: models that the list needs again. asked: fetched and not thrown out since */
static volatile u32 evict_want = 0; static u8* volatile evict_got = nullptr; static LightEvent e_evicted; u32 room_evicted = 0, room_fetched = 0, room_failed = 0; u64 room_fetching = 0; enum { SPARE = 6 << 20 };      /* always left for the textures of the general layer */
static bool pack_read(uint64_t at, uint8_t* to, uint32_t n) { u32 k = 0; return R_SUCCEEDED(FSFILE_Read(pack_file, &k, at, to, n)) && k == n; }
static LightEvent e_work, e_back;      /* for core 2: something new; for the game: something is done */
static LightLock fetch_lock; static std::vector<Arrival> coming;      /* two threads fetch: the reader (models of a file that is being read) and the game's (models that were thrown out). coming: what the reader has; the game gets it when its file is there */
struct Hold { LightLock& l; Hold(LightLock& k) : l(k) { LightLock_Lock(&l); } ~Hold() { LightLock_Unlock(&l); } };
static void fetch(u32 id, std::vector<Arrival>& to)
{
    Hold hold(fetch_lock); if (asked[id]) return; const u64 t = svcGetSystemTick(); const u32 n = store.entries[id].size; u8* b = nullptr;
    if (chip_space() > n + SPARE) b = (u8*)chip_alloc(n); if (!b) { evict_got = nullptr; evict_want = n; LightEvent_Signal(&e_work); while (evict_want) LightEvent_Wait(&e_evicted); b = evict_got; }
    if (!b || !store.read(id, b)) { if (b) chip_free(b); room_failed++; room_fetching += svcGetSystemTick() - t; return; } asked[id] = 1; to.push_back({id, b}); room_fetched++; room_kb += n >> 10; room_fetching += svcGetSystemTick() - t;
}
static void disc_read(u32 lsn, u32) { if (const Store::File* f = store.at(lsn)) for (u32 i = f->first; i < f->first + f->count; i++) fetch(i, arrived); }      /* the game's thread */
void room_fetch(u32 lsn) { if (room_state != 1) return; if (const Store::File* f = store.at(lsn)) for (u32 i = f->first; i < f->first + f->count; i++) fetch(i, coming); } void room_deliver(void) { arrived.insert(arrived.end(), coming.begin(), coming.end()); coming.clear(); }      /* the reader's thread; the game's thread, when the reader is done */
static void take(const Arrival& a, u32 picture)      /* core 2: the model is there */
{
    Kept*& k = kept[a.id]; if (!k) k = new Kept; const u8* b = a.block; const u32 n = store.entries[a.id].size; Model* m = &k->m; Look* l = &k->l; if (!m->use(b)) { chip_free(a.block); room_failed++; return; } k->block = a.block; k->size = n; k->used = picture; k->here = true; m->id = a.id; store.mark(a.id, m); if (m->name.empty()) m->name = store.entries[a.id].name; room_models++;
    l->grey = false; l->tex.assign(m->ntex, C3D_Tex()); l->hot.clear(); l->alpha.clear(); l->bright.clear(); l->face.clear(); static const u8 bpp[] = {32, 24, 16, 16, 16, 16, 16, 8, 8, 8, 4, 4, 4, 8};
    for (u32 i = 0; i < m->ntex; i++) { const Tex& r = m->tex[i]; C3D_Tex* t = &l->tex[i]; memset(t, 0, sizeof(*t)); t->data = (void*)(m->td + r.at); t->fmt = (GPU_TEXCOLOR)r.format; t->size = (u32)r.w * r.h * bpp[r.format] / 8; t->width = r.w; t->height = r.h; t->param = GPU_TEXTURE_MODE(GPU_TEX_2D) | (r.format == GPU_ETC1 ? GPU_TEXTURE_ETC1_PARAM : 0); t->maxLevel = r.levels;
        C3D_TexSetFilter(t, GPU_LINEAR, GPU_LINEAR); C3D_TexSetFilterMipmap(t, GPU_NEAREST); C3D_TexSetLodBias(t, -1);      /* one size sharper: nearest to the PS2, which has only the largest (measured, GATES.md) */
        C3D_TexSetWrap(t, r.ru ? GPU_REPEAT : GPU_CLAMP_TO_EDGE, r.rv & 1 ? GPU_REPEAT : GPU_CLAMP_TO_EDGE); }
    for (u32 i = 0; i < m->ntex; i++) l->hot.push_back(m->tex[i].rv >> 1 & 1);
    for (u32 i = 0; i < m->ndraw; i++) { const u8* v = m->vb + m->draw[i].vb + 15; const u32 st = m->draw[i].scroll & SOFT ? 24 : 16; const u8* const c = v - 3; int al = c[3], most = 0; for (u32 q = 0; q < m->draw[i].nv; q++) { const int x = c[q * st + 3]; most = std::max(most, x); if (x != al) al = -1; } l->alpha.push_back(al); l->bright.push_back(most > 0x80); }
    for (u32 i = 0; i < m->nface; i++) { const FaceSet& f = m->face[i]; u32 z = 0; for (u32 q = 0; q < f.pieces; q++) z += m->piece[f.first + q].size; u8* q = (u8*)malloc(z); l->plain.push_back(q); l->face.push_back(-1); for (u32 w = 0; w < f.pieces; w++) { const FacePiece& x = m->piece[f.first + w]; memcpy(q, m->td + x.at, x.size); q += x.size; } }
    if (m->kind == 3 && m->bones) for (u32 i = 0; i < m->ndraw; i++) { if (m->draw[i].scroll & SOFT) continue; Vertex* v = (Vertex*)(m->vb + m->draw[i].vb); for (u32 q = 0; q < m->draw[i].nv; q++) v[q].p[3] *= 3; }      /* the shader wants the bone's first row, not its number */
    GSPGPU_FlushDataCache(b, n); if (!k->known) { k->known = true; models.push_back(m); looks.push_back(l); tr->add(m); } else tr->back(m);
}
static void evict(u32 picture)      /* core 2, between two pictures: the chip may still draw the last one, so nothing that was drawn in the last pictures goes */
{
    /* free memory in many small holes is no use: models go until the new one fits in one piece */
    const u32 want = evict_want; u8* got = nullptr; auto fits = [&] { if (!got && chip_space() > want + SPARE + (1 << 20)) got = (u8*)chip_alloc(want); return got != nullptr; };
    for (u32 age : {1800, 300, 20}) while (!fits()) { Kept* old = nullptr; for (const Model* m : models) { Kept* k = kept[m->id]; if (k->here && picture - k->used > age && (!old || k->used < old->used)) old = k; } if (!old) break;
        tr->leave(&old->m); for (u8* q : old->l.plain) free(q); old->l.plain.clear(); old->l.face.clear(); old->l.tex.clear(); old->here = false; chip_free(old->block); old->block = nullptr; asked[old->m.id] = 0; room_evicted++; room_kb -= old->size >> 10; room_models--; }
    if (!got && chip_space() > want + (2 << 20)) got = (u8*)chip_alloc(want); evict_got = got; evict_want = 0; LightEvent_Signal(&e_evicted);
}
/* ---- drawing */
struct Prog { shaderProgram_s p; int mvp, grid, uvx, tint, fog, sel, bones, sh, shine, light; }; enum { LIST, BONE, JOINT, SHADE, FLAT, MIRROR, MIRROR_JOINT, LIGHT, LIGHT_JOINT, GLOW, PROGS }; static DVLB_s* shaders; static Prog pr[PROGS]; static C3D_AttrInfo attr, attr_soft;      /* one file with all programs: changing between them is only a few words for the chip */
static void progs(void)
{
    shaders = DVLB_ParseFile((u32*)all_shbin, all_shbin_size); for (int i = 0; i < PROGS; i++) { Prog* p = &pr[i]; shaderProgramInit(&p->p); shaderProgramSetVsh(&p->p, &shaders->DVLE[i]); auto at = [&](const char* s) { return (int)shaderInstanceGetUniformLocation(p->p.vertexShader, s); }; p->mvp = at("mvp"); p->grid = at("grid"); p->uvx = at("uvx"); p->tint = at("tint"); p->fog = at("fog"); p->sel = at("sel"); p->bones = at("bones"); p->sh = at("sh"); p->shine = at("shine"); p->light = at("light"); }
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
/* the third colour stage: alpha 238 -> 255. Only for the models; everything else must find it switched off, or the whole picture counts as glowing */
static void whole(bool on) { static int is = -1; if (is == on) return; is = on; C3D_TexEnv* e = C3D_GetTexEnv(2); C3D_TexEnvInit(e); if (on) { C3D_TexEnvColor(e, 18u << 24); C3D_TexEnvSrc(e, C3D_Alpha, GPU_PREVIOUS, GPU_CONSTANT, GPU_PREVIOUS); C3D_TexEnvFunc(e, C3D_Alpha, GPU_MULTIPLY_ADD); } }
#include "layer.h"
#include "shades.h"
/* own_alpha: the corners' alpha is needed (mixed with the background, or glowing, and not the same everywhere), so the fog is one value for the whole draw. glows: 0 no; 1 the texture has bright spots (its 0x80 is stored as 119, more as 255); 2 the corners are bright; 3 like 1, but mixed with the background: there 0x80 has to be "all of it" (119 -> 255), and the bright spots do not glow. With 1 and 2 the picture gets the alpha as it is, else half of it (255 = "1" = 0x80) */
static void settings(const State& s, bool own_alpha, int glows)
{
    static const GPU_TESTFUNC T[8] = {GPU_NEVER, GPU_ALWAYS, GPU_LESS, GPU_LEQUAL, GPU_EQUAL, GPU_GEQUAL, GPU_GREATER, GPU_NOTEQUAL}, Z[4] = {GPU_NEVER, GPU_ALWAYS, GPU_GEQUAL, GPU_GREATER}; const u32 al = s.alpha & 0xFF, ref = s.test >> 4 & 0xFF; const GPU_BLENDFACTOR A = glows == 1 || glows == 2 ? GPU_ONE : GPU_CONSTANT_ALPHA;
    C3D_AlphaTest(s.test & 1, T[s.test >> 1 & 7], glows == 1 ? ref * 119 / 128 : glows == 2 ? ref : std::min<u32>(255, ref * 255 / 128)); C3D_DepthTest(true, Z[s.test >> 17 & 3], (GPU_WRITEMASK)(((s.frame >> 32 & 0xFFFFFF) == 0xFFFFFF ? 0 : 7) | (s.frame >> 56 == 0xFF ? 0 : 8) | (s.zbuf >> 32 & 1 ? 0 : 16)));      /* the clouds leave the alpha of the glowing sky alone */
    if (al == 0x44 || al == 0x48 || al == 0x42) blend(al == 0x42 ? GPU_BLEND_REVERSE_SUBTRACT : GPU_BLEND_ADD, GPU_SRC_ALPHA, al == 0x44 ? GPU_ONE_MINUS_SRC_ALPHA : GPU_ONE, A, GPU_ZERO); else blend(GPU_BLEND_ADD, GPU_ONE, GPU_ZERO, A, GPU_ZERO);
    C3D_TexEnv* e = C3D_GetTexEnv(0); C3D_TexEnvInit(e); C3D_TexEnvSrc(e, C3D_RGB, GPU_TEXTURE0, GPU_PRIMARY_COLOR, GPU_PRIMARY_COLOR); C3D_TexEnvSrc(e, C3D_Alpha, GPU_TEXTURE0, own_alpha ? GPU_PRIMARY_COLOR : GPU_CONSTANT, GPU_PRIMARY_COLOR); C3D_TexEnvFunc(e, C3D_Both, GPU_MODULATE); C3D_TexEnvScale(e, C3D_RGB, GPU_TEVSCALE_2); C3D_TexEnvScale(e, C3D_Alpha, glows == 2 ? GPU_TEVSCALE_1 : glows == 3 ? GPU_TEVSCALE_4 : GPU_TEVSCALE_2);      /* 0x80 is "1" on the PS2 */
    e = C3D_GetTexEnv(1); C3D_TexEnvInit(e); C3D_TexEnvSrc(e, C3D_RGB, GPU_PREVIOUS, GPU_CONSTANT, own_alpha ? GPU_CONSTANT : GPU_PRIMARY_COLOR); C3D_TexEnvOpRgb(e, GPU_TEVOP_RGB_SRC_COLOR, GPU_TEVOP_RGB_SRC_COLOR, GPU_TEVOP_RGB_SRC_ALPHA); C3D_TexEnvFunc(e, C3D_RGB, GPU_INTERPOLATE);
    whole(glows == 3);
}
static void constants(u32 alpha, u32 fog) { static u32 a, f; C3D_TexEnv* e = C3D_GetTexEnv(0); if (e->color != (a = alpha << 24)) C3D_TexEnvColor(e, a); e = C3D_GetTexEnv(1); if (e->color != (f = fog)) C3D_TexEnvColor(e, f); }
static u32 index_of(const Model* m) { return m->slot; }
static void corners_of(const Model* m, const Draw& d) { C3D_BufInfo bi; BufInfo_Init(&bi); if (d.scroll & SOFT) BufInfo_Add(&bi, m->vb + d.vb, 24, 5, 0x43210); else BufInfo_Add(&bi, m->vb + d.vb, 16, 3, 0x210); C3D_SetBufInfo(&bi); }
static void bones_of(const Picture& p, const Call& c, const Draw& d, const Prog* q)
{
    C3D_FVec* o = C3D_FVUnifWritePtr(GPU_VERTEX_SHADER, q->bones, d.nbones * 3);
    for (int i = 0; i < d.nbones; i++)
    {
        const float* B = &p.bone[(c.bones + d.bone[i]) * 16]; if (!(d.scroll & SOFT)) { for (int r = 0; r < 3; r++) *o++ = FVec4_New(B[r], B[4 + r], B[8 + r], B[12 + r]); continue; }
        const float* I = c.m->inv + d.bone[i] * 12; for (int r = 0; r < 3; r++) { float v[4]; for (int k = 0; k < 4; k++) v[k] = I[k * 3] * B[r] + I[k * 3 + 1] * B[4 + r] + I[k * 3 + 2] * B[8 + r]; *o++ = FVec4_New(v[0], v[1], v[2], v[3] + B[12 + r]); }
    }
}
static void draw(const Picture& p)
{
    C3D_FrameDrawOn(scene); C3D_SetViewport(0, 0, now_c.w, now_c.h); C3D_BlendingColor(0x80000000u); C3D_SetScissor(GPU_SCISSOR_DISABLE, 0, 0, 0, 0); int block = -1, state = -1, kind = -1, cull = -1, mode = -1; u32 light = ~0u; const C3D_Tex* tex = NULL; C3D_Mtx m; Prog* q = NULL; size_t ground = 0;
    auto grounds = [&](u32 upto) { const size_t a = ground; while (ground < p.ground.size() && p.ground[ground].before <= upto) ground++; if (ground > a) { whole(false); shades_on(p, a, ground); block = state = kind = cull = -1; tex = NULL; } };
    for (u32 n = 0; n < p.calls.size(); n++)
    {
        grounds(n); const Call& c = p.calls[n]; const Draw& d = c.m->draw[c.draw]; Look& l = *looks[index_of(c.m)]; const State& s = p.states[c.state]; const Block& b = p.blocks[c.block]; const u32 al = s.alpha & 0xFF; const bool solid = al != 0x44 && al != 0x48 && al != 0x42; const int va = l.alpha[c.draw], glows = l.hot[d.tex] ? solid ? 1 : 3 : l.bright[c.draw] && solid ? 2 : 0; const bool oa = va < 0 && (!solid || glows == 2);
        const int k = c.m->kind == 3 && c.m->bones ? d.scroll & SHINE ? MIRROR_JOINT : d.scroll & LIT ? d.scroll & SOFT ? LIGHT_JOINT : LIGHT : d.scroll & SOFT ? JOINT : BONE : d.scroll & SHINE ? MIRROR : LIST; if (k != kind) { kind = k; q = &pr[k]; C3D_BindProgram(&q->p); C3D_SetAttrInfo(k == JOINT || k == MIRROR_JOINT || k == LIGHT_JOINT ? &attr_soft : &attr); block = -1; mode = -1; light = ~0u; }
        if (c.state != state || (oa | glows << 1) != mode) { if (state < 0 || p.states[state].xyoffset != s.xyoffset) block = -1; settings(s, oa, glows); state = c.state; mode = oa | glows << 1; set4(q->sel, oa, !oa, 0, 0); }
        if (c.block != block) { block = c.block; camera(b, s, &m); C3D_FVUnifMtx4x4(GPU_VERTEX_SHADER, q->mvp, &m); set4(q->tint, b.tint[0] / 32640.f, b.tint[1] / 32640.f, b.tint[2] / 32640.f, b.tint[3] / 32640.f); set4(q->fog, b.fog[0] / 255, b.fog[1] / 255, b.fog[2] / 255, b.fog[3] / 255); }
        u32 fog = s.fogcol & 0xFFFFFF, alpha = 0; if (oa) { const float w = d.grid[0] * b.m[3] + d.grid[1] * b.m[7] + d.grid[2] * b.m[11] + b.m[15]; fog |= (u32)std::max(0.f, std::min(255.f, std::max(b.fog[2], std::min(b.fog[3], b.fog[0] * w + b.fog[1])))) << 24; } else alpha = std::min<u32>(255, (va < 0 ? 128 : va) * b.tint[3] / 128); constants(alpha, fog);
        if (d.cull != cull) { cull = d.cull; C3D_CullFace(cull ? GPU_CULL_BACK_CCW : GPU_CULL_NONE); }
        C3D_Tex* t = &l.tex[d.tex]; if (t != tex) { C3D_TexBind(0, t); tex = t; }
        set4(q->grid, d.grid[0], d.grid[1], d.grid[2], d.grid[3]); const bool still = d.scroll & SHINE; set4(q->uvx, d.uv[0], d.uv[1], d.uv[2] + (still ? 0 : c.du * d.uv[0]), d.uv[3] + (still ? 0 : c.dv * d.uv[1])); if (d.scroll & SHINE) { const float* v = &p.shine[c.shine]; set4(q->shine, v[0], v[1], v[2], v[3]); set4(q->shine + 1, v[4], v[5], v[6], v[7]); } if (d.scroll & LIT && c.shine != light) { light = c.shine; for (int i = 0; i < 6; i++) { const float* v = &p.shine[c.shine + i * 4]; set4(i < 2 ? q->shine + i : q->light + i - 2, v[0], v[1], v[2], v[3]); } } if (k != LIST && k != MIRROR) bones_of(p, c, d, q);
        corners_of(c.m, d); C3D_DrawElements(GPU_TRIANGLES, c.count, C3D_UNSIGNED_SHORT, c.m->ib + c.first); st_draws++; st_tris += c.count / 3;
        if (glows == 3 && s.frame >> 56 != 0xFF)      /* once more, only the alpha of the bright spots: they glow */
        {
            whole(false); C3D_TexEnvScale(C3D_GetTexEnv(0), C3D_Alpha, GPU_TEVSCALE_2); C3D_AlphaTest(true, GPU_GREATER, 180); C3D_DepthTest(true, GPU_GEQUAL, GPU_WRITE_ALPHA); blend(GPU_BLEND_ADD, GPU_ONE, GPU_ZERO, GPU_ONE, GPU_ZERO);
            C3D_DrawElements(GPU_TRIANGLES, c.count, C3D_UNSIGNED_SHORT, c.m->ib + c.first); st_draws++; mode = -1;
        }
    }
    grounds(~0u); whole(false);
}
/* eyes and mouths: the pieces of the textures that are not as in this picture. Only between two pictures, when the chip is done */
static Picture pics[flat::SCENES];      /* the scenes of a picture */
static void greyen(u8* p, u32 n, u32 step)      /* Timeless River: the game takes the colours out of everything it loads there (0x1319D8: 0.299 red + 0.596 green + 0.211 blue, the numbers of the game; together a bit more than 1). The same for finished ETC1 blocks: only their two base colours change, the brightness steps in them stay */
{
    auto y = [](u32 r, u32 g, u32 b) { return std::min<u32>(255, (19609 * r + 39040 * g + 13825 * b + 32768) >> 16); };
    for (p += step - 8; n >= step; p += step, n -= step)
    {
        u32 h; memcpy(&h, p + 4, 4); u32 a, b; const u32 r = h >> 24, g = h >> 16 & 255, l = h >> 8 & 255;
        if (h & 2) { auto one = [](u32 c) { c &= 31; return c << 3 | c >> 2; }; auto two = [&](u32 c) { return one((c >> 3) + ((c & 7) ^ 4) - 4); }; a = y(one(r >> 3), one(g >> 3), one(l >> 3)); b = y(two(r), two(g), two(l)); } else { a = y((r >> 4) * 17, (g >> 4) * 17, (l >> 4) * 17); b = y((r & 15) * 17, (g & 15) * 17, (l & 15) * 17); }
        const int A = (a * 31 + 127) / 255, B = (b * 31 + 127) / 255; int d = B - A; u32 c; if (h & 2) d = std::max(-4, std::min(3, d)); if (d >= -4 && d <= 3) { c = A << 3 | (d & 7); h |= 2; } else { c = (a * 15 + 127) / 255 << 4 | (b * 15 + 127) / 255; }
        h = (h & 255) | c * 0x01010100u; memcpy(p + 4, &h, 4);
    }
}
u32 greyed = 0, coloured = 0;
static void papers(const Picture& p)      /* between two pictures, when the chip is done */
{
    static std::vector<const Model*> todo; todo.clear(); for (auto& c : p.calls) if (!c.m->absent && c.m->grey != kept[c.m->id]->l.grey && std::find(todo.begin(), todo.end(), c.m) == todo.end()) todo.push_back(c.m);
    for (const Model* m : todo)
    {
        Kept& k = *kept[m->id]; Look& l = k.l; u8* td = const_cast<u8*>(m->td);
        if (m->grey) { for (u32 i = 0; i < m->ntex; i++) greyen(td + m->tex[i].at, m->tex[i].size, m->tex[i].format == GPU_ETC1 ? 8 : 16); greyed++; }
        else { if (LightLock_TryLock(&fetch_lock)) continue;      /* never wait here: who holds it may be waiting for this core to make room */
            const bool ok = store.part(m->id, m->td - k.block, td, m->ntd); LightLock_Unlock(&fetch_lock); if (!ok) continue; std::fill(l.face.begin(), l.face.end(), -1); coloured++; }      /* the same model in another world: its colours once more from the card */
        l.grey = m->grey; GSPGPU_FlushDataCache(td, m->ntd);
    }
}
static void faces(const Picture& p)
{
    for (u32 i = 0; i < models.size(); i++)
    {
        const Model& m = *models[i]; if (!m.nface || m.absent) continue; bool there = false; for (auto& c : p.calls) if (c.m == &m) { there = true; break; } if (!there) continue;
        for (u32 k = 0; k < m.nface; k++)
        {
            int want = -1; for (auto& x : p.looks) if (x.m == &m && x.face == k) want = x.picture; if (want == looks[i]->face[k]) continue; looks[i]->face[k] = want; const FaceSet& f = m.face[k]; const u8* q = looks[i]->plain[k]; const u16* ix = m.face_index + f.index + std::max(0, want) * f.pieces; u32 lo = ~0u, hi = 0;
            for (u32 n = 0; n < f.pieces; n++) { const FacePiece& x = m.piece[f.first + n]; memcpy(const_cast<u8*>(m.td) + x.at, want < 0 ? q : m.face_data + ix[n] * 32, x.size); if (looks[i]->grey) greyen(const_cast<u8*>(m.td) + x.at, x.size, x.size == 64 ? 16 : 8); q += x.size; lo = std::min(lo, x.at); hi = std::max(hi, x.at + x.size); }
            if (hi > lo) GSPGPU_FlushDataCache(m.td + lo, hi - lo);
        }
    }
}
/* The sun: the game asks for the depth around it every few steps. It asks when the models of a picture are drawn and its windows and effects are not (those write depth, too): the graphics chip makes the copy between the two. An answer is one or two steps old */
static struct Sun { int x, y, w, h; long picture; int cw, ch; } sun_ask, sun_way, sun_have = {0, 0, 0, 0, -1000, 240, 320}; static volatile bool sun_new = false; static bool sun_moving = false; static u32* sun_mem; static u32 sun_z[256]; static LightLock sun_lock; u32 sun_asked = 0, sun_seen = 0; enum { SUN_ROWS = 5 };
static void sun_spot(const Sun& s, int i, int* px, int* py) { const int x = std::min(511, s.x + i % s.w), y = std::min(415, s.y + i / s.w); *px = (int)(s.cw - (y + .5f) * s.cw / 416); *py = 511 - (int)(s.ch - (x + .5f) * s.ch / 512); }      /* the picture lies on its side, the lines in memory run from top to bottom */
static void sun_answer(int x, int y, int w, int h, u32 z, u32* seen)
{
    LightLock_Lock(&sun_lock); if (frames - sun_have.picture < 60) for (int i = 0; i < w * h; i++) if (sun_z[(i / w) * sun_have.h / h * sun_have.w + (i % w) * sun_have.w / w] < z) { seen[i >> 5] |= 1u << (i & 31); sun_seen++; }
    sun_asked += w * h; sun_ask = {x, y, w, h, frames, 240, 320}; sun_new = true; LightLock_Unlock(&sun_lock);
}
static void sun_fetch(void)      /* directly after C3D_FrameBegin: the chip is done with the picture before */
{
    if (sun_moving) { sun_moving = false; GSPGPU_InvalidateDataCache(sun_mem, SUN_ROWS * 1024); int bx, by; sun_spot(sun_way, 0, &bx, &by); int ex, ey; sun_spot(sun_way, sun_way.w * sun_way.h - 1, &ex, &ey); bx = std::min(ex >> 3, 28); by >>= 3; LightLock_Lock(&sun_lock);
        for (int i = 0; i < sun_way.w * sun_way.h; i++) { int px, py; sun_spot(sun_way, i, &px, &py); static const u8 M[8] = {0, 1, 4, 5, 16, 17, 20, 21}; const int tx = std::min((px >> 3) - bx, 3), ty = std::min((py >> 3) - by, SUN_ROWS - 1); sun_z[i] = (sun_mem[ty * 256 + tx * 64 + M[px & 7] + 2 * M[py & 7]] & 0xFFFFFF) / 8; } sun_have = sun_way; LightLock_Unlock(&sun_lock); }
}
static void sun_order(void)      /* between the models and the layer */
{
    if (sun_new && !sun_moving) { LightLock_Lock(&sun_lock); sun_way = sun_ask; sun_way.cw = now_c.w; sun_way.ch = now_c.h; sun_new = false; LightLock_Unlock(&sun_lock); int bx, by, ex, ey; sun_spot(sun_way, 0, &bx, &by); sun_spot(sun_way, sun_way.w * sun_way.h - 1, &ex, &ey); const int tx = std::min(ex >> 3, 28), ty = by >> 3, rows = std::min<int>(SUN_ROWS, 64 - ty);
        GSPGPU_FlushDataCache(sun_mem, SUN_ROWS * 1024); C3D_SyncTextureCopy((u32*)scenes[0]->frameBuf.depthBuf + ty * 2048 + tx * 64, GX_BUFFER_DIM(1024 >> 4, (8192 - 1024) >> 4), sun_mem, GX_BUFFER_DIM(1024 >> 4, 0), rows * 1024, 8); sun_moving = true; }
}
static void frame(int scenes_n, Shown* rec, bool again = false)      /* scenes_n: how many scenes this picture has (pics), 0: only windows and effects */
{
    static u32 before = ~0u; { bool any = false; for (int k = 0; k < std::max(1, scenes_n); k++) any |= !outs[k].b.empty() || (scenes_n && !pics[k].calls.empty()); if (!any && movie_now < 0) return; }      /* never an empty picture: that can stop the chip */
    g_wait = true; const u64 t_ = svcGetSystemTick(); C3D_FrameBegin(0); t_part[3] += svcGetSystemTick() - t_; g_wait = false; sun_fetch(); for (int k = 0; k < scenes_n; k++) papers(pics[k]); if (scenes_n) faces(pics[scenes_n - 1]); if (before < shown.size()) shown[before].gpu = C3D_GetDrawingTime(); before = rec ? rec - shown.data() : ~0u; if (!again) { float work = 0; for (int k = 0; k < std::max(1, scenes_n); k++) work += layers(outs[k]) + layers(outs[UNDER + k]); choose_cut(work, rate_sixty); next_scene(); }
    C3D_RenderTargetClear(wide_now ? top8 : top, C3D_CLEAR_COLOR, 0x000000FF, 0); C3D_RenderTargetClear(glow_[0], C3D_CLEAR_COLOR, 0, 0); C3D_RenderTargetClear(scene, C3D_CLEAR_ALL, 0x00000080, 0);
    u32 *c0 = NULL, *c1 = NULL, cz, co = 0; if (g_dump) { GPUCMD_GetBuffer(&c0, &cz, &co); c0 += co; } u64 t = svcGetSystemTick(); layer_begin(std::max(1, scenes_n)); st_draws = st_tris = 0; float build = 0, flat_ = 0; u32 fd = 0;
    for (int k = 0; k < std::max(1, scenes_n); k++)
    {
        const bool fig = scenes_n && figure[k]; if (k && !fig && !menu[k]) C3D_RenderTargetClear(scene, C3D_CLEAR_ALL, 0x00000080, 0); if (scenes_n && !outs[UNDER + k].b.empty()) { layer_draw(UNDER + k, false); fd += fl_draws; }
        if (scenes_n) { const Picture& p = pics[k]; shades_make(p); t_part[4] += svcGetSystemTick() - t; C3D_RenderTarget* const at = scene; if (fig) { fig_c = now_c; scene = fig_; C3D_RenderTargetClear(scene, C3D_CLEAR_ALL, 0, 0); } draw(p); scene = at; if (k == scenes_n - 1 && !fig && !p.calls.empty()) sun_order(); }      /* a figure: into its own picture, the windows lay it over the rest */
        const u64 t1 = svcGetSystemTick(); layer_draw(k, k == std::max(1, scenes_n) - 1); const u64 t2 = svcGetSystemTick(); t_part[5] += t2 - t1; build += ms(t1 - t); flat_ += ms(t2 - t1); t = t2; fd += fl_draws;
    }
    if (g_dump) GPUCMD_GetBuffer(&c1, &cz, &co); C3D_FrameEnd(GX_CMDLIST_FLUSH); if (rec) { rec->build = build; rec->flat += flat_; rec->draws = st_draws + fd; u32 v = 0; for (auto& o : outs) v += o.v.size(); rec->tris = st_tris + v / 3; }
    if (g_dump) { char fn[48]; snprintf(fn, sizeof(fn), FOLDER "cmd_%d.bin", g_dump); g_dump = 0; if (scenes_n < 2) if (FILE* f = fopen(fn, "wb")) { fwrite(c0, 4, c1 + co - c0, f); fclose(f); } }
}
static void bmp(u32 picture)      /* emulator only: the owner's card needs seconds for every new 32 KB */
{
    u16 w, h; const u8* fb = gfxGetFramebuffer(GFX_TOP, GFX_LEFT, &w, &h); GSPGPU_InvalidateDataCache(fb, w * h * 3); char fn[64]; snprintf(fn, sizeof(fn), FOLDER "pic_%lu.bmp", (unsigned long)picture); FILE* f = fopen(fn, "wb"); if (!f) return; const u32 row = 3 * h, size = 54 + row * 240; u8 hd[54] = {'B', 'M'};
    auto p32 = [&](int o, u32 v) { memcpy(hd + o, &v, 4); }; p32(2, size); p32(10, 54); p32(14, 40); p32(18, h); p32(22, 240); hd[26] = 1; hd[28] = 24; static u8 line[2400]; fwrite(hd, 1, 54, f); for (int y = 0; y < 240; y++) { for (int x = 0; x < h; x++) memcpy(line + 3 * x, fb + (x * 240 + y) * 3, 3); fwrite(line, 1, row, f); } fclose(f);
}
/* ---- the two sides. Two pictures in turn: the game fills one, core 2 draws the other */
struct Side { flat::Feed feed; std::vector<Arrival> arrived; Settings given; volatile bool extra = false; u32 chcr, madr, qwc, tadr, from; volatile bool listed = false, closed = false; }; static Side side[2]; static int cur = 0; static Settings sent; static u64 scene_regs[flat::SCENES][128], scene_first[flat::SCENES][128]; static flat::Feed odd[flat::SCENES];      /* odd: pieces of no known model, see gate6/strange.h; scene_first: the settings when that list begins */ static std::vector<u32> shots; static u32 last_refresh = 0; static long now_ = -1;
static void wait_back(volatile bool& until_false) { const u64 t = svcGetSystemTick(); while (until_false) LightEvent_Wait(&e_back); room_waited += svcGetSystemTick() - t; }
static void blind(flat::Feed& f) { flat::Out& out = outs[0]; fl->blind = true; out.clear(); fl->run(f, out); out.clear(); if (pool.bytes > pool.limit) pool.tidy(*fl); pool.now++; fl->blind = false; }
struct Truncate { u32 old; Truncate() { asm volatile("vmrs %0, fpscr" : "=r"(old)); asm volatile("vmsr fpscr, %0" :: "r"(0x03C00000)); } ~Truncate() { asm volatile("vmsr fpscr, %0" :: "r"(old)); } };      /* effects: numbers are cut towards zero, as on the PS2 (the game's thread does that all the time) */
u32 room_rolled = 0;      /* lists that came after the clock went on */
static void next_picture(void)      /* the first thing of a new picture has come: the one before is complete */
{
    Side& s = side[cur]; if (!s.feed.w.empty() || s.feed.mains || movie_now >= 0) { if (now_ < SHOW_FROM) { blind(s.feed); s.feed.clear(); } else { s.closed = true; LightEvent_Signal(&e_work); cur ^= 1; wait_back(side[cur].closed); } } now_ = frames; side[cur].feed.picture = frames; intake.to = &side[cur].feed;
}
static void hook(int c, u32 chcr, u32 madr, u32 qwc, u32 tadr)      /* the game's thread */
{
    const u64 t = svcGetSystemTick(), w = room_waited; static long main_f = -1;
    /* A picture of the game begins when it shows the one before (this list, always its first). Not with the clock: while a place's name is on the screen a step takes longer than 1/60 s, and its windows and effects come in the next one; shown as a picture of their own they flicker */
    if (const bool flip = c == 2 && (tadr ? tadr : madr) == 0x349F00; frames != now_ && (flip || now_ < 0 || frames - now_ > 8)) next_picture(); else if (frames != now_) room_rolled++; Side& s = side[cur]; const bool show = frames >= SHOW_FROM;
    if (c == 15) intake.keep(madr, qwc & 0xFFFF, qwc >> 16, chcr);
    else if (c == 12) { LightLock_Lock(&pool_lock); intake.gif(madr, gfx_mem(madr), qwc); LightLock_Unlock(&pool_lock); }
    else if (c == 2) { Chain ch(gfx_mem, chcr, madr, qwc, tadr); Piece p; LightLock_Lock(&pool_lock); while (ch(p)) { sent.feed(p.data, p.qwc); intake.gif(p.addr, p.data, p.qwc); } LightLock_Unlock(&pool_lock); if (!show || sent.s.size() > 2000) { static u64 v[256]; static bool has[256]; memset(has, 0, sizeof(has)); for (auto& o : sent.s) v[o.r] = o.v, has[o.r] = true; sent.s.clear(); for (u32 i = 0; i < 256; i++) if (has[i]) { if (show) sent.s.push_back({(u8)i, v[i]}); else tr->set(i, v[i]); } } }
    else if (c == 1 && flat::scene_list(game_from()))      /* a scene's models; mostly one in a picture. All other lists of the vector unit are effects */
    {
        if (now_ == main_f) wait_back(s.listed); main_f = now_; wait_back(side[cur ^ 1].listed);      /* the list before is read; now the game may write over it */
        { LightLock_Lock(&wish_lock); std::vector<u32> w2; w2.swap(wishes); LightLock_Unlock(&wish_lock); for (u32 id : w2) fetch(id, arrived); } s.arrived.insert(s.arrived.end(), arrived.begin(), arrived.end()); arrived.clear();
        s.feed.models(); if (show) { s.given.s.swap(sent.s); sent.s.clear(); s.chcr = chcr; s.madr = madr; s.qwc = qwc; s.tadr = tadr; s.from = game_from(); s.listed = true; LightEvent_Signal(&e_work); if (s.from == flat::FIGURE) wait_back(s.listed); }      /* that menu has only one list and writes over it in every picture: wait until it is read */
    }
    else if (c == 1 && show) { Chain ch(gfx_mem, chcr, madr, qwc, tadr); Piece p; intake.list(); room_lists++; while (ch(p)) { if (chcr & 0x40) intake.vif(p.tag + 2, 8); intake.vif(p.data, p.qwc * 16); } }
    room_copying += svcGetSystemTick() - t - (room_waited - w);
}
Took* took = NULL; u32 took_n = 0, room_game = 0, room_blocked = 0; volatile u32 room_drawn = 0; u64 w60[6]; u32 n60 = 0; static u64 w60_t; static void w60_part(int k) { const u64 t = svcGetSystemTick(); if (rate_sixty && w60_t) w60[k] += t - w60_t; w60_t = t; } u64 room_busy = 0; u32 room_refresh(void) { return refresh(); }
/* HOME button and the end: between two pictures the thread stands still, so that nobody draws while the chip belongs to the home menu */
static volatile bool r_hold = false, r_leave = false, r_idle = false; static Thread r_th = NULL;
static void room_main(void*)
{
    C3D_Init(6 << 20); progs(); const bool targets = layer_start() && shades_start(); 
    if (targets) for (C3D_RenderTarget* r : {kept_, copy_, fig_, glow_[1], scenes[0], scenes[1]}) C3D_RenderTargetClear(r, C3D_CLEAR_COLOR, 0x00000080, 0); else strcpy(room_error, "no graphics memory");
    tr = new Translator(gfx_mem); bool ok = targets; if (ok && !store.open(FOLDER "models.idx")) { strcpy(room_error, "missing on the SD card: kh2/models.idx"); ok = false; }
    if (ok && R_FAILED(FSUSER_OpenFileDirectly(&pack_file, ARCHIVE_SDMC, fsMakePath(PATH_EMPTY, ""), fsMakePath(PATH_ASCII, "/kh2/models.bin"), FS_OPEN_READ, 0))) { strcpy(room_error, "missing on the SD card: kh2/models.bin"); ok = false; } store.get = pack_read; kept.assign(store.entries.size(), nullptr); asked.assign(store.entries.size(), 0);
    shown.reserve(STEPS + 8); room_checks.reserve(1024); if (emu_like) if (FILE* s = fopen(FOLDER "cut.txt", "r")) { if (fscanf(s, "%d", &cut_forced) != 1 || cut_forced >= CUTS_N) cut_forced = -1; fclose(s); } if (emu_like) if (FILE* s = fopen(FOLDER "shots.txt", "r")) { u32 v; while (fscanf(s, "%lu", (unsigned long*)&v) == 1) shots.push_back(v); fclose(s); }
    if (!ok) { room_state = 2; return; } LightLock_Init(&sun_lock); sun_mem = (u32*)linearMemAlign(SUN_ROWS * 1024, 128); if (sun_mem) gfx_sun = sun_answer; intake.to = &side[0].feed; gfx_hook = hook; disc_hook = disc_read; room_state = 1; u32 before = 0;
    for (int i = 0;; i ^= 1)
    {
        Side& s = side[i]; Shown r = {}; int mains = 0; w60_part(5);
        for (;;)      /* the game's lists, as they come, until the picture is complete */
        {
            if (evict_want) { evict(before); continue; } if (r_hold) { r_idle = true; if (r_leave) return; LightEvent_WaitTimeout(&e_work, 5000000); continue; } if (!s.listed) { if (s.closed && !s.listed) break; LightEvent_Wait(&e_work); continue; }
            w60_part(mains ? 2 : 0); const u64 t = svcGetSystemTick(); if (mains == flat::SCENES) { for (int k = 0; k + 1 < flat::SCENES; k++) std::swap(pics[k], pics[k + 1]), memcpy(scene_regs[k], scene_regs[k + 1], sizeof(scene_regs[0])), memcpy(scene_first[k], scene_first[k + 1], sizeof(scene_first[0])), std::swap(odd[k], odd[k + 1]), figure[k] = figure[k + 1], menu[k] = menu[k + 1], odd_first[k] = odd_first[k + 1]; mains--; }
            Picture& pic = pics[mains]; for (auto& a : s.arrived) take(a, before); s.arrived.clear(); for (auto& o : s.given.s) tr->set(o.r, o.v); memcpy(scene_first[mains], tr->regs(), sizeof(scene_first[0])); tr->target = flat::scene_target(s.from, tr->regs()[0x4C]); figure[mains] = tr->target == 0x140; menu[mains] = s.from == flat::FIGURE && !figure[mains]; tr->run_list(Chain(gfx_mem, s.chcr, s.madr, s.qwc, s.tadr), pic); flat::strange(Chain(gfx_mem, s.chcr, s.madr, s.qwc, s.tadr), pic.unknown_at, odd[mains]); odd_first[mains] = pic.first_unknown; memcpy(scene_regs[mains++], tr->regs(), sizeof(scene_regs[0])); r.list += ms(svcGetSystemTick() - t); for (auto* v : {&pic.calls, &pic.bodies}) for (auto& c : *v) kept[c.m->id]->used = before; if (!tr->wanted.empty()) { LightLock_Lock(&wish_lock); for (auto* m : tr->wanted) wishes.push_back(m->id); LightLock_Unlock(&wish_lock); tr->wanted.clear(); } r.bad += pic.unknown + pic.missing_bones; s.listed = false; LightEvent_Signal(&e_back); w60_part(1);
        }
        w60_part(2); const u32 p = r.picture = s.feed.picture; u64 t = svcGetSystemTick(); fl->picture = p; for (auto& o : outs) o.clear(); u64 a = svcGetSystemTick(), b; auto part = [&](int k) { b = svcGetSystemTick(); t_part[k] += b - a; a = b; }; n_part++; { Truncate cut; fl->figure = false; fl->run(s.feed, outs[mains ? UNDER : 0], 0, mains ? s.feed.at[0] : ~0u); if (mains && !flat::under(outs[UNDER])) outs[UNDER].clear(); part(0); for (int k = 0; k < mains; k++) { outs[k].clear(); fl->figure = figure[k]; if (!odd[k].w.empty()) { fl->adopt(scene_first[k]); fl->run(odd[k], outs[odd_first[k] ? UNDER + k : k]); } fl->adopt(scene_regs[k]); fl->run(s.feed, outs[k], s.feed.at[k], k + 1 < mains ? s.feed.at[k + 1] : ~0u); } part(1); }
        if (pool.bytes > pool.limit) { LightLock_Lock(&pool_lock); pool.tidy(*fl); LightLock_Unlock(&pool_lock); } pool.now++; s.feed.clear(); s.closed = false; LightEvent_Signal(&e_back); part(2); r.flat = ms(svcGetSystemTick() - t); if (!mains && outs[0].b.empty()) continue;
        t = svcGetSystemTick(); r.sixty = rate_sixty; if (!r.sixty && numbers) { for (int k = 0; k < std::max(1, mains); k++) { if (mains) r.number = k ? r.number * 31 + number(pics[k], models) : number(pics[0], models); r.flats = k ? r.flats * 31 + flat::number(outs[k], *fl) : flat::number(outs[0], *fl); if (!outs[UNDER + k].b.empty()) r.flats = r.flats * 31 + flat::number(outs[UNDER + k], *fl); } } r.check = ms(svcGetSystemTick() - t); room_busy += (u64)((r.list + r.flat) * CPU_TICKS_PER_MSEC);
        const u32 want = std::min<u32>(2, std::max<u32>(1, p - before)); before = p; w60_part(3); n60 += rate_sixty;
        static bool on = false; static u32 p0 = 0, r0 = 0; if (r.sixty)      /* 60: every picture has its place on the real clock. After a slow one the next comes as soon as it is ready, otherwise nothing would ever be caught up */
        {
            long late = (long)(refresh() - r0) - (long)(p - p0); if (!on || late < -6 || late > 8) { p0 = p; r0 = refresh() + 1; late = 0; } rate_behind = late >= 2;      /* two refreshes late: the game's next steps take two, so it keeps its speed */
            while ((long)(refresh() - r0) < (long)(p - p0) || refresh() == last_refresh) gspWaitForVBlank();
        }
        else while (refresh() - last_refresh < want) gspWaitForVBlank();
        if (!r.sixty) rate_behind = false; on = r.sixty; w60_part(4); const u32 now = refresh(); r.gap = !last_refresh ? want : std::min<u32>(999, now - last_refresh); last_refresh = now;
        if (took) { Took& k = took[took_n++ % TOOK]; auto b = [](float v) { return (u8)std::min(255.f, v * 10 + .5f); }; k = {p | (u32)r.sixty << 31, (u16)std::min<u32>(65535, __atomic_exchange_n(&room_game, 0, __ATOMIC_RELAXED)), (u8)std::min<u32>(255, r.gap), (u8)std::min<u32>(255, __atomic_exchange_n(&room_blocked, 0, __ATOMIC_RELAXED)), b(r.list), b(r.flat), 0, 0}; }
        Shown* rec = NULL; if (shown.size() < STEPS) { shown.push_back(r); rec = &shown.back(); } room_chain = ((room_chain ^ r.number) * 16777619u ^ r.flats) * 16777619u; if (++room_steps % 128 == 0 && room_checks.size() < room_checks.capacity()) room_checks.push_back({p, room_chain}); room_missing += r.bad != 0;
        bool shot = false; static u32 shot_before = 0; for (u32 k : shots) shot |= k <= p && k > shot_before; shot_before = p;      /* the game draws on even or on odd pictures: the first one from the wanted one on */
        if (shot) { g_dump = p; sun_new = true; } { const u64 f0 = svcGetSystemTick(), w0 = t_part[3]; frame(mains, rec); const u64 f1 = svcGetSystemTick() - f0 - (t_part[3] - w0); room_busy += f1; room_drawn = room_drawn + 1; if (took) { took[(took_n - 1) % TOOK].draw = (u8)std::min(255.f, ms(f1) * 10 + .5f); if (took_n > 1) took[(took_n - 2) % TOOK].gpu = (u8)std::min(255.f, C3D_GetDrawingTime() * 10 + .5f); } }
        if (shot) { const flat::Out& out = outs[std::max(0, mains - 1)]; char fn[64]; snprintf(fn, sizeof(fn), FOLDER "flat_%lu.bin", (unsigned long)p); if (FILE* q = fopen(fn, "wb")) { const u32 n[2] = {(u32)out.b.size(), (u32)out.v.size()}; fwrite(n, 4, 2, q); fwrite(out.b.data(), sizeof(flat::Batch), n[0], q); fwrite(out.v.data(), sizeof(flat::Corner), n[1], q); for (auto& b : out.b) { const u32 v = b.tex >= 0 ? fl->tex[b.tex]->sum : 0; fwrite(&v, 4, 1, q); } fclose(q); } }
        if (shot) { for (int k = 0; k < 4; k++) { frame(mains, NULL, true); C3D_FrameSync(); } C3D_FrameSync(); C3D_FrameSync(); bmp(p); last_refresh = refresh() - 2;
            char fn[64]; snprintf(fn, sizeof(fn), FOLDER "sun_%lu.bin", (unsigned long)p); if (FILE* q = fopen(fn, "wb")) { LightLock_Lock(&sun_lock); const u32 n[5] = {(u32)sun_have.x, (u32)sun_have.y, (u32)sun_have.w, (u32)sun_have.h, (u32)sun_have.picture}; fwrite(n, 4, 5, q); fwrite(sun_z, 4, 256, q); LightLock_Unlock(&sun_lock); fclose(q); } }      /* for gate6/walk/sun.py */
    }
}
void room_locks(void) { LightLock_Init(&mem_lock); LightLock_Init(&fetch_lock); } void room_movie(const u8* p) { movie_picture(p); }
bool room_start(bool emulator, bool numbers_) { emu_like = emulator; numbers = numbers_; LightLock_Init(&wish_lock); LightEvent_Init(&e_evicted, RESET_ONESHOT); LightEvent_Init(&e_work, RESET_ONESHOT); LightEvent_Init(&e_back, RESET_ONESHOT); LightLock_Init(&pool_lock); return (r_th = threadCreate(room_main, NULL, 256 << 10, 0x28, 2, false)) != NULL; }
bool room_hold(void) { if (!r_th || room_state != 1) return true; r_idle = false; r_hold = true; LightEvent_Signal(&e_work); for (int i = 0; i < 1500 && !r_idle; i++) svcSleepThread(2000000); return r_idle; }
void room_go_on(void) { r_hold = false; if (r_th) LightEvent_Signal(&e_work); }
bool room_stop(void) { if (!r_th) return true; r_leave = true; if (!room_hold() || R_FAILED(threadJoin(r_th, 3000000000ull))) return false; threadFree(r_th); r_th = NULL; C3D_Fini(); return true; }
void room_end(void) { for (int i = 0; i < 30 && (side[0].closed || side[1].closed || side[cur].listed); i++) svcSleepThread(100000000); svcSleepThread(100000000); }      /* the last list is read */
void room_report(char* to, u32 size)
{
    static const char* const N[] = {"unknown buffer", "no picture", "format", "copy", "setting", "vector unit"}; int n = snprintf(to, size, "Windows and effects: %lu textures made, %.1f MB kept; %lu pictures copied, %.1f MB kept; corners left out %lu\n", (unsigned long)fl->decoded, fl->tex_bytes / 1048576.0, (unsigned long)pool.all.size() - 1, pool.bytes / 1048576.0, (unsigned long)fl_lost);
    n += snprintf(to + n, size - n, "Core 2, ms for each picture:"); for (int i = 0; i < 6; i++) n += snprintf(to + n, size - n, " %s %.2f%s", PART[i], ms(t_part[i]) / std::max<u32>(1, n_part), i < 5 ? "," : ""); n += snprintf(to + n, size - n, "\nVector programs: %lu run, %lu left out (unseen), %lu translated, %lu not (first at %lx); shadows without a place %lu; sun: %u questions, %lu points, %lu of them free\n", (unsigned long)fl->vu.runs, (unsigned long)fl->vu.left_out, (unsigned long)fl->vu.translated, (unsigned long)fl->vu.unknown, (unsigned long)fl->vu.unknown_at, (unsigned long)shades_lost, (unsigned)sun_questions, (unsigned long)sun_asked, (unsigned long)sun_seen);
    if (n60) { static const char* const W[6] = {"waiting for a list", "reading it", "waiting for the end of the step", "windows", "waiting for the clock", "drawing"}; n += snprintf(to + n, size - n, "60 mode, core 2, ms for each picture:"); for (int i = 0; i < 6; i++) n += snprintf(to + n, size - n, " %s %.2f%s", W[i], ms(w60[i]) / n60, i < 5 ? "," : "\n"); }
    for (int i = 0; i < flat::Flat::M_KINDS; i++) if (fl->miss[i] && n < (int)size - 80) n += snprintf(to + n, size - n, "NOT KNOWN: %s %lu, first in picture %lu (%lx)\n", N[i], (unsigned long)fl->miss[i], (unsigned long)fl->miss_at[i][0], (unsigned long)fl->miss_at[i][1]);
}
bool room_chip(void) { return g_wait; }
const char* room_sizes(void)      /* emulator only: what is in the ordinary memory */
{
    static char s[200]; u32 n[6] = {}; if (fl) fl->sizes(n); size_t p = 0; for (auto& x : pics) p += x.calls.capacity() * sizeof(Call) + x.bone.capacity() * 4 + x.bodies.capacity() * sizeof(Call) + x.grounds.capacity() * sizeof(Call); for (auto& x : outs) p += x.v.capacity() * sizeof(flat::Corner) + x.b.capacity() * sizeof(flat::Batch); for (auto& x : side) p += x.feed.w.capacity() * 4;
    snprintf(s, sizeof(s), "pictures %.2f in %lu records, mended %lu, keys %lu, places %lu KB, textures %lu; pieces %lu, gone %lu; lists %.2f", pool.bytes / 1048576.0, (unsigned long)n[0], (unsigned long)n[1], (unsigned long)n[2], (unsigned long)n[5] / 1024, (unsigned long)n[4], (unsigned long)(tr ? tr->known() : 0), (unsigned long)(tr ? tr->known_gone() : 0), p / 1048576.0); return s;
}
float room_free(void) { return linearSpaceFree() / 1048576.0f; }
void* room_memory(u32 n) { return chip_alloc(n); }
