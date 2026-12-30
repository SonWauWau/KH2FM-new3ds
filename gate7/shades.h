/* Shadows of the characters. Part of stage.cpp. The game draws a simple body of the character from above into a small picture (128 x 128 points for the main character, 64 x 64 for others), softens it by a quarter of a point and lays it on the ground pieces around.
 * Here every shadow has a small picture of its own: alpha 255 where the body is, else 0; the outermost points stay empty, so nothing is drawn beside it */
static struct View { const Block* blocks; const float *bone, *matrix; const s16* slide; } vw; static void look_at(const Picture& p) { vw = {p.blocks.data(), p.bone.size() ? &p.bone[0] : nullptr, p.matrix.data(), nullptr}; } static void look_at(const between::Between& b) { vw = {b.blocks.data(), b.bone.size() ? &b.bone[0] : nullptr, b.matrix.data(), b.slide.empty() ? nullptr : b.slide.data()}; }      /* where the places come from: the step itself, or the middle between two steps */
static void bones_of(const Picture& p, const Call& c, const Draw& d, const Prog* q); static void corners_of(const Model* m, const Draw& d);
struct Field { C3D_Tex t; C3D_RenderTarget* r; int size; }; enum { LARGE = 3, SMALL = 12 }; static Field field[LARGE + SMALL]; static int field_of[LARGE + SMALL]; static u32 shades_lost;
static bool shades_start(void) { for (int i = 0; i < LARGE + SMALL; i++) { Field& f = field[i]; f.size = i < LARGE ? 128 : 64; if (!target(&f.t, &f.r, f.size, f.size, false)) return false; C3D_TexSetFilter(&f.t, GPU_LINEAR, GPU_LINEAR); } return true; }
static void one_colour(void) { C3D_TexEnv* e = C3D_GetTexEnv(0); C3D_TexEnvInit(e); C3D_TexEnvSrc(e, C3D_Both, GPU_CONSTANT, GPU_CONSTANT, GPU_CONSTANT); C3D_TexEnvFunc(e, C3D_Both, GPU_REPLACE); C3D_TexEnvInit(C3D_GetTexEnv(1)); }
static void shades_make(const Picture& p)
{
    look_at(p); if (p.shades.empty()) return; int big = 0, small = LARGE; C3D_TexBind(0, scene_t);      /* not read, but it must not be a picture that is drawn into */
    for (u32 i = 0; i < LARGE + SMALL; i++) field_of[i] = -1; for (u32 i = 0; i < p.shades.size(); i++) { int& n = p.shades[i].size > 64 ? big : small; if (i >= LARGE + SMALL || n >= (p.shades[i].size > 64 ? LARGE : LARGE + SMALL)) { shades_lost++; continue; } field_of[i] = n++; }
    layer_bind(); plain(); one_colour(); C3D_TexEnvColor(C3D_GetTexEnv(0), 0); blend(GPU_BLEND_ADD, GPU_ONE, GPU_ZERO, GPU_ONE, GPU_ZERO); for (int k = 0; k < LARGE + SMALL; k++) if (k < LARGE ? k < big : k < small) { C3D_FrameDrawOn(field[k].r); C3D_SetViewport(0, 0, field[k].size, field[k].size); rectangle(); }
    Prog* q = nullptr; C3D_Mtx m; one_colour(); C3D_TexEnvColor(C3D_GetTexEnv(0), 0xFF000000u);
    auto program = [&](int k) { if (q == &pr[k]) return; q = &pr[k]; C3D_BindProgram(&q->p); C3D_SetAttrInfo(k == JOINT ? &attr_soft : &attr); set4(q->tint, 0, 0, 0, 0); set4(q->fog, 0, 0, 0, 0); set4(q->sel, 0, 0, 0, 0); set4(q->uvx, 0, 0, 0, 0); C3D_FVUnifMtx4x4(GPU_VERTEX_SHADER, q->mvp, &m); };      /* JOINT: a character without a simple body is drawn whole, and its corners hang on several bones */
    for (u32 i = 0; i < p.shades.size() && i < LARGE + SMALL; i++)
    {
        if (field_of[i] < 0) continue; const Shade& h = p.shades[i]; const Field& f = field[field_of[i]]; const State& s = p.states[h.state]; const float* B = p.blocks[h.block].m; const float n = f.size, ox = (s.xyoffset & 0xFFFF) / 16.f - .5f, oy = (s.xyoffset >> 32 & 0xFFFF) / 16.f - .5f; float r[4][4];
        for (int k = 0; k < 4; k++) { const float x = B[k * 4], y = B[k * 4 + 1], w = B[k * 4 + 3]; r[0][k] = (x - ox * w) * 2 / n - w; r[1][k] = (y - oy * w) * 2 / n - w; r[2][k] = -.5f * w; r[3][k] = w; } for (int k = 0; k < 4; k++) m.r[k] = FVec4_New(r[k][0], r[k][1], r[k][2], r[k][3]);
        C3D_FrameDrawOn(f.r); C3D_SetViewport(0, 0, f.size, f.size); C3D_SetScissor(GPU_SCISSOR_NORMAL, 2, 2, f.size - 2, f.size - 2); q = nullptr;
        for (u32 k = h.first; k < h.first + h.count; k++) { const Call& c = p.bodies[k]; const Draw& d = c.m->draw[c.draw]; program(d.scroll & SOFT ? JOINT : BONE); set4(q->grid, d.grid[0], d.grid[1], d.grid[2], d.grid[3]); bones_of(p, c, d, q); corners_of(c.m, d); C3D_DrawElements(GPU_TRIANGLES, c.count, C3D_UNSIGNED_SHORT, c.m->ib + c.first); st_draws++; st_tris += c.count / 3; }
    }
}
static void shades_on(const Picture& p, size_t a, size_t e)      /* the ground pieces a to e, in the middle of the scene */
{
    Prog* q = &pr[SHADE]; C3D_BindProgram(&q->p); C3D_SetAttrInfo(&attr); C3D_AlphaTest(false, GPU_ALWAYS, 0); blend(GPU_BLEND_ADD, GPU_SRC_ALPHA, GPU_ONE_MINUS_SRC_ALPHA, GPU_ZERO, GPU_ONE); C3D_TexEnv* v = C3D_GetTexEnv(0); C3D_TexEnvInit(v); C3D_TexEnvSrc(v, C3D_RGB, GPU_CONSTANT, GPU_CONSTANT, GPU_CONSTANT); C3D_TexEnvFunc(v, C3D_RGB, GPU_REPLACE); C3D_TexEnvSrc(v, C3D_Alpha, GPU_TEXTURE0, GPU_CONSTANT, GPU_CONSTANT); C3D_TexEnvFunc(v, C3D_Alpha, GPU_MODULATE); C3D_TexEnvInit(C3D_GetTexEnv(1));
    int block = -1, state = -1, shade = -1, cull = -1; C3D_Mtx m; static const GPU_TESTFUNC Z[4] = {GPU_NEVER, GPU_ALWAYS, GPU_GEQUAL, GPU_GREATER};
    for (; a < e; a++)
    {
        const Ground& g = p.ground[a]; const Call& c = p.grounds[a]; const Draw& d = c.m->draw[c.draw]; const State& s = p.states[c.state]; if (g.shade >= LARGE + SMALL || field_of[g.shade] < 0 || c.m->kind != 2) continue;
        if (c.state != state) { if (state < 0 || p.states[state].xyoffset != s.xyoffset) block = -1; state = c.state; C3D_DepthTest(true, Z[s.test >> 17 & 3], GPU_WRITE_COLOR); } if (c.block != block) { block = c.block; camera(vw.blocks[block], s, &m); C3D_FVUnifMtx4x4(GPU_VERTEX_SHADER, q->mvp, &m); }
        if (g.shade != shade) { shade = g.shade; C3D_TexBind(0, &field[field_of[shade]].t); C3D_TexEnvColor(C3D_GetTexEnv(0), std::min<u32>(255, p.shades[shade].alpha * 255 / 128) << 24); } if (d.cull != cull) { cull = d.cull; C3D_CullFace(cull ? GPU_CULL_BACK_CCW : GPU_CULL_NONE); }
        const float* M = &vw.matrix[g.matrix * 16]; const float w = 1 / (d.grid[0] * M[3] + d.grid[1] * M[7] + d.grid[2] * M[11] + M[15]); for (int k = 0; k < 2; k++) set4(q->sh + k, M[k] * w, M[4 + k] * w, M[8 + k] * w, (d.grid[0] * M[k] + d.grid[1] * M[4 + k] + d.grid[2] * M[8 + k] + M[12 + k]) * w);
        set4(q->grid, d.grid[0], d.grid[1], d.grid[2], d.grid[3]); corners_of(c.m, d); C3D_DrawElements(GPU_TRIANGLES, c.count, C3D_UNSIGNED_SHORT, c.m->ib + c.first); st_draws++; st_tris += c.count / 3;
    }
}
