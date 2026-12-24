// Storybook's picture-book art for the launcher's screens (ui/launcher.rml), drawn by name as the shared pictures are
// (affogato/launcher/src/ui_render.cpp, which includes this file):
//   gen:pb_frame?v=0|1|2                    1280x800 picture-book page spread (paper grain, edge wash, pine silhouette,
//                                           botanical border leaves/ferns/tendrils, central vine gutter)
//   gen:pb_brush?c=4f6a8a&w=412&h=54&dots=1 ragged hand-painted brush ribbon (chosen row, primary/secondary buttons)
//   gen:pb_ring?s=empty|done|run|fail|active crisp ring/disc bullet (empty ring, forest dot, slate arc, fail dot, light disc)
//   gen:pb_forest?p=0..100                  480x400 progressive pine-forest + moon drawing for the build screen

constexpr float PI = 3.14159265358979323846f;

// an Image drawn on in layers, past its edges too
struct Canvas : Image {
	using Image::Image;
	void put(int x, int y, Rml::Colourb c, float a)
	{
		if (x >= 0 && y >= 0 && x < w && y < h)
			Image::put(x, y, c, a);
	}
	// alpha-over blend onto premultiplied RGBA
	void blend(int x, int y, Rml::Colourb c, float a)
	{
		if (x < 0 || y < 0 || x >= w || y >= h || a <= 0.f)
			return;
		a = std::clamp(a, 0.f, 1.f) * (c.alpha / 255.f);
		if (a <= 0.f)
			return;
		Rml::byte* p = &px[(size_t(y) * w + x) * 4];
		const float inv = 1.f - a;
		p[0] = Rml::byte(std::min(255.f, c.red * a + p[0] * inv + .5f));
		p[1] = Rml::byte(std::min(255.f, c.green * a + p[1] * inv + .5f));
		p[2] = Rml::byte(std::min(255.f, c.blue * a + p[2] * inv + .5f));
		p[3] = Rml::byte(std::min(255.f, 255.f * a + p[3] * inv + .5f));
	}
};

// Deterministic PRNG matching docs/mockup/launcher-picturebook.html
struct Rng {
	uint64_t seed;
	explicit Rng(uint64_t s) : seed(s) {}
	float next()
	{
		seed = (seed * 16807ULL) % 2147483647ULL;
		return float(seed) / 2147483647.f;
	}
	float range(float a, float b) { return a + next() * (b - a); }
	int pick_idx(int n) { return std::min(n - 1, int(next() * n)); }
};

static inline float hash2(int x, int y, uint32_t s)
{
	uint32_t h = uint32_t(x) * 374761393u + uint32_t(y) * 668265263u + s * 1442695041u;
	h = (h ^ (h >> 13)) * 1274126177u;
	return float((h ^ (h >> 16)) & 0xffffu) / 65535.f;
}

static float vnoise(float x, float y, uint32_t s)
{
	const int xi = int(std::floor(x)), yi = int(std::floor(y));
	float fx = x - xi, fy = y - yi;
	fx = fx * fx * (3.f - 2.f * fx);
	fy = fy * fy * (3.f - 2.f * fy);
	const float a = hash2(xi, yi, s), b = hash2(xi + 1, yi, s);
	const float c = hash2(xi, yi + 1, s), d = hash2(xi + 1, yi + 1, s);
	return (a + (b - a) * fx) + ((c + (d - c) * fx) - (a + (b - a) * fx)) * fy;
}

static float fbm(float x, float y, uint32_t s, int oct = 3)
{
	float sum = 0.f, amp = 0.5f, norm = 0.f;
	for (int i = 0; i < oct; i++)
	{
		sum += amp * vnoise(x, y, s + uint32_t(i * 19));
		norm += amp;
		x *= 2.03f;
		y *= 2.03f;
		amp *= 0.5f;
	}
	return sum / norm;
}

struct Pt { float x, y; };

static void append_quad(std::vector<Pt>& pts, Pt p0, Pt p1, Pt p2, int steps = 8)
{
	for (int i = 1; i <= steps; i++)
	{
		float t = float(i) / steps, u = 1.f - t;
		pts.push_back({u * u * p0.x + 2 * u * t * p1.x + t * t * p2.x, u * u * p0.y + 2 * u * t * p1.y + t * t * p2.y});
	}
}

static void append_cubic(std::vector<Pt>& pts, Pt p0, Pt p1, Pt p2, Pt p3, int steps = 12)
{
	for (int i = 1; i <= steps; i++)
	{
		float t = float(i) / steps, u = 1.f - t;
		float a = u * u * u, b = 3 * u * u * t, c = 3 * u * t * t, d = t * t * t;
		pts.push_back({a * p0.x + b * p1.x + c * p2.x + d * p3.x, a * p0.y + b * p1.y + c * p2.y + d * p3.y});
	}
}

static void transform_pts(std::vector<Pt>& pts, float cx, float cy, float rot_deg, float sx, float sy, float tx, float ty)
{
	const float rad = rot_deg * PI / 180.f, cs = std::cos(rad), sn = std::sin(rad);
	for (Pt& p : pts)
	{
		float x = (p.x - cx) * sx, y = (p.y - cy) * sy;
		p.x = x * cs - y * sn + tx;
		p.y = x * sn + y * cs + ty;
	}
}

// 4x supersampled scanline polygon fill (smooth anti-aliased edges for leaves, pines, ferns)
static void fill_poly(Canvas& im, const std::vector<Pt>& poly, Rml::Colourb col, float alpha, int clip_y1 = -1)
{
	if (poly.size() < 3 || alpha <= 0.f)
		return;
	float minx = 1e9f, maxx = -1e9f, miny = 1e9f, maxy = -1e9f;
	for (const Pt& p : poly)
	{
		minx = std::min(minx, p.x); maxx = std::max(maxx, p.x);
		miny = std::min(miny, p.y); maxy = std::max(maxy, p.y);
	}
	int x0 = std::max(0, int(std::floor(minx))), x1 = std::min(im.w - 1, int(std::ceil(maxx)));
	int y0 = std::max(0, int(std::floor(miny))), y1 = std::min(im.h - 1, int(std::ceil(maxy)));
	if (clip_y1 >= 0)
		y1 = std::min(y1, clip_y1);
	if (x0 > x1 || y0 > y1)
		return;
	const size_t n = poly.size();
	std::vector<float> xs;
	xs.reserve(32);
	std::vector<uint8_t> cov(size_t(x1 - x0 + 1));
	constexpr int SUB = 4;
	for (int y = y0; y <= y1; y++)
	{
		std::fill(cov.begin(), cov.end(), 0);
		for (int sy = 0; sy < SUB; sy++)
		{
			const float py = y + (sy + 0.5f) / SUB;
			xs.clear();
			for (size_t i = 0, j = n - 1; i < n; j = i++)
			{
				const Pt &a = poly[j], &b = poly[i];
				if ((a.y <= py && b.y > py) || (b.y <= py && a.y > py))
					xs.push_back(a.x + (py - a.y) * (b.x - a.x) / (b.y - a.y));
			}
			std::sort(xs.begin(), xs.end());
			for (size_t k = 0; k + 1 < xs.size(); k += 2)
			{
				int ix0 = std::max(x0, int(std::floor(xs[k])));
				int ix1 = std::min(x1, int(std::ceil(xs[k + 1])));
				for (int x = ix0; x <= ix1; x++)
				{
					float l = std::max(xs[k], float(x)), r = std::min(xs[k + 1], float(x + 1));
					if (r > l)
						cov[size_t(x - x0)] = uint8_t(std::min(255, int(cov[size_t(x - x0)]) + int((r - l) * (255.f / SUB) + 0.5f)));
				}
			}
		}
		for (int x = x0; x <= x1; x++)
			if (uint8_t c = cov[size_t(x - x0)])
				im.blend(x, y, col, alpha * (c / 255.f));
	}
}

static float seg_dist(float px, float py, Pt a, Pt b)
{
	float dx = b.x - a.x, dy = b.y - a.y, l2 = dx * dx + dy * dy;
	float t = l2 > 1e-6f ? std::clamp(((px - a.x) * dx + (py - a.y) * dy) / l2, 0.f, 1.f) : 0.f;
	return std::hypot(px - (a.x + t * dx), py - (a.y + t * dy));
}

// Anti-aliased stroked polyline (supports closed loops, dashed strokes, and partial progress drawing)
static void stroke_poly(Canvas& im, const std::vector<Pt>& pts, bool closed, float width, Rml::Colourb col, float alpha,
	float dash_on = 0.f, float dash_off = 0.f, float max_frac = 1.f, int clip_y1 = -1)
{
	if (pts.size() < 2 || alpha <= 0.f || max_frac <= 0.f)
		return;
	const size_t segs = closed ? pts.size() : pts.size() - 1;
	float total_len = 0.f;
	for (size_t i = 0; i < segs; i++)
	{
		const Pt &a = pts[i], &b = pts[(i + 1) % pts.size()];
		total_len += std::hypot(b.x - a.x, b.y - a.y);
	}
	const float limit = total_len * std::clamp(max_frac, 0.f, 1.f);
	const float hr = width * 0.5f;
	const float period = dash_on + dash_off;
	float acc = 0.f;
	for (size_t i = 0; i < segs && acc < limit; i++)
	{
		Pt a = pts[i], b = pts[(i + 1) % pts.size()];
		const float slen = std::hypot(b.x - a.x, b.y - a.y);
		if (slen < 1e-4f)
			continue;
		if (acc + slen > limit)
		{
			const float f = (limit - acc) / slen;
			b = {a.x + (b.x - a.x) * f, a.y + (b.y - a.y) * f};
		}
		const float eff = std::hypot(b.x - a.x, b.y - a.y);
		if (period > 0.f)
		{
			// draw dashed sub-segments
			float s0 = 0.f;
			while (s0 < eff)
			{
				const float phase = std::fmod(acc + s0, period);
				if (phase < dash_on)
				{
					const float s1 = std::min(eff, s0 + (dash_on - phase));
					Pt p0 = {a.x + (b.x - a.x) * (s0 / eff), a.y + (b.y - a.y) * (s0 / eff)};
					Pt p1 = {a.x + (b.x - a.x) * (s1 / eff), a.y + (b.y - a.y) * (s1 / eff)};
					int x0 = std::max(0, int(std::floor(std::min(p0.x, p1.x) - hr - 1)));
					int x1 = std::min(im.w - 1, int(std::ceil(std::max(p0.x, p1.x) + hr + 1)));
					int y0 = std::max(0, int(std::floor(std::min(p0.y, p1.y) - hr - 1)));
					int y1 = std::min(im.h - 1, int(std::ceil(std::max(p0.y, p1.y) + hr + 1)));
					if (clip_y1 >= 0) y1 = std::min(y1, clip_y1);
					for (int y = y0; y <= y1; y++)
						for (int x = x0; x <= x1; x++)
						{
							float d = seg_dist(x + 0.5f, y + 0.5f, p0, p1) - hr;
							if (d < 1.f) im.blend(x, y, col, alpha * coverage(d));
						}
					s0 = s1 + dash_off;
				}
				else
					s0 += period - phase;
			}
		}
		else
		{
			int x0 = std::max(0, int(std::floor(std::min(a.x, b.x) - hr - 1)));
			int x1 = std::min(im.w - 1, int(std::ceil(std::max(a.x, b.x) + hr + 1)));
			int y0 = std::max(0, int(std::floor(std::min(a.y, b.y) - hr - 1)));
			int y1 = std::min(im.h - 1, int(std::ceil(std::max(a.y, b.y) + hr + 1)));
			if (clip_y1 >= 0) y1 = std::min(y1, clip_y1);
			for (int y = y0; y <= y1; y++)
				for (int x = x0; x <= x1; x++)
				{
					float d = seg_dist(x + 0.5f, y + 0.5f, a, b) - hr;
					if (d < 1.f) im.blend(x, y, col, alpha * coverage(d));
				}
		}
		acc += slen;
	}
}

static void draw_circle(Canvas& im, float cx, float cy, float r, Rml::Colourb col, float alpha, float stroke = 0.f)
{
	const float pad = stroke > 0.f ? stroke * 0.5f + 2.f : 2.f;
	int x0 = std::max(0, int(std::floor(cx - r - pad))), x1 = std::min(im.w - 1, int(std::ceil(cx + r + pad)));
	int y0 = std::max(0, int(std::floor(cy - r - pad))), y1 = std::min(im.h - 1, int(std::ceil(cy + r + pad)));
	for (int y = y0; y <= y1; y++)
		for (int x = x0; x <= x1; x++)
		{
			float dist = std::hypot(x + 0.5f - cx, y + 0.5f - cy);
			float d = stroke > 0.f ? std::fabs(dist - r) - stroke * 0.5f : dist - r;
			if (d < 1.f)
				im.blend(x, y, col, alpha * coverage(d));
		}
}

// Exact pine silhouette from docs/mockup/launcher-picturebook.html
static std::vector<Pt> pine_poly(float cx, float base, float h, float w, int tiers)
{
	const float top = base - h;
	struct Tier { float x, y, ix, iy; };
	std::vector<Tier> P;
	for (int i = 0; i < tiers; i++)
	{
		float t = float(i + 1) / tiers, y = top + h * t * 0.92f, hw = w * 0.5f * (0.35f + 0.65f * t);
		P.push_back({cx + hw, y, cx + hw * 0.55f, y - h * 0.06f});
	}
	std::vector<Pt> pts;
	pts.push_back({cx, top});
	for (int i = 0; i < tiers; i++)
	{
		Pt prev = pts.back();
		append_quad(pts, prev, {P[i].x - (P[i].x - cx) * 0.25f, P[i].y - h * 0.08f}, {P[i].x, P[i].y}, 5);
		if (i < tiers - 1)
			append_quad(pts, pts.back(), {(P[i].x + P[i].ix) * 0.5f, P[i].y - h * 0.01f}, {P[i].ix, P[i].iy + h * 0.02f}, 4);
	}
	pts.push_back({cx + w * 0.05f, base + 30.f});
	pts.push_back({cx - w * 0.05f, base + 30.f});
	for (int i = tiers - 1; i >= 0; i--)
	{
		float lx = 2 * cx - P[i].x, lix = 2 * cx - P[i].ix;
		if (i < tiers - 1)
		{
			pts.push_back({lix, P[i].iy + h * 0.02f});
			append_quad(pts, pts.back(), {(lx + lix) * 0.5f, P[i].y - h * 0.01f}, {lx, P[i].y}, 4);
		}
		else
			pts.push_back({lx, P[i].y});
		Pt end = i > 0 ? Pt{2 * cx - P[i - 1].ix, P[i - 1].iy + h * 0.02f} : Pt{cx, top};
		append_quad(pts, pts.back(), {lx + (cx - lx) * 0.25f, P[i].y - h * 0.08f}, end, 5);
	}
	return pts;
}

static void draw_leaf(Canvas& im, float x, float y, float w, float h, float rot_deg, Rml::Colourb col, float alpha, bool veined)
{
	// Symbol viewBox="-20 -50 40 50" mapped to (x, y) with size (w, h)
	std::vector<Pt> poly = {{0.f, 0.f}};
	append_cubic(poly, {0.f, 0.f}, {-14.f, -14.f}, {-16.f, -34.f}, {0.f, -50.f}, 7);
	append_cubic(poly, {0.f, -50.f}, {16.f, -34.f}, {14.f, -14.f}, {0.f, 0.f}, 7);
	const float sx = w / 40.f, sy = h / 50.f;
	transform_pts(poly, -20.f, -50.f, rot_deg, sx, sy, x, y);
	fill_poly(im, poly, col, alpha);
	if (veined)
	{
		std::vector<Pt> vein = {{0.f, -4.f}, {0.f, -44.f}};
		transform_pts(vein, -20.f, -50.f, rot_deg, sx, sy, x, y);
		stroke_poly(im, vein, false, std::max(1.f, 1.5f * sx), {238, 235, 227, 255}, alpha * 0.55f);
	}
}

static void draw_fern(Canvas& im, float tx, float ty, float rot_deg, float sc, Rml::Colourb col, float alpha)
{
	auto xform = [&](std::vector<Pt>& p) {
		transform_pts(p, 0.f, 0.f, rot_deg, sc, sc, tx, ty);
	};
	std::vector<Pt> stem = {{0.f, 0.f}};
	append_cubic(stem, {0.f, 0.f}, {2.f, -40.f}, {0.f, -80.f}, {-4.f, -118.f}, 12);
	xform(stem);
	stroke_poly(im, stem, false, 2.8f * sc, col, alpha);
	struct Pair { float sx, sy, lx, ly1, ly2, rx, ry1, ry2; };
	const Pair pairs[] = {
		{1.f, -14.f, -32.f, -18.f, -8.f, 32.f, -20.f, -10.f},
		{1.f, -36.f, -29.f, -41.f, -31.f, 29.f, -42.f, -32.f},
		{0.f, -58.f, -24.f, -63.f, -54.f, 24.f, -64.f, -55.f},
		{-1.f, -80.f, -19.f, -84.f, -77.f, 18.f, -85.f, -78.f},
		{-3.f, -100.f, -14.f, -103.f, -98.f, 11.f, -104.f, -99.f},
	};
	for (const Pair& pr : pairs)
	{
		std::vector<Pt> L = {{pr.sx, pr.sy}};
		append_cubic(L, {pr.sx, pr.sy}, {pr.lx * 0.35f, pr.ly1}, {pr.lx * 0.72f, pr.ly1}, {pr.lx, pr.sy + 2.f}, 6);
		append_cubic(L, {pr.lx, pr.sy + 2.f}, {pr.lx * 0.68f, pr.ly2}, {pr.lx * 0.35f, pr.ly2}, {pr.sx, pr.sy}, 6);
		xform(L);
		fill_poly(im, L, col, alpha);

		std::vector<Pt> R = {{pr.sx, pr.sy}};
		append_cubic(R, {pr.sx, pr.sy}, {pr.rx * 0.38f, pr.ry1}, {pr.rx * 0.75f, pr.ry1}, {pr.rx, pr.sy - 2.f}, 6);
		append_cubic(R, {pr.rx, pr.sy - 2.f}, {pr.rx * 0.75f, pr.ry2}, {pr.rx * 0.38f, pr.ry2}, {pr.sx, pr.sy}, 6);
		xform(R);
		fill_poly(im, R, col, alpha);
	}
}

static void draw_curl(Canvas& im, float tx, float ty, float rot_deg, float sc, Rml::Colourb col, float alpha)
{
	std::vector<Pt> c = {{-50.f, 40.f}};
	append_cubic(c, {-50.f, 40.f}, {-40.f, -10.f}, {0.f, -40.f}, {30.f, -30.f}, 12);
	append_cubic(c, {30.f, -30.f}, {55.f, -22.f}, {52.f, 10.f}, {30.f, 14.f}, 10);
	append_cubic(c, {30.f, 14.f}, {14.f, 17.f}, {6.f, 2.f}, {16.f, -6.f}, 8);
	append_cubic(c, {16.f, -6.f}, {22.f, -10.f}, {30.f, -6.f}, {28.f, 0.f}, 6);
	transform_pts(c, 0.f, 0.f, rot_deg, sc, sc, tx, ty);
	stroke_poly(im, c, false, 6.2f * sc, col, alpha);
}

static const Rml::Colourb k_tints[7] = {
	{127, 169, 166, 255}, // #7fa9a6
	{156, 192, 180, 255}, // #9cc0b4
	{111, 154, 147, 255}, // #6f9a93
	{185, 211, 220, 255}, // #b9d3dc
	{143, 179, 173, 255}, // #8fb3ad
	{95, 143, 127, 255},  // #5f8f7f
	{169, 199, 196, 255}, // #a9c7c4
};

// 1280x800 picture-book page spread (docs/mockup/launcher-picturebook.html)
Canvas pb_frame(const Params& p)
{
	const int variant = int(p.num("v", 0));
	Canvas im(1280, 800);
	const Rml::Colourb paper(238, 235, 227, 255); // #eeebe3
	const Rml::Colourb wash_l(143, 179, 173, 255), wash_r(156, 192, 180, 255), wash_t(185, 211, 220, 255);

	// 1. Paper ground + subtle paper grain + organic watercolor edge wash
	for (int y = 0; y < im.h; y++)
	{
		for (int x = 0; x < im.w; x++)
		{
			// subtle warm tooth matching #paperTex
			const float grain = (hash2(x, y, 9) - 0.5f) * 7.f;
			float r = paper.red + grain, g = paper.green + grain * 0.95f, b = paper.blue + grain * 0.85f;
			// organic wavy edge wash pooling around margins, clear of the menu
			const float n = (fbm(x * 0.011f, y * 0.011f, 3 + uint32_t(variant * 7), 3) - 0.5f) * 44.f;
			const float dl = std::clamp(1.f - (float(x) + n) / 96.f, 0.f, 1.f);
			const float dr = std::clamp(1.f - (float(im.w - 1 - x) - n) / 96.f, 0.f, 1.f);
			const float dt = std::clamp(1.f - (float(y) + n * 0.8f) / 68.f, 0.f, 1.f);
			const float db = std::clamp(1.f - (float(im.h - 1 - y) - n * 0.8f) / 76.f, 0.f, 1.f);
			auto smooth = [](float t) { return t * t * (3.f - 2.f * t); };
			auto over = [&](Rml::Colourb c, float a) {
				r = r * (1.f - a) + c.red * a;
				g = g * (1.f - a) + c.green * a;
				b = b * (1.f - a) + c.blue * a;
			};
			if (dl > 0.f) over(wash_l, smooth(dl) * 0.50f);
			if (dr > 0.f) over(wash_r, smooth(dr) * 0.52f);
			if (dt > 0.f) over(wash_t, smooth(dt) * 0.45f);
			if (db > 0.f) over(wash_r, smooth(db) * 0.48f);
			Rml::byte* q = &im.px[(size_t(y) * im.w + x) * 4];
			q[0] = Rml::byte(std::clamp(r, 0.f, 255.f));
			q[1] = Rml::byte(std::clamp(g, 0.f, 255.f));
			q[2] = Rml::byte(std::clamp(b, 0.f, 255.f));
			q[3] = 255;
		}
	}

	// 2. Faint pine stand + moon silhouette on right page (title, setup, mods, settings)
	if (variant != 2)
	{
		draw_circle(im, 1010.f, 200.f, 70.f, {227, 235, 236, 255}, 0.55f);
		const float pines[4][3] = {{930.f, 420.f, 160.f}, {1050.f, 520.f, 200.f}, {1150.f, 380.f, 150.f}, {860.f, 300.f, 110.f}};
		for (auto& pn : pines)
			fill_poly(im, pine_poly(pn[0], 800.f, pn[1], pn[2], 6), {207, 221, 224, 255}, 0.48f);
	}

	// 3. Hand-cut botanical leaves around edges (thick in corners, thinning toward bare paper)
	Rng rng(4 + uint64_t(variant));
	const char sides[7] = {'l', 'l', 'r', 'r', 't', 'b', 'b'};
	for (int i = 0; i < 140; i++)
	{
		const char side = sides[rng.pick_idx(7)];
		float x = 0.f, y = 0.f;
		const float t = std::pow(rng.next(), 1.6f);
		if (side == 'l') { x = rng.range(-10.f, 58.f); y = rng.next() < 0.5f ? t * 400.f : 800.f - t * 400.f; }
		else if (side == 'r') { x = rng.range(1222.f, 1290.f); y = rng.next() < 0.5f ? t * 400.f : 800.f - t * 400.f; }
		else if (side == 't') { y = rng.range(-10.f, 38.f); x = rng.next() < 0.5f ? t * 640.f : 1280.f - t * 640.f; }
		else { y = rng.range(762.f, 810.f); x = rng.next() < 0.5f ? t * 640.f : 1280.f - t * 640.f; }
		const bool veined = rng.next() < 0.6f;
		const float lw = rng.range(22.f, 46.f), lh = rng.range(30.f, 60.f);
		const float rot = rng.range(0.f, 360.f);
		const Rml::Colourb col = k_tints[rng.pick_idx(7)];
		const float op = rng.range(0.55f, 0.90f);
		draw_leaf(im, x, y, lw, lh, rot, col, op, veined);
	}

	// 4. Corner ferns and swirling tendrils
	const float ferns[4][4] = {{20.f, 800.f, 35.f, 1.3f}, {1262.f, 800.f, -35.f, 1.4f}, {20.f, 0.f, 150.f, 1.2f}, {1262.f, 0.f, -150.f, 1.3f}};
	for (auto& f : ferns)
		draw_fern(im, f[0], f[1], f[2], f[3], {127, 169, 166, 255}, 0.78f);

	struct CurlDef { float x, y, r, s; Rml::Colourb c; };
	const CurlDef curls[4] = {
		{1226.f, 760.f, 0.f, 0.8f, {111, 154, 147, 255}},
		{60.f, 70.f, 200.f, 0.8f, {143, 179, 173, 255}},
		{1222.f, 52.f, 110.f, 0.7f, {156, 192, 180, 255}},
		{54.f, 754.f, -30.f, 0.7f, {127, 169, 166, 255}},
	};
	for (const CurlDef& cd : curls)
		draw_curl(im, cd.x, cd.y, cd.r, cd.s, cd.c, 0.82f);

	// 5. Soft central mist keeping the page calm
	for (int y = 60; y < 740; y++)
	{
		for (int x = 80; x < 1200; x++)
		{
			float dx = (x - 640.f) / 530.f, dy = (y - 400.f) / 310.f;
			float d = dx * dx + dy * dy;
			if (d < 1.f)
			{
				float a = (1.f - d) * (1.f - d) * 0.28f;
				im.blend(x, y, paper, a);
			}
		}
	}

	// 6. Central hand-cut vine gutter between the two pages (x = 620)
	std::vector<Pt> vine = {{620.f, 150.f}};
	for (int y = 150; y < 690; y += 60)
	{
		const float cx = 620.f + ((y % 120) ? 14.f : -14.f);
		append_quad(vine, {620.f, float(y)}, {cx, float(y + 30)}, {620.f, float(y + 60)}, 8);
	}
	stroke_poly(im, vine, false, 2.f, {156, 192, 180, 255}, 0.72f);
	for (int y = 175, idx = 0; y < 690; y += 60, idx++)
	{
		const float sgn = (idx % 2) ? 1.f : -1.f;
		draw_leaf(im, 620.f + sgn * 6.f, float(y), 16.f, 22.f, sgn * 60.f, k_tints[rng.pick_idx(7)], 0.85f, false);
	}
	return im;
}

// Hand-painted irregular brush stroke ribbon (chosen menu/setting row, primary/secondary buttons)
Canvas pb_brush(const Params& p)
{
	const int w = std::clamp(int(p.num("w", 412)), 48, 800);
	const int h = std::clamp(int(p.num("h", 54)), 20, 120);
	const Rml::Colourb col = p.color("c", {79, 106, 138, 255}); // #4f6a8a
	const bool dots = p.num("dots", 1) > 0.5f;
	const uint32_t seed = uint32_t(p.num("s", 11));
	Canvas im(w, h);
	const float right_end = dots ? float(w - 14) : float(w - 6);
	for (int y = 0; y < h; y++)
	{
		for (int x = 0; x < w; x++)
		{
			const float fx = x + 0.5f, fy = y + 0.5f;
			// gentle ragged perturbation along top/bottom/left/right edges
			const float ntop = (fbm(fx * 0.045f, 1.3f, seed, 2) - 0.5f) * 6.5f;
			const float nbot = (fbm(fx * 0.045f, 9.7f, seed + 5, 2) - 0.5f) * 6.5f;
			const float nleft = (fbm(2.1f, fy * 0.14f, seed + 13, 2) - 0.5f) * 5.0f;
			const float nright = (fbm(7.4f, fy * 0.14f, seed + 29, 2) - 0.5f) * 7.5f;
			// subtle taper near the right tail
			const float tail = std::clamp((fx - (right_end - 24.f)) / 24.f, 0.f, 1.f);
			const float ytop = h * 0.12f + ntop + tail * tail * h * 0.12f;
			const float ybot = h * 0.88f + nbot - tail * tail * h * 0.12f;
			const float xleft = 5.f + nleft + std::fabs(fy - h * 0.5f) * 0.08f;
			const float xright = right_end + nright - std::fabs(fy - h * 0.5f) * 0.22f;
			const float dx = std::max(xleft - fx, fx - xright);
			const float dy = std::max(ytop - fy, fy - ybot);
			const float d = std::max(dx, dy);
			if (d < 1.5f)
				im.put(x, y, col, coverage(d));
		}
	}
	if (dots && w >= 200)
	{
		draw_circle(im, float(w - 8), h * 0.50f, 3.8f, col, 1.f);
		draw_circle(im, float(w - 15), h * 0.37f, 2.3f, col, 1.f);
	}
	return im;
}

// Crisp ring / disc bullet matching picture-book list items
Canvas pb_ring(const Params& p)
{
	const Rml::String st = p.v.count("s") ? p.v.at("s") : Rml::String("empty");
	Canvas im(56, 56);
	const float cx = 28.f, cy = 28.f;
	if (st == "done")
		draw_circle(im, cx, cy, 22.f, {95, 143, 127, 255}, 1.f); // forest green #5f8f7f
	else if (st == "fail")
		draw_circle(im, cx, cy, 22.f, {184, 86, 86, 255}, 1.f); // muted crimson #b85656
	else if (st == "active")
		draw_circle(im, cx, cy, 25.f, {247, 245, 239, 255}, 1.f); // warm cream #f7f5ef
	else if (st == "run")
	{
		// 270-degree open arc in slate blue #4f6a8a
		const Rml::Colourb col(79, 106, 138, 255);
		const float r = 20.f, sw = 5.f;
		for (int y = 0; y < 56; y++)
			for (int x = 0; x < 56; x++)
			{
				const float dx = x + 0.5f - cx, dy = y + 0.5f - cy;
				const float ang = std::atan2(dy, dx); // -pi..pi; leave gap on right (-0.65..0.65)
				if (ang > -0.65f && ang < 0.65f)
					continue;
				const float d = std::fabs(std::hypot(dx, dy) - r) - sw * 0.5f;
				if (d < 1.f)
					im.put(x, y, col, coverage(d));
			}
	}
	else
	{
		// empty ring: #c9ced3 with slightly cooler #b4bcc4 left edge
		const float r = 20.f, sw = 5.2f;
		for (int y = 0; y < 56; y++)
			for (int x = 0; x < 56; x++)
			{
				const float dx = x + 0.5f - cx, dy = y + 0.5f - cy;
				const float d = std::fabs(std::hypot(dx, dy) - r) - sw * 0.5f;
				if (d < 1.f)
				{
					const float t = std::clamp((dx + r) / (2.f * r), 0.f, 1.f);
					Rml::Colourb c(Rml::byte(180 + 21 * t), Rml::byte(188 + 18 * t), Rml::byte(196 + 15 * t), 255);
					im.put(x, y, c, coverage(d));
				}
			}
	}
	return im;
}

// 480x400 progressive pine-forest drawing for the build screen (docs/mockup/launcher-picturebook.html)
Canvas pb_forest(const Params& p)
{
	const float prog = std::clamp(p.num("p", 0.f) / 100.f, 0.f, 1.f);
	Canvas im(480, 400);
	// Moon
	draw_circle(im, 330.f, 120.f, 54.f, {227, 235, 236, 255}, 0.72f);
	draw_circle(im, 330.f, 120.f, 54.f, {133, 147, 163, 255}, 1.f, 1.8f);
	// 7 pines filling in from left to right as build progress advances
	const float trees[7][3] = {
		{50.f, 150.f, 70.f}, {115.f, 210.f, 88.f}, {185.f, 175.f, 76.f},
		{250.f, 240.f, 100.f}, {320.f, 190.f, 80.f}, {385.f, 220.f, 90.f}, {445.f, 150.f, 66.f},
	};
	const Rml::Colourb fills[3] = {{156, 192, 180, 255}, {127, 169, 166, 255}, {143, 179, 173, 255}};
	const Rml::Colourb ink(70, 88, 110, 255); // #46586e
	Rng rng(21);
	for (int k = 0; k < 7; k++)
	{
		const Rml::Colourb fcol = fills[rng.pick_idx(3)];
		const float t0 = float(k) / 7.f, t1 = float(k + 1) / 7.f;
		auto poly = pine_poly(trees[k][0], 380.f, trees[k][1], trees[k][2], 6);
		if (prog >= t1 || prog >= 0.999f)
		{
			fill_poly(im, poly, fcol, 0.75f, 382);
			stroke_poly(im, poly, true, 1.7f, ink, 0.95f, 0.f, 0.f, 1.f, 382);
		}
		else if (prog > t0)
		{
			const float local = (prog - t0) / (t1 - t0);
			// faint dotted guide for the remaining part + crisp ink drawing in
			stroke_poly(im, poly, true, 1.4f, ink, 0.25f, 3.f, 7.f, 1.f, 382);
			stroke_poly(im, poly, true, 1.8f, ink, 0.95f, 0.f, 0.f, local, 382);
		}
		else
		{
			stroke_poly(im, poly, true, 1.5f, ink, 0.35f, 3.f, 7.f, 1.f, 382);
		}
	}
	// Ground horizon line
	stroke_poly(im, {{0.f, 383.f}, {480.f, 383.f}}, false, 1.8f, ink, 0.95f);
	return im;
}

bool game_picture(const Rml::String& name, const Params& p, Image& im)
{
	if (name == "pb_frame")
		im = pb_frame(p);
	else if (name == "pb_brush")
		im = pb_brush(p);
	else if (name == "pb_ring")
		im = pb_ring(p);
	else if (name == "pb_forest")
		im = pb_forest(p);
	else
		return false;
	return true;
}
