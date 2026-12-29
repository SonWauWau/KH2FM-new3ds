/* The drawing of Gate 3, its code unchanged (gate3/app/main.cpp is included), at a real 30 pictures a second in step with the game */
#include "draw.h"
#include <vector>
#define __ctru_heap_size g3_heap_size
#define __ctru_linear_heap_size g3_linear_size
#define main g3_main
#pragma GCC diagnostic ignored "-Wunused-function"
#pragma GCC diagnostic ignored "-Wunused-variable"
#include "../gate3/app/main.cpp"
#undef main
bool draw_miscount = false; Step* steps[2]; volatile int draw_state = 0; static LightEvent e_begin, e_go, e_done, e_end; static volatile int sc_no, sc_n;
static void view(const Cfg& c, int k, float* eye, float* at) { const int s = k / 240 % room.h->nspot; const float an = (k % 240) * 6.2831853f / 240; scene(c, room.spot[s], an); camera(room.spot[s], an, eye, at); }      /* as turn() in Gate 3 */
static u32 refresh(void) { return C3D_FrameCounter(0); }
static volatile u32 done_n = 0, done_at[64]; static void picture_done(void*) { done_at[done_n & 63] = C3D_FrameCounter(0); done_n = done_n + 1; }      /* the chip copied a finished picture for the screen (one per frame()); it appears with the next refresh */
static void run(int no, int n)
{
    Cfg c; c.enemies = no ? 6 : 3; float eye[3], at[3]; static Rec r[2]; for (int i = 0; i < 6; i++) { view(c, 0, eye, at); frame(c, eye, at, NULL); }
    Step* s = steps[no]; u32 last = refresh(); const u32 t0 = tick; std::vector<u32> began(n);
    for (int k = 0; k < n; k++) {
        view(c, k, eye, at); while (refresh() - last < 2) gspWaitForVBlank(); const u32 v = refresh(); s[k].gap = v - last; last = v; began[k] = v;
        LightEvent_Signal(&e_go);
#ifdef PLANT      /* faults on purpose: does the test notice? */
        if (no && k % 10 == 5) svcSleepThread(45000000); if (!no && k == 100) { Cfg x = c; x.enemies = 4; view(x, k, eye, at); }
#endif
        frame(c, eye, at, &r[k & 1]); if (k) { s[k - 1].gpu = r[~k & 1].gpu; s[k - 1].ready = done_at[(t0 + k - 1) & 63] + 1 - began[k - 1]; }
        s[k].cpu = r[k & 1].cpu; s[k].draws = r[k & 1].draws; s[k].tris = r[k & 1].tris; LightEvent_Wait(&e_done);
    }
    frame(c, eye, at, NULL); s[n - 1].gpu = r[(n - 1) & 1].gpu; s[n - 1].ready = done_at[(t0 + n - 1) & 63] + 1 - began[n - 1]; for (int i = 0; i < 120 && done_n != tick; i++) gspWaitForVBlank(); if (done_n != tick) draw_miscount = true;      /* one "ready" per picture, or the table is wrong */
    if (emu_like) { picture(c, 0, 60, no ? "both_fight" : "both_walk"); tick += 4; }      /* picture() draws 4 and sets the clock back */
}
static void draw_main(void*)
{
    /* the setup of render_main() in Gate 3 */
    C3D_Init(6 << 20); gspSetEventCallback(GSPGPU_EVENT_PPF, picture_done, NULL, false); top = C3D_RenderTargetCreate(240, 400, GPU_RB_RGBA8, GPU_RB_DEPTH24_STENCIL8); topw = NULL; C3D_RenderTargetSetOutput(top, GFX_TOP, GFX_LEFT, GX_TRANSFER_IN_FORMAT(GX_TRANSFER_FMT_RGBA8) | GX_TRANSFER_OUT_FORMAT(GX_TRANSFER_FMT_RGB8));
    bool ok = top && C3D_TexInitVRAM(&atlas, 512, 512, GPU_RGBA8); if (ok) { C3D_TexSetFilter(&atlas, GPU_LINEAR, GPU_LINEAR); C3D_TexSetWrap(&atlas, GPU_CLAMP_TO_EDGE, GPU_CLAMP_TO_EDGE); shadow_rt = C3D_RenderTargetCreateFromTex(&atlas, GPU_TEXFACE_2D, 0, -1); ok = shadow_rt != NULL; }
    for (int i = 0; ok && i < TILES; i++) { C3D_Tex* t = &shade[i]; *t = atlas; t->data = (u8*)atlas.data + i * 0x10000; t->size = 0x10000; t->width = t->height = 128; C3D_TexSetWrap(t, GPU_CLAMP_TO_EDGE, GPU_CLAMP_TO_EDGE); shade_rt[i] = C3D_RenderTargetCreateFromTex(t, GPU_TEXFACE_2D, 0, -1); ok = shade_rt[i] != NULL; }
    prog(&pr_room, room_shbin, room_shbin_size); prog(&pr_skin, skin_shbin, skin_shbin_size); prog(&pr_recv, recv_shbin, recv_shbin_size); AttrInfo_Init(&attr); AttrInfo_AddLoader(&attr, 0, GPU_SHORT, 4); AttrInfo_AddLoader(&attr, 1, GPU_SHORT, 2); AttrInfo_AddLoader(&attr, 2, GPU_UNSIGNED_BYTE, 4); make_quads();
    ok = ok && load(&hud, "hud") && load(&sora, "P_EX100") && load(&donald, "P_EX020") && load(&goofy, "P_EX030"); for (int i = 0; ok && i < NENEMY; i++) ok = load(&enemy[i], ENAME[i]); ok = ok && open_room(0);
    if (!ok) { draw_state = 2; return; }
    { Cfg c; float eye[3], at[3]; for (int i = 0; i < 20; i++) { view(c, 0, eye, at); frame(c, eye, at, NULL); } C3D_FrameSync(); C3D_FrameSync(); } draw_state = 1;
    for (;;) { LightEvent_Wait(&e_begin); run(sc_no, sc_n); LightEvent_Signal(&e_end); }
}
bool draw_start(bool emulator)
{
    emu_like = emulator; LightEvent_Init(&e_begin, RESET_ONESHOT); LightEvent_Init(&e_go, RESET_ONESHOT); LightEvent_Init(&e_done, RESET_ONESHOT); LightEvent_Init(&e_end, RESET_ONESHOT);
    return threadCreate(draw_main, NULL, 256 << 10, 0x28, 2, true) != NULL;
}
void draw_begin(int no, int n) { steps[no] = (Step*)calloc(n + 1, sizeof(Step)); sc_no = no; sc_n = n; LightEvent_Signal(&e_begin); LightEvent_Wait(&e_go); }
void draw_next(int k, float game, float io) { Step& s = steps[sc_no][k]; s.game = game; s.io = io; const bool end = k + 1 >= sc_n; LightEvent_Signal(&e_done); LightEvent_Wait(end ? &e_end : &e_go); }
u32 draw_tick(void) { return tick; }
bool draw_chip(void) { return g_wait; }
float draw_free(void) { return linearSpaceFree() / 1048576.0f; }
