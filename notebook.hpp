// notebook.hpp - "engineer's notebook" look: procedural desk + paper textures and a small pencil toolkit.
// Every stroke is a few wobbly line segments with pressure changes, a second offset pass and tiny paper-coloured gaps
// (graphite grain). All of it is deterministic: the same seed always gives the same hand-drawn line, so a page can be
// drawn once into a layer and reused. Built only from the basic draw calls, plus the notebook extras of the SFML backend.
// Like the rest of the project: no std::vector, no <algorithm>, no enum.
#pragma once
#include "gfx.hpp"

#ifdef USE_RAYLIB                                  // raylib build: the extras are stubbed, the notebook falls back to flat colours
inline void SetNoteFont(int) {}
inline void DrawTextRot(const char* s, float x, float y, int size, float, Color c) { DrawText(s, (int)x, (int)y, size, c); }
inline int GenTexture(int, int, Color (*)(int, int)) { return -1; }
inline void DrawGenTexture(int, float, float, Color) {}
inline int MakeLayer() { return -1; }
inline void BeginLayer(int) {}
inline void EndLayer() {}
inline void DrawLayer(int, float, float, float) {}
inline float CharAdvance(int c, int, int size) { char b[2] = {(char)c, 0}; return (float)MeasureText(b, size) + 1.0f; }
#endif

namespace nb {

// ------------------------------------------------------------------ small maths
inline float cl(float v, float a, float b) { return v < a ? a : (v > b ? b : v); }
inline float sstep(float a, float b, float x) { float t = cl((x - a) / (b - a), 0, 1); return t * t * (3 - 2 * t); }
inline float lerpf(float a, float b, float t) { return a + (b - a) * t; }
inline unsigned hu(int x, int y, int s) { unsigned h = (unsigned)x * 374761393u + (unsigned)y * 668265263u + (unsigned)s * 2246822519u + 1013904223u; h = (h ^ (h >> 13)) * 1274126177u; return h ^ (h >> 16); }
inline float h01(int x, int y = 0, int s = 0) { return (float)(hu(x, y, s) & 0xFFFFFF) / 16777215.0f; }
inline float vnoise(float x, float y, int s) {      // smooth value noise, 0..1
    int xi = (int)std::floor(x), yi = (int)std::floor(y); float fx = x - xi, fy = y - yi; fx = fx * fx * (3 - 2 * fx); fy = fy * fy * (3 - 2 * fy);
    float a = h01(xi, yi, s), b = h01(xi + 1, yi, s), c = h01(xi, yi + 1, s), d = h01(xi + 1, yi + 1, s);
    return lerpf(lerpf(a, b, fx), lerpf(c, d, fx), fy);
}
inline float fbm(float x, float y, int s, int oct) { float v = 0, a = 0.5f, n = 0; for (int i = 0; i < oct; ++i) { v += a * vnoise(x, y, s + i * 17); n += a; x *= 2.03f; y *= 2.03f; a *= 0.5f; } return v / n; }
inline float wob(float t, int seed) { return vnoise(t, seed * 0.37f + 0.5f, seed) * 2.0f - 1.0f; }   // smooth 1D wobble, about -0.6..0.6
inline unsigned char u8c(float v) { return (unsigned char)(v < 0 ? 0 : (v > 255 ? 255 : v)); }

// ------------------------------------------------------------------ scene geometry (1280 x 760 window)
const float RULE0 = 70, PITCH = 28; const int NRULES = 20;       // first blue rule and spacing; text baselines sit on these
const Rectangle PAGE_L = {58, 30, 580, 598}, PAGE_R = {642, 30, 580, 598};
const float GUTTER = 640;

// ------------------------------------------------------------------ procedural textures
inline float sdBox(float x, float y, float cx, float cy, float hw, float hh, float r) {
    float qx = std::fabs(x - cx) - hw + r, qy = std::fabs(y - cy) - hh + r;
    float ox = std::fmax(qx, 0.0f), oy = std::fmax(qy, 0.0f);
    return std::sqrt(ox * ox + oy * oy) + std::fmin(std::fmax(qx, qy), 0.0f) - r;
}
inline void deskPx(float x, float y, float& r, float& g, float& b) {   // wood planks: grain rings, long fibres, knots, seams
    const float PH = 190; int p = (int)std::floor(y / PH); float py = y - p * PH;
    float tint = h01(p, 3, 5);
    float br = lerpf(88, 124, tint), bg = lerpf(55, 84, tint), bb = lerpf(31, 51, tint);
    float kx = 330 + p * 410, ky = p * PH + 95, kd = std::sqrt(((x - kx) / 1.7f) * ((x - kx) / 1.7f) + (y - ky) * (y - ky));
    float warp = 24.0f * std::exp(-(kd / 44.0f) * (kd / 44.0f)) + 10.0f * std::exp(-(kd / 120.0f) * (kd / 120.0f));
    float q = fbm(x * 0.0035f + p * 7.3f, (py + warp) * 0.03f + p * 3.1f, 11, 3);
    float ring = 0.5f + 0.5f * std::sin((py + warp) * 0.21f + q * 26.0f);
    float fibre = vnoise(x * 0.010f + p * 31, py * 0.55f + p * 17, 13);
    float tone = 0.78f + 0.22f * ring * (0.55f + 0.45f * fibre) + 0.12f * (fibre - 0.5f) + 0.05f * (h01((int)x, (int)y, 3) - 0.5f);
    tone *= 1.0f - 0.35f * std::exp(-(kd / 13.0f) * (kd / 13.0f));                                     // dark knot core
    float seam = 1.0f; if (py < 2.2f) seam = 0.32f; else if (py < 3.4f) seam = 1.18f;                  // dark gap, then a lit bevel
    float jx = std::fabs(std::fmod(x + p * 233.0f, 760.0f)); if (jx < 2.0f) seam = std::fmin(seam, 0.45f);   // butt joints between boards
    r = br * tone * seam; g = bg * tone * seam; b = bb * tone * seam;
}
inline Color scenePx(int xi, int yi) {              // desk + black marbled cover + two yellowed pages with blue rules, margins, a coffee ring
    float x = xi + 0.5f, y = yi + 0.5f, r, g, b;
    float dc = sdBox(x, y, 640, 329, 600, 313, 16);   // cover: x 40..1240, y 16..642
    if (dc > 0) {
        deskPx(x, y, r, g, b);
        float ds = sdBox(x - 10, y - 15, 640, 329, 600, 313, 16), sh = 0.66f * (1.0f - sstep(-6, 32, ds)); r *= 1 - sh; g *= 1 - sh; b *= 1 - sh;
    } else {
        float m = fbm(x * 0.05f, y * 0.05f, 21, 4), w = sstep(0.57f, 0.70f, m), sp = (h01(xi / 2, yi / 2, 8) > 0.93f && m > 0.42f) ? 1.0f : 0.0f;
        float cv = 22 + 205 * std::fmax(w * 0.85f, sp * 0.7f); r = cv; g = cv; b = cv + 2;
        if (dc > -2.5f) { float e = (dc + 2.5f) / 2.5f; r += 24 * e; g += 24 * e; b += 24 * e; }          // worn edge highlight
        bool inL = x >= 56 && x < GUTTER && y >= 28 && y < 628, inR = x >= GUTTER && x < 1224 && y >= 28 && y < 628;
        if (inL || inR) {
            float px0 = inL ? 56.0f : 1224.0f, side = inL ? (x - 56.0f) : (1224.0f - x);                     // side = distance from the outer edge of this page block
            float big = fbm(x * 0.010f, y * 0.010f, 31, 3), fib = vnoise(x * 0.9f, y * 0.06f, 5), fib2 = vnoise(x * 0.05f, y * 0.8f, 6), gr = h01(xi, yi, 9);
            float edge = 1.0f - sstep(0, 70, std::fmin(std::fmin(side, y - 28.0f), 628.0f - y));              // yellowing towards the outer edges
            r = 236 + 12 * (big - 0.5f); g = 223 + 12 * (big - 0.5f); b = 176 + 14 * (big - 0.5f);
            r = lerpf(r, 222, edge * 0.8f); g = lerpf(g, 197, edge * 0.8f); b = lerpf(b, 138, edge * 0.8f);
            float fi = (fib - 0.5f) * 8 + (fib2 - 0.5f) * 5 + (gr - 0.5f) * 6; r += fi; g += fi; b += fi * 1.2f;
            float dg = std::fabs(x - GUTTER), gut = std::exp(-(dg / 24.0f) * (dg / 24.0f)), curve = 0.05f * std::exp(-((dg - 80.0f) / 50.0f) * ((dg - 80.0f) / 50.0f));
            float k = 1.0f - 0.46f * gut + curve; r *= k; g *= k; b *= k;                                    // gutter shadow + the page lifting away from the spine
            // blue rules (slightly uneven, fading at the page edges)
            if (y > RULE0 - 2 && y < RULE0 + PITCH * (NRULES - 1) + 2) {
                float ry = std::fmod(y - RULE0 + PITCH * 40, PITCH); float d = std::fmin(ry, PITCH - ry);
                float la = cl(1.25f - d, 0, 1) * (0.62f + 0.3f * vnoise(x * 0.03f, y * 0.1f, 4)) * sstep(4, 18, side) * sstep(0, 14, std::fmin(x - 56.0f, 1224.0f - x) + 6);
                r = lerpf(r, 92, la * 0.72f); g = lerpf(g, 128, la * 0.72f); b = lerpf(b, 198, la * 0.72f);
            }
            // pink double margin line
            float mx = inL ? 104.0f : 692.0f; float dm = std::fmin(std::fabs(x - mx), std::fabs(x - mx - 3.5f)); float ma = cl(1.1f - dm, 0, 1) * 0.5f;
            r = lerpf(r, 214, ma); g = lerpf(g, 104, ma); b = lerpf(b, 112, ma);
            // stacked page edges on the outer side and at the bottom
            if (side < 7.0f) { float band = (std::fmod(side * 1.15f, 2.0f) < 1.0f) ? 0.90f : 1.0f; float k2 = lerpf(0.82f, band, sstep(0, 6.5f, side)); r *= k2; g *= k2; b *= k2; }
            if (y > 620.0f) { float band = (std::fmod((y - 620.0f) * 1.15f, 2.0f) < 1.0f) ? 0.9f : 1.0f; float k2 = lerpf(1.0f, band * 0.86f, sstep(620, 622, y)); r *= k2; g *= k2; b *= k2; }
            (void)px0;
            // coffee ring (right page, bottom corner)
            float cr = std::sqrt((x - 1190) * (x - 1190) + (y - 592) * (y - 592)), wv = 0.7f + 0.6f * vnoise(std::atan2(y - 592, x - 1190) * 4.0f, 1.0f, 12);
            float ring = std::exp(-((cr - 38) / 2.2f) * ((cr - 38) / 2.2f)) * wv * 0.24f + (cr < 38 ? 0.045f : 0.0f);
            r = lerpf(r, 150, ring); g = lerpf(g, 98, ring); b = lerpf(b, 46, ring);
        } else { r *= 0.9f; g *= 0.9f; b *= 0.9f; }
    }
    float lx = (x - 470) / 900.0f, ly = (y - 210) / 700.0f, Lt = cl(1.13f - 0.52f * (lx * lx + ly * ly), 0.5f, 1.15f);   // desk-lamp falloff over everything
    return Color{u8c(r * Lt), u8c(g * Lt), u8c(b * Lt), 255};
}

// ------------------------------------------------------------------ pencil strokes
const Color GRAPH = {48, 50, 57, 255}, PAPER = {236, 224, 180, 255};
const Color CP_GREEN = {64, 158, 88, 255}, CP_BLUE = {64, 110, 196, 255}, CP_YELLOW = {226, 180, 36, 255}, CP_RED = {202, 70, 62, 255};
struct Pts { Vector2 p[160]; int n; Pts() : n(0) {} void add(float x, float y) { if (n < 160) { p[n].x = x; p[n].y = y; ++n; } } };

// one stroke through ready-made points. prog < 1 draws only the first part (used for the "being drawn" animation)
inline void stroke(const Pts& pt, float w, float dark, int seed, Color ink = GRAPH, float prog = 1.0f) {
    if (pt.n < 2 || prog <= 0) return;
    float total = 0; for (int i = 1; i < pt.n; ++i) total += std::hypot(pt.p[i].x - pt.p[i - 1].x, pt.p[i].y - pt.p[i - 1].y);
    float limit = total * cl(prog, 0, 1), acc = 0;
    for (int i = 1; i < pt.n; ++i) {
        Vector2 a = pt.p[i - 1], b = pt.p[i]; float sl = std::hypot(b.x - a.x, b.y - a.y); if (sl < 0.01f) continue;
        if (acc >= limit) break;
        if (acc + sl > limit) { float u = (limit - acc) / sl; b = Vector2{a.x + (b.x - a.x) * u, a.y + (b.y - a.y) * u}; sl *= u; }
        float ux = (b.x - a.x) / sl, uy = (b.y - a.y) / sl, nx = -uy, ny = ux;
        float press = 0.60f + 0.40f * vnoise(acc / 26.0f + seed * 1.7f, 0.5f, seed + 3);            // pencil pressure drifts along the stroke
        float th = w * (0.78f + 0.5f * press), al = dark * press;
        Vector2 a2 = {a.x - ux * th * 0.5f, a.y - uy * th * 0.5f}, b2 = {b.x + ux * th * 0.5f, b.y + uy * th * 0.5f};
        DrawLineEx(a2, b2, th, Color{ink.r, ink.g, ink.b, u8c(255 * al)});
        DrawLineEx({a2.x + nx * 0.75f, a2.y + ny * 0.75f}, {b2.x + nx * 0.75f, b2.y + ny * 0.75f}, th * 0.55f, Color{ink.r, ink.g, ink.b, u8c(255 * al * 0.50f)});   // second, offset pass = softer edge
        int ng = (int)(sl / 4.0f); for (int k = 0; k <= ng; ++k) {                                                                                             // graphite grain: tiny gaps where the paper shows through
            unsigned hh = hu(i * 31 + k, seed, 77); if ((hh & 7) > 3) continue; float off = ((float)((hh >> 4) & 255) / 255.0f - 0.5f) * th * 1.1f, t = ng ? (float)k / ng : 0.0f;
            DrawRectangleRec({a.x + (b.x - a.x) * t + nx * off - 0.6f, a.y + (b.y - a.y) * t + ny * off - 0.6f, 1.25f, 1.25f}, Color{PAPER.r, PAPER.g, PAPER.b, u8c(150 * al)}); }
        acc += sl;
    }
}
inline void wobblePts(Pts& dst, Vector2 a, Vector2 b, float amp, int seed) {      // a -> b with a hand-wobble across the line
    float dx = b.x - a.x, dy = b.y - a.y, len = std::hypot(dx, dy); if (len < 0.5f) { dst.add(a.x, a.y); return; }
    float ux = dx / len, uy = dy / len, nx = -uy, ny = ux; int n = (int)(len / 9.0f); if (n < 2) n = 2;
    for (int i = 0; i <= n; ++i) { float t = (float)i / n, o = wob(t * len / 50.0f + seed * 3.1f, seed) * amp; dst.add(a.x + dx * t + nx * o, a.y + dy * t + ny * o); }
}
inline void line(Vector2 a, Vector2 b, float w = 1.6f, float dark = 0.85f, int seed = 1, Color ink = GRAPH, float prog = 1.0f) {
    float len = std::hypot(b.x - a.x, b.y - a.y); Pts p; wobblePts(p, a, b, std::fmin(1.5f, 0.45f + len * 0.006f), seed); stroke(p, w, dark, seed, ink, prog);
}
inline void curve(Vector2 a, Vector2 c, Vector2 b, float w, float dark, int seed, float prog = 1.0f, Color ink = GRAPH) {     // quadratic bezier a -> b bent towards c
    Pts p; int n = 22; float ph = seed * 2.7f;
    for (int i = 0; i <= n; ++i) { float t = (float)i / n, u = 1 - t, x = u * u * a.x + 2 * u * t * c.x + t * t * b.x, y = u * u * a.y + 2 * u * t * c.y + t * t * b.y; float o = wob(t * 5 + ph, seed) * 1.2f; p.add(x + o, y - o * 0.6f); }
    stroke(p, w, dark, seed, ink, prog);
}
inline void arrowHead(Vector2 tip, float dx, float dy, float sz, float w, float dark, int seed, Color ink = GRAPH) {   // two flicks back from the tip
    float l = std::hypot(dx, dy); if (l < 0.001f) return; dx /= l; dy /= l;
    for (int s = -1; s <= 1; s += 2) { float an = s * (0.45f + 0.12f * (h01(seed, s, 4) - 0.5f)), ca = std::cos(an), sa = std::sin(an), bx = -(dx * ca - dy * sa), by = -(dx * sa + dy * ca);
        float ln = sz * (0.85f + 0.3f * h01(seed, s + 5, 6)); line(tip, {tip.x + bx * ln, tip.y + by * ln}, w, dark, seed + s * 5 + 11, ink); }
}
inline void doubleArrow(Vector2 a, Vector2 b, float w, float dark, int seed) {
    line(a, b, w, dark, seed); float dx = b.x - a.x, dy = b.y - a.y; arrowHead(b, dx, dy, 9, w, dark, seed + 1); arrowHead(a, -dx, -dy, 9, w, dark, seed + 2);
}
inline void rect(Rectangle r, float w = 1.7f, float dark = 0.85f, int seed = 1, float over = 4.5f) {   // sketched box: sides overshoot the corners, corners never quite meet
    float j = 1.6f; Vector2 tl = {r.x + (h01(1, seed, 1) - 0.5f) * j, r.y + (h01(2, seed, 1) - 0.5f) * j}, tr = {r.x + r.width + (h01(3, seed, 1) - 0.5f) * j, r.y + (h01(4, seed, 1) - 0.5f) * j};
    Vector2 br = {r.x + r.width + (h01(5, seed, 1) - 0.5f) * j, r.y + r.height + (h01(6, seed, 1) - 0.5f) * j}, bl = {r.x + (h01(7, seed, 1) - 0.5f) * j, r.y + r.height + (h01(8, seed, 1) - 0.5f) * j};
    Vector2 P[5] = {tl, tr, br, bl, tl};
    for (int s = 0; s < 4; ++s) { Vector2 a = P[s], b = P[s + 1]; float dx = b.x - a.x, dy = b.y - a.y, l = std::hypot(dx, dy); if (l < 1) continue; dx /= l; dy /= l;
        float o1 = over * h01(s, seed, 2), o2 = over * h01(s, seed, 3); line({a.x - dx * o1, a.y - dy * o1}, {b.x + dx * o2, b.y + dy * o2}, w, dark, seed * 7 + s);
        if (h01(s, seed, 9) > 0.55f) line({a.x + dx * l * 0.1f + dy * 0.9f, a.y + dy * l * 0.1f - dx * 0.9f}, {b.x - dx * l * 0.2f + dy * 0.9f, b.y - dy * l * 0.2f - dx * 0.9f}, w * 0.6f, dark * 0.5f, seed * 11 + s); }   // sometimes a side is gone over twice
}
inline void circle(Vector2 c, float rad, float w = 1.5f, float dark = 0.85f, int seed = 1, Color ink = GRAPH, float prog = 1.0f) {   // hand circle: start angle random, ends a little past the start
    Pts p; int n = (int)cl(rad * 1.1f, 14, 70); float a0 = h01(seed, 1, 20) * 6.2832f, span = 6.2832f + 0.30f + 0.2f * h01(seed, 2, 20);
    for (int i = 0; i <= n; ++i) { float t = (float)i / n, an = a0 + span * t, rr = rad * (1.0f + 0.045f * wob(t * 3.0f + seed, seed)) + 0.9f * t; p.add(c.x + std::cos(an) * rr, c.y + std::sin(an) * rr * (1.0f + 0.03f * h01(seed, 3, 20))); }
    stroke(p, w, dark, seed, ink, prog);
}
inline void closedPoly(const Vector2* v, int n, float w, float dark, int seed, Color ink = GRAPH, float over = 3.0f) {   // outline through corner points, each side drawn on its own so the corners overshoot a little
    for (int i = 0; i < n; ++i) { Vector2 a = v[i], b = v[(i + 1) % n]; float dx = b.x - a.x, dy = b.y - a.y, l = std::hypot(dx, dy); if (l < 0.5f) continue; dx /= l; dy /= l;
        float o1 = over * h01(i, seed, 41), o2 = over * h01(i, seed, 42); line({a.x - dx * o1, a.y - dy * o1}, {b.x + dx * o2, b.y + dy * o2}, w, dark, seed * 5 + i, ink); }
}
inline void hexagon(float cx, float cy, float hw, float hh, float w, float dark, int seed) {   // flat-top hexagon, pointed left and right
    float in = hh * 0.9f; Vector2 v[6] = {{cx - hw, cy}, {cx - hw + in, cy - hh}, {cx + hw - in, cy - hh}, {cx + hw, cy}, {cx + hw - in, cy + hh}, {cx - hw + in, cy + hh}}; closedPoly(v, 6, w, dark, seed);
}

// ---- hatching and shading: parallel pencil strokes clipped to a polygon (stars, circles, button wells, bars)
inline void hatchPoly(const Vector2* poly, int n, float angleDeg, float spacing, float w, float dark, int seed, Color ink = GRAPH, float cover = 1.0f, bool zig = false) {
    float an = angleDeg * 3.14159265f / 180.0f, dx = std::cos(an), dy = std::sin(an), px = -dy, py = dx;
    float pmin = 1e9f, pmax = -1e9f; for (int i = 0; i < n; ++i) { float d = poly[i].x * px + poly[i].y * py; if (d < pmin) pmin = d; if (d > pmax) pmax = d; }
    bool haveLast = false; Vector2 last = {0, 0}; int k = 0;
    for (float s = pmin + spacing * 0.5f; s < pmax; s += spacing * (0.82f + 0.36f * h01(k, seed, 51)), ++k) {
        float ts[24]; int nt = 0;
        for (int i = 0; i < n; ++i) { Vector2 a = poly[i], b = poly[(i + 1) % n]; float ca = a.x * px + a.y * py - s, cb = b.x * px + b.y * py - s;
            if ((ca < 0) != (cb < 0) && nt < 24) { float u = ca / (ca - cb); ts[nt++] = (a.x + (b.x - a.x) * u) * dx + (a.y + (b.y - a.y) * u) * dy; } }
        for (int i = 1; i < nt; ++i) for (int j = i; j > 0 && ts[j - 1] > ts[j]; --j) swp(ts[j - 1], ts[j]);
        if (h01(k, seed, 52) > cover) { haveLast = false; continue; }
        for (int i = 0; i + 1 < nt; i += 2) {
            float t0 = ts[i] + 0.8f * h01(k, seed, 53), t1 = ts[i + 1] - 0.8f * h01(k, seed, 54); if (t1 - t0 < 1.5f) continue;
            Vector2 a = {px * s + dx * t0, py * s + dy * t0}, b = {px * s + dx * t1, py * s + dy * t1};
            if (zig) { if (k & 1) swp(a, b); if (haveLast) line(last, a, w, dark * 0.9f, seed * 3 + k + 100, ink); haveLast = true; last = b; }
            Pts pp; wobblePts(pp, a, b, 0.35f, seed * 13 + k); stroke(pp, w, dark * (0.75f + 0.25f * h01(k, seed, 55)), seed * 17 + k, ink);
        }
    }
}
inline void hatchRect(Rectangle r, float angleDeg, float spacing, float w, float dark, int seed, Color ink = GRAPH, float cover = 1.0f) {
    Vector2 v[4] = {{r.x, r.y}, {r.x + r.width, r.y}, {r.x + r.width, r.y + r.height}, {r.x, r.y + r.height}}; hatchPoly(v, 4, angleDeg, spacing, w, dark, seed, ink, cover);
}
inline void discPoly(Vector2* out, int n, Vector2 c, float rad) { for (int i = 0; i < n; ++i) { float an = 6.2832f * i / n; out[i] = {c.x + std::cos(an) * rad, c.y + std::sin(an) * rad}; } }
inline void coloredDot(Vector2 c, float rad, Color pencil, int seed) {      // small circle filled with coloured-pencil scribble
    Vector2 v[18]; discPoly(v, 18, c, rad - 0.6f); hatchPoly(v, 18, -55 + 20 * h01(seed, 1, 60), 1.9f, 1.15f, 0.78f, seed, pencil, 1.0f, true);
    hatchPoly(v, 18, 35, 3.0f, 0.9f, 0.35f, seed + 5, pencil, 0.8f);
    circle(c, rad, 1.5f, 0.85f, seed + 1);
}
inline void starPts(Vector2* v, float cx, float cy, float R) { for (int k = 0; k < 10; ++k) { float an = (-90 + 36 * k) * 3.14159265f / 180.0f, rr = (k & 1) ? R * 0.42f : R; v[k] = {cx + std::cos(an) * rr, cy + std::sin(an) * rr}; } }
inline void star(float cx, float cy, float R, float shade, int seed) {    // pencil star outline; shade 0..1 = how heavily it is hatched
    Vector2 v[10]; starPts(v, cx, cy, R); closedPoly(v, 10, 1.9f, 0.9f, seed, GRAPH, 3.5f);
    if (shade > 0.02f) { Vector2 in[10]; starPts(in, cx, cy, R * 0.93f); hatchPoly(in, 10, 52, lerpf(5.0f, 2.0f, shade), 1.2f, 0.5f + 0.4f * shade, seed + 9, GRAPH, 0.7f + 0.3f * shade, shade > 0.6f); }
}

// ---- handwriting text (the notebook font, jittered letter by letter)
inline float adv(int c, int prev, int size) { float a = CharAdvance(c, prev, size); if (c == ' ') a += size * 0.20f; return a; }   // handwriting needs a wider word gap
inline float penW(const char* s, int size) { SetNoteFont(1); float w = 0; int prev = 0; for (int i = 0; s[i]; ++i) { w += adv((unsigned char)s[i], prev, size); prev = (unsigned char)s[i]; } SetNoteFont(0); return w; }
// baseline = y of the writing line. dark 0..1 (graphite strength), bold adds extra passes, slope drifts the baseline across the line
inline void penText(const char* s, float x, float baseline, int size, float dark, int seed, int bold = 0, float slope = 0.0f, Color ink = GRAPH) {
    SetNoteFont(1); float pen = x; int prev = 0; const float TOP = 0.80f;      // baseline sits about 0.80 * size below the top of the glyph box (Patrick Hand)
    for (int i = 0; s[i]; ++i) {
        unsigned char ch = (unsigned char)s[i]; float ad = adv(ch, prev, size); prev = ch;
        if (ch != ' ') {
            char one[2] = {(char)ch, 0}; int sz = size + (h01(i, seed, 61) > 0.82f ? 1 : (h01(i, seed, 62) > 0.86f ? -1 : 0));
            float dy = 1.25f * wob(i * 0.33f + seed, seed + 1) + (h01(i, seed, 63) - 0.5f) * 0.9f + slope * (pen - x), rot = 3.4f * wob(i * 0.55f + seed * 2.0f, seed + 2) + (h01(i, seed, 64) - 0.5f) * 1.6f;
            float jx = (h01(i, seed, 65) - 0.5f) * 0.7f, al = dark * (0.86f + 0.14f * h01(i, seed, 66)), top = baseline - sz * TOP + dy;
            DrawTextRot(one, pen + jx, top, sz, rot, Color{ink.r, ink.g, ink.b, u8c(255 * al)});
            DrawTextRot(one, pen + jx + 0.5f, top + 0.35f, sz, rot, Color{ink.r, ink.g, ink.b, u8c(255 * al * 0.55f)});         // thicker graphite
            for (int b2 = 0; b2 < bold; ++b2) { float ox = (b2 & 1) ? 0.9f : 0.0f, oy = (b2 & 2) ? 0.8f : 0.0f; DrawTextRot(one, pen + jx + ox + 0.9f, top + oy, sz, rot, Color{ink.r, ink.g, ink.b, u8c(255 * al * 0.8f)}); }
        }
        pen += ad + (h01(i, seed, 67) - 0.5f) * 0.5f;
    }
    SetNoteFont(0);
}
inline void penTextC(const char* s, float cx, float baseline, int size, float dark, int seed, int bold = 0) { penText(s, cx - penW(s, size) / 2, baseline, size, dark, seed, bold); }
inline int wrapLines(const char* s, float width, int size, int* breaks, int maxLines) {   // word-wrap; fills the start index of each line, returns the line count
    int n = 0, lineStart = 0, lastSpace = -1; float w = 0; int prev = 0; int len = (int)std::strlen(s);
    if (maxLines > 0) breaks[n++] = 0;
    for (int i = 0; i <= len; ++i) {
        unsigned char ch = (unsigned char)s[i];
        if (ch == 0) break;
        if (ch == '\n') { if (n < maxLines) breaks[n++] = i + 1; lineStart = i + 1; lastSpace = -1; w = 0; prev = 0; continue; }
        if (ch == ' ') lastSpace = i;
        w += adv(ch, prev, size); prev = ch;
        if (w > width && lastSpace > lineStart) { if (n < maxLines) breaks[n++] = lastSpace + 1; lineStart = lastSpace + 1; i = lastSpace; lastSpace = -1; w = 0; prev = 0; }
    }
    return n;
}
inline float penPara(const char* s, float x, float baseline, float width, int size, float pitch, float dark, int seed, int bold = 0, bool draw = true, int* linesOut = 0) {   // returns the baseline of the next free line
    int br[40]; SetNoteFont(1); int n = wrapLines(s, width, size, br, 40); SetNoteFont(0); int len = (int)std::strlen(s);
    for (int i = 0; i < n; ++i) {
        int a = br[i], b = (i + 1 < n) ? br[i + 1] : len; while (b > a && (s[b - 1] == ' ' || s[b - 1] == '\n')) --b;
        char buf[200]; int m = b - a; if (m > 199) m = 199; for (int k = 0; k < m; ++k) buf[k] = s[a + k]; buf[m] = 0;
        if (draw) penText(buf, x, baseline + i * pitch, size, dark, seed + i * 7, bold, 0.0035f * (h01(i, seed, 70) - 0.5f) * 2.0f);
    }
    if (linesOut) *linesOut = n; return baseline + n * pitch;
}
inline void underline(float x0, float x1, float y, float w, float dark, int seed, bool twice = true) {
    Pts p; int n = (int)((x1 - x0) / 14) + 2; for (int i = 0; i <= n; ++i) { float t = (float)i / n; p.add(x0 + (x1 - x0) * t, y + 1.6f * wob(t * 4 + seed, seed) + 1.2f * t); } stroke(p, w, dark, seed);
    if (twice) { Pts q; for (int i = 0; i <= n; ++i) { float t = (float)i / n; q.add(x0 + 6 + (x1 - x0 - 14) * t, y + 4.2f + 1.6f * wob(t * 4 + seed + 9, seed + 2)); } stroke(q, w * 0.85f, dark * 0.8f, seed + 3); }
}

// ---- wear: smudges and half-erased marks
inline void smudge(float x, float y, float len, float angDeg, float rad, float alpha, int seed) {    // a soft grey smear (side of the hand dragged through the graphite)
    float an = angDeg * 3.14159265f / 180.0f; int n = 9;
    for (int i = 0; i < n; ++i) { float t = (float)i / (n - 1), cx = x + std::cos(an) * len * t + (h01(i, seed, 80) - 0.5f) * rad * 0.6f, cy = y + std::sin(an) * len * t + (h01(i, seed, 81) - 0.5f) * rad * 0.6f, rr = rad * (0.75f + 0.5f * h01(i, seed, 82));
        float a = alpha * (0.5f + 0.5f * std::sin(3.14159f * t) ) * (0.6f + 0.4f * h01(i, seed, 83));
        DrawCircleV({cx, cy}, rr, Color{74, 74, 82, u8c(255 * a * 0.35f)}); DrawCircleV({cx, cy}, rr * 0.62f, Color{74, 74, 82, u8c(255 * a * 0.35f)}); DrawCircleV({cx, cy}, rr * 0.3f, Color{74, 74, 82, u8c(255 * a * 0.35f)}); }
}
inline void eraserRub(Rectangle r, int seed) {                      // faint ghost strokes that were rubbed out, with a pale streak and a grey residue over them
    for (int k = 0; k < 5; ++k) { float y = r.y + r.height * (0.1f + 0.8f * h01(k, seed, 90)); float x0 = r.x + r.width * 0.1f * h01(k, seed, 91), x1 = r.x + r.width * (0.75f + 0.25f * h01(k, seed, 92));
        line({x0, y}, {x1, y + (h01(k, seed, 93) - 0.5f) * 10}, 1.4f, 0.20f, seed * 9 + k); }
    for (int k = 0; k < 3; ++k) { float y0 = r.y + r.height * (0.15f + 0.35f * k), t = 6 + 7 * h01(k, seed, 94); DrawLineEx({r.x - 2, y0 + 10}, {r.x + r.width + 2, y0 - 8}, t, Color{PAPER.r, PAPER.g, PAPER.b, 105}); }
    smudge(r.x + r.width * 0.15f, r.y + r.height * 0.6f, r.width * 0.7f, -6, 6, 0.30f, seed + 4);
}

// ------------------------------------------------------------------ little room icons (each fits a box of about 46 x 34 around its centre)
inline void iconCamera(float cx, float cy, int s) {            // wall camera with a lens and a sketched view cone
    rect({cx - 16, cy - 8, 28, 16}, 1.4f, 0.85f, s, 2.5f); circle({cx + 1, cy}, 5.5f, 1.3f, 0.85f, s + 1); circle({cx + 1, cy}, 2.0f, 1.1f, 0.7f, s + 2);
    line({cx - 4, cy - 8}, {cx - 4, cy - 13}, 1.3f, 0.8f, s + 3); line({cx - 8, cy - 13}, {cx + 2, cy - 13}, 1.3f, 0.8f, s + 4);
    line({cx + 12, cy - 5}, {cx + 22, cy - 11}, 1.0f, 0.5f, s + 5); line({cx + 12, cy + 5}, {cx + 22, cy + 11}, 1.0f, 0.5f, s + 6);
}
inline void iconKey(float cx, float cy, int s) {               // keycard: card, chip, stripe
    rect({cx - 19, cy - 11, 38, 24}, 1.4f, 0.85f, s, 2.5f); rect({cx - 14, cy - 5, 9, 7}, 1.1f, 0.8f, s + 1, 1.5f);
    line({cx - 19, cy + 6}, {cx + 19, cy + 6}, 1.2f, 0.7f, s + 2); line({cx + 2, cy - 6}, {cx + 14, cy - 6}, 1.1f, 0.65f, s + 3); line({cx + 2, cy - 1}, {cx + 10, cy - 1}, 1.1f, 0.65f, s + 4);
}
inline void iconMonitor(float cx, float cy, int s) {           // desk computer
    rect({cx - 18, cy - 14, 36, 22}, 1.4f, 0.85f, s, 2.5f); rect({cx - 14, cy - 10, 28, 14}, 1.0f, 0.5f, s + 1, 1.0f);
    line({cx - 5, cy + 8}, {cx - 7, cy + 14}, 1.3f, 0.8f, s + 2); line({cx + 5, cy + 8}, {cx + 7, cy + 14}, 1.3f, 0.8f, s + 3); line({cx - 11, cy + 14}, {cx + 11, cy + 14}, 1.4f, 0.85f, s + 4);
    line({cx - 8, cy - 4}, {cx + 4, cy - 4}, 1.0f, 0.55f, s + 5); line({cx - 8, cy}, {cx + 9, cy}, 1.0f, 0.55f, s + 6);
}
inline void iconCabinet(float cx, float cy, int s) {           // filing cabinet, three drawers
    rect({cx - 14, cy - 16, 28, 33}, 1.4f, 0.85f, s, 2.5f);
    for (int i = 0; i < 3; ++i) { float y = cy - 16 + 11 * i; if (i) line({cx - 14, y}, {cx + 14, y}, 1.3f, 0.8f, s + i); line({cx - 4, y + 5.5f}, {cx + 4, y + 5.5f}, 1.5f, 0.85f, s + 4 + i); }
}
inline void iconServer(float cx, float cy, int s) {            // server rack: three units with LEDs
    for (int i = 0; i < 3; ++i) { float y = cy - 17 + 12 * i; rect({cx - 18, y, 36, 10}, 1.3f, 0.82f, s + i, 2.0f); DrawCircleV({cx - 12, y + 5}, 1.3f, Color{GRAPH.r, GRAPH.g, GRAPH.b, 200}); line({cx - 4, y + 5}, {cx + 12, y + 5}, 1.1f, 0.6f, s + 5 + i); }
}
inline void iconPanel(float cx, float cy, int s) {             // control panel: sliders and a dial
    rect({cx - 19, cy - 15, 38, 30}, 1.4f, 0.85f, s, 2.5f); for (int i = 0; i < 3; ++i) { float x = cx - 12 + 8 * i; line({x, cy - 10}, {x, cy + 2}, 1.1f, 0.7f, s + 1 + i); rect({x - 2.5f, cy - 6 + 4 * (i & 1) - 1, 5, 4}, 1.0f, 0.8f, s + 5 + i, 1.0f); }
    circle({cx + 12, cy + 6}, 5, 1.2f, 0.8f, s + 9); line({cx + 12, cy + 6}, {cx + 15, cy + 3}, 1.1f, 0.8f, s + 10);
}
inline void iconSafe(float cx, float cy, int s) {              // the vault: safe with a dial and a handle
    rect({cx - 17, cy - 15, 34, 30}, 1.5f, 0.88f, s, 2.5f); rect({cx - 13, cy - 11, 26, 22}, 1.0f, 0.5f, s + 1, 1.0f); circle({cx, cy}, 6.5f, 1.4f, 0.85f, s + 2);
    for (int i = 0; i < 4; ++i) { float an = i * 1.5708f + 0.4f; line({cx + std::cos(an) * 2, cy + std::sin(an) * 2}, {cx + std::cos(an) * 6, cy + std::sin(an) * 6}, 1.0f, 0.7f, s + 3 + i); }
    line({cx - 15, cy + 15}, {cx - 15, cy + 19}, 1.4f, 0.8f, s + 8); line({cx + 15, cy + 15}, {cx + 15, cy + 19}, 1.4f, 0.8f, s + 9);
}
}  // namespace nb
