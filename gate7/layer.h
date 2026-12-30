/* The general layer (../flat.h) on the 3DS's chip: windows, letters, faces, status display, effects, glow, kept pictures. Part of stage.cpp.
 * The scene lies in a texture (scene_t: 256 x 512, used 240 x 320, on its side). What needs the finished scene reads it from there; the chip never reads the picture it draws into: before that it is drawn into copy_t.
 * A picture's alpha is kept as on the PS2: 0x80 = 1, more = glows */
static C3D_RenderTarget *top, *top8, *scenes[2], *scene8, *scene, *copy_, *kept_, *fig_, *glow_[2]; static C3D_Tex scene_x[2], scene8_t, *scene_t, *last_t, copy_t, kept_t, fig_t, glow_t[2];      /* two scenes in turn: some effects use the finished picture before this one (last_t). scene8: for up to 800 points, 256 x 1024; its first half is the memory of the first scene. Then there is no turn: last_t gets a copy when it is needed */
#include "between.h"
static between::Between btw[flat::SCENES]; static between::Step step_now[flat::SCENES], step_before[flat::SCENES]; static std::vector<u32> spots_now, spots_before; static float field_x[flat::SCENES], field_y[flat::SCENES];      /* the picture between two steps of the game */
/* How many points a picture has. Normally 240 x 320 as the screen shows it. When the chip will not be done in time (large fights: up to 37 layers over each other), fewer, and when there is time left and the player wants it, more. Every kept picture knows its own size */
struct Cut { int w, h; bool operator==(const Cut& o) const { return w == o.w && h == o.h; } }; static const Cut CUTS[] = {{240, 800}, {240, 720}, {240, 640}, {240, 560}, {240, 480}, {240, 400}, {240, 320}, {216, 288}, {192, 256}, {168, 224}}; enum { SHARP = 4, USUAL = 6, CUTS_N = 10 };      /* 800: one point for every point of the wide screen; 640: the same with the PS2's shape */
static Cut now_c = CUTS[USUAL], scene_c[2] = {CUTS[USUAL], CUTS[USUAL]}, copy_c = CUTS[USUAL], kept_c = CUTS[USUAL], fig_c = CUTS[USUAL], half_c = CUTS[USUAL], scene8_c = CUTS[USUAL]; static int scene_k = 0; static bool eight_now = false; static Cut most480(Cut c) { return {c.w, std::min(c.h, 480)}; }      /* the copies have room for 480 */
static void next_scene(void) { eight_now = now_c.h > 480; if (eight_now) { scene = scene8; scene_t = &scene8_t; last_t = &scene_x[1]; scene8_c = now_c; scene_k = 1; return; } scene_k ^= 1; const int k = scene_k; scene = scenes[k]; scene_t = &scene_x[k]; last_t = &scene_x[k ^ 1]; scene_c[k] = now_c; }
static Cut cut_of(const C3D_Tex* t) { return t == &scene8_t ? scene8_c : t == &scene_x[0] ? scene_c[0] : t == &scene_x[1] ? scene_c[1] : t == &copy_t ? copy_c : t == &kept_t ? kept_c : t == &fig_t ? fig_c : now_c; }
 static C3D_AttrInfo attr2;
static LightLock pool_lock; static flat::Pool pool; static flat::Intake intake(pool); static flat::Flat* fl; static flat::Out outs[flat::SCENES * 2]; enum { UNDER = flat::SCENES };      /* from UNDER on: what lies under every scene */ static bool figure[flat::SCENES], menu[flat::SCENES], odd_first[flat::SCENES];      /* menu: drawn over what is there already */      /* what lies over every scene */
struct FlatTex { C3D_Tex t; bool twice; float ku, kv; u32 lo, hi; bool listed; }; static std::vector<FlatTex*> fresh;      /* twice: alpha is stored doubled (0x80 -> 255). lo, hi: what was written since the chip saw it */
static void tex_make(flat::Texture& T)
{
    FlatTex* f = new FlatTex; const u32 w = std::max<u32>(8, T.w), h = std::max<u32>(8, T.h); f->ku = (float)T.w / w; f->kv = (float)T.h / h; T.own = NULL; T.bytes = 0; LightLock_Lock(&mem_lock); const bool there = C3D_TexInit(&f->t, w, h, GPU_RGBA8); LightLock_Unlock(&mem_lock); if (!there) { delete f; return; } f->twice = T.most <= 0x80; f->lo = ~0u; f->hi = 0; f->listed = false; T.own = f; T.bytes = w * h * 4;
}
static void tex_fill(flat::Texture& T, u32 X, u32 Y, u32 n, u32 m, const flat::u32* p, u32 row)      /* a part whose place and size are whole tiles of 8 x 8, or everything */
{
    FlatTex* f = (FlatTex*)T.own; if (!f) return; const u32 w = f->t.width, h = f->t.height; static u8 Z[64]; if (!Z[1]) for (u32 i = 0; i < 64; i++) { u32 x = 0, y = 0; for (u32 b = 0; b < 3; b++) x |= (i >> (2 * b) & 1) << b, y |= (i >> (2 * b + 1) & 1) << b; Z[i] = y * 8 + x; }
    for (u32 ty = 0; ty < std::max<u32>(8, m); ty += 8) for (u32 tx = 0; tx < std::max<u32>(8, n); tx += 8)
    {
        const u32 at = (h - 8 - (Y + ty)) * w + (X + tx) * 8; u32* o = (u32*)f->t.data + at; f->lo = std::min(f->lo, at * 4); f->hi = std::max(f->hi, at * 4 + 256);      /* upside down: the chip counts from below */
        for (u32 i = 0; i < 64; i++) { const u32 x = tx + (Z[i] & 7), y = ty + 7 - (Z[i] >> 3); u32 c = p[(y < m ? y : y % m) * row + (x < n ? x : x % n)]; if (f->twice) { const u32 a = c >> 24; c = (c & 0xFFFFFF) | (a >= 0x80 ? 255u : a * 2) << 24; } o[i] = __builtin_bswap32(c); }
    }
    if (!f->listed) { f->listed = true; fresh.push_back(f); }
}
static void tex_flush(void) { for (FlatTex* f : fresh) { GSPGPU_FlushDataCache((u8*)f->t.data + f->lo, f->hi - f->lo); f->lo = ~0u; f->hi = 0; f->listed = false; } fresh.clear(); }
static void tex_drop(flat::Texture& T) { if (FlatTex* f = (FlatTex*)T.own) { fresh.erase(std::remove(fresh.begin(), fresh.end(), f), fresh.end()); LightLock_Lock(&mem_lock); C3D_TexDelete(&f->t); LightLock_Unlock(&mem_lock); delete f; } T.own = NULL; }      /* only textures that were not used for some pictures: the chip is done with them */
static struct { int place, depth, tint, tcu, tcv; } uf; enum { CORNERS = 32768 }; static flat::Corner* corners[2]; static flat::Corner* cv; static u32 cn = 0, cw = 0, buf = 0; static u32 fl_draws, fl_lost; static int gl_place, gl_tc[6];
/* The two halves of the chip's memory work at the same time. A: the scenes, the picture of a figure, the shadows, half of the glow; B: their depth, the wide screen, the copies: so a picture and its depth, or what is read and what is written, are in different ones */
static void half_of(void** p, u32 size, vramAllocPos at) { if (((u32)*p < 0x1F300000) == (at == VRAM_ALLOC_A)) return; if (void* q = vramAllocAt(size, at)) { vramFree(*p); *p = q; } }
static bool target(C3D_Tex* t, C3D_RenderTarget** r, int w, int h, bool depth, vramAllocPos at = VRAM_ALLOC_A) { if (!C3D_TexInitVRAM(t, w, h, GPU_RGBA8)) return false; half_of(&t->data, w * h * 4, at); if (depth) *r = C3D_RenderTargetCreateFromTex(t, GPU_TEXFACE_2D, 0, GPU_RB_DEPTH24_STENCIL8); else { *r = C3D_RenderTargetCreateFromTex(t, GPU_TEXFACE_2D, 0, -1); } C3D_TexSetWrap(t, GPU_CLAMP_TO_EDGE, GPU_CLAMP_TO_EDGE); return *r != NULL; }
static bool layer_start(void)
{
    top = C3D_RenderTargetCreate(240, 400, GPU_RB_RGBA8, -1); top8 = C3D_RenderTargetCreate(240, 800, GPU_RB_RGBA8, -1); if (top && top8) half_of(&top->frameBuf.colorBuf, 240 * 400 * 4, VRAM_ALLOC_B), half_of(&top8->frameBuf.colorBuf, 240 * 800 * 4, VRAM_ALLOC_B); if (!top || !top8 || !target(&scene8_t, &scene8, 256, 1024, true)) return false; scene_x[0] = scene8_t; scene_x[0].height = 512; scene_x[0].size = 256 * 512 * 4; if (!(scenes[0] = C3D_RenderTargetCreateFromTex(&scene_x[0], GPU_TEXFACE_2D, 0, -1)) || !target(&scene_x[1], &scenes[1], 256, 512, false) || !target(&copy_t, &copy_, 256, 512, false, VRAM_ALLOC_B) || !target(&kept_t, &kept_, 256, 512, false) || !target(&fig_t, &fig_, 256, 512, false) || !target(&glow_t[0], &glow_[0], 128, 256, false) || !target(&glow_t[1], &glow_[1], 128, 256, false, VRAM_ALLOC_B)) return false;
    for (C3D_RenderTarget* r : {scenes[0], scenes[1], fig_}) C3D_FrameBufDepth(&r->frameBuf, scene8->frameBuf.depthBuf, GPU_RB_DEPTH24_STENCIL8); C3D_FrameBufDepth(&top8->frameBuf, scene8->frameBuf.depthBuf, GPU_RB_DEPTH24_STENCIL8); next_scene();      /* one depth buffer is enough */
    auto at = [&](const char* s) { return (int)shaderInstanceGetUniformLocation(pr[FLAT].p.vertexShader, s); }; uf = {at("place"), at("depth"), at("tint"), at("tcu"), at("tcv")};
    { auto gl = [&](const char* s) { return (int)shaderInstanceGetUniformLocation(pr[GLOW].p.vertexShader, s); }; gl_place = gl("place"); gl_tc[0] = gl("tcu"); gl_tc[1] = gl("tcv"); gl_tc[2] = gl("depth"); gl_tc[3] = gl("tint"); gl_tc[4] = gl("shine"); gl_tc[5] = gl_tc[4] + 1; }
    AttrInfo_Init(&attr2); AttrInfo_AddLoader(&attr2, 0, GPU_FLOAT, 4); AttrInfo_AddLoader(&attr2, 1, GPU_FLOAT, 2); AttrInfo_AddLoader(&attr2, 2, GPU_UNSIGNED_BYTE, 4); for (auto& c : corners) if (!(c = (flat::Corner*)linearAlloc(CORNERS * sizeof(flat::Corner)))) return false;
    pool.take = picture_take; pool.give = picture_give; fl = new flat::Flat(pool); fl->make = tex_make; fl->fill = tex_fill; fl->drop = tex_drop; LightLock_Init(&pool_lock); fl->lock = [](bool on) { if (on) LightLock_Lock(&pool_lock); else LightLock_Unlock(&pool_lock); }; return true;
}
static void places(float edge) { const float e = std::min(edge, 250.f / now_c.h); set4(uf.place, -2 / 416.f, 1 - edge / 208, -2 / 512.f, 1 - e / 256); }      /* e: with more than 500 points in a line half a PS2 point is more than half of ours, and a rectangle over everything would leave out the first one */      /* the PS2's points have their middle at whole numbers: the game's corners need half a point (edge .5), rectangles over the whole picture none */
static void blend(GPU_BLENDEQUATION eq, GPU_BLENDFACTOR s, GPU_BLENDFACTOR d, GPU_BLENDFACTOR as, GPU_BLENDFACTOR ad) { C3D_AlphaBlend(eq, GPU_BLEND_ADD, s, d, as, ad); }
/* texture x colour, then fog. rgb: 0 colour, 1 texture, 2 both x 2; alpha the same with `scale` (0: x 1, 1: x 2, 2: x 4) */
static void tev(int rgb, int alpha, int scale, bool fogged = false, u32 fog = 0)
{
    C3D_TexEnv* e = C3D_GetTexEnv(0); C3D_TexEnvInit(e); C3D_TexEnvSrc(e, C3D_RGB, rgb ? GPU_TEXTURE0 : GPU_PRIMARY_COLOR, GPU_PRIMARY_COLOR, GPU_PRIMARY_COLOR); C3D_TexEnvFunc(e, C3D_RGB, rgb == 2 ? GPU_MODULATE : GPU_REPLACE); C3D_TexEnvScale(e, C3D_RGB, rgb == 2 ? GPU_TEVSCALE_2 : GPU_TEVSCALE_1);
    C3D_TexEnvSrc(e, C3D_Alpha, alpha ? GPU_TEXTURE0 : GPU_PRIMARY_COLOR, GPU_PRIMARY_COLOR, GPU_PRIMARY_COLOR); C3D_TexEnvFunc(e, C3D_Alpha, alpha == 2 ? GPU_MODULATE : GPU_REPLACE); C3D_TexEnvScale(e, C3D_Alpha, (GPU_TEVSCALE)scale);
    e = C3D_GetTexEnv(1); C3D_TexEnvInit(e); if (fogged) { C3D_TexEnvColor(e, fog); C3D_TexEnvSrc(e, C3D_RGB, GPU_PREVIOUS, GPU_CONSTANT, GPU_CONSTANT); C3D_TexEnvOpRgb(e, GPU_TEVOP_RGB_SRC_COLOR, GPU_TEVOP_RGB_SRC_COLOR, GPU_TEVOP_RGB_SRC_ALPHA); C3D_TexEnvFunc(e, C3D_RGB, GPU_INTERPOLATE); }
}
/* picture * (1 + A) - source * A in two draws that end the same, also where it gets too bright: first picture - source * A / (1 + A), then that x (1 + A). A / (1 + A) is nearly A x (1 - A / 2). The third and fourth colour stage; 0 switches them off again */
static void burn(int step)
{
    C3D_TexEnv *e = C3D_GetTexEnv(2), *g = C3D_GetTexEnv(3); C3D_TexEnvInit(e); C3D_TexEnvInit(g);
    if (step == 1)
    {
        C3D_TexEnvColor(e, 128u << 24); C3D_TexEnvSrc(e, C3D_RGB, GPU_PREVIOUS, GPU_PREVIOUS, GPU_PREVIOUS); C3D_TexEnvOpRgb(e, GPU_TEVOP_RGB_SRC_COLOR, GPU_TEVOP_RGB_SRC_ALPHA, GPU_TEVOP_RGB_SRC_COLOR); C3D_TexEnvFunc(e, C3D_RGB, GPU_MODULATE); C3D_TexEnvSrc(e, C3D_Alpha, GPU_PREVIOUS, GPU_CONSTANT, GPU_PREVIOUS); C3D_TexEnvFunc(e, C3D_Alpha, GPU_MODULATE);
        C3D_TexEnvSrc(g, C3D_RGB, GPU_PREVIOUS, GPU_PREVIOUS, GPU_PREVIOUS); C3D_TexEnvOpRgb(g, GPU_TEVOP_RGB_SRC_COLOR, GPU_TEVOP_RGB_ONE_MINUS_SRC_ALPHA, GPU_TEVOP_RGB_SRC_COLOR); C3D_TexEnvFunc(g, C3D_RGB, GPU_MODULATE);
    }
    else if (step == 2) { C3D_TexEnvSrc(e, C3D_RGB, GPU_PREVIOUS, GPU_PREVIOUS, GPU_PREVIOUS); C3D_TexEnvOpRgb(e, GPU_TEVOP_RGB_SRC_ALPHA, GPU_TEVOP_RGB_SRC_COLOR, GPU_TEVOP_RGB_SRC_COLOR); C3D_TexEnvFunc(e, C3D_RGB, GPU_REPLACE); }
}
/* a texture place in the PS2's picture (512 x 512, the picture in the first 416 lines) -> in one of our pictures on its side */
static void places_of_picture(float U, float V, float mx = 0, float my = 0, float kx = 1, float ky = 1) { set4(uf.tcu, 0, -U * ky * 512 / 416, 0, U * (1 - my)); set4(uf.tcv, -V * kx, 0, 0, V * (1 - mx)); }
static void rectangle(void) { C3D_DrawArrays(GPU_TRIANGLES, cw, 6); fl_draws++; }
static void plain(void) { C3D_SetScissor(GPU_SCISSOR_DISABLE, 0, 0, 0, 0); C3D_AlphaTest(false, GPU_ALWAYS, 0); C3D_DepthTest(false, GPU_ALWAYS, GPU_WRITE_COLOR); set4(uf.tint, 1 / 255.f, 1 / 255.f, 1 / 255.f, 1 / 255.f); places(0); }
static void onto(C3D_RenderTarget* t, int x, int y, int w, int h, C3D_Tex* from, bool linear) { C3D_FrameDrawOn(t); C3D_SetViewport(x, y, w, h); C3D_TexSetFilter(from, linear ? GPU_LINEAR : GPU_NEAREST, linear ? GPU_LINEAR : GPU_NEAREST); C3D_TexBind(0, from); }
static void picture_to(C3D_RenderTarget* t, C3D_Tex* from, int y, int h) { const Cut c = cut_of(from); onto(t, 0, y, t == top || t == top8 ? 240 : c.w, h, from, h != c.h || (t == top && c.w != 240)); plain(); tev(1, 1, 0); blend(GPU_BLEND_ADD, GPU_ONE, GPU_ZERO, GPU_ONE, GPU_ZERO); places_of_picture(c.w / 256.f, (float)c.h / from->height); rectangle(); }
static bool wide_now = false; static bool direct(const Cut& c); static void show_scene(void) { if (direct(now_c)) return; const bool f = wish_.full; if (wide_now) picture_to(top8, scene_t, f ? 0 : 80, f ? 800 : 640); else picture_to(top, scene_t, f ? 0 : 40, f ? 400 : 320); }
/* The status display, windows and text at the end of a picture: when the scene has fewer points than the screen, they are drawn after it has been enlarged, straight onto the screen, and stay sharp */
static int hud_y = 0, hud_which = -1; static u32 hud_from = ~0u; static u32 hud_drawn = 0;
static void scene_again(void) { C3D_FrameDrawOn(scene); C3D_SetViewport(0, hud_y, now_c.w, now_c.h); places(.5f); C3D_TexBind(0, &kept_t); }      /* the texture is not read, but after a copy it was still the scene itself, and a draw without texture then had its own target set (gate3/cmdcheck.py) */
/* how many texture units work: citro3d switches one on when something is bound to it and never off again (its own way to do it crashes), and every one costs time in every draw. The units stand at word 70 of its state (this version); at the next C3D_TexBind it counts them */
extern "C" u32 __C3D_Context[]; static void units(int n) { for (int i = n; i < 3; i++) __C3D_Context[70 + i] = 0; }
/* The bright parts (alpha over 0x80) at half size, blurred by laying the picture over itself, moved, twelve times half and half as the game does it; then added to the picture. The game does it in 20 steps; here one rectangle does two or three of them at once, with the picture in several texture units: half the picture itself, half (a quarter each) the moved ones. The result is the same up to rounding */
static void layer_bind(void);
static bool between_now = false, glow_have = false; static int glow_n = 0; static Cut glow_c;      /* between_now: this is a picture between two steps. Its glow is the one of the step before: soft light has moved by next to nothing, and it costs as much as three whole pictures */
static void glow_add(C3D_Tex* t, Cut c) { plain(); tev(1, 1, 0); onto(scene, 0, 0, now_c.w, now_c.h, t, true); blend(GPU_BLEND_ADD, GPU_ONE, GPU_ONE, GPU_ZERO, GPU_ONE); places_of_picture(c.w / 256.f, c.h / 512.f); rectangle(); places(.5f); }
static void glow(void)
{
    if (between_now && glow_have) { glow_add(&glow_t[0], glow_c); return; } const Cut cg = most480(now_c); const int w = cg.w, h = cg.h; const float U = w / 256.f, V = h / 512.f, S = (float)now_c.h / scene_t->height; plain(); onto(glow_[0], 0, 0, 128, 256, scene_t, false); tev(1, 1, 0); { C3D_TexEnv* e = C3D_GetTexEnv(0); C3D_TexEnvInit(e); C3D_TexEnvSrc(e, C3D_Both, GPU_CONSTANT, GPU_CONSTANT, GPU_CONSTANT); C3D_TexEnvFunc(e, C3D_Both, GPU_REPLACE); C3D_TexEnvColor(e, 0); } blend(GPU_BLEND_ADD, GPU_ONE, GPU_ZERO, GPU_ONE, GPU_ZERO); rectangle();      /* emptied by a rectangle, and only when something glows: a clear is a command of its own, and between two commands the 2DS lets the chip wait (up to 2 ms, see beat_test) */
    tev(1, 1, 0); onto(glow_[0], 0, 0, w / 2, h / 2, scene_t, now_c.h != h); blend(GPU_BLEND_ADD, GPU_ONE, GPU_ZERO, GPU_ONE, GPU_ZERO); C3D_AlphaTest(true, GPU_GREATER, 0x80); set4(uf.tcu, 0, -w / 256.f * 512 / 416, 0, (w - .5f) / 256); set4(uf.tcv, -S, 0, 0, S - .5f / scene_t->height); rectangle(); C3D_AlphaTest(false, GPU_ALWAYS, 0); int k = 0;
    C3D_BindProgram(&pr[GLOW].p); set4(gl_place, -2 / 416.f, 1, -2 / 512.f, 1); auto place = [&](int unit, float mx, float my, float kx, float ky) { mx /= 256; my /= 208; set4(gl_tc[unit * 2], 0, -U * ky * 512 / 416, 0, U * (1 - my)); set4(gl_tc[unit * 2 + 1], -V * kx, 0, 0, V * (1 - mx)); };
    auto mix = [](int stage, GPU_TEVSRC a, GPU_TEVSRC b) { C3D_TexEnv* e = C3D_GetTexEnv(stage); C3D_TexEnvInit(e); C3D_TexEnvColor(e, 0x80808080u); C3D_TexEnvSrc(e, C3D_Both, a, b, GPU_CONSTANT); C3D_TexEnvFunc(e, C3D_Both, GPU_INTERPOLATE); };
    auto pass = [&](int n) { C3D_Tex* t = &glow_t[k]; onto(glow_[k ^ 1], 0, 0, w / 2, h / 2, t, true); for (int i = 1; i < n; i++) C3D_TexBind(i, t); place(0, 0, 0, 1, 1); rectangle(); k ^= 1; };
    mix(0, GPU_TEXTURE1, GPU_TEXTURE2); mix(1, GPU_TEXTURE0, GPU_PREVIOUS); for (int s = 1; s <= 2; s++) for (int ax = 0; ax < 2; ax++) { place(1, ax * s, !ax * s, 1, 1); place(2, -ax * s, -!ax * s, 1, 1); pass(3); }
    units(2); mix(0, GPU_TEXTURE0, GPU_TEXTURE1); C3D_TexEnvInit(C3D_GetTexEnv(1)); place(1, 0, 0, 1, 202 / 208.f); pass(2); place(1, 0, 0, 250 / 256.f, 1); pass(2); place(1, 0, 6, 1, 202 / 208.f); pass(2); place(1, 6, 0, 250 / 256.f, 1); pass(2);
    units(1); layer_bind(); half_c = glow_c = cg; glow_add(&glow_t[k], cg); glow_have = !k && ++glow_n == 1;
}
static u32 out_at[flat::SCENES * 2], out_end;
static void layer_begin(int count, bool mid)      /* after C3D_FrameBegin: this picture's corners. mid: between two steps, what lies in the room moves with the camera */
{
    tex_flush(); buf ^= 1; cv = corners[buf]; cw = 0; static const u8 K[6] = {0, 1, 3, 0, 3, 2}; for (int i = 0; i < 6; i++) { flat::Corner& c = cv[i]; c.x = K[i] & 1 ? 512 : 0; c.y = K[i] & 2 ? 416 : 0; c.z = 0; c.w = 1; c.s = c.x / 512; c.t = c.y / 512; memset(c.c, 255, 4); }
    u32 at = 6; for (int k = 0; k < count * 2; k++) { const int which = k < count ? k : UNDER + k - count; const flat::Out& out = outs[which]; out_at[which] = at; const u32 n = std::min<u32>(out.v.size(), CORNERS - at) / 3 * 3; fl_lost += out.v.size() - n; memcpy(cv + at, out.v.data(), n * sizeof(flat::Corner));
        if (mid) for (auto& b : out.b) if (b.first + b.count <= n && between::Between::in_room(b, out.v.data(), spots_before)) btw[k % count].corners(&out.v[b.first], cv + at + b.first, b.count, field_x[k % count], field_y[k % count]); at += n; } out_end = at; GSPGPU_FlushDataCache(cv, at * sizeof(flat::Corner));
}
/* What the chip will need for this picture, before it is drawn: the area of all windows and effects in whole pictures (a rough count is enough; what lies outside is cut off), its copies, and what every picture needs. How long one whole picture takes is measured all the time (cal) */
static float layers(const flat::Out& out)
{
    float sum = 0; bool copied = false; for (auto& b : out.b)
    {
        if (b.kind == flat::GLOWS) { sum += 3; copied = false; continue; } if (b.kind != flat::DRAW) { sum += 1; continue; } if (b.tex == flat::PICTURE) { sum += !copied; copied = true; } else copied = false;
        const float X0 = std::max<int>(0, b.sx0), X1 = std::min<int>(512, b.sx1 + 1), Y0 = std::max<int>(0, b.sy0), Y1 = std::min<int>(416, b.sy1 + 1); if (X0 >= X1 || Y0 >= Y1) continue; float a = 0; const flat::Corner* c = &out.v[b.first];
        for (u32 i = 0; i + 2 < b.count; i += 3, c += 3) { float x[3], y[3]; for (int k = 0; k < 3; k++) x[k] = std::min(X1, std::max(X0, c[k].x)), y[k] = std::min(Y1, std::max(Y0, c[k].y)); a += fabsf((x[1] - x[0]) * (y[2] - y[0]) - (x[2] - x[0]) * (y[1] - y[0])); }
        flat::Mix m; sum += a * (.5f / (512 * 416)) * (flat::mix(b, m) && m.burn ? 2 : 1);
    }
    return sum;
}
volatile int cut_w = 240, cut_h = 320; volatile float chip_ms = 0; Wish wish_ = {false, false, true, false, true}; u32 cut_steps[10]; static float cal = 1, told_ = 0; static int cut_now = 0 /* starts as sharp as allowed; choose_cut limits it */, cut_calm = 0, cut_forced = -1;
/* A scene with as many points as the screen goes there directly (present in stage.cpp): one whole picture less to paint */
static u32 try_ = 0;      /* chip test (stage.cpp): what is left out or done differently */ enum { TRY_BIAS = 1, TRY_ORDER = 2, TRY_NO_MODELS = 4, TRY_NO_LAYER = 8, TRY_NO_GLOW = 16, TRY_OLD = 32, TRY_NO_SHADES = 64 };
static bool direct(const Cut& c) { return wide_now && wish_.full && c.w == 240 && c.h == 800 && !(try_ & TRY_OLD); }
static float need(float work, int k) { return .85f * cal * ((wide_now ? 4 : 2) + (work + (direct(CUTS[k]) ? 2.5f : 3.5f)) * CUTS[k].w * CUTS[k].h / 76800.f); }
static void measure(float took_) { chip_ms = took_; if (!emu_like && told_ > 0 && took_ > .5f) cal += (std::min(3.f, std::max(.3f, took_ / told_)) - cal) * .15f; }      /* how long the picture before took on the chip */
static int cut_best(bool sixty, bool figs) { return sixty ? USUAL : wish_.eight && !figs ? wish_.full ? 0 : 2 : wish_.eight || wish_.sharp ? SHARP : USUAL; }      /* figs: a menu with a figure, which has a picture of its own with room for 480 */
/* two pictures for one step: the size at which each is done in time. The normal size may shrink for it; who wants it sharp gets it sharp, and 60 only when there is time for it */
static const float BUDGET2 = 13; static int cut_two(float work) { const int best = cut_best(false, false), worst = best == USUAL && wish_.ease ? CUTS_N - 2 : best; int k = best; while (k < worst && need(work, k) > BUDGET2) k++; return need(work, k) > BUDGET2 + .5f ? -1 : k; }
/* the size of this picture. sixty: half the time. Down at once, up again one step after a second of easy pictures, so that the sharpness does not flicker */
static void choose_cut(float work, bool sixty, bool two = false, bool figs = false)
{
    const float budget = sixty || two ? 13.f : 28.f;      /* of 33.3: the chip works while core 2 still writes, and every picture has its fixed place (stage.cpp) */
    auto need = [&](int k) { return ::need(work, k); };
    const int best = cut_best(sixty, figs), worst = wish_.ease ? two ? CUTS_N - 2 : CUTS_N - 1 : best > USUAL ? best : USUAL; int k = best; while (k < worst && need(k) > budget) k++;
    if (k > cut_now) cut_now = k, cut_calm = 0; else if (k < cut_now && need(cut_now - 1) < budget * .88f) { if (++cut_calm >= 30) cut_now--, cut_calm = 0; } else cut_calm = 0;
    if (cut_now < best) cut_now = best; if (cut_now > worst) cut_now = worst; if (cut_forced >= 0) cut_now = figs ? std::max(cut_forced, (int)SHARP) : cut_forced; now_c = CUTS[cut_now]; cut_w = now_c.w; cut_h = now_c.h; told_ = need(cut_now) / cal; cut_steps[cut_now]++;
    if (const bool w = (wish_.sharp || wish_.eight) && !sixty; w != wide_now) { C3D_FrameSync(); wide_now = w; gfxSetWide(wide_now); }
}
static void layer_bind(void) { C3D_BindProgram(&pr[FLAT].p); C3D_SetAttrInfo(&attr2); C3D_BufInfo b; BufInfo_Init(&b); BufInfo_Add(&b, cv, sizeof(flat::Corner), 3, 0x210); C3D_SetBufInfo(&b); C3D_CullFace(GPU_CULL_NONE); set4(uf.depth, -NEAR / 16777216.f, -1, -1e-6f, 0); }
/* a movie: the game's thread writes its pictures into three textures in turn (lines 8 to 207 of 256, black above and below), the drawing puts the newest one under everything the game draws */
static C3D_Tex movie_t[3]; static volatile int movie_now = -1; static u8* movie_mem = NULL; static u32 movie_n = 0;
static void movie_picture(const u8* p)
{
    if (!p) { movie_now = -1; return; } enum { SIZE = 512 * 256 / 2 };
    if (!movie_mem) { if (!(movie_mem = (u8*)chip_alloc(SIZE * 3))) return; for (u32 i = 0; i < SIZE * 3 / 8; i++) ((u64*)movie_mem)[i] = 0xFFFF0000ull; GSPGPU_FlushDataCache(movie_mem, SIZE * 3); for (int i = 0; i < 3; i++) { C3D_Tex* t = &movie_t[i]; memset(t, 0, sizeof(*t)); t->data = movie_mem + i * SIZE; t->fmt = GPU_ETC1; t->size = SIZE; t->width = 512; t->height = 256; t->param = GPU_TEXTURE_MODE(GPU_TEX_2D) | GPU_TEXTURE_ETC1_PARAM; C3D_TexSetFilter(t, GPU_LINEAR, GPU_LINEAR); C3D_TexSetWrap(t, GPU_CLAMP_TO_EDGE, GPU_CLAMP_TO_EDGE); } }
    const int k = movie_n++ % 3; u8* to = movie_mem + k * SIZE + 2048; for (int y = 0; y < 25; y++) memcpy(to + y * 2048, p + y * 1280, 1280); GSPGPU_FlushDataCache(to, 25 * 2048); movie_now = k;
}
static void movie_draw(void)      /* 320 x 200 in the middle of 320 x 240 */
{
    const int k = movie_now; if (k < 0) return; plain(); tev(1, 0, 0); blend(GPU_BLEND_ADD, GPU_ONE, GPU_ZERO, GPU_ONE, GPU_ZERO); C3D_TexBind(0, &movie_t[k]); set4(uf.tcu, 320 / 512.f, 0, 0, 0); set4(uf.tcv, 0, -(512 / 416.f) * 240 / 256, 0, 1 + 12 / 256.f); rectangle();
}
static void send(bool must); static bool last_used = false;
/* Which pieces those are: the last ones, back to the first that needs the scene: its depth, its picture, or a glow. The round gauges use the depth as a stencil: a shape without colour goes in first, then the ring asks for it. Such a ring needs nothing of the scene */
static u32 last_used_at = 0, frame_n = 0;
static void hud_find(int which)
{
    frame_n++; if (!wide_now || movie_now >= 0 || now_c.h >= (wish_.full ? 800 : 640) || (last_used_at && frame_n - last_used_at <= 60)) return; const flat::Out& o = outs[which]; u32 k = o.b.size();
    for (; k; k--)
    {
        const flat::Batch& b = o.b[k - 1]; flat::Mix m; if (b.kind != flat::DRAW || b.tex < flat::NONE || !b.ztst) break; if (flat::mix(b, m) && (m.dst == flat::F_D || m.dst == flat::F_1D || m.src == flat::F_D || m.src == flat::F_1D)) break; if (b.ztst < 2) continue;
        if (k < 2) break; const flat::Batch& s = o.b[k - 2]; if (s.kind != flat::DRAW || s.tex != flat::NONE || s.colour || !s.zwrite || s.ztst != 1) break;
    }
    if (k < o.b.size()) { hud_from = k; hud_which = which; }
}
static void layer_draw(int which, u32 from = 0, u32 to = ~0u)
{
    u32 since = 0, at_ = 0;
    const flat::Out& out = outs[which]; cn = out_at[which];
    static const GPU_TESTFUNC T[8] = {GPU_NEVER, GPU_ALWAYS, GPU_LESS, GPU_LEQUAL, GPU_EQUAL, GPU_GEQUAL, GPU_GREATER, GPU_NOTEQUAL}, Z[4] = {GPU_NEVER, GPU_ALWAYS, GPU_GEQUAL, GPU_GREATER}; static const GPU_BLENDFACTOR F[] = {GPU_ZERO, GPU_ONE, GPU_SRC_ALPHA, GPU_ONE_MINUS_SRC_ALPHA, GPU_CONSTANT_COLOR, GPU_ONE_MINUS_CONSTANT_COLOR, GPU_DST_ALPHA, GPU_ONE_MINUS_DST_ALPHA};
    fl_draws = 0; layer_bind(); scene_again(); if (!which && !from) movie_draw(), scene_again(); bool copied = false; const u32 end = std::min<u32>(cn + out.v.size(), out_end);
    for (auto& b : out.b)
    {
        if (at_ >= to) break; if (at_++ < from) continue;
        if (b.kind == flat::GLOWS) { if (!(try_ & TRY_NO_GLOW)) glow(); copied = false; continue; } if (b.kind == flat::KEEPS) { kept_c = most480(now_c); picture_to(kept_, scene_t, 0, kept_c.h); scene_again(); continue; } if (b.kind == flat::HALVES) { glow_have = false; half_c = most480(now_c); onto(glow_[0], 0, 0, half_c.w / 2, half_c.h / 2, scene_t, true); plain(); tev(1, 1, 0); blend(GPU_BLEND_ADD, GPU_ONE, GPU_ZERO, GPU_ONE, GPU_ZERO); places_of_picture(now_c.w / 256.f, (float)now_c.h / scene_t->height, -1 / 512.f, -1 / 416.f); rectangle(); scene_again(); continue; } if (cn + b.first + b.count > end) continue; const bool pic = b.tex == flat::PICTURE; if (pic && !copied) { copy_c = most480(now_c); picture_to(copy_, scene_t, 0, copy_c.h); scene_again(); copied = true; } if (!pic) copied = false;
        if (++since == 40) since = 0, send(false); last_used |= b.tex == flat::LAST_PICTURE; u32 most = 0; for (u32 i = 0; i < b.count; i++) most = std::max<u32>(most, out.v[b.first + i].c[3]); const bool twice = most <= 0x80; bool ttwice = false; const int tex = b.tex == flat::NONE ? 0 : 1; const FlatTex* t = NULL;
        if (b.tex >= 0) { t = (const FlatTex*)fl->tex[b.tex]->own; if (!t) { fl_lost += b.count; continue; } ttwice = t->twice; C3D_Tex* x = const_cast<C3D_Tex*>(&t->t); C3D_TexSetFilter(x, GPU_LINEAR, GPU_LINEAR); C3D_TexSetWrap(x, b.rep_u ? GPU_REPEAT : GPU_CLAMP_TO_EDGE, b.rep_v ? GPU_REPEAT : GPU_CLAMP_TO_EDGE); C3D_TexBind(0, x); set4(uf.tcu, t->ku, 0, 0, 0); set4(uf.tcv, 0, t->kv, 0, 0); }
        else if (tex) { const bool half = b.tex == flat::HALF_PICTURE; C3D_Tex* x = half ? &glow_t[0] : pic ? &copy_t : b.tex == flat::LAST_PICTURE ? last_t : b.tex == flat::FIGURE_PICTURE ? &fig_t : &kept_t; const Cut c = half ? half_c : cut_of(x); const GPU_TEXTURE_FILTER_PARAM flt = b.linear || !(c == now_c) ? GPU_LINEAR : GPU_NEAREST; C3D_TexSetFilter(x, flt, flt); C3D_TexBind(0, x); places_of_picture(c.w / 256.f, c.h / 512.f); }
        const bool both = b.tfx == 0; const int alpha = !tex || !b.tcc ? 0 : both ? 2 : 1, doubled = (alpha != 1 && twice) + (alpha != 0 && ttwice), want = alpha == 2 ? 2 : 1; tev(!tex ? 0 : both ? 2 : 1, alpha, want - doubled, b.fog, b.fogcol); set4(uf.tint, 1 / 255.f, 1 / 255.f, 1 / 255.f, alpha != 1 && twice ? 2 / 255.f : 1 / 255.f);
        flat::Mix m; if (!flat::mix(b, m)) { m = {flat::F_A, flat::F_1A, false}; } C3D_AlphaTest(b.atst != 1, T[b.atst], std::min(255, b.aref * 2)); C3D_DepthTest(true, Z[b.ztst], (GPU_WRITEMASK)((b.colour ? 7 : 0) | (b.alpha ? 8 : 0) | (b.zwrite ? 16 : 0))); const u32 fix = std::min(255, b.fix * 2); C3D_BlendingColor(fix * 0x10101 | 0x80000000u); blend(m.minus ? GPU_BLEND_REVERSE_SUBTRACT : GPU_BLEND_ADD, F[m.src], F[m.dst], b.colour ? GPU_CONSTANT_ALPHA : GPU_ONE, GPU_ZERO);      /* a draw of alpha only: it is there to be mixed with (F_D), so 1 means 1; everything else as on the PS2, 1/2 means 1 */

        const int x0 = std::max<int>(0, b.sx0), x1 = std::min<int>(512, b.sx1 + 1), y0 = std::max<int>(0, b.sy0), y1 = std::min<int>(416, b.sy1 + 1); if (x0 >= x1 || y0 >= y1) continue;
        if (x0 || y0 || x1 < 512 || y1 < 416) { const int W = now_c.w, H = now_c.h; const u32 l = W - (y1 * W + W / 2 + 207) / 416, r = W - (y0 * W + W / 2 + 207) / 416, o = H - (x1 * H + H / 2 + 255) / 512, u = H - (x0 * H + H / 2 + 255) / 512;      /* the same points as a rectangle with these corners (places(.5)) */
            if (l >= r || o >= u) continue; C3D_SetScissor(GPU_SCISSOR_NORMAL, l, o + hud_y, r, u + hud_y); } else C3D_SetScissor(GPU_SCISSOR_DISABLE, 0, 0, 0, 0);
        if (m.burn)
        {
            const GPU_WRITEMASK w = (GPU_WRITEMASK)((b.colour ? 7 : 0) | (b.alpha ? 8 : 0)); burn(1); C3D_AlphaTest(b.atst != 1, T[b.atst], b.aref); C3D_DepthTest(true, Z[b.ztst], w); blend(GPU_BLEND_REVERSE_SUBTRACT, GPU_ONE, GPU_ONE, GPU_CONSTANT_ALPHA, GPU_ZERO); C3D_DrawArrays(GPU_TRIANGLES, cn + b.first, b.count); fl_draws++;
            burn(2); C3D_AlphaTest(b.atst != 1, T[b.atst], std::min(255, b.aref * 2)); C3D_DepthTest(true, Z[b.ztst], (GPU_WRITEMASK)(w | (b.zwrite ? 16 : 0))); blend(GPU_BLEND_ADD, GPU_DST_COLOR, GPU_ONE, GPU_CONSTANT_ALPHA, GPU_ZERO); C3D_DrawArrays(GPU_TRIANGLES, cn + b.first, b.count); fl_draws++; burn(0); continue;
        }
        C3D_DrawArrays(GPU_TRIANGLES, cn + b.first, b.count); fl_draws++;
    }
}
static void hud_draw(void)      /* after show_scene */
{
    if (hud_which < 0) return; const Cut c = now_c; C3D_RenderTarget* const s = scene; now_c = {240, wish_.full ? 800 : 640}; hud_y = wish_.full ? 0 : 80; scene = top8; layer_draw(hud_which, hud_from); scene = s; now_c = c; hud_y = 0; hud_drawn++;
}
