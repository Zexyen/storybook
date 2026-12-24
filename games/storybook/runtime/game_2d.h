/* Storybook's 2D draws at shapes other than 16:9: Affogato's nvn_vk_draw.c includes this before it replays commands and calls
 * the four game_2d_* functions. It sees that file's state (R, tex_lookup, wintex_is, rs_*). */
/* 2D UI backdrop expansion and HUD corner anchoring for non-16:9 aspect ratios (16:10, 21:9, 32:9, ...).
 * h_ui_ortho expands the 0..1280 x 0..720 ortho camera symmetrically ([-pad_x..1280+pad_x] for >16:9,
 * [-pad_y..720+pad_y] for <16:9) so 2D UI and 16:9 movies have 1:1 square pixels centered in the frame.
 * Full-screen backdrops/parchment/fades expand edge-to-edge via c3; corner HUD elements anchor to the screen edges
 * via c4 when hud_area = screen (!gfx_options()->hud_centre), and stay inside 16:9 when hud_area = 16:9. */
static uint8_t g_uw_cb[512][256];
static unsigned g_uw_cbn;
static int g_uw_on;                     /* 0 = none, 1 = restored ubo[0][0], 2 = restored ubo[0][1] */
static Range g_uw_keep;
static int g_uw_sc_on, g_uw_sc_keep[4];
static long long g_uw_frame = -1, g_uw_3d_frame = -1;
static int g_uw_menu_bg, g_uw_layer;         /* this frame: a menu page was drawn / a full-screen layer (1) or a page frame's strip (2) was: what follows lies on a page, not on the game */
__declspec(dllimport) extern volatile int game_cutscene_now;      /* game_shim_eh.c h_frame_clock */

static void uw_write_cached(void *dst, const void *src, size_t n) {
    memcpy(dst, src, n);
    ring_inval_range((uint64_t)(uintptr_t)dst, n);
}
static int uw_vrange(const Cmd *m, int indexed, uint64_t *lo, uint64_t *hi) {
    if (!indexed) {
        uint64_t first = m->a[1], count = m->a[2];
        if (!count || count > 4096) return 0;
        *lo = first; *hi = first + count;
        return 1;
    }
    unsigned t = (unsigned)m->a[1] < 3 ? (unsigned)m->a[1] : 1;
    uint64_t count = m->a[2];
    if (!count || count > 16384 || !m->a[3]) return 0;
    const uint8_t *ib = (const uint8_t *)P(m->a[3]);
    int32_t bv = (int32_t)m->a[4];
    int64_t lo_s = 0x7fffffffll, hi_s = -1;
    uint32_t rst = t == 0 ? 0xffu : t == 1 ? 0xffffu : 0xffffffffu;
    for (uint64_t i = 0; i < count; i++) {
        uint32_t idx = t == 0 ? ib[i] : t == 1 ? ((const uint16_t *)ib)[i] : ((const uint32_t *)ib)[i];
        if (R.restart && idx == rst) continue;
        int64_t v = (int64_t)idx + bv;
        if (v < 0) return 0;
        if (v < lo_s) lo_s = v;
        if (v + 1 > hi_s) hi_s = v + 1;
    }
    if (hi_s <= lo_s || hi_s - lo_s > 4096) return 0;
    *lo = (uint64_t)lo_s; *hi = (uint64_t)hi_s;
    return 1;
}
/* The page turn's snapshot: the game first copies its window into the 16:9 scene target (1600x900) with its
 * full-screen pass, whose vertex constants c4[0..3] are the quad in clip space. It makes the quad as much wider as the
 * window is than the target (2.69 = 2 * 2152 / 1600) under the window's viewport, so the old page was the window's left
 * part, enlarged, for the whole turn. That target holds the whole picture here (rs_xstretch): the whole quad, and the
 * whole target for its viewport (game_2d_viewport). The copies after it take the same part back and are left alone. */
static void uw_active_dims(int *w, int *h) {
    if (R.have_viewport && R.viewport[0] == 0.0f && R.viewport[1] == 0.0f && R.viewport[2] >= 640.0f && R.viewport[3] >= 360.0f) {
        int vw = (int)(R.viewport[2] + 0.5f), vh = (int)(R.viewport[3] + 0.5f);
        if (rs_window_class(vw, vh)) { *w = vw; *h = vh; return; }
    }
    *w = g_rs_bw; *h = g_rs_bh;
}
static void uw_snapshot(void) {
    const Tex *ct = R.col[0].tex;
    const Range *u = &R.ubo[0][1];
    if (!rs_169_class(ct->b.width, ct->b.height) || !u->addr || u->size < 32 || u->size > 256) return;
    const float *q = (const float *)P(u->addr);
    int vpw, vph;
    uw_active_dims(&vpw, &vph);
    float kx = (float)vpw / (float)ct->b.width, ky = (float)vph / (float)ct->b.height;
    if (q[0] != -1.0f || q[1] != 1.0f || fabsf(q[2] - 2.0f * kx) > 1e-3f || fabsf(q[3] + 2.0f * ky) > 1e-3f) return;
    Tex *t0 = NULL; View tv; SamplerParams sp;
    if (!(tex_lookup(1, 0, &t0, &tv, &sp) & 1) || !wintex_is(t0)) return;
    uint8_t tmp[256]; memcpy(tmp, q, (size_t)u->size);
    ((float *)tmp)[2] = 2.0f; ((float *)tmp)[3] = -2.0f;
    uint8_t *dst = g_uw_cb[g_uw_cbn++ & 511];
    uw_write_cached(dst, tmp, (size_t)u->size);
    g_uw_keep = *u; g_uw_on = 2;
    R.ubo[0][1].addr = (uint64_t)(uintptr_t)dst;
}
static void game_2d_begin(const Cmd *m, int indexed) {
    g_uw_on = 0; g_uw_sc_on = 0;
    if (R.depth.tex) { g_uw_3d_frame = nvn_front_frame_next(); return; }
    if (g_rs_bw <= 0 || g_rs_bh <= 0 || g_rs_bw * 9 == g_rs_bh * 16) return;
    if (R.prog[0] && R.ncol == 1 && R.col[0].tex && !wintex_is(R.col[0].tex)) uw_snapshot();
    if (!R.prog[0] || R.ncol != 1 || !R.col[0].tex || !wintex_is(R.col[0].tex)) return;
    Tex *t0 = NULL; View tv; SamplerParams sp;
    int has_t0 = (tex_lookup(1, 0, &t0, &tv, &sp) & 1) != 0;
    if (has_t0 && is_movie_y(t0)) return;
    const Range *u0 = &R.ubo[0][0], *u1 = &R.ubo[0][1];
    if (!u0->addr || u0->size < 0xc0 || u0->size > 256 || !u1->addr || u1->size < 0x78 || u1->size > 256) return;
    const float *c3 = (const float *)P(u0->addr), *c4 = (const float *)P(u1->addr);
    if (c3[44] != 0.0f || c3[45] != 0.0f || c3[46] != 0.0f || c3[47] != 1.0f) return;
    if (fabsf(c4[28] - 1280.0f) > 1.0f || fabsf(c4[29] - 720.0f) > 1.0f) return;
    int vpw, vph;
    uw_active_dims(&vpw, &vph);
    double ra = (double)vpw / (double)vph;
    float pad_x = 0.0f, pad_y = 0.0f;
    if (ra > 16.0 / 9.0) {
        double vw = 720.0 * ra;
        if (fabsf(c3[32] - (float)(2.0 / vw)) > 2e-5f) return;
        pad_x = (float)((vw - 1280.0) * 0.5);
    } else {
        double vh = 1280.0 / ra;
        if (fabsf(c3[37] + (float)(2.0 / vh)) > 2e-5f) return;
        pad_y = (float)((vh - 720.0) * 0.5);
    }
    if (!R.vbuf[0].addr || R.vstream[0].stride < 16 || (R.vattr[0] & 0xff) != 0x2e ||
        ((R.vattr[0] >> 8) & 31) != 0 || ((R.vattr[0] >> 14) & 0xffff) != 0) return;
    uint64_t lo = 0, hi = 0, stride = R.vstream[0].stride;
    if (!uw_vrange(m, indexed, &lo, &hi) || hi * stride > R.vbuf[0].size) return;
    float x0 = 1e30f, x1 = -1e30f, y0 = 1e30f, y1 = -1e30f;
    const uint8_t *vb = (const uint8_t *)P(R.vbuf[0].addr);
    for (uint64_t i = lo; i < hi; i++) {
        const float *v = (const float *)(vb + i * stride);
        float wx = c4[0] * v[0] + c4[1] * v[1] + c4[2] * v[2] + c4[3];
        float wy = c4[4] * v[0] + c4[5] * v[1] + c4[6] * v[2] + c4[7];
        if (wx < x0) x0 = wx; if (wx > x1) x1 = wx;
        if (wy < y0) y0 = wy; if (wy > y1) y1 = wy;
    }
    long long f = nvn_front_frame_next();
    if (f != g_uw_frame) { g_uw_frame = f; g_uw_menu_bg = g_uw_layer = 0; }

    /* Rule A: full-screen 1280x720 backdrop / parchment page / screen fade */
    if (x0 <= 8.0f && x1 >= 1272.0f && y0 <= 8.0f && y1 >= 712.0f) {
        if (has_t0 && t0->b.width >= 256 && c4[19] > 0.95f) g_uw_menu_bg = 1;
        if (c4[19] > 0.02f) g_uw_layer |= 1;
        uint8_t tmp[256]; memcpy(tmp, c3, (size_t)u0->size);
        ((float *)tmp)[32] = 2.0f / 1280.0f; ((float *)tmp)[35] = -1.0f;
        ((float *)tmp)[37] = -2.0f / 720.0f; ((float *)tmp)[39] = 1.0f;
        uint8_t *dst = g_uw_cb[g_uw_cbn++ & 511];
        uw_write_cached(dst, tmp, (size_t)u0->size);
        g_uw_keep = *u0; g_uw_on = 1;
        R.ubo[0][0].addr = (uint64_t)(uintptr_t)dst;
        return;
    }
    float dx = 0.0f, dy = 0.0f;
    /* Rule B: full-width top/bottom edge strip (e.g. menu paper border gradient) */
    if (x0 <= 8.0f && x1 >= 1272.0f && (y0 <= 8.0f || y1 >= 712.0f)) {
        g_uw_layer |= 2;
        if (pad_x > 0.0f) {
            uint8_t tmp[256]; memcpy(tmp, c3, (size_t)u0->size);
            ((float *)tmp)[32] = 2.0f / 1280.0f; ((float *)tmp)[35] = -1.0f;
            uint8_t *dst = g_uw_cb[g_uw_cbn++ & 511];
            uw_write_cached(dst, tmp, (size_t)u0->size);
            g_uw_keep = *u0; g_uw_on = 1;
            R.ubo[0][0].addr = (uint64_t)(uintptr_t)dst;
            return;
        }
        if (pad_y > 0.0f) {
            if (y0 <= 8.0f && y1 <= 180.0f) dy = -pad_y;
            else if (y1 >= 712.0f && y0 >= 540.0f) dy = pad_y;
        }
    }

    /* Rule C: top/bottom edge decorative trims on 16:10 menu pages */
    if (dx == 0.0f && dy == 0.0f && pad_y > 0.0f && g_uw_menu_bg) {
        if (y0 <= 2.0f && y1 <= 180.0f) dy = -pad_y;
        else if (y1 >= 718.0f && y0 >= 540.0f) dy = pad_y;
    }
    /* Rule D: corner HUD & outer-corner loading icon anchoring when hud_area = screen (!hud_centre) */
    if (dx == 0.0f && dy == 0.0f && !gfx_options()->hud_centre) {
        if (x1 - x0 <= 96.0f && y1 - y0 <= 96.0f && x0 >= 1175.0f && y0 >= 615.0f && !(g_uw_layer & 2)) {      /* not a page frame's own corner */
            /* Outer bottom-right loading / autosave icon (swirl / quill) */
            dx = pad_x; dy = pad_y;
        }
        /* the HUD lies on the game: not in a cutscene (the storybook's text belongs to its page in the middle), and not
         * what is drawn on a full-screen layer or inside a page frame (a tutorial page, the picture-book frame) */
        if (dx == 0.0f && dy == 0.0f && g_uw_3d_frame == f && !g_uw_layer && !game_cutscene_now) {
            if (pad_x > 0.0f && (y1 < 260.0f || y0 > 500.0f)) {
                if (x0 < 360.0f && x1 < 560.0f) dx = -pad_x;
                else if (x1 > 920.0f && x0 > 720.0f) dx = pad_x;
            }
            if (pad_y > 0.0f) {
                if (y0 < 180.0f && y1 < 280.0f && (x1 < 520.0f || x0 > 760.0f || y1 < 120.0f)) dy = -pad_y;
                else if (y1 > 540.0f && y0 > 440.0f && (x1 < 520.0f || x0 > 760.0f || y0 > 600.0f)) dy = pad_y;
            }
        }
    }
    if (dx == 0.0f && dy == 0.0f) return;
    uint8_t tmp[256]; memcpy(tmp, c4, (size_t)u1->size);
    ((float *)tmp)[3] += dx;
    ((float *)tmp)[7] += dy;
    uint8_t *dst = g_uw_cb[g_uw_cbn++ & 511];
    uw_write_cached(dst, tmp, (size_t)u1->size);
    g_uw_keep = *u1; g_uw_on = 2;
    R.ubo[0][1].addr = (uint64_t)(uintptr_t)dst;
    if (R.have_scissor && (R.scissor[0] > 0 || R.scissor[1] > 0 || R.scissor[2] < vpw || R.scissor[3] < vph)) {
        memcpy(g_uw_sc_keep, R.scissor, sizeof g_uw_sc_keep);
        g_uw_sc_on = 1;
        double px_per_v = pad_x > 0.0f ? (double)vph / 720.0 : (double)vpw / 1280.0;
        R.scissor[0] += (int)floor((double)dx * px_per_v + 0.5);
        R.scissor[1] += (int)floor((double)dy * px_per_v + 0.5);
        R.dyn_dirty = 1;
    }
}
static void game_2d_end(void) {
    if (g_uw_on == 1) R.ubo[0][0] = g_uw_keep;
    else if (g_uw_on == 2) R.ubo[0][1] = g_uw_keep;
    g_uw_on = 0;
    if (g_uw_sc_on) { memcpy(R.scissor, g_uw_sc_keep, sizeof R.scissor); g_uw_sc_on = 0; R.dyn_dirty = 1; }
}
/* Before an indirect draw: one with a depth target is the scene's. */
static void game_2d_indirect(void) { if (R.depth.tex) g_uw_3d_frame = nvn_front_frame_next(); }
/* The window's viewport on a 16:9 target of another shape (uw_snapshot: 2152x900 on 1600x900, or handheld 1720x720 on 1280x720)
 * is the whole target. x, y, w, h: the viewport in the pass's pixels. */
static void game_2d_viewport(float *x, float *y, float *w, float *h) {
    if (R.pass_rs && R.have_viewport && R.pass_sx != R.pass_sy && R.viewport[0] == 0 && R.viewport[1] == 0 && R.ncol == 1 && R.col[0].tex &&
        R.viewport[2] >= (float)R.col[0].tex->b.width - 1.0f && R.viewport[3] >= (float)R.col[0].tex->b.height - 1.0f &&
        rs_window_class((int)(R.viewport[2] + 0.5f), (int)(R.viewport[3] + 0.5f))) { *x = *y = 0; *w = (float)R.pass_w; *h = (float)R.pass_h; }
}
