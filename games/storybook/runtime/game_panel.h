/* Storybook's picture-book look of the settings panel and the first-start screen (Affogato's pcmenu.c includes this in place of
 * its own look and draws the rows, tabs and texts with it). The same look as the launcher's (../launcher/ui/launcher.rcss).
 * Marcellus: SIL OFL 1.1, OFL-Marcellus.txt. */
static const unsigned char k_font_head[] = {
#embed "Marcellus-pcmenu.ttf"
};
static stbtt_fontinfo g_f_head;
static int panel_fonts(void) { return stbtt_InitFont(&g_f_head, k_font_head, stbtt_GetFontOffsetForIndex(k_font_head, 0)); }
#define PANEL_HEAD (&g_f_head)
#define PANEL_LABEL(sel) (&g_f_head)
#define PANEL_LEFT 40
#define PANEL_LABEL_X 34
#define PANEL_ROWS_SLIDE 1
/* Palette in BGRA byte order {b, g, r} */
static const Rgb C_PAPER    = {227, 235, 238}, C_CREAM    = {239, 245, 247}, C_INK      = {110, 88, 70},
                 C_INK_SOFT = {140, 122, 107}, C_MUTE     = {163, 147, 133}, C_RING     = {203, 198, 191},
                 C_BRUSH    = {138, 106, 79},  C_FOREST   = {127, 143, 95},  C_SAGE     = {180, 192, 156},
                 C_TEAL     = {166, 169, 127}, C_FAIRY    = {220, 211, 185}, C_WASH_L   = {173, 179, 143},
                 C_PINE_BG  = {224, 221, 207}, C_MOON_BG  = {236, 235, 227}, C_CRIMSON  = {86, 86, 184}, C_RULE   = {214, 218, 218},
                 C_COVER0   = {76, 62, 50},    C_COVER1   = {96, 80, 66};
static const Rgb k_pb_tints[7] = {
    {166, 169, 127}, {180, 192, 156}, {147, 154, 111}, {220, 211, 185},
    {173, 179, 143}, {127, 143, 95},  {196, 199, 169}
};
/* what pcmenu.c calls them */
#define C_TEXT         C_INK
#define C_MUTED        C_MUTE
#define C_ACCENT       C_FOREST
#define C_RED          C_CRIMSON
#define C_BORDER       C_SAGE
#define C_DIVIDER      C_RULE
#define C_PANEL        C_PAPER
#define C_FOOT         C_PAPER
#define C_ROW_SEL      C_BRUSH
#define C_TAB_ON       C_INK
#define C_SEL_TEXT     C_CREAM
#define C_SEL_VALUE    C_CREAM
#define C_SEL_KEY2     C_SAGE
#define C_SEL_MUTED    C_SAGE
#define C_SEL_LINE     C_CREAM
#define C_SEL_LINE_CAP C_CREAM
#define C_NOTE         C_FOREST
static void hgrad_a(int x, int y, int w, int h, Rgb a, Rgb b, float a0, float a1) {
    for (int i = 0; i < w; i++) { float t = (float)i / (w > 1 ? w - 1 : 1); rect(x + i, y, 1, h, mix(a, b, t), a0 + (a1 - a0) * t); }
}
/* ---- procedural picture-book vector art (matching launcher/src/ui_render.cpp) ---- */
typedef struct { float x, y; } PbPt;
static inline float pb_clamp(float v, float lo, float hi) { return v < lo ? lo : v > hi ? hi : v; }
static inline float pb_hash2(int x, int y, uint32_t s) {
    uint32_t h = (uint32_t)x * 374761393u + (uint32_t)y * 668265263u + s * 1442695041u;
    h = (h ^ (h >> 13)) * 1274126177u;
    return (float)((h ^ (h >> 16)) & 0xffffu) / 65535.0f;
}
static float pb_vnoise(float x, float y, uint32_t s) {
    int xi = (int)floorf(x), yi = (int)floorf(y);
    float fx = x - xi, fy = y - yi;
    fx = fx * fx * (3.0f - 2.0f * fx); fy = fy * fy * (3.0f - 2.0f * fy);
    float a = pb_hash2(xi, yi, s), b = pb_hash2(xi + 1, yi, s);
    float c = pb_hash2(xi, yi + 1, s), d = pb_hash2(xi + 1, yi + 1, s);
    return a + (b - a) * fx + (c - a) * fy + (a - b - c + d) * fx * fy;
}
static float pb_fbm(float x, float y, uint32_t s, int oct) {
    float sum = 0, amp = 0.5f, freq = 1.0f, norm = 0;
    for (int i = 0; i < oct; i++) { sum += pb_vnoise(x * freq, y * freq, s + (uint32_t)i * 31u) * amp; norm += amp; amp *= 0.5f; freq *= 2.03f; }
    return sum / norm;
}
static float pb_rng(uint64_t *seed) { *seed = (*seed * 16807ULL) % 2147483647ULL; return (float)(*seed) / 2147483647.0f; }
static float pb_range(uint64_t *seed, float a, float b) { return a + pb_rng(seed) * (b - a); }
static int pb_pick(uint64_t *seed, int n) { int i = (int)(pb_rng(seed) * n); return i >= n ? n - 1 : i; }

static int pb_append_quad(PbPt *out, int n, int maxn, PbPt a, PbPt c, PbPt b, int steps) {
    for (int i = 1; i <= steps && n < maxn; i++) {
        float t = (float)i / steps, u = 1.0f - t;
        out[n].x = u * u * a.x + 2 * u * t * c.x + t * t * b.x;
        out[n].y = u * u * a.y + 2 * u * t * c.y + t * t * b.y;
        n++;
    }
    return n;
}
static int pb_append_cubic(PbPt *out, int n, int maxn, PbPt a, PbPt c1, PbPt c2, PbPt b, int steps) {
    for (int i = 1; i <= steps && n < maxn; i++) {
        float t = (float)i / steps, u = 1.0f - t;
        out[n].x = u * u * u * a.x + 3 * u * u * t * c1.x + 3 * u * t * t * c2.x + t * t * t * b.x;
        out[n].y = u * u * u * a.y + 3 * u * u * t * c1.y + 3 * u * t * t * c2.y + t * t * t * b.y;
        n++;
    }
    return n;
}
static void pb_xform(PbPt *pts, int n, float cx, float cy, float rot_deg, float sx, float sy, float tx, float ty) {
    float r = rot_deg * 3.14159265f / 180.0f, cs = cosf(r), sn = sinf(r);
    for (int i = 0; i < n; i++) {
        float x = (pts[i].x - cx) * sx, y = (pts[i].y - cy) * sy;
        pts[i].x = tx + x * cs - y * sn;
        pts[i].y = ty + x * sn + y * cs;
    }
}
static void pb_fill_poly(const PbPt *poly, int n, Rgb col, float alpha, int x_clip_min, int y_clip_max) {
    if (n < 3) return;
    float minx = 1e9f, miny = 1e9f, maxx = -1e9f, maxy = -1e9f;
    for (int i = 0; i < n; i++) {
        if (poly[i].x < minx) minx = poly[i].x; if (poly[i].x > maxx) maxx = poly[i].x;
        if (poly[i].y < miny) miny = poly[i].y; if (poly[i].y > maxy) maxy = poly[i].y;
    }
    int x0 = (int)floorf(minx), x1 = (int)ceilf(maxx);
    int y0 = (int)floorf(miny), y1 = (int)ceilf(maxy);
    if (x0 < x_clip_min) x0 = x_clip_min; if (x1 >= g_pw) x1 = g_pw - 1;
    if (y0 < 0) y0 = 0; if (y1 >= g_ph) y1 = g_ph - 1;
    if (y_clip_max > 0 && y1 >= y_clip_max) y1 = y_clip_max - 1;
    if (x0 > x1 || y0 > y1) return;
    int span = x1 - x0 + 1;
    uint8_t *cov = (uint8_t *)malloc((size_t)span);
    if (!cov) return;
    float xs[64];
    for (int y = y0; y <= y1; y++) {
        memset(cov, 0, (size_t)span);
        for (int sy = 0; sy < 4; sy++) {
            float py = y + (sy + 0.5f) * 0.25f;
            int nx = 0;
            for (int i = 0, j = n - 1; i < n && nx < 64; j = i++) {
                PbPt a = poly[j], b = poly[i];
                if ((a.y <= py && b.y > py) || (b.y <= py && a.y > py))
                    xs[nx++] = a.x + (py - a.y) * (b.x - a.x) / (b.y - a.y);
            }
            for (int a = 1; a < nx; a++) { float key = xs[a]; int b = a - 1; while (b >= 0 && xs[b] > key) { xs[b + 1] = xs[b]; b--; } xs[b + 1] = key; }
            for (int k = 0; k + 1 < nx; k += 2) {
                int ix0 = (int)floorf(xs[k]), ix1 = (int)ceilf(xs[k + 1]);
                if (ix0 < x0) ix0 = x0; if (ix1 > x1) ix1 = x1;
                for (int x = ix0; x <= ix1; x++) {
                    float l = xs[k] > (float)x ? xs[k] : (float)x, r = xs[k + 1] < (float)(x + 1) ? xs[k + 1] : (float)(x + 1);
                    if (r > l) { int v = cov[x - x0] + (int)((r - l) * 63.75f + 0.5f); cov[x - x0] = (uint8_t)(v > 255 ? 255 : v); }
                }
            }
        }
        for (int x = x0; x <= x1; x++) if (cov[x - x0]) put(x, y, col, alpha * (cov[x - x0] / 255.0f));
    }
    free(cov);
}
static float pb_seg_dist(float px, float py, PbPt a, PbPt b) {
    float dx = b.x - a.x, dy = b.y - a.y, l2 = dx * dx + dy * dy;
    float t = l2 > 1e-6f ? pb_clamp(((px - a.x) * dx + (py - a.y) * dy) / l2, 0.0f, 1.0f) : 0.0f;
    return hypotf(px - (a.x + dx * t), py - (a.y + dy * t));
}
static void pb_stroke_poly(const PbPt *pts, int n, int closed, float width, Rgb col, float alpha, float dash_on, float dash_off, float max_frac, int x_clip_min, int y_clip_max) {
    if (n < 2) return;
    int segs = closed ? n : n - 1;
    float total_len = 0;
    for (int i = 0; i < segs; i++) {
        PbPt a = pts[i], b = pts[(i + 1) % n];
        total_len += hypotf(b.x - a.x, b.y - a.y);
    }
    float limit = total_len * pb_clamp(max_frac, 0.0f, 1.0f);
    float half = width * 0.5f, period = dash_on + dash_off, acc = 0;
    for (int i = 0; i < segs; i++) {
        PbPt a = pts[i], b = pts[(i + 1) % n];
        float seg_len = hypotf(b.x - a.x, b.y - a.y);
        if (seg_len < 1e-4f) continue;
        if (acc >= limit) break;
        if (acc + seg_len > limit) {
            float f = (limit - acc) / seg_len;
            b.x = a.x + (b.x - a.x) * f; b.y = a.y + (b.y - a.y) * f;
            seg_len = limit - acc;
        }
        int x0 = (int)floorf((a.x < b.x ? a.x : b.x) - half - 1.5f), x1 = (int)ceilf((a.x > b.x ? a.x : b.x) + half + 1.5f);
        int y0 = (int)floorf((a.y < b.y ? a.y : b.y) - half - 1.5f), y1 = (int)ceilf((a.y > b.y ? a.y : b.y) + half + 1.5f);
        if (x0 < x_clip_min) x0 = x_clip_min; if (x1 >= g_pw) x1 = g_pw - 1;
        if (y0 < 0) y0 = 0; if (y1 >= g_ph) y1 = g_ph - 1;
        if (y_clip_max > 0 && y1 >= y_clip_max) y1 = y_clip_max - 1;
        float dx = b.x - a.x, dy = b.y - a.y, inv_l2 = 1.0f / (seg_len * seg_len);
        for (int y = y0; y <= y1; y++) for (int x = x0; x <= x1; x++) {
            float px = x + 0.5f, py = y + 0.5f;
            float d = pb_seg_dist(px, py, a, b) - half;
            if (d >= 1.0f) continue;
            float cov = pb_clamp(0.5f - d, 0.0f, 1.0f);
            if (period > 0.0f) {
                float proj = pb_clamp(((px - a.x) * dx + (py - a.y) * dy) * inv_l2, 0.0f, 1.0f);
                float pos = fmodf(acc + proj * seg_len, period);
                if (pos > dash_on) continue;
            }
            put(x, y, col, alpha * cov);
        }
        acc += seg_len;
    }
}
static int pb_pine_poly(PbPt *out, int maxn, float cx, float base, float h, float w, int tiers) {
    float top = base - h;
    float P[8][4];
    for (int i = 0; i < tiers; i++) {
        float t = (float)(i + 1) / tiers, y = top + h * t * 0.92f, hw = w * 0.5f * (0.35f + 0.65f * t);
        P[i][0] = cx + hw; P[i][1] = y; P[i][2] = cx + hw * 0.55f; P[i][3] = y - h * 0.06f;
    }
    int n = 0;
    out[n++] = (PbPt){cx, top};
    PbPt cur = {cx, top};
    for (int i = 0; i < tiers; i++) {
        PbPt tip = {P[i][0], P[i][1]}, c1 = {P[i][0] - (P[i][0] - cx) * 0.25f, P[i][1] - h * 0.08f};
        n = pb_append_quad(out, n, maxn, cur, c1, tip, 4);
        cur = tip;
        if (i < tiers - 1) {
            PbPt in = {P[i][2], P[i][3] + h * 0.02f}, c2 = {(P[i][0] + P[i][2]) * 0.5f, P[i][1] - h * 0.01f};
            n = pb_append_quad(out, n, maxn, cur, c2, in, 3);
            cur = in;
        }
    }
    if (n < maxn) out[n++] = (PbPt){cx + w * 0.05f, base + 30.0f};
    if (n < maxn) out[n++] = (PbPt){cx - w * 0.05f, base + 30.0f};
    cur = out[n - 1];
    for (int i = tiers - 1; i >= 0; i--) {
        float lx = 2 * cx - P[i][0], y = P[i][1], lix = 2 * cx - P[i][2], iy = P[i][3];
        if (i < tiers - 1) {
            PbPt in = {lix, iy + h * 0.02f};
            if (n < maxn) out[n++] = in;
            cur = in;
            PbPt tip = {lx, y}, c2 = {(lx + lix) * 0.5f, y - h * 0.01f};
            n = pb_append_quad(out, n, maxn, cur, c2, tip, 3);
            cur = tip;
        } else {
            PbPt tip = {lx, y};
            if (n < maxn) out[n++] = tip;
            cur = tip;
        }
        PbPt next = i > 0 ? (PbPt){2 * cx - P[i - 1][2], P[i - 1][3] + h * 0.02f} : (PbPt){cx, top};
        PbPt c1 = {lx + (cx - lx) * 0.25f, y - h * 0.08f};
        n = pb_append_quad(out, n, maxn, cur, c1, next, 4);
        cur = next;
    }
    return n;
}
static void pb_draw_leaf(float x, float y, float w, float h, float rot_deg, Rgb col, float alpha, int veined, int x_clip_min) {
    PbPt pts[32]; int n = 0;
    pts[n++] = (PbPt){0, 0};
    n = pb_append_cubic(pts, n, 32, (PbPt){0, 0}, (PbPt){-14, -14}, (PbPt){-16, -34}, (PbPt){0, -50}, 7);
    n = pb_append_cubic(pts, n, 32, (PbPt){0, -50}, (PbPt){16, -34}, (PbPt){14, -14}, (PbPt){0, 0}, 7);
    pb_xform(pts, n, -20.0f, -50.0f, rot_deg, w / 40.0f, h / 50.0f, x, y);
    pb_fill_poly(pts, n, col, alpha, x_clip_min, 0);
    if (veined) {
        PbPt vein[2] = {{0, -4}, {0, -44}};
        pb_xform(vein, 2, -20.0f, -50.0f, rot_deg, w / 40.0f, h / 50.0f, x, y);
        pb_stroke_poly(vein, 2, 0, 1.5f * (w / 40.0f), C_PAPER, alpha * 0.55f, 0, 0, 1.0f, x_clip_min, 0);
    }
}
static void pb_draw_fern(float tx, float ty, float rot_deg, float sc, Rgb col, float alpha, int x_clip_min) {
    PbPt stem[16]; int n = 0;
    stem[n++] = (PbPt){0, 0};
    n = pb_append_cubic(stem, n, 16, (PbPt){0, 0}, (PbPt){2, -40}, (PbPt){0, -80}, (PbPt){-4, -118}, 10);
    pb_xform(stem, n, 0, 0, rot_deg, sc, sc, tx, ty);
    pb_stroke_poly(stem, n, 0, 2.8f * sc, col, alpha, 0, 0, 1.0f, x_clip_min, 0);
    static const float fr[5][6] = {
        {1, -14, -32, -12, 32, -16}, {1, -36, -29, -36, 29, -38}, {0, -58, -24, -59, 24, -60},
        {-1, -80, -19, -81, 18, -82}, {-3, -100, -14, -101, 11, -102}
    };
    for (int i = 0; i < 5; i++) {
        PbPt fl[24], frt[24];
        PbPt o = {fr[i][0], fr[i][1]}, lp = {fr[i][2], fr[i][3]}, rp = {fr[i][4], fr[i][5]};
        int nl = 0, nr = 0;
        fl[nl++] = o;
        nl = pb_append_cubic(fl, nl, 24, o, (PbPt){o.x + (lp.x - o.x) * 0.35f, o.y - 4.5f}, (PbPt){o.x + (lp.x - o.x) * 0.72f, o.y - 4.5f}, lp, 5);
        nl = pb_append_cubic(fl, nl, 24, lp, (PbPt){o.x + (lp.x - o.x) * 0.70f, o.y + 4.5f}, (PbPt){o.x + (lp.x - o.x) * 0.35f, o.y + 4.5f}, o, 5);
        pb_xform(fl, nl, 0, 0, rot_deg, sc, sc, tx, ty);
        pb_fill_poly(fl, nl, col, alpha, x_clip_min, 0);
        frt[nr++] = o;
        nr = pb_append_cubic(frt, nr, 24, o, (PbPt){o.x + (rp.x - o.x) * 0.35f, o.y - 5.5f}, (PbPt){o.x + (rp.x - o.x) * 0.72f, o.y - 5.5f}, rp, 5);
        nr = pb_append_cubic(frt, nr, 24, rp, (PbPt){o.x + (rp.x - o.x) * 0.70f, o.y + 4.0f}, (PbPt){o.x + (rp.x - o.x) * 0.35f, o.y + 4.0f}, o, 5);
        pb_xform(frt, nr, 0, 0, rot_deg, sc, sc, tx, ty);
        pb_fill_poly(frt, nr, col, alpha, x_clip_min, 0);
    }
}
static void pb_draw_curl(float tx, float ty, float rot_deg, float sc, Rgb col, float alpha, int x_clip_min) {
    PbPt c[40]; int n = 0;
    c[n++] = (PbPt){-50, 40};
    n = pb_append_cubic(c, n, 40, (PbPt){-50, 40}, (PbPt){-40, -10}, (PbPt){0, -40}, (PbPt){30, -30}, 10);
    n = pb_append_cubic(c, n, 40, (PbPt){30, -30}, (PbPt){55, -22}, (PbPt){52, 10}, (PbPt){30, 14}, 9);
    n = pb_append_cubic(c, n, 40, (PbPt){30, 14}, (PbPt){14, 17}, (PbPt){6, 2}, (PbPt){16, -6}, 7);
    n = pb_append_cubic(c, n, 40, (PbPt){16, -6}, (PbPt){22, -10}, (PbPt){30, -6}, (PbPt){28, 0}, 5);
    pb_xform(c, n, 0, 0, rot_deg, sc, sc, tx, ty);
    pb_stroke_poly(c, n, 0, 5.8f * sc, col, alpha, 0, 0, 1.0f, x_clip_min, 0);
}
static void pb_draw_vine(float vx, float y0, float y1, float s, uint64_t *rng, int x_clip_min) {
    PbPt vine[128]; int nv = 0;
    float step = 60.0f * s;
    vine[nv++] = (PbPt){vx, y0};
    int k = 0;
    for (float y = y0; y < y1 - 1.0f && nv < 120; y += step, k++) {
        float ny = y + step < y1 ? y + step : y1;
        float sway = (k & 1) ? 12.0f * s : -12.0f * s;
        nv = pb_append_quad(vine, nv, 128, (PbPt){vx, y}, (PbPt){vx + sway, (y + ny) * 0.5f}, (PbPt){vx, ny}, 5);
    }
    pb_stroke_poly(vine, nv, 0, 2.0f * s, C_SAGE, 0.72f, 0, 0, 1.0f, x_clip_min, 0);
    k = 0;
    for (float y = y0 + 24.0f * s; y < y1 - 12.0f * s; y += step, k++) {
        float sgn = (k & 1) ? 1.0f : -1.0f;
        pb_draw_leaf(vx + sgn * 5.0f * s, y, 15.0f * s, 21.0f * s, sgn * 60.0f, k_pb_tints[pb_pick(rng, 7)], 0.85f, 0, x_clip_min);
    }
}
/* Ragged hand-painted ink-brush ribbon (selected row & first-start progress fill) */
static void pb_draw_brush(float bx, float by, float bw, float bh, Rgb col, int dots, uint64_t seed) {
    if (bw < 6.0f || bh < 4.0f) return;
    int x0 = (int)floorf(bx) - 1, x1 = (int)ceilf(bx + bw) + 2;
    int y0 = (int)floorf(by) - 1, y1 = (int)ceilf(by + bh) + 2;
    if (x0 < 0) x0 = 0; if (x1 >= g_pw) x1 = g_pw - 1;
    if (y0 < 0) y0 = 0; if (y1 >= g_ph) y1 = g_ph - 1;
    float s = bh / 44.0f;
    float tail = dots ? 18.0f * s : 8.0f * s;
    float body_w = bw - tail - 4.0f * s;
    if (body_w < 4.0f) body_w = 4.0f;
    float top_off[15], bot_off[15];
    for (int i = 0; i <= 14; i++) { top_off[i] = pb_range(&seed, -1.8f, 2.2f) * s; bot_off[i] = pb_range(&seed, -2.2f, 1.8f) * s; }
    for (int y = y0; y <= y1; y++) for (int x = x0; x <= x1; x++) {
        float lx = x + 0.5f - bx, ly = y + 0.5f - by;
        float disp_x = (pb_fbm(lx * 0.055f, ly * 0.055f, 17, 2) - 0.5f) * 3.8f * s;
        float disp_y = (pb_fbm(lx * 0.055f, ly * 0.055f, 41, 2) - 0.5f) * 3.8f * s;
        float px = lx + disp_x, py = ly + disp_y;
        float u = pb_clamp((px - 4.0f * s) / body_w, 0.0f, 1.0f);
        float fi = u * 14.0f; int idx = (int)fi; if (idx > 13) idx = 13;
        float fr = fi - idx;
        float y_top = bh * 0.10f + top_off[idx] * (1.0f - fr) + top_off[idx + 1] * fr;
        float y_bot = bh * 0.90f + bot_off[idx] * (1.0f - fr) + bot_off[idx + 1] * fr;
        float left_cap = 3.0f * s + fabsf(py - bh * 0.5f) * 0.14f;
        float right_cap = 4.0f * s + body_w + 6.0f * s * (1.0f - pb_clamp(fabsf(py - bh * 0.5f) / (bh * 0.48f), 0.0f, 1.0f));
        float d_in = px - left_cap;
        if (right_cap - px < d_in) d_in = right_cap - px;
        if (py - y_top < d_in) d_in = py - y_top;
        if (y_bot - py < d_in) d_in = y_bot - py;
        float cov = pb_clamp(0.5f + d_in, 0.0f, 1.0f);
        if (cov > 0.0f) put(x, y, col, cov);
    }
    if (dots && bw > 180.0f * s) {
        disc(bx + bw - 7.0f * s, by + bh * 0.50f, 3.4f * s, col, 0);
        disc(bx + bw - 13.5f * s, by + bh * 0.36f, 2.0f * s, col, 0);
    }
}
/* Progressive 7-pine forest + moon drawing (480x400 logical, scaled by sc at ox, oy) */
static void pb_draw_forest(float ox, float oy, float sc, float prog) {
    prog = pb_clamp(prog, 0.0f, 1.0f);
    float mcx = ox + 330.0f * sc, mcy = oy + 120.0f * sc, mr = 54.0f * sc;
    disc(mcx, mcy, mr, C_MOON_BG, 0);
    disc(mcx, mcy, mr, C_MUTE, 1.8f * sc);
    static const float trees[7][3] = {
        {50, 150, 70}, {115, 210, 88}, {185, 175, 76},
        {250, 240, 100}, {320, 190, 80}, {385, 220, 90}, {445, 150, 66}
    };
    const Rgb fills[3] = {C_SAGE, C_TEAL, C_WASH_L};
    int y_ground = (int)floorf(oy + 382.0f * sc);
    uint64_t rng = 21;
    PbPt poly[128];
    for (int k = 0; k < 7; k++) {
        Rgb fcol = fills[pb_pick(&rng, 3)];
        float t0 = (float)k / 7.0f, t1 = (float)(k + 1) / 7.0f;
        int np = pb_pine_poly(poly, 128, ox + trees[k][0] * sc, oy + 380.0f * sc, trees[k][1] * sc, trees[k][2] * sc, 6);
        if (prog >= t1 || prog >= 0.999f) {
            pb_fill_poly(poly, np, fcol, 0.75f, 0, y_ground);
            pb_stroke_poly(poly, np, 1, 1.7f * sc, C_INK, 0.95f, 0, 0, 1.0f, 0, y_ground);
        } else if (prog > t0) {
            float local = (prog - t0) / (t1 - t0);
            pb_stroke_poly(poly, np, 1, 1.4f * sc, C_INK, 0.25f, 3.0f * sc, 7.0f * sc, 1.0f, 0, y_ground);
            pb_stroke_poly(poly, np, 1, 1.8f * sc, C_INK, 0.95f, 0, 0, local, 0, y_ground);
        } else {
            pb_stroke_poly(poly, np, 1, 1.5f * sc, C_INK, 0.35f, 3.0f * sc, 7.0f * sc, 1.0f, 0, y_ground);
        }
    }
    PbPt line[2] = {{ox, oy + 383.0f * sc}, {ox + 480.0f * sc, oy + 383.0f * sc}};
    pb_stroke_poly(line, 2, 0, 1.8f * sc, C_INK, 0.95f, 0, 0, 1.0f, 0, 0);
}

/* ---- GPU sprite bridge (nvn_vk_pcmenu.c) ---- */
/* Render the parchment right-hand book page ground (cached per window size in g_pbg) */
static void panel_ground(int W, int H, float s, float edge) {
    int ex = (int)floorf(edge);
    for (int y = 0; y < H; y++) {
        /* Left of spine (visible only in CPU fallback): calm storybook cloth cover */
        Rgb cov = mix(C_COVER0, C_COVER1, (float)y / (H > 1 ? H - 1 : 1));
        for (int x = 0; x < ex && x < W; x++) {
            float g = (pb_hash2(x, y, 5) - 0.5f) * 4.0f;
            uint8_t *p = g_px + ((size_t)y * W + x) * 4;
            p[0] = (uint8_t)pb_clamp(cov.b + g, 0, 255); p[1] = (uint8_t)pb_clamp(cov.g + g, 0, 255);
            p[2] = (uint8_t)pb_clamp(cov.r + g, 0, 255); p[3] = 255;
        }
        /* Right of spine: warm parchment paper + subtle tooth + soft watercolor edge wash */
        for (int x = ex < 0 ? 0 : ex; x < W; x++) {
            float grain = (pb_hash2(x, y, 9) - 0.5f) * 7.0f;
            float r = C_PAPER.r + grain, g = C_PAPER.g + grain * 0.95f, b = C_PAPER.b + grain * 0.85f;
            float n = (pb_fbm(x * 0.011f / s, y * 0.011f / s, 11, 3) - 0.5f) * 34.0f * s;
            float dl = pb_clamp(1.0f - ((float)(x - ex) + n * 0.5f) / (44.0f * s), 0.0f, 1.0f);
            float dr = pb_clamp(1.0f - ((float)(W - 1 - x) - n) / (78.0f * s), 0.0f, 1.0f);
            float dt = pb_clamp(1.0f - ((float)y + n * 0.7f) / (56.0f * s), 0.0f, 1.0f);
            float db = pb_clamp(1.0f - ((float)(H - 1 - y) - n * 0.7f) / (64.0f * s), 0.0f, 1.0f);
            float al = dl * dl * (3.0f - 2.0f * dl) * 0.28f;
            float ar = dr * dr * (3.0f - 2.0f * dr) * 0.48f;
            float at = dt * dt * (3.0f - 2.0f * dt) * 0.40f;
            float ab = db * db * (3.0f - 2.0f * db) * 0.44f;
            if (al > 0) { r = r * (1 - al) + C_WASH_L.r * al; g = g * (1 - al) + C_WASH_L.g * al; b = b * (1 - al) + C_WASH_L.b * al; }
            if (ar > 0) { r = r * (1 - ar) + C_SAGE.r * ar;   g = g * (1 - ar) + C_SAGE.g * ar;   b = b * (1 - ar) + C_SAGE.b * ar; }
            if (at > 0) { r = r * (1 - at) + C_FAIRY.r * at;  g = g * (1 - at) + C_FAIRY.g * at;  b = b * (1 - at) + C_FAIRY.b * at; }
            if (ab > 0) { r = r * (1 - ab) + C_SAGE.r * ab;   g = g * (1 - ab) + C_SAGE.g * ab;   b = b * (1 - ab) + C_SAGE.b * ab; }
            uint8_t *p = g_px + ((size_t)y * W + x) * 4;
            p[0] = (uint8_t)pb_clamp(b, 0, 255); p[1] = (uint8_t)pb_clamp(g, 0, 255); p[2] = (uint8_t)pb_clamp(r, 0, 255); p[3] = 255;
        }
    }
    /* Faint pale pine stand + moon silhouette on the lower right of the page */
    float px0 = edge + (W - edge) * 0.62f;
    disc(px0 + 40.0f * s, 170.0f * s, 56.0f * s, C_MOON_BG, 0);
    const float pines[4][3] = {
        {px0 - 50.0f * s, 360.0f * s, 140.0f * s}, {px0 + 60.0f * s, 450.0f * s, 175.0f * s},
        {px0 + 150.0f * s, 330.0f * s, 130.0f * s}, {px0 - 115.0f * s, 260.0f * s, 100.0f * s}
    };
    PbPt poly[128];
    for (int i = 0; i < 4; i++) {
        int np = pb_pine_poly(poly, 128, pines[i][0], (float)H, pines[i][1], pines[i][2], 6);
        pb_fill_poly(poly, np, C_PINE_BG, 0.44f, ex, 0);
    }
    /* Hand-cut botanical leaves around the right, top-right, and bottom-right margins (clear of header text) */
    uint64_t rng = 13;
    for (int i = 0; i < 56; i++) {
        int side = pb_pick(&rng, 4);
        float t = powf(pb_rng(&rng), 1.9f), lx, ly;
        if (side <= 1) { lx = W - pb_range(&rng, -6.0f, 32.0f) * s; ly = pb_rng(&rng) < 0.5f ? t * H * 0.45f : H - t * H * 0.45f; }
        else if (side == 2) { ly = pb_range(&rng, -12.0f, 14.0f) * s; lx = W - t * (W - edge) * 0.58f; }
        else { ly = H - pb_range(&rng, -8.0f, 24.0f) * s; lx = W - t * (W - edge) * 0.65f; }
        pb_draw_leaf(lx, ly, pb_range(&rng, 18.0f, 34.0f) * s, pb_range(&rng, 24.0f, 44.0f) * s,
                     pb_range(&rng, 0.0f, 360.0f), k_pb_tints[pb_pick(&rng, 7)], pb_range(&rng, 0.48f, 0.80f), pb_rng(&rng) < 0.6f, ex);
    }
    pb_draw_fern(W - 14.0f * s, (float)H, -35.0f, 1.15f * s, C_TEAL, 0.72f, ex);
    pb_draw_fern(W - 14.0f * s, 0.0f, -150.0f, 1.05f * s, C_TEAL, 0.72f, ex);
    pb_draw_curl(W - 44.0f * s, H - 34.0f * s, 0.0f, 0.65f * s, C_FOREST, 0.70f, ex);
    pb_draw_curl(W - 46.0f * s, 42.0f * s, 110.0f, 0.60f * s, C_SAGE, 0.75f, ex);
    /* Crisp spine rule + delicate hand-cut vine running down the page's left edge */
    rect(ex, 0, (int)(2 * s) > 1 ? (int)(2 * s) : 1, H, C_INK, 0.22f);
    pb_draw_vine(edge + 18.0f * s, 72.0f * s, H - 72.0f * s, s * 0.90f, &rng, ex);
}
static void panel_sel(float left, float y, float width, float rowh, float s, int cap, int row) {
    pb_draw_brush(left - 4 * s, y - 1 * s, width + 10 * s, rowh + 2 * s, cap ? C_CRIMSON : C_BRUSH, 1, 71ULL + (uint64_t)row * 13ULL);
    float cy = y + rowh * 0.5f;
    disc(left + 16 * s, cy, 8.0f * s, C_CREAM, 0);
    const char *m = cap ? "!" : "\xE2\x80\xBA";
    text(&g_f_uib, left + 16 * s - text_w(&g_f_uib, m, 13 * s, 0) * 0.5f, (int)(cy + 4.5f * s), m, 13 * s, cap ? C_CRIMSON : C_BRUSH, 0);
}
static void panel_row(float left, float y, float width, float rowh, float s) {
    hgrad_a((int)(left + 8 * s), (int)y + (int)rowh - 1, (int)(width - 16 * s), 1, C_INK, C_INK, 0.14f, 0.04f);
    disc(left + 16 * s, y + rowh * 0.5f, 6.8f * s, C_RING, 1.8f * s);
}
static void panel_foot(int ex, int W, int H, float band_y, float s) {
    int foot = (int)(H - 64 * s);
    rect(ex, (int)band_y, W - ex, foot - (int)band_y, C_CREAM, 0.72f);
    hgrad_a(ex + (int)(28 * s), (int)band_y, W - ex - (int)(56 * s), 1, C_SAGE, C_SAGE, 0.75f, 0.25f);
    rect(ex, foot, W - ex, H - foot, C_PAPER, 0.88f);
    hgrad_a(ex + (int)(28 * s), foot, W - ex - (int)(56 * s), 1, C_INK, C_INK, 0.14f, 0.04f);
}

/* ---- First-start shader preparation screen: full two-page picture-book spread ---- */
static void draw_prep_ground(int W, int H, float s) {
    for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) {
        float grain = (pb_hash2(x, y, 9) - 0.5f) * 7.0f;
        float r = C_PAPER.r + grain, g = C_PAPER.g + grain * 0.95f, b = C_PAPER.b + grain * 0.85f;
        float n = (pb_fbm(x * 0.011f / s, y * 0.011f / s, 17, 3) - 0.5f) * 40.0f * s;
        float dl = pb_clamp(1.0f - ((float)x + n) / (86.0f * s), 0.0f, 1.0f);
        float dr = pb_clamp(1.0f - ((float)(W - 1 - x) - n) / (86.0f * s), 0.0f, 1.0f);
        float dt = pb_clamp(1.0f - ((float)y + n * 0.8f) / (60.0f * s), 0.0f, 1.0f);
        float db = pb_clamp(1.0f - ((float)(H - 1 - y) - n * 0.8f) / (68.0f * s), 0.0f, 1.0f);
        float al = dl * dl * (3.0f - 2.0f * dl) * 0.48f, ar = dr * dr * (3.0f - 2.0f * dr) * 0.50f;
        float at = dt * dt * (3.0f - 2.0f * dt) * 0.44f, ab = db * db * (3.0f - 2.0f * db) * 0.46f;
        if (al > 0) { r = r * (1 - al) + C_WASH_L.r * al; g = g * (1 - al) + C_WASH_L.g * al; b = b * (1 - al) + C_WASH_L.b * al; }
        if (ar > 0) { r = r * (1 - ar) + C_SAGE.r * ar;   g = g * (1 - ar) + C_SAGE.g * ar;   b = b * (1 - ar) + C_SAGE.b * ar; }
        if (at > 0) { r = r * (1 - at) + C_FAIRY.r * at;  g = g * (1 - at) + C_FAIRY.g * at;  b = b * (1 - at) + C_FAIRY.b * at; }
        if (ab > 0) { r = r * (1 - ab) + C_SAGE.r * ab;   g = g * (1 - ab) + C_SAGE.g * ab;   b = b * (1 - ab) + C_SAGE.b * ab; }
        uint8_t *p = g_px + ((size_t)y * W + x) * 4;
        p[0] = (uint8_t)pb_clamp(b, 0, 255); p[1] = (uint8_t)pb_clamp(g, 0, 255); p[2] = (uint8_t)pb_clamp(r, 0, 255); p[3] = 255;
    }
    uint64_t rng = 6;
    const int sides[7] = {0, 0, 1, 1, 2, 3, 3};
    for (int i = 0; i < 120; i++) {
        int side = sides[pb_pick(&rng, 7)];
        float t = powf(pb_rng(&rng), 1.6f), lx = 0, ly = 0;
        if (side == 0) { lx = pb_range(&rng, -8.0f, 52.0f) * s; ly = pb_rng(&rng) < 0.5f ? t * H * 0.5f : H - t * H * 0.5f; }
        else if (side == 1) { lx = W - pb_range(&rng, -8.0f, 52.0f) * s; ly = pb_rng(&rng) < 0.5f ? t * H * 0.5f : H - t * H * 0.5f; }
        else if (side == 2) { ly = pb_range(&rng, -8.0f, 34.0f) * s; lx = pb_rng(&rng) < 0.5f ? t * W * 0.5f : W - t * W * 0.5f; }
        else { ly = H - pb_range(&rng, -8.0f, 34.0f) * s; lx = pb_rng(&rng) < 0.5f ? t * W * 0.5f : W - t * W * 0.5f; }
        pb_draw_leaf(lx, ly, pb_range(&rng, 20.0f, 42.0f) * s, pb_range(&rng, 26.0f, 54.0f) * s,
                     pb_range(&rng, 0.0f, 360.0f), k_pb_tints[pb_pick(&rng, 7)], pb_range(&rng, 0.52f, 0.88f), pb_rng(&rng) < 0.6f, 0);
    }
    pb_draw_fern(18.0f * s, (float)H, 35.0f, 1.25f * s, C_TEAL, 0.78f, 0);
    pb_draw_fern(W - 18.0f * s, (float)H, -35.0f, 1.30f * s, C_TEAL, 0.78f, 0);
    pb_draw_fern(18.0f * s, 0.0f, 150.0f, 1.15f * s, C_TEAL, 0.78f, 0);
    pb_draw_fern(W - 18.0f * s, 0.0f, -150.0f, 1.25f * s, C_TEAL, 0.78f, 0);
    pb_draw_curl(W - 50.0f * s, H - 36.0f * s, 0.0f, 0.75f * s, C_FOREST, 0.78f, 0);
    pb_draw_curl(56.0f * s, 64.0f * s, 200.0f, 0.75f * s, C_WASH_L, 0.78f, 0);
    pb_draw_curl(W - 54.0f * s, 48.0f * s, 110.0f, 0.65f * s, C_SAGE, 0.80f, 0);
    pb_draw_curl(50.0f * s, H - 42.0f * s, -30.0f, 0.65f * s, C_TEAL, 0.78f, 0);
    /* Soft central parchment mist keeping the page interior clear of edge leaves */
    for (int y = (int)(54 * s); y < H - (int)(54 * s); y++) {
        float dy = ((float)y - H * 0.5f) / (H * 0.40f);
        for (int x = (int)(74 * s); x < W - (int)(74 * s); x++) {
            float dx = ((float)x - W * 0.5f) / (W * 0.43f);
            float d2 = dx * dx + dy * dy;
            if (d2 < 1.0f) { float m = (1.0f - d2) * (1.0f - d2) * 0.50f; put(x, y, C_PAPER, m); }
        }
    }
    float sw = 1280.0f * s, sh = 720.0f * s, ox = ((float)W - sw) * 0.5f, oy = ((float)H - sh) * 0.5f;
    pb_draw_vine(ox + sw * 0.484f, oy + 128.0f * s, oy + sh - 104.0f * s, s, &rng, 0);
    /* Left-page static header and calm footnote */
    float lx = ox + 104.0f * s;
    text(&g_f_uib, lx, (int)(oy + 110 * s), "STORYBOOK  \xC2\xB7  FIRST START", 13 * s, C_FOREST, 2.8f * s);
    text(&g_f_head, lx, (int)(oy + 164 * s), "Preparing shaders", 42 * s, C_INK, 1.6f * s);
    text(&g_f_head, lx + 2 * s, (int)(oy + 196 * s), "Your copy is being drawn, page by page.", 17 * s, C_INK_SOFT, 0.5f * s);
    text(&g_f_ui, lx, (int)(oy + 548 * s), "First start only  \xC2\xB7  closing the window keeps what is done.", 15 * s, C_MUTE, 0.5f * s);
    text(&g_f_ui, ox + 128.0f * s, (int)(oy + sh - 64 * s), g_prep.info, 14 * s, C_MUTE, 0.8f * s);
}
static void draw_prep(int W, int H) {
    float s = scale_of(W, H), sw = 1280.0f * s, sh = 720.0f * s, ox = ((float)W - sw) * 0.5f, oy = ((float)H - sh) * 0.5f;
    alloc_panel(W, H);
    if (!g_px) return;
    g_rect[0] = 0; g_rect[1] = 0; g_rect[2] = W; g_rect[3] = H;
    if (g_bg && (g_bg_w != W || g_bg_h != H)) { free(g_bg); g_bg = NULL; }
    if (!g_bg) {
        draw_prep_ground(W, H, s);
        g_bg = malloc((size_t)W * H * 4); g_bg_w = W; g_bg_h = H;
        if (g_bg) memcpy(g_bg, g_px, (size_t)W * H * 4);
    } else memcpy(g_px, g_bg, (size_t)W * H * 4);
    /* Right page: progressive 7-pine forest + moon drawing and big percentage readout */
    float fsc = s * 0.92f;
    float fx = ox + sw * 0.535f, fy = oy + 86.0f * s;
    pb_draw_forest(fx, fy, fsc, g_prep.pct / 100.0f);
    char t[96];
    snprintf(t, sizeof t, "%d%%", g_prep.pct);
    float rx = fx + 14.0f * s;
    int rbase = (int)(fy + 400.0f * fsc + 66.0f * s);
    float endx = text(&g_f_head, rx, rbase, t, 58 * s, C_INK, 1.5f * s);
    text(&g_f_head, endx + 14 * s, rbase - (int)(4 * s), g_prep.reading ? "READING" : "SHADERS", 18 * s, C_FOREST, 2.8f * s);
    /* Left page: stage count, ETA, and ragged-brush progress ribbon */
    float lx = ox + 100.0f * s, barw = ox + sw * 0.484f - lx - 56.0f * s;
    if (g_prep.reading) snprintf(t, sizeof t, "Reading the game data");
    else snprintf(t, sizeof t, "%lld of about %lld stages", g_prep.done, g_prep.total);
    text(&g_f_head, lx, (int)(oy + 320 * s), t, 22 * s, C_INK, 0.8f * s);
    if (g_prep.eta >= 0) snprintf(t, sizeof t, "About %d:%02d remaining", g_prep.eta / 60, g_prep.eta % 60);
    else snprintf(t, sizeof t, "Estimating time remaining");
    text(&g_f_ui, lx, (int)(oy + 352 * s), t, 17 * s, C_INK_SOFT, 0.3f * s);
    rect((int)lx, (int)(oy + 392 * s), (int)barw, (int)(12 * s), C_SAGE, 0.35f);
    float f = pb_clamp(g_prep.pct / 100.0f, 0.0f, 1.0f);
    if (f > 0.01f) pb_draw_brush(lx - 2 * s, oy + 386 * s, barw * f + 6 * s, 24 * s, C_BRUSH, 0, 101ULL);
}
