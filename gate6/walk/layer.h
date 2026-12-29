/* The general layer (../flat.h) on the 3DS's chip: windows, letters, faces, status display, effects, glow, kept pictures. Part of stage.cpp.
 * The scene lies in a texture (scene_t: 256 x 512, used 240 x 320, on its side). What needs the finished scene reads it from there; the chip never reads the picture it draws into: before that it is drawn into copy_t.
 * A picture's alpha is kept as on the PS2: 0x80 = 1, more = glows */
static C3D_RenderTarget *top, *scenes[2], *scene, *copy_, *kept_, *glow_[2]; static C3D_Tex scene_x[2], *scene_t, *last_t, copy_t, kept_t, glow_t[2];      /* two scenes in turn: some effects use the finished picture before this one (last_t) */
static void next_scene(void) { static int k = 0; k ^= 1; scene = scenes[k]; scene_t = &scene_x[k]; last_t = &scene_x[k ^ 1]; }
 static C3D_AttrInfo attr2;
static LightLock pool_lock; static flat::Pool pool; static flat::Intake intake(pool); static flat::Flat* fl; static flat::Out out;
struct FlatTex { C3D_Tex t; bool twice; float ku, kv; u32 lo, hi; bool listed; }; static std::vector<FlatTex*> fresh;      /* twice: alpha is stored doubled (0x80 -> 255). lo, hi: what was written since the chip saw it */
static void tex_make(flat::Texture& T)
{
    FlatTex* f = new FlatTex; const u32 w = std::max<u32>(8, T.w), h = std::max<u32>(8, T.h); f->ku = (float)T.w / w; f->kv = (float)T.h / h; T.own = NULL; T.bytes = 0; if (!C3D_TexInit(&f->t, w, h, GPU_RGBA8)) { delete f; return; } f->twice = T.most <= 0x80; f->lo = ~0u; f->hi = 0; f->listed = false; T.own = f; T.bytes = w * h * 4;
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
static void tex_drop(flat::Texture& T) { if (FlatTex* f = (FlatTex*)T.own) { fresh.erase(std::remove(fresh.begin(), fresh.end(), f), fresh.end()); C3D_TexDelete(&f->t); delete f; } T.own = NULL; }      /* only textures that were not used for some pictures: the chip is done with them */
static struct { int place, depth, tint, tcu, tcv; } uf; enum { CORNERS = 6144 }; static flat::Corner* corners[2]; static flat::Corner* cv; static u32 cn = 0, cw = 0, buf = 0; static u32 fl_draws, fl_lost;
static bool target(C3D_Tex* t, C3D_RenderTarget** r, int w, int h, bool depth) { if (!C3D_TexInitVRAM(t, w, h, GPU_RGBA8)) return false; if (depth) *r = C3D_RenderTargetCreateFromTex(t, GPU_TEXFACE_2D, 0, GPU_RB_DEPTH24_STENCIL8); else { *r = C3D_RenderTargetCreateFromTex(t, GPU_TEXFACE_2D, 0, -1); } C3D_TexSetWrap(t, GPU_CLAMP_TO_EDGE, GPU_CLAMP_TO_EDGE); return *r != NULL; }
static bool layer_start(void)
{
    top = C3D_RenderTargetCreate(240, 400, GPU_RB_RGBA8, -1); if (!top || !target(&scene_x[0], &scenes[0], 256, 512, true) || !target(&scene_x[1], &scenes[1], 256, 512, false) || !target(&copy_t, &copy_, 256, 512, false) || !target(&kept_t, &kept_, 256, 512, false) || !target(&glow_t[0], &glow_[0], 128, 256, false) || !target(&glow_t[1], &glow_[1], 128, 256, false)) return false;
    C3D_FrameBufDepth(&scenes[1]->frameBuf, scenes[0]->frameBuf.depthBuf, GPU_RB_DEPTH24_STENCIL8); next_scene();      /* one depth buffer is enough */
    C3D_RenderTargetSetOutput(top, GFX_TOP, GFX_LEFT, GX_TRANSFER_IN_FORMAT(GX_TRANSFER_FMT_RGBA8) | GX_TRANSFER_OUT_FORMAT(GX_TRANSFER_FMT_RGB8));
    auto at = [&](const char* s) { return (int)shaderInstanceGetUniformLocation(pr[FLAT].p.vertexShader, s); }; uf = {at("place"), at("depth"), at("tint"), at("tcu"), at("tcv")};
    AttrInfo_Init(&attr2); AttrInfo_AddLoader(&attr2, 0, GPU_FLOAT, 4); AttrInfo_AddLoader(&attr2, 1, GPU_FLOAT, 2); AttrInfo_AddLoader(&attr2, 2, GPU_UNSIGNED_BYTE, 4); for (auto& c : corners) if (!(c = (flat::Corner*)linearAlloc(CORNERS * sizeof(flat::Corner)))) return false;
    fl = new flat::Flat(pool); fl->make = tex_make; fl->fill = tex_fill; fl->drop = tex_drop; LightLock_Init(&pool_lock); fl->lock = [](bool on) { if (on) LightLock_Lock(&pool_lock); else LightLock_Unlock(&pool_lock); }; return true;
}
static void places(float edge) { set4(uf.place, -2 / 416.f, 1 - edge / 208, -2 / 512.f, 1 - edge / 256); }      /* the PS2's points have their middle at whole numbers: the game's corners need half a point (edge .5), rectangles over the whole picture none */
static void blend(GPU_BLENDEQUATION eq, GPU_BLENDFACTOR s, GPU_BLENDFACTOR d, GPU_BLENDFACTOR as, GPU_BLENDFACTOR ad) { C3D_AlphaBlend(eq, GPU_BLEND_ADD, s, d, as, ad); }
/* texture x colour, then fog. rgb: 0 colour, 1 texture, 2 both x 2; alpha the same with `scale` (0: x 1, 1: x 2, 2: x 4) */
static void tev(int rgb, int alpha, int scale, bool fogged = false, u32 fog = 0)
{
    C3D_TexEnv* e = C3D_GetTexEnv(0); C3D_TexEnvInit(e); C3D_TexEnvSrc(e, C3D_RGB, rgb ? GPU_TEXTURE0 : GPU_PRIMARY_COLOR, GPU_PRIMARY_COLOR, GPU_PRIMARY_COLOR); C3D_TexEnvFunc(e, C3D_RGB, rgb == 2 ? GPU_MODULATE : GPU_REPLACE); C3D_TexEnvScale(e, C3D_RGB, rgb == 2 ? GPU_TEVSCALE_2 : GPU_TEVSCALE_1);
    C3D_TexEnvSrc(e, C3D_Alpha, alpha ? GPU_TEXTURE0 : GPU_PRIMARY_COLOR, GPU_PRIMARY_COLOR, GPU_PRIMARY_COLOR); C3D_TexEnvFunc(e, C3D_Alpha, alpha == 2 ? GPU_MODULATE : GPU_REPLACE); C3D_TexEnvScale(e, C3D_Alpha, (GPU_TEVSCALE)scale);
    e = C3D_GetTexEnv(1); C3D_TexEnvInit(e); if (fogged) { C3D_TexEnvColor(e, fog); C3D_TexEnvSrc(e, C3D_RGB, GPU_PREVIOUS, GPU_CONSTANT, GPU_CONSTANT); C3D_TexEnvOpRgb(e, GPU_TEVOP_RGB_SRC_COLOR, GPU_TEVOP_RGB_SRC_COLOR, GPU_TEVOP_RGB_SRC_ALPHA); C3D_TexEnvFunc(e, C3D_RGB, GPU_INTERPOLATE); }
}
/* a texture place in the PS2's picture (512 x 512, the picture in the first 416 lines) -> in one of our pictures on its side */
static void places_of_picture(float U, float V, float mx = 0, float my = 0, float kx = 1, float ky = 1) { set4(uf.tcu, 0, -U * ky * 512 / 416, 0, U * (1 - my)); set4(uf.tcv, -V * kx, 0, 0, V * (1 - mx)); }
static void rectangle(void) { C3D_DrawArrays(GPU_TRIANGLES, cw, 6); fl_draws++; }
static void plain(void) { C3D_SetScissor(GPU_SCISSOR_DISABLE, 0, 0, 0, 0); C3D_AlphaTest(false, GPU_ALWAYS, 0); C3D_DepthTest(false, GPU_ALWAYS, GPU_WRITE_COLOR); set4(uf.tint, 1 / 255.f, 1 / 255.f, 1 / 255.f, 1 / 255.f); places(0); }
static void onto(C3D_RenderTarget* t, int x, int y, int w, int h, C3D_Tex* from, bool linear) { C3D_FrameDrawOn(t); C3D_SetViewport(x, y, w, h); C3D_TexSetFilter(from, linear ? GPU_LINEAR : GPU_NEAREST, linear ? GPU_LINEAR : GPU_NEAREST); C3D_TexBind(0, from); }
static void picture_to(C3D_RenderTarget* t, C3D_Tex* from, int y) { onto(t, 0, y, 240, 320, from, false); plain(); tev(1, 1, 0); blend(GPU_BLEND_ADD, GPU_ONE, GPU_ZERO, GPU_ONE, GPU_ZERO); places_of_picture(240 / 256.f, 320 / 512.f); rectangle(); }
static void scene_again(void) { C3D_FrameDrawOn(scene); C3D_SetViewport(0, 0, 240, 320); places(.5f); }
/* The bright parts (alpha over 0x80) at half size, blurred by laying the picture over itself, moved, twelve times half and half as the game does it (two moves in opposite directions in one go); then added to the picture */
static void glow(void)
{
    const float U = 120 / 128.f, V = 160 / 256.f; plain(); tev(1, 1, 0); onto(glow_[0], 0, 0, 120, 160, scene_t, false); blend(GPU_BLEND_ADD, GPU_ONE, GPU_ZERO, GPU_ONE, GPU_ZERO); C3D_AlphaTest(true, GPU_GREATER, 0x80); set4(uf.tcu, 0, -240 / 256.f * 512 / 416, 0, 239.5f / 256); set4(uf.tcv, -320 / 512.f, 0, 0, 319.5f / 512); rectangle(); C3D_AlphaTest(false, GPU_ALWAYS, 0); int k = 0;
    auto pass = [&] { onto(glow_[k ^ 1], 0, 0, 120, 160, &glow_t[k], true); k ^= 1; blend(GPU_BLEND_ADD, GPU_ONE, GPU_ZERO, GPU_ONE, GPU_ZERO); places_of_picture(U, V); rectangle(); blend(GPU_BLEND_ADD, GPU_CONSTANT_ALPHA, GPU_ONE_MINUS_CONSTANT_ALPHA, GPU_ONE, GPU_ZERO); };
    auto over = [&](float part, float mx, float my, float kx, float ky) { C3D_BlendingColor((u32)(part * 255 + .5f) << 24); places_of_picture(U, V, mx / 256, my / 208, kx, ky); rectangle(); };
    for (int s = 1; s <= 2; s++) for (int ax = 0; ax < 2; ax++) { pass(); over(1 / 3.f, ax * s, !ax * s, 1, 1); over(1 / 4.f, -ax * s, -!ax * s, 1, 1); }
    pass(); over(.5f, 0, 0, 1, 202 / 208.f); pass(); over(.5f, 0, 0, 250 / 256.f, 1); pass(); over(.5f, 0, 6, 1, 202 / 208.f); pass(); over(.5f, 6, 0, 250 / 256.f, 1);
    onto(scene, 0, 0, 240, 320, &glow_t[k], true); blend(GPU_BLEND_ADD, GPU_ONE, GPU_ONE, GPU_ZERO, GPU_ONE); places_of_picture(U, V); rectangle(); places(.5f);
}
static void layer_begin(void)      /* after C3D_FrameBegin: this picture's corners */
{
    tex_flush(); buf ^= 1; cv = corners[buf]; cw = 0; static const u8 K[6] = {0, 1, 3, 0, 3, 2}; for (int i = 0; i < 6; i++) { flat::Corner& c = cv[i]; c.x = K[i] & 1 ? 512 : 0; c.y = K[i] & 2 ? 416 : 0; c.z = 0; c.w = 1; c.s = c.x / 512; c.t = c.y / 512; memset(c.c, 255, 4); }
    cn = 6; const u32 n = std::min<u32>(out.v.size(), CORNERS - cn) / 3 * 3; fl_lost += out.v.size() - n; memcpy(cv + cn, out.v.data(), n * sizeof(flat::Corner)); GSPGPU_FlushDataCache(cv, (cn + n) * sizeof(flat::Corner));
}
static void layer_bind(void) { C3D_BindProgram(&pr[FLAT].p); C3D_SetAttrInfo(&attr2); C3D_BufInfo b; BufInfo_Init(&b); BufInfo_Add(&b, cv, sizeof(flat::Corner), 3, 0x210); C3D_SetBufInfo(&b); C3D_CullFace(GPU_CULL_NONE); set4(uf.depth, -NEAR / 16777216.f, -1, -1e-6f, 0); }
static void layer_draw(void)
{
    static const GPU_TESTFUNC T[8] = {GPU_NEVER, GPU_ALWAYS, GPU_LESS, GPU_LEQUAL, GPU_EQUAL, GPU_GEQUAL, GPU_GREATER, GPU_NOTEQUAL}, Z[4] = {GPU_NEVER, GPU_ALWAYS, GPU_GEQUAL, GPU_GREATER}; static const GPU_BLENDFACTOR F[] = {GPU_ZERO, GPU_ONE, GPU_SRC_ALPHA, GPU_ONE_MINUS_SRC_ALPHA, GPU_CONSTANT_COLOR, GPU_ONE_MINUS_CONSTANT_COLOR};
    fl_draws = 0; layer_bind(); scene_again(); bool copied = false; const u32 end = std::min<u32>(cn + out.v.size(), CORNERS);
    for (auto& b : out.b)
    {
        if (b.kind == flat::GLOWS) { glow(); copied = false; continue; } if (b.kind == flat::KEEPS) { picture_to(kept_, scene_t, 0); scene_again(); continue; } if (b.kind == flat::HALVES) { onto(glow_[0], 0, 0, 120, 160, scene_t, true); plain(); tev(1, 1, 0); blend(GPU_BLEND_ADD, GPU_ONE, GPU_ZERO, GPU_ONE, GPU_ZERO); places_of_picture(240 / 256.f, 320 / 512.f, -1 / 512.f, -1 / 416.f); rectangle(); scene_again(); continue; } if (cn + b.first + b.count > end) continue; const bool pic = b.tex == flat::PICTURE; if (pic && !copied) { picture_to(copy_, scene_t, 0); scene_again(); copied = true; } if (!pic) copied = false;
        u32 most = 0; for (u32 i = 0; i < b.count; i++) most = std::max<u32>(most, out.v[b.first + i].c[3]); const bool twice = most <= 0x80; bool ttwice = false; const int tex = b.tex == flat::NONE ? 0 : 1; const FlatTex* t = NULL;
        if (b.tex >= 0) { t = (const FlatTex*)fl->tex[b.tex]->own; if (!t) { fl_lost += b.count; continue; } ttwice = t->twice; C3D_Tex* x = const_cast<C3D_Tex*>(&t->t); C3D_TexSetFilter(x, GPU_LINEAR, GPU_LINEAR); C3D_TexSetWrap(x, b.rep_u ? GPU_REPEAT : GPU_CLAMP_TO_EDGE, b.rep_v ? GPU_REPEAT : GPU_CLAMP_TO_EDGE); C3D_TexBind(0, x); set4(uf.tcu, t->ku, 0, 0, 0); set4(uf.tcv, 0, t->kv, 0, 0); }
        else if (tex) { const bool half = b.tex == flat::HALF_PICTURE; C3D_Tex* x = half ? &glow_t[0] : pic ? &copy_t : b.tex == flat::LAST_PICTURE ? last_t : &kept_t; C3D_TexSetFilter(x, b.linear ? GPU_LINEAR : GPU_NEAREST, b.linear ? GPU_LINEAR : GPU_NEAREST); C3D_TexBind(0, x); if (half) places_of_picture(120 / 128.f, 160 / 256.f); else places_of_picture(240 / 256.f, 320 / 512.f); }
        const bool both = b.tfx == 0; const int alpha = !tex || !b.tcc ? 0 : both ? 2 : 1, doubled = (alpha != 1 && twice) + (alpha != 0 && ttwice), want = alpha == 2 ? 2 : 1; tev(!tex ? 0 : both ? 2 : 1, alpha, want - doubled, b.fog, b.fogcol); set4(uf.tint, 1 / 255.f, 1 / 255.f, 1 / 255.f, alpha != 1 && twice ? 2 / 255.f : 1 / 255.f);
        flat::Mix m; if (!flat::mix(b, m)) m = {flat::F_A, flat::F_1A, false}; C3D_AlphaTest(b.atst != 1, T[b.atst], std::min(255, b.aref * 2)); C3D_DepthTest(true, Z[b.ztst], (GPU_WRITEMASK)((b.colour ? 7 : 0) | (b.alpha ? 8 : 0) | (b.zwrite ? 16 : 0))); const u32 fix = std::min(255, b.fix * 2); C3D_BlendingColor(fix * 0x10101 | 0x80000000u); blend(m.minus ? GPU_BLEND_REVERSE_SUBTRACT : GPU_BLEND_ADD, F[m.src], F[m.dst], GPU_CONSTANT_ALPHA, GPU_ZERO);
        const int x0 = std::max<int>(0, b.sx0), x1 = std::min<int>(512, b.sx1 + 1), y0 = std::max<int>(0, b.sy0), y1 = std::min<int>(416, b.sy1 + 1); if (x0 >= x1 || y0 >= y1) continue;
        if (x0 || y0 || x1 < 512 || y1 < 416) { const u32 l = 240 - (y1 * 240 + 208) / 416, r = 240 - (y0 * 240 + 208) / 416, o = 320 - (x1 * 320 + 256) / 512, u = 320 - (x0 * 320 + 256) / 512; if (l >= r || o >= u) continue; C3D_SetScissor(GPU_SCISSOR_NORMAL, l, o, r, u); } else C3D_SetScissor(GPU_SCISSOR_DISABLE, 0, 0, 0, 0);
        C3D_DrawArrays(GPU_TRIANGLES, cn + b.first, b.count); fl_draws++;
    }
    picture_to(top, scene_t, 40);
}
