/* The PS2's kernel (threads, semaphores, interrupts, time), the game's own task switch, and the way from an address to a function */
#include "os.h"
#include "../gate7/snd.h"
#include <set>
#ifndef __3DS__
#include <sys/mman.h>
#include <signal.h>
#include <execinfo.h>
#include <unistd.h>
#include <xmmintrin.h>
#include <time.h>
#include <sys/time.h>
#include <ucontext.h>
#endif
u64 now = 0; int verbose = 1; long frames = 0; static long max_frames = 600; static bool in_int = false, want = false; static int32_t given = 0;
PS2Runtime* runtime;
/* ---- host stacks */
static long st_switch, st_look, st_yield, st_sys, st_fib;      /* counts for stat() */
struct Fiber { void* sp; u8* mem; LCtx keep; std::function<void()> f; };
static Fiber main_fiber, *cur = &main_fiber; static std::vector<Fiber*> spare; static std::vector<Fiber*> all_fibers;
extern "C" void gm_switch(void** save, void* load);
#ifdef __3DS__
enum { HOSTSTACK = 0x10000 };      /* host_stacks() says how much of it was ever used: never more than 14.3 KB so far. With 0x40000 the heap was full after 8 minutes on the 2DS */
asm(".text\n.arm\n.align 2\n.globl gm_switch\n.type gm_switch, %function\ngm_switch:\n push {r3-r11, lr}\n vpush {d8-d15}\n str sp, [r0]\n mov sp, r1\n vpop {d8-d15}\n pop {r3-r11, pc}\n");
static void fiber_main(void) { cur->f(); die("a host stack ended"); }
static Fiber* fiber_new(std::function<void()> f)
{
    Fiber* n; if (spare.empty()) { st_fib++; n = new Fiber; n->mem = host_stack(HOSTSTACK); for (u32 i = 0; i < HOSTSTACK; i += 4) *(gm_u32*)(n->mem + i) = 0x5A5AA5A5; all_fibers.push_back(n); } else { n = spare.back(); spare.pop_back(); }
    n->f = f; u32* s = (u32*)(n->mem + HOSTSTACK - 64); *--s = (u32)fiber_main; for (int i = 0; i < 9 + 16; i++) *--s = 0; n->sp = s; memset(&n->keep, 0, sizeof(LCtx)); return n;
}
u32 host_stacks(int* n) { u32 most = 0; for (Fiber* f : all_fibers) { u32 i = 0; while (i < HOSTSTACK && *(gm_u32*)(f->mem + i) == 0x5A5AA5A5) i += 4; most = std::max(most, HOSTSTACK - i); } *n = all_fibers.size(); return most; }
#else
enum { HOSTSTACK = 0x200000 };
asm(".text\n.globl gm_switch\ngm_switch:\n push %rbp\n push %rbx\n push %r12\n push %r13\n push %r14\n push %r15\n sub $8,%rsp\n stmxcsr (%rsp)\n mov %rsp,(%rdi)\n mov %rsi,%rsp\n ldmxcsr (%rsp)\n add $8,%rsp\n pop %r15\n pop %r14\n pop %r13\n pop %r12\n pop %rbx\n pop %rbp\n ret\n");
static void fiber_main(void) { cur->f(); die("a host stack ended"); }
static Fiber* fiber_new(std::function<void()> f)
{
    Fiber* n; if (spare.empty()) { st_fib++; n = new Fiber; n->mem = (u8*)mmap(0, HOSTSTACK, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_NORESERVE, -1, 0); mprotect(n->mem, 0x4000, PROT_NONE); } else { n = spare.back(); spare.pop_back(); }
    n->f = f; void** s = (void**)(n->mem + HOSTSTACK - 64); *--s = 0; *--s = (void*)fiber_main; for (int i = 0; i < 6; i++) *--s = 0; *--s = (void*)(uintptr_t)_mm_getcsr(); n->sp = s; memset(&n->keep, 0, sizeof(LCtx)); return n;
}
#endif
static void fiber_to(Fiber* n) { if (n == cur) return; st_switch++; Fiber* o = cur; o->keep = *C; cur = n; gm_switch(&o->sp, n->sp); const int32_t b = C->budget; *C = cur->keep; C->budget = b; }      /* (a new one sets up C itself) */
/* ---- messages */
#ifdef __3DS__
static void out(const char* f, va_list a) { char b[600]; int l = snprintf(b, sizeof(b), "[%8.4f] ", (double)now / CLOCK); vsnprintf(b + l, sizeof(b) - l, f, a); host_out(b); }
static void trace(void) {} static void threads_print(void); static bool dying = false;
void die(const char* f, ...) { va_list a; va_start(a, f); out(f, a); va_end(a); if (!dying) { dying = true; char b[80]; snprintf(b, sizeof(b), "in picture %ld", frames); host_out(b); } host_end(false); }
#else
static FILE* logf_; static void out(const char* f, va_list a) { char b[4000]; vsnprintf(b, sizeof(b), f, a); fprintf(logf_ ? logf_ : stdout, "[%8.4f] %s\n", (double)now / CLOCK, b); fflush(logf_ ? logf_ : stdout); }
static void trace(void) { void* p[60]; int n = backtrace(p, 60); fflush(stdout); char c[4000]; int l = snprintf(c, sizeof(c), "addr2line -f -s -e /proc/%d/exe", getpid()); for (int i = 2; i < n; i++) l += snprintf(c + l, sizeof(c) - l, " %p", (void*)((char*)p[i] - 1)); snprintf(c + l, sizeof(c) - l, " | paste - - | awk '{print \"    \" $1, $2}' | grep -v '??' | head -40"); if (system(c)) {} }
static void threads_print(void); static bool dying = false;
void die(const char* f, ...) { va_list a; va_start(a, f); out(f, a); va_end(a); if (!dying) { dying = true; printf("STOP. The way here:\n"); trace(); threads_print(); if (const char* o = getenv("STOPMEM")) if (FILE* m = fopen(o, "wb")) { fwrite(RAM, 1, 32 << 20, m); fclose(m); } } fflush(stdout); _exit(3); }
static void crash(int s, siginfo_t* i, void*) { if (s == SIGALRM) die("nothing happened for 10 seconds: an endless loop"); die("signal %d at host address %p", s, i->si_addr); }
#endif
void note(const char* f, ...) { if (!verbose) return; va_list a; va_start(a, f); out(f, a); va_end(a); }
std::string text(u32 a) { std::string s; for (int i = 0; i < 300 && M8(a + i); i++) s += (char)M8(a + i); return s; }
/* ---- address to function */
extern const FnTab tab_main[], tab_ovl_title[], tab_ovl_shop[], tab_ovl_movie[], tab_ovl_gumibattle[], tab_ovl_gumimenu[];
static struct { const char* n; const FnTab* t; int c; u8 head[64]; } mods[] = {{"main", tab_main}, {"title", tab_ovl_title}, {"shop", tab_ovl_shop}, {"movie", tab_ovl_movie}, {"gumibattle", tab_ovl_gumibattle}, {"gumimenu", tab_ovl_gumimenu}};
static int ovl = 0; enum { OVL = 0x1F18000 };
static const FnTab* find(int m, u32 a) { const FnTab* t = mods[m].t; int l = 0, h = mods[m].c; while (l < h) { int k = (l + h) / 2; if (t[k].a < a) l = k + 1; else h = k; } return l < mods[m].c && t[l].a == a ? &t[l] : NULL; }
/* the game's "go to this room": only ever called directly, so it is not on the list; lib.cpp's warp needs it */
void FUN_00104f58_0x104f58(uint32_t, uint32_t, uint32_t, uint32_t, float, float, float, float, float, float, float, float);
static void t_goto(void) { FUN_00104f58_0x104f58(A0, A1, A2, A3, C->f_[12], C->f_[13], C->f_[14], C->f_[15], C->f_[16], C->f_[17], C->f_[18], C->f_[19]); }
uint64_t ps2__ZN2YS8PROGRESS7SetFlagEi_0x181178(uint32_t, uint32_t, uint64_t); static void t_flag(void) { C->g[2] = ps2__ZN2YS8PROGRESS7SetFlagEi_0x181178(A0, C->g[29], C->g[30]); }      /* a step of the story, for the tests */
/* for the tests (play.cpp, "call"): 105DE0 opens a shop (its number); 1041F0 the way of the Gummi ship (its number), then 102080 with 32BA48 flies it, with 32BA90 opens the Gummi garage */
void func_00105de0_0x105de0(uint32_t, uint32_t, uint64_t); void func_001041f0_0x1041f0(uint32_t); static const FnTab extra_[] = {{0x105DE0, [] { func_00105de0_0x105de0(A0, C->g[29], C->g[30]); }, "shop"}, {0x1041F0, [] { func_001041f0_0x1041f0(A0); }, "way of the Gummi ship"}};
static const FnTab* lookup(u32 a)
{
    if (const FnTab* t = find(0, a)) return t; for (const FnTab& g : extra_) if (g.a == a) return &g; if (a == 0x181178) { static const FnTab g = {0x181178, t_flag, "PROGRESS::SetFlag"}; return &g; } if (a == 0x104F58) { static const FnTab g = {0x104F58, t_goto, "FUN_00104f58"}; return &g; } if (a < OVL) return NULL;
    if (!ovl || memcmp(mods[ovl].head, RAM + OVL, 64)) { ovl = 0; for (int i = 1; i < 6; i++) if (!memcmp(mods[i].head, RAM + OVL, 64)) { ovl = i; note("code overlay: %s", mods[i].n); break; } if (!ovl) die("call to 0x%x, but no overlay is loaded", a); }
    return find(ovl, a);
}
const char* where(u32 a) { const FnTab* t = a >= 0x100000 && a < 0x2000000 && !(a & 3) ? (a < OVL ? find(0, a) : ovl ? find(ovl, a) : NULL) : NULL; return t ? t->n : "?"; }
GmFn gm_lookup_call(u32 a)
{
    static struct { u32 a; GmFn f; } last[4096]; auto& k = last[a >> 2 & 4095]; st_look++; if (k.a == a) return k.f;      /* the main program never changes; the overlays are looked up every time */
    const FnTab* t = lookup(a); if (!t) die("call through a register to 0x%x: not on the list", a); if (a < OVL) k = {a, t->f}; return t->f;
}
void gm_lost(u32 pc) { die("a function did not come back to 0x%x", pc); }
void gm_noreturn(LCtx*) { die("a function came back that never does"); }
void gm_255(const char* f, float a, float b) { static std::map<std::string, int> n; u32 x, y; memcpy(&x, &a, 4); memcpy(&y, &b, 4); if (n[f]++ < 1) note("number beyond the range in %s: %08x %08x", f, x, y); }      /* only with GM_WATCH255, see lean_rt.h */
void gm_break(u32 pc) { die("break at 0x%x (division by zero)", pc); }
void gm_overflow(LCtx*, u32 pc) { die("overflow at 0x%x", pc); }
/* ---- time */
/* who called what runs now */
u32 game_from(void) { return (u32)C->g[31]; }
/* something that runs beside the game and waits in between (the sound program's threads): side_run goes there, side_wait comes back */
struct Side { Fiber *f, *back; }; static Side* side_now = NULL; void* side_new(std::function<void()> f) { Side* s = new Side; s->f = fiber_new(f); s->back = NULL; return s; } void side_run(void* p) { Side* s = (Side*)p; s->back = cur; side_now = s; fiber_to(s->f); side_now = NULL; } void side_wait(void) { fiber_to(side_now->back); }
/* what is going to happen: the latest first, the next one at the end (of those at the same moment the older one happens first). There are few; every transfer makes one */
struct Event { u64 first; u32 fn; }; static std::vector<Event> events; static std::vector<std::function<void()>> todo; static std::vector<u32> todo_free;      /* the functions stay where they are (todo), only 16 bytes move */
void at(u64 w, std::function<void()> f)
{
    u32 k; if (todo_free.empty()) { k = todo.size(); todo.push_back(std::move(f)); } else { k = todo_free.back(); todo_free.pop_back(); todo[k] = std::move(f); }
    size_t a = 0, b = events.size(); while (a < b) { const size_t m = (a + b) / 2; if (events[m].first <= w) b = m; else a = m + 1; } events.insert(events.begin() + a, Event{w, k});      /* behind all that are later than w */
}
static int slow = 1;       /* SLOW="5 20500": from picture 20500 on every instruction takes five times as long on the game's clock */
static void budget_new(void) { u64 n = events.empty() ? now + 100000 : events.back().first; int64_t b = n > now ? n - now : 1; if (b > 200000) b = 200000; if (slow > 1) b = b / slow + 1; C->budget = given = (int32_t)b; }
static void charge(void) { if (in_int) return; const int32_t d = given - C->budget; if (d > 0) now += (u64)d * slow; given = C->budget; }
u32 call(u32 fn, u32 a0, u32 a1, u32 a2, u32 a3)
{
    static LCtx keep[4]; static int deep = 0; if (deep == 4) die("interrupt in interrupt"); keep[deep] = *C; const bool was = in_int; in_int = true; C->budget = 1 << 30; C->g[4] = (int64_t)(s32)a0; C->g[5] = (int64_t)(s32)a1; C->g[6] = (int64_t)(s32)a2; C->g[7] = (int64_t)(s32)a3;
    C->g[29] = 0x7F000 - deep * 0x4000; C->g[31] = 0; deep++; gm_lookup_call(fn)(); deep--; const u32 r = (u32)C->g[2]; const auto st = C->cop0_status; *C = keep[deep]; (void)st; in_int = was; return r;
}
static bool open_int(void) { return C->cop0_status & 0x10000; }
static void happen(void) { while (!events.empty() && events.back().first <= now) { const u32 k = events.back().fn; auto f = std::move(todo[k]); todo[k] = nullptr; todo_free.push_back(k); events.pop_back(); const bool w = in_int; in_int = true; f(); in_int = w; } }
/* ---- interrupts */
struct Handler { int id, cause; u32 fn, arg, gp; }; static std::vector<Handler> ints, dmas; static int next_id = 1; static u32 int_mask = 0, dma_mask = 0;
static void run(std::vector<Handler>& v, int cause) { const auto c = v; for (auto& h : c) if (h.cause == cause) { const u64 gp = C->g[28]; C->g[28] = h.gp; const s32 r = call(h.fn, cause, h.arg, 0); C->g[28] = gp; if (r == -1) break; } }
void interrupt(int cause) { if (int_mask >> cause & 1) run(ints, cause); }
bool int_on(int cause) { if (int_mask >> cause & 1) for (auto& h : ints) if (h.cause == cause) return true; return false; }
bool dma_on(int ch) { return dma_mask >> ch & 1; }
void dma_interrupt(int ch) { if (dma_on(ch)) run(dmas, ch); }
/* ---- threads */
bool os_idle = false; static u64 picture_at = 0; float os_phase(void) { return (float)(now - picture_at) / FRAME; }      /* idle: every thread of the game waits. phase: where in this 1/60 s the game's clock is, 0 to 1 */
enum { RUN = 1, READY = 2, WAIT = 4, SUSPEND = 8, DORMANT = 16 }; enum { W_NONE, W_SLEEP, W_SEMA, W_HOST };
struct Thread { int id, status, prio, prio0, wake, why, sema; u32 fn, stack, size, gp, attr, option; Fiber* fiber; bool suspended; u64 order; std::function<bool()> ready; };
static std::map<int, Thread*> threads; static Thread* me; static u64 order = 0; static int next_thread = 1;
struct Sema { int count, max, init; u32 option; }; static std::map<int, Sema> semas; static int next_sema = 1;
static void threads_print(void)
{
    printf("threads (now: %d):\n", me ? me->id : 0); for (auto& [i, t] : threads) printf("  %d %s prio %d start %x %s%s\n", i, t->status == RUN ? "runs" : t->status == READY ? "ready" : t->status == DORMANT ? "off" : t->why == W_SLEEP ? "sleeps" : t->why == W_SEMA ? ("waits for semaphore " + std::to_string(t->sema)).c_str() : "waits", t->prio, t->fn, where(t->fn), t->suspended ? " suspended" : "");
    for (auto& [i, s] : semas) printf("  semaphore %d: %d of %d\n", i, s.count, s.max);
}
static Thread* best(void) { Thread* b = NULL; for (auto& [i, t] : threads) if ((t->status == READY || t->status == RUN) && !t->suspended && (!b || t->prio < b->prio || t->prio == b->prio && t->order < b->order)) b = t; return b; }
static void ready(Thread* t) { t->status = READY; t->order = ++order; want = true; }
static void poll_host(void) { for (auto& [i, t] : threads) if (t->status == WAIT && t->why == W_HOST && t->ready()) ready(t); }
static void schedule(void)      /* gives the processor to the most important thread that can run; comes back when it is this one's turn again */
{
    for (;;) {
        want = false; poll_host(); Thread* b = best();
        if (b) { if (b != me) { if (me && me->status == RUN) me->status = READY; me = b; b->status = RUN; budget_new(); if (b->fiber != cur) fiber_to(b->fiber); } else b->status = RUN; if (me->status == RUN) return; continue; }
        if (events.empty()) die("no thread can run and nothing is going to happen"); if (events.back().first > now) now = events.back().first; const auto s = C->cop0_status; C->cop0_status |= 0x10000; os_idle = true; happen(); os_idle = false; C->cop0_status = s;
    }
}
#ifdef __3DS__
extern "C" int32_t gm_yield_c(int32_t b)      /* through gate2/keep.s */
#else
int32_t gm_yield(int32_t b)
#endif
{
    st_yield++;
    if (in_int) return 1 << 30; C->budget = b; if (given > b) now += (u64)(given - b) * slow; given = b; dma_poll(); if (open_int()) { happen(); if (want) schedule(); } budget_new(); return C->budget;
}
void wait_until(std::function<bool()> r) { if (r()) return; if (in_int) die("waiting in an interrupt"); me->status = WAIT; me->why = W_HOST; me->ready = r; schedule(); }
bool sema_signal(int id)
{
    auto s = semas.find(id); if (s == semas.end()) return false; Thread* w = NULL; for (auto& [i, t] : threads) if (t->status == WAIT && t->why == W_SEMA && t->sema == id && (!w || t->order < w->order)) w = t;
    if (w) { ready(w); return true; } if (s->second.count < s->second.max) s->second.count++; return true;
}
static void thread_end(Thread* t) { if (t->fiber) { if (t->fiber != cur) spare.push_back(t->fiber); t->fiber = NULL; } t->status = DORMANT; }
static void thread_start(Thread* t, u32 arg)
{
    t->prio = t->prio0; t->wake = 0; t->suspended = false; t->fiber = fiber_new([t, arg] { memset((void*)C, 0, sizeof(LCtx)); C->cop0_status = 0x10000; C->g[4] = (int64_t)(s32)arg; C->g[28] = t->gp; C->g[29] = t->stack + t->size - 0x20; C->g[31] = 0; budget_new(); gm_lookup_call(t->fn)(); note("thread %d ended by itself", t->id); t->status = DORMANT; schedule(); }); ready(t);
}
static Thread* thr(u32 id) { auto t = threads.find(id == 0 && me ? me->id : id); return t == threads.end() ? NULL : t->second; }
static std::map<u32, u32> alarms; static int next_alarm = 1;
void os_syscall(int n)
{
    st_sys++;
    const bool in = in_int; const int k = n < 0 ? -n : n; Thread* t;
    switch (k) {
    case 0x02: note("video mode: interlace %d mode %d field %d", A0, A1, A2); return ret(0);
    case 0x04: die("the game ends itself, Exit(%d)", A0);
    case 0x06: die("the game starts another program: %s", text(A0).c_str());
    case 0x0D: case 0x0E: case 0x0F: return ret(0);
    case 0x10: ints.insert(A2 ? ints.end() : ints.begin(), {next_id, (int)A0, A1, A3, (u32)C->g[28]}); note("interrupt %d -> %s", A0, where(A1)); return ret(next_id++);
    case 0x12: dmas.insert(A2 ? dmas.end() : dmas.begin(), {next_id, (int)A0, A1, A3, (u32)C->g[28]}); note("DMA interrupt %d -> %s", A0, where(A1)); return ret(next_id++);
    case 0x11: case 0x13: { auto& v = k == 0x11 ? ints : dmas; for (size_t i = 0; i < v.size(); i++) if (v[i].cause == (int)A0 && v[i].id == (int)A1) { v.erase(v.begin() + i); return ret(0); } return ret(-1); }
    case 0x14: case 0x1A: { const bool w = int_mask >> A0 & 1; int_mask |= 1u << A0; return ret(!w); }
    case 0x15: case 0x1B: { const bool w = int_mask >> A0 & 1; int_mask &= ~(1u << A0); return ret(w); }
    case 0x16: case 0x1C: { const bool w = dma_mask >> A0 & 1; dma_mask |= 1u << A0; return ret(!w); }
    case 0x17: case 0x1D: { const bool w = dma_mask >> A0 & 1; dma_mask &= ~(1u << A0); return ret(w); }
    case 0x18: case 0x1E: { const int id = next_alarm++; const u32 fn = A1, arg = A2, time = A0, gp = (u32)C->g[28]; alarms[id] = 1; at(now + (u64)(time & 0xFFFF) * LINE, [=] { if (!alarms.erase(id)) return; const u64 g = C->g[28]; C->g[28] = gp; call(fn, id, time, arg); C->g[28] = g; }); return ret(id); }
    case 0x19: case 0x1F: return ret(alarms.erase(A0) ? 0 : -1);
    case 0x20: { t = new Thread(); const u32 p = A0; t->id = next_thread++; t->status = DORMANT; t->fn = M32(p + 4); t->stack = M32(p + 8); t->size = M32(p + 12); t->gp = M32(p + 16); t->prio0 = t->prio = M32(p + 20); t->attr = M32(p + 28); t->option = M32(p + 32); threads[t->id] = t; note("thread %d: %s, prio %d, stack %x + %x", t->id, where(t->fn), t->prio, t->stack, t->size); return ret(t->id); }
    case 0x21: if (!(t = thr(A0)) || t->status != DORMANT) return ret(-1); threads.erase(t->id); delete t; return ret(A0);
    case 0x22: if (!(t = thr(A0)) || t->status != DORMANT) return ret(-1); { const int id = A0; thread_start(t, A1); ret(id); if (!in) schedule(); } return;
    case 0x23: case 0x24: t = me; note("thread %d ends", t->id); if (k == 0x24) threads.erase(t->id); t->status = DORMANT; schedule(); die("a thread that ended runs again");
    case 0x25: case 0x26: if (!(t = thr(A0)) || t == me) return ret(-1); thread_end(t); return ret(A0);
    case 0x29: case 0x2A: if (!(t = thr(A0))) return ret(-1); { const int o = t->prio; t->prio = A1; t->order = ++order; want = true; ret(o); if (!in) schedule(); } return;
    case 0x2B: case 0x2C: { const int p = A0; for (auto& [i, x] : threads) if (x->prio == p && (x->status == READY || x->status == RUN) && !x->suspended && x == best()) { x->order = ++order; break; } want = true; ret(p); if (!in) schedule(); return; }
    case 0x2D: case 0x2E: if (!(t = thr(A0)) || t->status != WAIT) return ret(-1); ready(t); ret(A0); if (!in) schedule(); return;
    case 0x2F: return ret(me ? me->id : 1);
    case 0x30: case 0x31: if (!(t = thr(A0))) return ret(-1); if (const u32 p = A1) { M32(p) = t->suspended ? SUSPEND | (t->status == WAIT ? WAIT : 0) : t->status; M32(p + 4) = t->fn; M32(p + 8) = t->stack; M32(p + 12) = t->size; M32(p + 16) = t->gp; M32(p + 20) = t->prio0; M32(p + 24) = t->prio; M32(p + 28) = t->attr; M32(p + 32) = t->option; M32(p + 36) = t->why == W_SLEEP ? 1 : t->why == W_SEMA ? 2 : 0; M32(p + 40) = t->sema; M32(p + 44) = t->wake; } return ret(t->suspended ? SUSPEND : t->status);
    case 0x32: if (me->wake) { me->wake--; return ret(me->id); } { const int id = me->id; me->status = WAIT; me->why = W_SLEEP; schedule(); return ret(id); }
    case 0x33: case 0x34: if (!(t = thr(A0))) return ret(-1); if (t->status == WAIT && t->why == W_SLEEP) { ready(t); } else t->wake++; ret(A0); if (!in && want) schedule(); return;
    case 0x35: case 0x36: if (!(t = thr(A0))) return ret(-1); { const int w = t->wake; t->wake = 0; return ret(w); }
    case 0x37: case 0x38: if (!(t = thr(A0))) return ret(-1); t->suspended = true; ret(A0); want = true; if (!in) schedule(); return;
    case 0x39: case 0x3A: if (!(t = thr(A0))) return ret(-1); t->suspended = false; ret(A0); want = true; if (!in) schedule(); return;
    case 0x3C: { const u32 st = A1, sz = A2; me = new Thread(); me->id = next_thread++; me->status = RUN; me->prio = me->prio0 = 0; me->gp = A0; me->stack = st; me->size = sz; me->fiber = cur; me->fn = 0x10001C; threads[me->id] = me; note("main thread: stack %x + %x, gp %x", st, sz, A0); return ret((st == 0xFFFFFFFF ? 0x2000000 : st + sz) - 0x2A0); }
    case 0x3D: note("heap: %x + %x", A0, A1); M32(0x7FF00) = A0; M32(0x7FF04) = A1 == 0xFFFFFFFF ? 0x1FE0000 : A0 + A1; return ret(M32(0x7FF04));
    case 0x3E: return ret(M32(0x7FF04));
    case 0x40: { const u32 p = A0; semas[next_sema] = {(int)M32(p + 8), (int)M32(p + 4), (int)M32(p + 8), M32(p + 20)}; return ret(next_sema++); }
    case 0x41: { const int id = A0; if (!semas.erase(id)) return ret(-1); for (auto& [i, x] : threads) if (x->status == WAIT && x->why == W_SEMA && x->sema == id) { x->sema = -1; ready(x); } ret(id); if (!in && want) schedule(); return; }
    case 0x42: case 0x43: { const u32 id = A0; ret(sema_signal(id) ? id : -1); if (!in && want) schedule(); return; }
    case 0x44: { const int id = A0; auto s = semas.find(id); if (s == semas.end()) return ret(-1); if (s->second.count > 0) { s->second.count--; return ret(id); } if (in) die("WaitSema in an interrupt"); me->status = WAIT; me->why = W_SEMA; me->sema = id; me->order = ++order; schedule(); return ret(me->sema < 0 ? -1 : id); }
    case 0x45: case 0x46: { auto s = semas.find(A0); if (s == semas.end() || s->second.count <= 0) return ret(-1); s->second.count--; return ret(A0); }
    case 0x47: case 0x48: { auto s = semas.find(A0); if (s == semas.end()) return ret(-1); const u32 p = A1; int w = 0; for (auto& [i, x] : threads) w += x->status == WAIT && x->why == W_SEMA && x->sema == (int)A0; M32(p) = s->second.count; M32(p + 4) = s->second.max; M32(p + 8) = s->second.init; M32(p + 12) = w; M32(p + 20) = s->second.option; return ret(A0); }
    case 0x4A: return ret(0);
    case 0x4B: M32(A0) = 0 << 16; return ret(0);                          /* Japanese, no summer time, 4:3 */
    case 0x5A: case 0x5B: case 0x74: case 0x82: case 0x56: case 0x57: return ret(0);     /* changes to the kernel's own code */
    case 0x83: return ret(0);
    case 0x64: case 0x68: return ret(0);
    case 0x70: return ret(M32(0x7FF10)); case 0x71: { const u32 o = M32(0x7FF10); M32(0x7FF10) = A0; return ret(o); }
    case 0x73: M32(0x7FF20) = A0; M32(0x7FF24) = A1; return ret(0);
    case 0x7C: return ret(-1);
    case 0x7F: return ret(0x2000000);
    default: die("kernel call 0x%x (%d) is missing: %x %x %x %x", k, n, A0, A1, A2, A3);
    }
}
void os_call(OsSite* k)
{
    if (!k->kind) { const char *s = k->s, *p = strstr(s, "::"); if (!strncmp(s, "runtime->handleSyscall", 22)) k->kind = 1; else if (p) { std::string n(p + 2, strcspn(p + 2, "(")); k->f = lib_find(n.c_str()); k->kind = k->f ? 2 : 3; if (!k->f) k->s = strdup(n.c_str()); } else if (strstr(s, "TLB") || strstr(s, "LLBit")) k->kind = 4; else die("what is this: %s", s); }
    const int32_t keep = C->budget; if (!in_int) { charge(); if (open_int() && !events.empty() && events.back().first <= now) { happen(); } }
    if (k->kind == 1) os_syscall((s32)C->g[3]); else if (k->kind == 2) { extern long st_lib; st_lib++; k->f(); } else if (k->kind == 3 && !lib_call(k->s)) die("library function %s is missing: %x %x %x %x %x %x %x %x", k->s, A0, A1, A2, A3, A4, A5, A6, A7);
    if (!in_int) { if (want && open_int() && me) { const u64 v = C->g[2]; schedule(); C->g[2] = v; } budget_new(); } else C->budget = keep;
}
/* ---- the game's task switch: 0x105620 saves this task and goes on with another, 0x102350 lets a task run until it gives up. A task's place in memory (its stack's lower end) names it */
static std::map<u32, std::pair<u32, long>> task_born;      /* stack -> function, picture (PC tests) */
static bool task_end = false; static Fiber* tracer = NULL; long st_forgotten = 0; struct Task { Fiber* f; bool scheduler; u32 task; }; static std::map<u32, Task> tasks;
/* The game can take a character away in the middle of its task: the task's memory is simply given back, and nobody tells us. A task (task + 0x34 = its stack) that does not name this stack any more, or whose stack is marked as not started, never runs again: its host stack is free */
static void tasks_forgotten(void)
{
    for (auto i = tasks.begin(); i != tasks.end();) { const u32 st = i->first, k = i->second.task; if (!i->second.scheduler && i->second.f != cur && k && (M32(k + 0x34) != st || !M8(st + 0xF0))) { st_forgotten++; spare.push_back(i->second.f); i = tasks.erase(i); } else ++i; }
}
extern "C++" {
u32 FUN_00105550_0x105550(u32) { die("setjmp by itself"); } u32 FUN_001055b8_0x1055b8(u32) { die("longjmp by itself"); }
u32 ps2__Z16wtarget_00105620jjjj_0x105620(u32)
{
    const u32 r = (u32)C->g[31], save = A0, load = A1; auto t = tasks.find(load); if (t == tasks.end()) die("task switch from %x to unknown %x", save, load);
    M32(save + 0x10) = (u32)C->g[29]; M32(save + 0x30) = r; M32(save) = (u32)C->g[28]; { Task& s = tasks[save]; s.f = cur; s.scheduler = false; } if (me) me->fiber = t->second.f; const int32_t b = C->budget, g = given; const u32 st = C->cop0_status; fiber_to(t->second.f); while (tracer) { Fiber* back = tracer; tracer = NULL; trace(); fiber_to(back); } C->budget = b; (void)g; C->cop0_status = st; if (me) me->fiber = cur; C->g[2] = 2; return r;
}
u32 FUN_00102350_0x102350(u32)
{
    const u32 r = (u32)C->g[31], task = A0, st = M32(task + 0x34);
    if (!st) { const u32 fn = M32(task); gm_lookup_call(fn)(); return r; }
    const u32 q = M32(task + 0x24) + 0x20; u32& lv = *(u32*)&M32(0x32BB28); lv--; M32(0x3A7B60 + lv * 4) = q;      /* 0x1056e8: the queue on the list of those that run */
    tasks[q] = {cur, true, 0}; bool go = false; Fiber* to = NULL;
    if (!M8(st + 0xF0)) {
        M8(st + 0xF0) = 1; const u32 fn = M32(task), sp = st + M32(st + 0xFC) + 0x100, gp = (u32)C->g[28]; auto o = tasks.find(st); if (o != tasks.end()) { spare.push_back(o->second.f); tasks.erase(o); } if (verbose) task_born[st] = {fn, frames};
        if (spare.empty()) tasks_forgotten();
        const LCtx c = *C; to = fiber_new([=] { *C = c; C->g[29] = sp; C->g[28] = gp; C->g[4] = task; C->g[31] = 0x1023F4; gm_lookup_call(fn)(); const u32 back = M32(0x3A7B60 + M32(0x32BB28) * 4); auto t = tasks.find(back); if (t == tasks.end()) die("the end of a task: nobody to go back to"); task_end = true; if (me) me->fiber = t->second.f; tasks[st] = {cur, false, task}; Fiber* const b = t->second.f; fiber_to(b); die("a task that ended runs again"); }); go = true;
    } else if ((s32)M32(st + 0xF4) > 0) M32(st + 0xF4)--;
    else if (MF(st + 0xF8) > 0) MF(st + 0xF8) = MF(st + 0xF8) - MF(0x349E10);
    else { auto t = tasks.find(st); if (t == tasks.end()) die("task %x (%x) has no host stack", task, st); to = t->second.f; go = true; }
    if (go) { task_end = false; if (me) me->fiber = to; const int32_t b = C->budget; const u32 cs = C->cop0_status; fiber_to(to); C->budget = b; C->cop0_status = cs; if (me) me->fiber = cur; if (task_end) { task_end = false; auto o = tasks.find(st); spare.push_back(o->second.f); tasks.erase(o); M32(task) = 0; } else if (auto o = tasks.find(st); o != tasks.end()) o->second.task = task; }
    lv++; return r;
} }
/* Sony's library writes a timer register with interrupts off and comes back with "eret" */
u32 FUN_0030f620_0x30f620(u32) { gm_slow_write(C, 0x10000000 | (A0 & 0xFFFF), A1, 4); return (u32)C->g[31]; }
void stacks_print(void)
{
    static long most = 0; std::map<u32, int> by; int gone = 0, sch = 0; for (auto& [st, t] : tasks) { if (t.scheduler) { sch++; continue; } auto b = task_born.find(st); by[b == task_born.end() ? 0 : b->second.first]++; if (!M8(st + 0xF0)) gone++; }
    most = std::max(most, (long)tasks.size() - sch); printf("STACKS picture %ld: %ld made, %zu spare, %zu tasks (%d no longer marked as running), %d schedulers, %ld taken back, most tasks %ld:", frames, st_fib, spare.size(), tasks.size() - sch, gone, sch, st_forgotten, most); for (auto& [f, n] : by) printf(" %x x%d", f, n); printf("\n");
}
static void tasks_print(void) { for (auto& [st, t] : tasks) if (!t.scheduler && t.f != cur) { printf("task with stack %x, sleeps %d pictures, waits here:\n", st, (s32)M32(st + 0xF4)); fflush(stdout); tracer = cur; fiber_to(t.f); } }
#ifndef __3DS__
/* ---- start */
/* PEEK="1f2f57c:10 341708+70:3": prints these words when one has changed since the last picture; with +, at that distance from where the first word points. 341708+70:3 is the place of the player */
static void peek(void) {
    struct W { u32 a; int off, n; }; static std::vector<W> w; static std::map<u32, std::vector<u32>> old; static bool first = true;
    if (first) { first = false; if (const char* e = getenv("PEEK")) { unsigned a, o; int n, l; for (;;) { if (sscanf(e, " %x+%x:%d%n", &a, &o, &n, &l) == 3) w.push_back({a, (int)o, n}); else if (sscanf(e, " %x:%d%n", &a, &n, &l) == 2) w.push_back({a, -1, n}); else break; e += l; } } }
    for (auto [a, off, n] : w) { std::vector<u32> v; const u32 at = off < 0 ? a : M32(a) + off; if (off >= 0 && !M32(a)) continue; for (int i = 0; i < n; i++) v.push_back(M32(at + 4 * i)); if (v == old[a]) continue; old[a] = v; printf("[%8.4f] picture %ld, %x:", (double)now / CLOCK, frames, a); for (u32 x : v) printf(" %x", x); puts(""); }
}
/* DUMP="20000 20100": writes the 32 MB of memory at these pictures to build/gate4/ram_PICTURE */
static void dump(void) {
    static std::set<long> at; static bool first = true; if (first) { first = false; if (const char* e = getenv("DUMP")) { long v; int l; while (sscanf(e, " %ld%n", &v, &l) == 1) { at.insert(v); e += l; } } }
    if (at.count(frames)) { const std::string n = std::string(getenv("HOME")) + "/kh2-3ds/build/gate4/ram_" + std::to_string(frames); if (FILE* f = fopen(n.c_str(), "wb")) { fwrite(RAM, 1, 0x2000000, f); fclose(f); } }
}
extern long st_lib; extern bool st_on; void lib_counts(void); void hw_counts(long);
/* PROF="19000 20900": where the PC's time goes between these pictures: build/gate4/prof.txt, one line for each sample with the ways in (addresses for addr2line) */
static FILE* prof_f; static void prof_hit(int, siginfo_t*, void* u) { void* p[12]; const int n = backtrace(p, 12); char b[400]; int l = snprintf(b, sizeof(b), "%llx", (unsigned long long)((ucontext_t*)u)->uc_mcontext.gregs[REG_RIP]); for (int i = 3; i < n; i++) l += snprintf(b + l, sizeof(b) - l, " %p", p[i]); b[l++] = '\n'; fwrite(b, 1, l, prof_f); }
static void prof(void) { static long a = -1, b = 0; if (a < 0) { a = 0; if (const char* e = getenv("PROF")) sscanf(e, "%ld %ld", &a, &b); } if (!b) return; static timer_t tm; itimerspec t = {}; if (frames == a) { prof_f = fopen("build/gate4/prof.txt", "w"); void* p[4]; backtrace(p, 4); struct sigaction s = {}; s.sa_sigaction = prof_hit; s.sa_flags = SA_SIGINFO | SA_RESTART; sigaction(SIGPROF, &s, 0); t.it_interval.tv_nsec = t.it_value.tv_nsec = 100000; sigevent se = {}; se.sigev_notify = SIGEV_SIGNAL; se.sigev_signo = SIGPROF; timer_create(CLOCK_MONOTONIC, &se, &tm); timer_settime(tm, 0, &t, 0); } else if (frames == b) { timer_delete(tm); fclose(prof_f); } }
static void stat(void)      /* STAT=1: what each 600 pictures needed, and the processor time of this PC for every picture (build/gate4/pictures.txt or the file TIMES) */
{
    { static const long every = getenv("STACKS") ? atol(getenv("STACKS")) : 0; if (every && frames % every == 0) stacks_print(); }
    static int on = -1; if (on < 0) on = getenv("STAT") != NULL; if (!on) return; static timespec t0; timespec t; clock_gettime(CLOCK_THREAD_CPUTIME_ID, &t); static FILE* f = fopen(getenv("TIMES") ? getenv("TIMES") : "build/gate4/pictures.txt", "w"); fprintf(f, "%ld %ld\n", frames, (t.tv_sec - t0.tv_sec) * 1000000000L + t.tv_nsec - t0.tv_nsec); t0 = t;
    st_on = true; if (frames % 600 == 0) hw_counts(600);
    if (frames % 600 == 0 || frames >= max_frames) { extern long st_steps; static long o[7]; const long v[7] = {st_switch, st_look, st_yield, st_sys, st_lib, st_fib, st_steps}; printf("picture %ld, steps of the game %ld; for one picture: %.1f changes of stack, %.1f calls through a register, %.1f safe points, %.1f kernel calls, %.1f library calls; stacks so far %ld\n", frames, v[6] - o[6], (v[0] - o[0]) / 600., (v[1] - o[1]) / 600., (v[2] - o[2]) / 600., (v[3] - o[3]) / 600., (v[4] - o[4]) / 600., st_fib); memcpy(o, v, sizeof(o)); }
    if (frames >= max_frames) { lib_counts(); fclose(f); }
}
#endif
#ifndef __3DS__
/* HASH="2000 9000": the page numbers at these pictures into build/gate4/hash.bin, PLACES=file: the player's places, both for gate5 */
static void hashes(void)
{
    static std::set<long> at; static FILE *f, *g; static bool first = true; if (first) { first = false; if (const char* e = getenv("HASH")) { long v; int l; while (sscanf(e, " %ld%n", &v, &l) == 1) { at.insert(v); e += l; } f = fopen("build/gate4/hash.bin", "wb"); } if (const char* e = getenv("PLACES")) g = fopen(e, "wb"); }
    if (f && at.count(frames)) { static u32 h[8193]; h[0] = frames; page_hashes(h + 1); fwrite(h, 4, 8193, f); fflush(f); }
    static u32 old[3]; if (g && M32(0x341708)) { const u32 p = M32(0x341708) + 0x70, v[4] = {(u32)frames, M32(p), M32(p + 4), M32(p + 8)}; if (memcmp(old, v + 1, 12)) { memcpy(old, v + 1, 12); fwrite(v, 4, 4, g); fflush(g); } }
}
#endif
static void vblank(void)
{
    frames++; picture_at = now;
#ifdef __3DS__
    host_picture(frames);
#else
    stat(); prof(); peek(); dump(); hashes(); static int s1 = 1; static long s0 = -1; if (s0 < 0) { s0 = 0; if (const char* e = getenv("SLOW")) sscanf(e, "%d %ld", &s1, &s0); } if (frames >= s0) slow = s1; alarm(10);
#endif
    if (M32(0x7FF20)) { M32(M32(0x7FF20)) = 1; M32(0x7FF20) = 0; } lib_frame(); snd_time(); interrupt(2); at(now + 22 * LINE, [] { interrupt(3); });
    if (frames >= max_frames) {
#ifdef __3DS__
        host_end(true);
#else
        printf("[%8.4f] %ld pictures, end of this run\n", (double)now / CLOCK, frames); if (verbose > 1) tasks_print(); threads_print(); fflush(stdout); _exit(0);
#endif
    }
    static u64 first = now; at(first + (u64)frames * FRAME, vblank);
}
uint32_t entry_0x10001c();
static void load(std::function<std::string(std::string)> rd)      /* the program from the disc into the memory, the heads of the overlays */
{
    const std::string e = rd("SLPM_666.75"); const u8* p = (const u8*)e.data(); u32 ph = *(u32*)(p + 28); for (int i = 0; i < *(u16*)(p + 44); i++) { const u32* h = (const u32*)(p + ph + i * 32); if (h[0] == 1) { note("program part: %x + %x (file %x)", h[2], h[5], h[4]); memcpy(RAM + h[2], p + h[1], h[4]); } }
    for (int i = 0; i < 6; i++) { while (mods[i].t[mods[i].c].f) mods[i].c++; if (i) { const std::string o = rd(std::string("ovl/") + "ovl_" + mods[i].n + ".x"); memcpy(mods[i].head, o.data(), 64); } }
    for (int i = 1; i < 6; i++) for (int k = 1; k < i; k++) if (!memcmp(mods[i].head, mods[k].head, 64)) die("overlays %s and %s begin the same", mods[i].n, mods[k].n);
}
[[noreturn]] static void start(void) { C->cop0_status = 0x10000; at(FRAME, vblank); budget_new(); entry_0x10001c(); die("the main program ended"); }
#ifdef __3DS__
void game_run(long n) { max_frames = n; load([](std::string s) { return host_file(s.c_str()); }); hw_init(); lib_init(NULL); start(); }      /* the memory is there and empty, the rounding is set */
#else
int main(int c, char** v)
{
    const char* iso = NULL; for (int i = 1; i < c; i++) if (!strcmp(v[i], "-q")) verbose = 0; else if (!strcmp(v[i], "-v")) verbose = 2; else if (!strcmp(v[i], "-n") && i + 1 < c) max_frames = atol(v[++i]); else iso = v[i];
    setvbuf(stdout, NULL, _IOLBF, 0); if (mmap(RAM - 0x8000, 0x2010000, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE, -1, 0) != RAM - 0x8000 || mmap((void*)GM_CTX, 0x10000, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE, -1, 0) != (void*)GM_CTX) die("the fixed addresses are taken");
    static u8 alt[0x10000]; stack_t ss = {alt, 0, sizeof(alt)}; sigaltstack(&ss, 0); struct sigaction sa = {}; sa.sa_sigaction = crash; sa.sa_flags = SA_SIGINFO | SA_ONSTACK; for (int s : {SIGSEGV, SIGBUS, SIGFPE, SIGILL, SIGABRT, SIGALRM, SIGINT}) sigaction(s, &sa, 0);
    const std::string A = std::string(getenv("HOME")) + "/kh2-3ds/assets/"; auto rd = [&](std::string n) { FILE* f = fopen((A + n).c_str(), "rb"); if (!f) die("%s is missing", n.c_str()); std::string s; char b[65536]; size_t k; while ((k = fread(b, 1, sizeof(b), f)) > 0) s.append(b, k); fclose(f); return s; };
    load(rd);
    hw_init(); lib_init(iso); _mm_setcsr(0x1F80 | 0x6000 | 0x8000 | 0x40);      /* toward zero, tiny numbers are 0 */
    start();
}
#endif
