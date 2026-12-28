/* Storybook's side of the shim: affogato/runtime/game_shim_eh.h has the shared part and every variable the runtime imports. */
#include "game_shim_eh.h"
#include "fps_counters.h"
#include "scene_step.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

/* Weak references to lifted game functions so stand-in / smoke builds (affogato/tools/agbuild/src/smoke.rs) still link. */
#define B3_FN __attribute__((weak))

/* ============================================================================
 * Arbitrary FPS support (60 .. 960 FPS) for Bayonetta Origins (PRJ_041.nss)
 *
 * Bayonetta Origins is built on the Platinum Engine's 60 Hz base cadence with
 * an explicit 30 FPS throttle bit (bit 23 of state_flags at 0x7101db5260),
 * driven by a 30/60 FPS mode mailbox at 0x7104b27ed8 (uint32 mode, uint32 prio).
 *
 * - state_flags (0x7101db5260):
 *     bit 23 (0x00800000): 30 fps mode (halves 60 Hz counts, fixed step 2.0)
 *     bit 27 (0x08000000): Pass 1 vs Pass 2 marker in 2-pass fixed-step scenes
 *     bits 28 & 30 (0x50000000): fixed-step 30 fps cutscene/event mode
 * - fps mailbox (0x7104b27ed8): (mode: 0=30fps, 1=60fps; prio: writers use 0/1)
 *     Writing (mode=1, prio=2) in h_frame_clock after the main loop resets it
 *     to (~0ULL) keeps all 5 30fps writers out and lets all 9 readers see 60fps.
 * - present-interval request (0x71050ce170) & current (0x71050ce174):
 *     0 -> interval 1 (60 / target fps), 1 -> interval 2 (30 fps), 2 -> interval 4 (15 fps)
 * - frame clock (0x7101db5750, updated by f_710146f1b4):
 *     +272 (0x110): float step (in 60 Hz frames)
 *     +276 (0x114): float carry
 *     +284 (0x11c): float per (ms per 60 Hz frame, 1000/60)
 *     +288 (0x120): float ms (measured last frame length in ms)
 * - global step override: *(float *)0x7101d5bbd8 (wins if > 0.0f)
 * ============================================================================ */
#define SB_STATE_FLAGS_ADDR   0x7101db5260ULL
#define SB_FPS_MAILBOX_ADDR   0x7104b27ed8ULL
#define SB_PRESENT_REQ_ADDR   0x71050ce170ULL
#define SB_PRESENT_CUR_ADDR   0x71050ce174ULL
#define SB_GLOBAL_STEP_ADDR   0x7101d5bbd8ULL
#define SB_MAIN_PASS_RET      0x7100ff9ee0ULL
#define SB_IMP_SIGNAL_LEVENT  175

static int uncap_on(void) {
    static int v = -1;
    if (v < 0) { const char *e = getenv("RECOMPS_UNCAP"); v = e && atoi(e) != 0; }
    return v;
}
static int stock30_on(void) {
    static int v = -1;
    if (v < 0) { const char *e = getenv("AG_STOCK_30"); v = e && atoi(e) != 0; }
    return v;
}
static int target_fps_cfg(void) {
    static int v = -1;
    if (v < 0) {
        const char *e = getenv("RECOMPS_TARGET_FPS");
        int n = e && e[0] ? atoi(e) : 60;
        v = n < 30 ? 30 : n > 960 ? 960 : n;
    }
    return v;
}
static uint32_t state_flags(void) {
    uint32_t f;
    memcpy(&f, (void *)(uintptr_t)SB_STATE_FLAGS_ADDR, 4);
    return f;
}
static void state_flags_set(uint32_t f) {
    memcpy((void *)(uintptr_t)SB_STATE_FLAGS_ADDR, &f, 4);
}

__declspec(dllexport) volatile int game_cutscene_now;      /* 1 while the game runs a cutscene (its fixed-step mode, whatever cutscene_fps is); nvn_vk_draw.c uw2d_begin */
static int g_fps_forced;                                   /* this fixed-step frame forces present interval 1 (mode 0) */
static int g_one_pass;                                     /* this fixed-step frame runs 1 alternating logic pass instead of 2 */
static int g_half;                                         /* last fixed-step frame ran Kind 1 alone -> next runs Kind 2 */

/* ---- Host overrides ---- */
B3_FN void f_710146f1b4(Ctx *c);

void h_frame_clock(Ctx *c) {
    static int last_mode = -1;
    static float owed, avg = 1.0f;
    static int was_fixed;

    uint64_t obj = c->x[0];

    if (!game_cutscene_fps) {
        const char *e = getenv("AG_CUTSCENE_FPS");
        game_cutscene_fps = e && atoi(e) == 60 ? 60 : 30;
    }

    uint32_t flags = state_flags();
    uint32_t cur_present = 0;
    memcpy(&cur_present, (void *)(uintptr_t)SB_PRESENT_CUR_ADDR, 4);

    if (!stock30_on()) {
        /* Switch Bayonetta Origins from its stock 30 fps flag (bit 23) to its native 60 Hz cadence,
         * and hold the 30/60 fps request mailbox at (mode=1 [60fps], prio=2) so none of the five
         * priority-0/1 writers re-enable 30 fps and all nine per-frame readers see 60 fps mode. */
        int had_bit23 = (flags & 0x00800000u) != 0;
        if (had_bit23) {
            flags &= ~0x00800000u;
            state_flags_set(flags);
        }
        uint64_t req60 = 0x0000000200000001ULL;
        memcpy((void *)(uintptr_t)SB_FPS_MAILBOX_ADDR, &req60, 8);
        /* If the caller passed (s0=2.0, w1=0) solely because bit 23 was set before this first tick,
         * convert immediately to measured 60 Hz mode (s0=1.0, w1=1). */
        if (had_bit23 && (uint32_t)c->x[1] == 0 && (flags & 0x50000000u) != 0x50000000u && cur_present != 2) {
            c->v[0].f[0] = 1.0f;
            c->x[1] = 1;
        }
    }

    int fixed = (uint32_t)c->x[1] == 0;
    float s0 = c->v[0].f[0];
    int cutscene_fixed = fixed && s0 == 1.0f && (flags & 0x50000000u) == 0x50000000u;
    int load_fixed = fixed && s0 == 4.0f;

    game_cutscene_now = cutscene_fixed;
    g_fps_forced = !stock30_on() && cutscene_fixed && (game_cutscene_fps == 60 || uncap_on());
    __atomic_store_n(&g_one_pass, g_fps_forced, __ATOMIC_RELEASE);

    int mode = load_fixed ? 2 : cutscene_fixed ? (g_fps_forced ? 3 : 1) : fixed ? 4 : 0;
    if (mode != last_mode) {
        struct timespec ts;
        timespec_get(&ts, TIME_UTC);
        printf("fps clock: mode=%d (%s) flags=0x%08x target=%d fps (uncap=%d cutscene_fps=%d) at %.3f s\n",
               mode,
               mode == 0 ? "gameplay measured" : mode == 1 ? "cutscene fixed 30fps" : mode == 2 ? "loading 15fps" : mode == 3 ? "cutscene fixed unlocked" : "stock 30fps",
               flags, target_fps_cfg(), uncap_on(), (int)game_cutscene_fps,
               (double)ts.tv_sec + ts.tv_nsec / 1e9);
        fflush(stdout);
        last_mode = mode;
    }

    f_710146f1b4(c);

    if (cutscene_fixed) {
        float v, ms;
        memcpy(&v, (void *)(uintptr_t)(obj + 272), 4);
        memcpy(&ms, (void *)(uintptr_t)(obj + 288), 4);
        float even = g_one_pass ? (30.0f / (float)(uncap_on() ? target_fps_cfg() : 60)) : 1.0f;
        float due = (ms > 0.0f && ms == ms) ? ms / (1000.0f / 30.0f) : even;
        if (!was_fixed || (flags & 0x4001u)) { owed = 0.0f; due = even; if (avg < even) avg = even; }
        float k = scene_step(&owed, &avg, due, even);
        v *= g_one_pass ? (2.0f * k) : k;
        memcpy((void *)(uintptr_t)(obj + 272), &v, 4);
    } else if (load_fixed && uncap_on()) {
        float ms, per;
        memcpy(&ms, (void *)(uintptr_t)(obj + 288), 4);
        memcpy(&per, (void *)(uintptr_t)(obj + 284), 4);
        if (per > 0.0f && ms > 0.0f && ms == ms) {
            float v = ms / per;
            if (v < 0.01f) v = 0.01f;
            if (v > 4.0f) v = 4.0f;
            memcpy((void *)(uintptr_t)(obj + 272), &v, 4);
        }
    }
    if (!cutscene_fixed) {      /* scene_step.h: the mean goes on between scenes, so a scene starts at the machine's own frame rate */
        float ms;
        memcpy(&ms, (void *)(uintptr_t)(obj + 288), 4);
        if (ms > 0.0f && ms == ms) scene_mean(&avg, ms / (1000.0f / 30.0f));
    }
    was_fixed = cutscene_fixed;

    /* Above 60 fps: lower the measured step floor from 1.0 to 0.01 (safely below 60/960 = 0.0625 so
     * sub-ms jitter at 960 fps never hits the floor and speeds up), clear carry, keep the 2.0 ceiling
     * and the global step override (0x7101d5bbd8). */
    if (!fixed && uncap_on()) {
        float ov, ms, per;
        memcpy(&ov, (void *)(uintptr_t)SB_GLOBAL_STEP_ADDR, 4);
        memcpy(&ms, (void *)(uintptr_t)(obj + 288), 4);
        memcpy(&per, (void *)(uintptr_t)(obj + 284), 4);
        if (!(ov > 0.0f) && per > 0.0f && ms == ms) {
            float s = ms / per, z = 0.0f;
            s = s < 0.01f ? 0.01f : s > 2.0f ? 2.0f : s;
            memcpy((void *)(uintptr_t)(obj + 272), &s, 4);
            memcpy((void *)(uintptr_t)(obj + 276), &z, 4);
        }
    }

    /* The frame counters (../lifter/fps_counters.txt) follow the step above 60 fps; at 60 and below every one moves as made. */
    if (uncap_on() || fc_on > 0) {
        float st;
        memcpy(&st, (void *)(uintptr_t)(obj + 272), 4);
        fps_counters_tick(c, st);
    }
}

static float sb_rdf32(uint64_t addr) {
    uint32_t bits = rd32(addr);
    float f;
    memcpy(&f, &bits, 4);
    return f;
}

/* The step of this tick for an object, in 60 Hz frames (2.0 at stock 30 fps): its own time node, or the global one */
static float obj_step(uint64_t obj) {
    uint64_t tnp = obj ? rd64(obj + 2016ULL) : 0;
    uint64_t tn = rd64(tnp ? tnp : 0x7101db5880ULL);
    if (tn) return sb_rdf32(tn + 44ULL);
    return rd64(0x71050c0810ULL) ? sb_rdf32(0x7101db5834ULL) : 1.0f;
}

/* Patched at 0x7100581c68 (replacing: ldr q18, [x19, #576]) inside the character ground-snap check
 * (f_7100581a04). When grounded with vel.y <= 0, the game snaps pos.y back to the floor if
 * pos.y < ground.y + s6 + 1e-7, where s6 = (vel.y < 0 ? vel.y : 0) + 0.49f. That 0.49 m/frame
 * allowance assumes stock 30 fps (dt = 2.0 60 Hz frames): above 30 fps, scripted incremental lifts
 * that raise pos.y directly without clearing grounded or setting vel.y > 0 (such as Amadan Dubh's
 * Em0300_OnCannon jump at 25 m/s: +0.80 m/frame at 30 fps vs +0.41 m/frame at 60 fps) fall below
 * 0.49 m and get snapped back to the floor forever.
 * Scale the per-frame allowance by dt / 2.0 (exact match at stock 30 fps) and the downward vel.y
 * term by dt (matching pos += vel * dt in f_7100581680), but only while the character's gravity
 * scale ([x19, #0x34]) is 0, as such lifts set it. With gravity on, the allowance is how high a
 * ledge a runner steps down without falling, which does not depend on the frame rate: scaled, Jeanne
 * drops off 0.3 m tree roots and her run breaks into fall and landing motions (#51). */
void h_ground_snap(Ctx *c) {
    memcpy(&c->v[18], (const void *)(uintptr_t)(c->x[19] + 576ULL), 16);
    if (stock30_on()) return;
    uint32_t grounded = (uint32_t)c->x[8];
    float vy = c->v[1].f[0];
    if (!grounded || !(vy <= 0.0f) || sb_rdf32(c->x[19] + 0x34ULL) != 0.0f) return;
    float dt = obj_step(c->x[20]);
    if (!(dt > 0.0f) || dt >= 2.0f) return;
    float s6 = 0.49f * (dt * 0.5f);
    if (vy < 0.0f) s6 += vy * dt;
    memset(&c->v[6], 0, 16);
    c->v[6].f[0] = s6;
}

/* Patched at 0x7100891e4c (replacing: fmov s2, w9 = 0.05f) in the NPC run state's update (f_7100891ba8). An NPC that
 * moved less than 0.05 m since the last tick, for 0.2 s, counts as stuck and is put 0.5 m along the normal of what it
 * touches. The 0.05 m is per 30 fps step (1.5 m/s): Jeanne runs at 5 m/s, 0.083 m a step at 60 fps but 0.042 m at
 * 120, so there she was thrown back 0.5 m every 0.2 s of her run (#51). Scale it by the step. */
void h_npc_stuck(Ctx *c) {
    float d = 0.05f;
    if (!stock30_on()) d *= obj_step(c->x[20]) * 0.5f;
    memset(&c->v[2], 0, 16);
    c->v[2].f[0] = d;
}

/* Patched at 0x71007d588c (replacing: mov w8, #0x34000000) in BehaviorWaterArea's update (f_71007d56a0), just before
 * it stores the new water height s1 on its way to the target s0. The speed (+5100) brakes at 1.5 m/s^2 to a floor of
 * 1e-5 m/s, and depending on the step length it gets there slightly off the target. A step at the floor speed is
 * smaller than a float can add to a height like -91, so the move never ends, and the area drops every later level
 * request while it is moving. Chalkroot Hollow's lake (-87 -> -91.35 -> -95) ends its first move at the 30 fps step but
 * not at 60 fps. At the floor speed the move is over: land on the target, and the game's own check ends it. */
void h_water_level(Ctx *c) {
    c->x[8] = 0x34000000ULL;
    if (!stock30_on() && sb_rdf32(c->x[20] + 5100ULL) <= 1e-5f) c->v[1] = c->v[0];
}

/* Synthetic BL hook at six sites across the event timeline player (f_7101411500 and helpers
 * f_7101418bf8, f_7101421220, f_71014219d4, f_7101422044, f_7101422114). Each checks
 * `(state_flags & 0x50000000) == 0x50000000` via `bics wzr, w_mask, w_sf` (w_mask = 0x50000000)
 * to pick a 2-tick timeline frame quantum in stock 30 fps 2-pass cutscenes vs 1 tick in 60 fps
 * scenes. With cutscene_fps=60 or RECOMPS_UNCAP=1 (g_one_pass != 0), h_main_pass runs one pass
 * per presented frame while keeping state_flags 0x50000000 set, so a 2-tick hold rewind at
 * storybook page-turn prompts (L - 2 -> L - 1 -> L - 2) presents both frames and oscillates
 * the 3D camera at 30 Hz. Replacing the 0x50000000 mask with ~0u while g_one_pass is active
 * selects the engine's native 1-tick quantum (holding at the cut's final frame L - 1, vs L - 2
 * on stock 30 fps's second pass) across 60..960 fps while leaving stock 30 fps (g_one_pass == 0)
 * bit-identical. */
void h_ev_quantum(Ctx *c) {
    uint64_t mask = __atomic_load_n(&g_one_pass, __ATOMIC_ACQUIRE) ? 0xffffffffULL : 0x50000000ULL;
    switch (c->x[30]) {
    case 0x7101411668ULL: /* f_7101411500 @ 0x7101411664: ldr w24, [x25, #168] */
        c->x[24] = (uint64_t)rd32(c->x[25] + 168ULL);
        c->x[21] = mask;
        break;
    case 0x7101419ea8ULL: /* f_7101418bf8 @ 0x7101419ea4: mov w12, #0x50000000 */
        c->x[12] = mask;
        break;
    case 0x71014212b4ULL: /* f_7101421220 @ 0x71014212b0: mov w16, #0x50000000 */
        c->x[16] = mask;
        break;
    case 0x7101421a54ULL: /* f_71014219d4 @ 0x7101421a50: mov w15, #0x50000000 */
        c->x[15] = mask;
        break;
    case 0x7101422084ULL: /* f_7101422044 @ 0x7101422080: mov w11, #0x50000000 */
        c->x[11] = mask;
        break;
    case 0x7101422130ULL: /* f_7101422114 @ 0x710142212c: mov w10, #0x50000000 */
        c->x[10] = mask;
        break;
    default:
        break;
    }
}

void h_main_pass(Ctx *c) {
    if (c->x[30] == SB_MAIN_PASS_RET) {
        if (g_fps_forced) {
            uint32_t req = 0;
            memcpy(&req, (void *)(uintptr_t)SB_PRESENT_REQ_ADDR, 4);
            if (req == 1) {
                uint32_t zero = 0;
                memcpy((void *)(uintptr_t)SB_PRESENT_REQ_ADDR, &zero, 4);
            }
        }
        int one_pass = __atomic_load_n(&g_one_pass, __ATOMIC_ACQUIRE);
        if (one_pass) {
            /* Skip Pass 2 (bit 28 of x20 checked at L_7100ffa0bc) and alternate Kind 1 / Kind 2
             * (bit 27 of state_flags and x20: clearing both prevents L_7100ffa140 from double-running
             * deferred post-pass hooks that Kind 2 runs inline). */
            c->x[20] &= ~(uint64_t)0x10000000ULL;
            if (scene_second(&g_half, one_pass)) {
                state_flags_set(state_flags() & ~0x08000000u);
                c->x[20] &= ~(uint64_t)0x08000000ULL;
            }
        } else {
            g_half = 0;
        }
    }
    host_import(c, SB_IMP_SIGNAL_LEVENT);
}

/* ============================================================================
 * Ultrawide (21:9, 32:9, arbitrary wide) and 16:10 aspect ratio support
 * ============================================================================ */
static float sb_aspect(void) {
    static float a = -1.0f;
    if (a < 0.0f) {
        const char *e = getenv("RECOMPS_ASPECT");
        float v = e ? (float)atof(e) : 0.0f;
        if (v < 0.25f || v > 8.0f || fabsf(v - 16.0f / 9.0f) < 0.005f) v = 0.0f;
        a = v;
    }
    return a;
}

/* Compute aspect-adjusted screen dimensions.
 * Wider than 16:9 (ultrawide: 21:9, 32:9, ...): keep base height (900 docked / 720 handheld) and widen width.
 * Narrower than 16:9 (e.g. 16:10): keep base width (1600 docked / 1280 handheld) and expand height (1600x1000 / 1280x800)
 * so the backing render-target pool is always >= 1600x900 (docked) / 1280x720 (handheld) for hardcoded 16:9 views. */
static void sb_dims(int handheld, uint32_t *w, uint32_t *h) {
    uint32_t bw = handheld ? 1280u : 1600u;
    uint32_t bh = handheld ? 720u : 900u;
    float a = sb_aspect();
    if (a > 0.0f) {
        if (a > 16.0f / 9.0f) {
            uint32_t nw = (uint32_t)((double)bh * (double)a + 2.0) & ~3u;
            if (nw < bw) nw = bw;
            if (nw > 8192u) nw = 8192u;
            bw = nw;
        } else {
            uint32_t nh = (uint32_t)((double)bw / (double)a + 2.0) & ~3u;
            if (nh < bh) nh = bh;
            if (nh > 4320u) nh = 4320u;
            bh = nh;
        }
    }
    *w = bw;
    *h = bh;
}

static double sb_aspect_mem_scale(void) {
    float a = sb_aspect();
    if (a <= 0.0f) return 1.0;
    return a > 16.0f / 9.0f ? (double)a * 9.0 / 16.0 : (16.0 / 9.0) / (double)a;
}

/* Pure double tan(x) and atan(x) for x in [0, 1.4] so game.so needs no extra libm imports under -nostdlib. */
static double sb_tan(double x) {
    double x2 = x * x;
    double cf = 19.0;
    for (int k = 17; k >= 1; k -= 2) cf = (double)k - x2 / cf;
    return x / cf;
}
static double sb_atan(double x) {
    int inv = 0;
    if (x > 1.0) { x = 1.0 / x; inv = 1; }
    double u = x / (1.0 + sqrt(1.0 + x * x));
    double u2 = u * u, sum = 0.0, term = u;
    for (int k = 0; k < 12; k++) {
        sum += term / (double)(2 * k + 1);
        term *= -u2;
    }
    double r = 2.0 * sum;
    return inv ? 1.5707963267948966 - r : r;
}

static void sb_wrf32(uint64_t addr, float v) {
    uint32_t bits;
    memcpy(&bits, &v, 4);
    wr32(addr, bits);
}

B3_FN void f_71015555e4(Ctx *c);
void h_gfx_setup(Ctx *c) {
    double sc = sb_aspect_mem_scale();
    if (sc > 1.001 && c->x[0]) {
        uint64_t rt_heap = rd64(c->x[0] + 0x88ULL);
        uint64_t grown = ((uint64_t)((double)rt_heap * sc) + 0x1fffffULL) & ~0x1fffffULL;
        wr64(c->x[0] + 0x88ULL, grown);
        uint32_t dw, dh, hw, hh;
        sb_dims(0, &dw, &dh);
        sb_dims(1, &hw, &hh);
        printf("storybook: aspect %.6f -> docked %ux%u, handheld %ux%u, RT heap 0x%llx -> 0x%llx\n",
               (double)sb_aspect(), dw, dh, hw, hh, (unsigned long long)rt_heap, (unsigned long long)grown);
        fflush(stdout);
    }
    f_71015555e4(c);
}

static int g_sb_handheld;

static float sb_rendered_aspect(void) {
    float a = sb_aspect();
    if (a <= 0.0f) return 0.0f;
    uint32_t w = 0, h = 0;
    sb_dims(g_sb_handheld, &w, &h);
    return (w > 0 && h > 0) ? (float)((double)w / (double)h) : a;
}

/* Patched at 0x71015572f8 (replacing: str w8, [sp, #0x60]) inside Hw::cGraphicDevice::initialize.
 * c->x[23]/c->x[27] are the NVN window texture size (docked), [sp+0x58]/[sp+0x60] are the active mode size. */
void h_win_dims(Ctx *c) {
    wr32(c->x[31] + 0x60ULL, (uint32_t)c->x[8]);
    int handheld = ((uint32_t)c->x[8] == 720u);
    g_sb_handheld = handheld;
    if (sb_aspect() <= 0.0f) return;
    uint32_t dw, dh, aw, ah;
    sb_dims(0, &dw, &dh);
    sb_dims(handheld, &aw, &ah);
    c->x[23] = dw;
    c->x[27] = dh;
    wr32(c->x[31] + 0x58ULL, aw);
    wr32(c->x[31] + 0x60ULL, ah);
}

/* Patched at 0x7100ffa9d0 (replacing: csel w25, w9, w8, eq) in the per-frame window crop check.
 * w26 == 0 means docked, w26 != 0 means handheld; w27 = width, w25 = height. */
void h_crop_dims(Ctx *c) {
    int handheld = ((uint32_t)c->x[26] != 0u);
    g_sb_handheld = handheld;
    uint32_t w, h;
    sb_dims(handheld, &w, &h);
    c->x[27] = w;
    c->x[25] = h;
}

/* Patched at 0x710100262c (replacing: str w21, [x9, #0xb0]) in the 2D ortho camera initializer.
 * x9 = [0x71050cf800] holds three 0x40-byte ortho structs (0..1280 x 0..720).
 * Expand all three symmetrically around 1280x720 to match the active screen aspect ratio so
 * virtual 1280x720 UI elements and 16:9 movies render with 1:1 square pixels centered in the frame. */
void h_ui_ortho(Ctx *c) {
    uint64_t base = c->x[9];
    wr32(base + 0xb0ULL, (uint32_t)c->x[21]);
    float a = sb_aspect();
    if (a <= 0.0f || !base) return;
    uint32_t dw = 0, dh = 0;
    sb_dims(g_sb_handheld, &dw, &dh);
    double ra = (dw > 0 && dh > 0) ? (double)dw / (double)dh : (double)a;
    float l = 0.0f, r = 1280.0f, t = 0.0f, b = 720.0f;
    if (ra > 16.0 / 9.0 + 1e-4) {
        double vw = 720.0 * ra;
        double px = (vw - 1280.0) * 0.5;
        l = (float)(-px);
        r = (float)(1280.0 + px);
    } else if (ra < 16.0 / 9.0 - 1e-4) {
        double vh = 1280.0 / ra;
        double py = (vh - 720.0) * 0.5;
        t = (float)(-py);
        b = (float)(720.0 + py);
    }
    printf("storybook: ui_ortho [%.2f..%.2f] x [%.2f..%.2f] (dims %ux%u)\n", (double)l, (double)r, (double)t, (double)b, dw, dh);
    fflush(stdout);
    for (int i = 0; i < 3; i++) {
        uint64_t o = base + (uint64_t)i * 0x40ULL;
        sb_wrf32(o + 0x18ULL, l);
        sb_wrf32(o + 0x1cULL, r);
        sb_wrf32(o + 0x20ULL, t);
        sb_wrf32(o + 0x24ULL, b);
        wr32(o + 0x30ULL, 1u);
    }
}

B3_FN void f_7101049220(Ctx *c);
void h_rt_pool_init(Ctx *c) {
    if (sb_aspect() > 0.0f) {
        int handheld = ((uint32_t)c->x[1] == 720u);
        uint32_t w, h;
        sb_dims(handheld, &w, &h);
        c->x[0] = w;
        c->x[1] = h;
    }
    f_7101049220(c);
}

B3_FN void f_7101049350(Ctx *c);
void h_rt_targets_init(Ctx *c) {
    if (sb_aspect() > 0.0f) {
        int handheld = ((uint32_t)c->x[1] == 720u);
        uint32_t w, h;
        sb_dims(handheld, &w, &h);
        c->x[0] = w;
        c->x[1] = h;
    }
    f_7101049350(c);
}

/* Camera projection & frustum update (0x710152840c).
 * x0 points to a pointer to the camera struct:
 *   +0x270 near, +0x274 far, +0x278 aspect, +0x27c vfov (rad), +0x28c proj_dirty.
 * Only touches screen-aspect cameras (initial aspect near 16:9 or target aspect); leaves 1:1 shadow/reflection cameras alone.
 * For >16:9 (ultrawide): Hor+ (keeps vfov, sets aspect = target).
 * For <16:9 (e.g. 16:10): Vert+ (sets aspect = target, temporarily expands vfov so horizontal FOV matches 16:9). */
B3_FN void f_710152840c(Ctx *c);
void h_cam_proj(Ctx *c) {
    float a = sb_rendered_aspect();
    uint64_t cam = (a > 0.0f && c->x[0]) ? rd64(c->x[0]) : 0;
    uint32_t saved_fov_bits = 0;
    int restore_fov = 0;
    if (cam) {
        uint32_t abits = rd32(cam + 0x278ULL);
        float cur_a;
        memcpy(&cur_a, &abits, 4);
        int is_screen = (fabsf(cur_a - 16.0f / 9.0f) < 0.08f) || (fabsf(cur_a - a) < 0.08f);
        if (is_screen) {
            if (fabsf(cur_a - a) > 1e-4f) {
                uint32_t nbits;
                memcpy(&nbits, &a, 4);
                wr32(cam + 0x278ULL, nbits);
                wr32(cam + 0x28cULL, 1u);
            }
            if (a < 16.0f / 9.0f) {
                saved_fov_bits = rd32(cam + 0x27cULL);
                float fov;
                memcpy(&fov, &saved_fov_bits, 4);
                if (fov > 0.01f && fov < 2.8f) {
                    double t = sb_tan((double)fov * 0.5) * (16.0 / 9.0) / (double)a;
                    float nfov = (float)(2.0 * sb_atan(t));
                    if (nfov > 2.95f) nfov = 2.95f;
                    uint32_t fbits;
                    memcpy(&fbits, &nfov, 4);
                    wr32(cam + 0x27cULL, fbits);
                    wr32(cam + 0x28cULL, 1u);
                    restore_fov = 1;
                }
            }
        }
    }
    f_710152840c(c);
    if (restore_fov) wr32(cam + 0x27cULL, saved_fov_bits);
}
