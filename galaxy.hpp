// galaxy.hpp - Galaxy Map VISUALS (no game logic): procedural galaxies, the spaceship + engine trail, deep-space backdrop with parallax
// stars / nebulae / shooting stars, planets with rings, lock icons and static noise. Everything is drawn through the batched sprite
// renderer in sfml_fx.hpp. The game flow that uses these pieces (cinematics, input, saving) is in galaxy_flow.hpp.
// No std::vector / <algorithm> / enums: fixed arrays and int constants, like the rest of the project.
#pragma once
#include "sfml_fx.hpp"

namespace gx {
using fx::B_ADD; using fx::B_ALPHA;
const float PI = 3.14159265f, TAU = 6.2831853f;
const int MAXG = 12;                                   // most galaxies (acts) the map can show; more acts than this are ignored
const int NSTAR = 440, NDUST = 80, NMOTE = 56;          // particles per galaxy (kept low on purpose: 60 FPS on laptops)
const int ROUTE_N = 48;                                 // points per route curve between two galaxies
const int K_SPIRAL = 0, K_NEBULA = 1, K_RING = 2, K_PINWHEEL = 3, K_GLOBULAR = 4, K_BARRED = 5;     // galaxy shapes
float T = 0;                                            // seconds, set by the caller every frame

inline float lerp(float a, float b, float t) { return a + (b - a) * t; }
inline float sat(float x) { return x < 0 ? 0 : (x > 1 ? 1 : x); }
inline float ease(float t) { t = sat(t); return t * t * (3 - 2 * t); }                      // smoothstep
inline float easeOut(float t) { t = sat(t); return 1 - (1 - t) * (1 - t) * (1 - t); }
inline float easeInOut(float t) { t = sat(t); return t < 0.5f ? 4 * t * t * t : 1 - std::pow(-2 * t + 2, 3.0f) / 2; }
inline float backOut(float t) { t = sat(t); float c1 = 1.70158f, c3 = c1 + 1; return 1 + c3 * std::pow(t - 1, 3.0f) + c1 * std::pow(t - 1, 2.0f); }
inline float hash(int n) { unsigned s = (unsigned)n * 2654435761u + 977u; s ^= s >> 15; s *= 2246822519u; s ^= s >> 13; return (float)(s & 0xFFFF) / 65535.0f; }
inline Color mix(Color a, Color b, float t) { t = sat(t); return Color{(unsigned char)(a.r + (b.r - a.r) * t), (unsigned char)(a.g + (b.g - a.g) * t), (unsigned char)(a.b + (b.b - a.b) * t), (unsigned char)(a.a + (b.a - a.a) * t)}; }
inline Color al(Color c, float a) { a = sat(a); return Color{c.r, c.g, c.b, (unsigned char)(255 * a)}; }                // colour with alpha 0..1
inline Color grey(Color c, float t) { return mix(c, Color{118, 128, 156, 255}, t); }                                   // drain colour towards cold grey (locked things)
inline Color hsv(float h, float s, float v) {
    h = h - std::floor(h); float r = 0, g = 0, b = 0; int i = (int)(h * 6); float f = h * 6 - i, p = v * (1 - s), q = v * (1 - f * s), t = v * (1 - (1 - f) * s);
    switch (i % 6) { case 0: r = v; g = t; b = p; break; case 1: r = q; g = v; b = p; break; case 2: r = p; g = v; b = t; break; case 3: r = p; g = q; b = v; break; case 4: r = t; g = p; b = v; break; default: r = v; g = p; b = q; }
    return Color{(unsigned char)(r * 255), (unsigned char)(g * 255), (unsigned char)(b * 255), 255};
}
struct Rn { unsigned s; explicit Rn(unsigned seed) : s(seed * 2654435761u + 12345u) {} float f() { s = s * 1664525u + 1013904223u; return ((s >> 8) & 0xFFFF) / 65535.0f; } float g() { return (f() + f() + f() - 1.5f) / 1.5f; } };   // f: 0..1, g: roughly -1..1 bell

// ------------------------------------------------------------------ galaxy styles: one per Act. Acts beyond the table get a generated style (new hue, rotating shape)
struct Style { const char* name; const char* topic; const char* blurb; int kind; Color a, b, c; float size, tilt, spin; };
inline Style styleFor(int act) {
    static const Style T4[8] = {
        {"THE BLUEPRINT WING", "Binary Tree", "Binary trees: read traversals, heights, LCA and mirror images to crack the wing.", K_SPIRAL, {80, 215, 255, 255}, {50, 110, 255, 255}, {200, 240, 255, 255}, 1.00f, 0.60f, 0.16f},
        {"THE SORTED WING", "Binary Search Tree", "Binary search trees: search, insert, delete and range-query the sorted vaults.", K_NEBULA, {255, 90, 225, 255}, {140, 60, 255, 255}, {255, 190, 250, 255}, 1.10f, 0.80f, 0.11f},
        {"THE ARCHITECT'S WING", "AVL Tree", "AVL trees: spot the imbalance and repair it with single and double rotations.", K_RING, {255, 150, 55, 255}, {255, 62, 40, 255}, {255, 220, 160, 255}, 1.00f, 0.56f, -0.13f},
        {"THE HEAP FORTRESS", "Max Heap & Heap Sort", "Max heaps: build, repair and extract, then finish the vault with heap sort.", K_PINWHEEL, {255, 214, 80, 255}, {255, 160, 30, 255}, {255, 245, 200, 255}, 0.94f, 0.92f, 0.20f},
        {"", "", "", K_BARRED, {90, 255, 150, 255}, {30, 190, 110, 255}, {210, 255, 225, 255}, 1.04f, 0.66f, 0.14f},
        {"", "", "", K_GLOBULAR, {120, 200, 255, 255}, {190, 120, 255, 255}, {245, 235, 255, 255}, 0.86f, 1.00f, 0.09f},
        {"", "", "", K_SPIRAL, {255, 110, 120, 255}, {200, 40, 90, 255}, {255, 210, 215, 255}, 1.00f, 0.58f, -0.15f},
        {"", "", "", K_PINWHEEL, {120, 255, 235, 255}, {30, 170, 200, 255}, {215, 255, 250, 255}, 0.96f, 0.88f, 0.17f}};
    Style s = T4[(act - 1) % 8 < 0 ? 0 : (act - 1) % 8];
    if (act > 8) { float h = std::fmod(0.07f + (act - 1) * 0.381966f, 1.0f); s.a = hsv(h, 0.55f, 1.0f); s.b = hsv(h + 0.07f, 0.85f, 0.95f); s.c = mix(s.a, Color{255, 255, 255, 255}, 0.7f); s.kind = (act - 1) % 6; }
    return s;
}

// ------------------------------------------------------------------ one galaxy = a few hundred star / dust particles in polar coordinates on a tilted, slowly rotating disc
struct Star { float r, th, sz, br, ph; unsigned char ck; };
struct Galaxy {
    int act = 1; Style st; float x = 0, y = 0, R = 90;        // layout (game coordinates)
    float rot0 = 0, spinAng = 0;                             // orientation of the disc on screen, and how far it has turned
    float hot = 0, lock = 0, burst = 0;                      // hover amount, how locked it looks (0..1, animates when it unlocks), unlock flash
    Star s[NSTAR]; Star d[NDUST]; float orb[3][4];           // stars, dust clouds, three little orbiting planets (radius, phase, speed, size)
};
Galaxy G[MAXG]; int nG = 0;

inline void buildGalaxy(Galaxy& g, int act) {
    g.act = act; g.st = styleFor(act); Rn rn((unsigned)act * 7919u + 13u); g.rot0 = (rn.f() - 0.5f) * 1.2f; g.spinAng = rn.f() * TAU;
    int k = g.st.kind; float clump[7][2]; for (int i = 0; i < 7; ++i) { clump[i][0] = 0.25f + rn.f() * 0.7f; clump[i][1] = rn.f() * TAU; }
    for (int i = 0; i < NSTAR; ++i) {
        Star& s = g.s[i]; float r, th; float u = rn.f();
        if (k == K_SPIRAL || k == K_PINWHEEL) {
            int arms = k == K_SPIRAL ? 2 : 5; float wind = k == K_SPIRAL ? 5.6f : 2.7f, sc = k == K_SPIRAL ? 0.30f : 0.12f;
            if (u < 0.15f) { r = 0.02f + std::pow(rn.f(), 2.0f) * 0.22f; th = rn.f() * TAU; }
            else { r = 0.10f + std::pow(rn.f(), 0.85f) * 0.90f; th = (i % arms) * TAU / arms + r * wind + rn.g() * sc * (0.35f + 0.65f * r); }
        } else if (k == K_NEBULA) {
            if (u < 0.20f) { r = rn.f() * 0.40f; th = 0.35f + (rn.f() < 0.5f ? 0.0f : PI) + rn.g() * 0.10f; }                                  // central bar
            else if (u < 0.60f) { int c = i % 7; r = clump[c][0] + rn.g() * 0.10f; th = clump[c][1] + rn.g() * 0.30f; }                                // star-forming clumps
            else { r = 0.12f + std::pow(rn.f(), 0.9f) * 0.88f; th = (i % 2) * PI + r * 3.6f + rn.g() * 0.55f; }                                      // fat arms
        } else if (k == K_RING) {
            if (u < 0.52f) { r = 0.60f + rn.g() * 0.075f; th = rn.f() * TAU; }
            else if (u < 0.74f) { r = std::pow(rn.f(), 2.0f) * 0.22f; th = rn.f() * TAU; }
            else if (u < 0.90f) { r = rn.f() * 0.62f; th = (i % 4) * PI / 2 + rn.g() * 0.06f; }
            else { r = 0.78f + rn.f() * 0.22f; th = rn.f() * TAU; }
        } else if (k == K_GLOBULAR) {
            r = std::pow(rn.f(), 0.85f) * 0.95f; th = rn.f() * TAU;
        } else {                                                                                                                                  // barred spiral
            if (u < 0.30f) { r = rn.f() * 0.46f; th = 0.5f + (rn.f() < 0.5f ? 0.0f : PI) + rn.g() * 0.07f; }
            else { r = 0.44f + std::pow(rn.f(), 0.9f) * 0.56f; th = 0.5f + (i % 2) * PI + (r - 0.44f) * 4.4f + rn.g() * 0.22f; }
        }
        s.r = r; s.th = th; s.sz = 1.0f + rn.f() * rn.f() * 2.6f; s.br = 0.35f + rn.f() * 0.65f; s.ph = rn.f() * 6.28f;
        s.ck = r < 0.24f ? 2 : (rn.f() < 0.22f ? 0 : 1); if (rn.f() < 0.10f) s.ck = 0;
    }
    for (int i = 0; i < NDUST; ++i) { Star& d = g.d[i]; const Star& src = g.s[(i * 5 + 2) % NSTAR]; d.r = src.r * (0.9f + rn.f() * 0.2f); d.th = src.th + rn.g() * 0.25f; d.sz = 12 + rn.f() * 30; d.br = 0.06f + rn.f() * 0.10f; d.ph = rn.f() * 6.28f; d.ck = (unsigned char)(rn.f() < 0.5f ? 1 : 2); }
    for (int i = 0; i < 3; ++i) { g.orb[i][0] = 0.34f + 0.24f * i + rn.f() * 0.08f; g.orb[i][1] = rn.f() * TAU; g.orb[i][2] = (0.22f + 0.16f * rn.f()) * (rn.f() < 0.5f ? -1.0f : 1.0f); g.orb[i][3] = 2.0f + rn.f() * 1.8f; }
}
inline Color pal(const Galaxy& g, int ck) { Color c = ck == 2 ? g.st.a : (ck == 1 ? g.st.b : g.st.c); return grey(c, g.lock * 0.88f); }

// draw one galaxy (additive light). alpha: overall visibility 0..1. sizeK: sprite growth with camera zoom (stars grow slower than the geometry, so zooming in "flies through" them)
inline void drawGalaxy(const Galaxy& g, float alpha, float spriteK = -1) {
    fx::State& fs = fx::S(); if (spriteK < 0) spriteK = std::pow(fs.zoom < 1 ? 1.0f : fs.zoom, 0.45f);
    float hot = g.hot, R = g.R * (1 + 0.09f * hot), lockDim = 1 - 0.50f * g.lock, boost = (1 + 0.55f * hot) * lockDim * alpha, tilt = g.st.tilt, cr = std::cos(g.rot0), sr = std::sin(g.rot0);
    float pulse = 0.86f + 0.14f * std::sin(T * 1.3f + g.act * 1.7f) + 0.5f * g.burst;
    fx::setBlend(B_ADD);
    // outer halo + disc glow: the soft light that makes the galaxy "pulse"
    fx::quad(fx::T_GLOW, g.x, g.y, R * 3.0f, R * 3.0f, 0, al(pal(g, 1), 0.13f * boost * pulse), B_ADD);
    fx::quad(fx::T_GLOW, g.x, g.y, R * 2.15f, R * 2.15f * tilt, g.rot0, al(pal(g, 1), 0.20f * boost * pulse), B_ADD);
    // dust clouds
    for (int i = 0; i < NDUST; ++i) { const Star& d = g.d[i]; float ang = d.th + g.spinAng / (0.35f + d.r * 0.9f), lx = d.r * std::cos(ang), ly = d.r * std::sin(ang) * tilt;
        float wx = g.x + R * (lx * cr - ly * sr), wy = g.y + R * (lx * sr + ly * cr), sz = d.sz * (R / 95.0f) * (0.9f + 0.1f * std::sin(T * 0.4f + d.ph));
        fx::quad(fx::T_CLOUD, wx, wy, sz * 2.0f, sz * 2.0f, d.ph + g.spinAng * 0.2f, al(pal(g, d.ck), d.br * boost * 1.3f), B_ADD); }
    // stars
    for (int i = 0; i < NSTAR - NMOTE; ++i) { const Star& s = g.s[i]; float ang = s.th + g.spinAng / (0.35f + s.r * 0.9f), lx = s.r * std::cos(ang), ly = s.r * std::sin(ang) * tilt;
        float wx = g.x + R * (lx * cr - ly * sr), wy = g.y + R * (lx * sr + ly * cr), tw = 0.72f + 0.28f * std::sin(T * (1.2f + s.ph * 0.3f) + s.ph * 6);
        float px = s.sz * (R / 95.0f) * spriteK * 3.2f; Color c = mix(pal(g, s.ck), Color{255, 255, 255, 255}, 0.35f * s.br * (1 - g.lock));
        fx::quadPx(fx::T_DOT, wx, wy, px, px, 0, al(c, s.br * tw * boost), B_ADD); }
    // drifting particle dust: motes slowly flow outward along the disc and fade at the rim
    for (int i = NSTAR - NMOTE; i < NSTAR; ++i) { const Star& s = g.s[i]; float rr = std::fmod(s.r * 0.6f + T * (0.012f + 0.01f * s.br), 1.0f), fa = ease(rr / 0.15f) * ease((1 - rr) / 0.25f);
        float ang = s.th + g.spinAng / (0.35f + rr * 0.9f) + rr * 2.0f, lx = rr * std::cos(ang), ly = rr * std::sin(ang) * tilt, wx = g.x + R * (lx * cr - ly * sr), wy = g.y + R * (lx * sr + ly * cr);
        float px = (1.2f + s.sz * 0.7f) * spriteK * 2.4f; fx::quadPx(fx::T_DOT, wx, wy, px, px, 0, al(pal(g, 0), 0.55f * fa * boost), B_ADD); }
    // little planets on tilted orbits (faint orbit line + a glowing dot)
    for (int o = 0; o < 3; ++o) { float orR = g.orb[o][0] * R, a = g.orb[o][1] + T * g.orb[o][2] * (1 + 1.6f * hot);
        fx::ellipse(g.x, g.y, orR * cr * 0 + orR, orR * tilt, g.rot0, 0, TAU, 40, 1.0f, al(pal(g, 0), 0.10f * boost), al(pal(g, 0), 0.10f * boost), B_ADD);
        float ex = orR * std::cos(a), ey = orR * tilt * std::sin(a), wx = g.x + ex * cr - ey * sr, wy = g.y + ex * sr + ey * cr, pz = g.orb[o][3] * (R / 95.0f) * spriteK;
        fx::quadPx(fx::T_GLOW, wx, wy, pz * 4.2f, pz * 4.2f, 0, al(pal(g, 0), 0.55f * boost), B_ADD); fx::quadPx(fx::T_DOT, wx, wy, pz * 2.0f, pz * 2.0f, 0, al(Color{255, 255, 255, 255}, 0.95f * lockDim * alpha), B_ADD); }
    // bright core with a slowly turning flare
    fx::quad(fx::T_GLOW, g.x, g.y, R * 0.95f, R * 0.95f, 0, al(pal(g, 2), 0.55f * boost * pulse), B_ADD);
    fx::quad(fx::T_GLOW, g.x, g.y, R * 0.40f, R * 0.40f, 0, al(mix(pal(g, 0), Color{255, 255, 255, 255}, 0.6f), 0.80f * boost * pulse), B_ADD);
    fx::quad(fx::T_STAR4, g.x, g.y, R * 0.62f, R * 0.62f, T * 0.15f * (g.act % 2 ? 1.0f : -1.0f), al(pal(g, 0), 0.55f * boost), B_ADD);
}

// ------------------------------------------------------------------ routes between galaxies (S-shaped curves) and flight paths along them
struct Route { float x[ROUTE_N], y[ROUTE_N], s[ROUTE_N]; float len; };
Route RT[MAXG];
inline void buildRoute(Route& r, const Galaxy& a, const Galaxy& b) {
    float dx = b.x - a.x; float px[4] = {a.x, a.x + dx * 0.48f, b.x - dx * 0.48f, b.x}, py[4] = {a.y, a.y, b.y, b.y}; r.len = 0;
    for (int i = 0; i < ROUTE_N; ++i) { float t = (float)i / (ROUTE_N - 1), u = 1 - t; r.x[i] = u * u * u * px[0] + 3 * u * u * t * px[1] + 3 * u * t * t * px[2] + t * t * t * px[3]; r.y[i] = u * u * u * py[0] + 3 * u * u * t * py[1] + 3 * u * t * t * py[2] + t * t * t * py[3];
        if (i) { float ex = r.x[i] - r.x[i - 1], ey = r.y[i] - r.y[i - 1]; r.len += std::sqrt(ex * ex + ey * ey); } r.s[i] = r.len; }
}
inline void routeAt(const Route& r, float d, float& x, float& y, float& ang) {         // point at distance d along the route (clamped), and its direction
    if (d <= 0) d = 0; if (d >= r.len) d = r.len; int i = 1; while (i < ROUTE_N - 1 && r.s[i] < d) ++i;
    float s0 = r.s[i - 1], s1 = r.s[i], f = s1 > s0 ? (d - s0) / (s1 - s0) : 0; x = r.x[i - 1] + (r.x[i] - r.x[i - 1]) * f; y = r.y[i - 1] + (r.y[i] - r.y[i - 1]) * f; ang = std::atan2(r.y[i] - r.y[i - 1], r.x[i] - r.x[i - 1]);
}
const int GX_PATH_MAX = MAXG * (ROUTE_N + 30);
struct Path { float x[GX_PATH_MAX], y[GX_PATH_MAX], s[GX_PATH_MAX]; int n; float len; float leave[MAXG], arrive[MAXG]; };   // flight path; leave/arrive = distance at which the ship leaves / reaches galaxy i
inline float portR(int g) { return G[g].R * 1.30f; }
inline void portPos(int g, int side, float& x, float& y, float& ang) {        // side 0 = incoming (left) port, 1 = outgoing (right) port
    float a;
    if (side == 1 && g < nG - 1) routeAt(RT[g], portR(g), x, y, a);
    else if (side == 0 && g > 0) routeAt(RT[g - 1], RT[g - 1].len - portR(g), x, y, a);
    else { x = G[g].x + (side ? 1 : -1) * portR(g); y = G[g].y; }
    ang = std::atan2(y - G[g].y, x - G[g].x);
}
inline int parkSide(int g) { return g < nG - 1 ? 1 : 0; }                    // where the ship idles: on the outgoing side (the last galaxy has none: incoming side)
inline void parkPos(int g, float& x, float& y) { float a; portPos(g, parkSide(g), x, y, a); }
inline void pAdd(Path& p, float x, float y) { if (p.n >= GX_PATH_MAX) return; if (p.n) { float ex = x - p.x[p.n - 1], ey = y - p.y[p.n - 1]; p.len += std::sqrt(ex * ex + ey * ey); } p.x[p.n] = x; p.y[p.n] = y; p.s[p.n] = p.len; ++p.n; }
inline void pArc(Path& p, int g, int s0, int s1) {                          // half-way round the underside of galaxy g, from one port to the other
    float x0, y0, a0, x1, y1, a1; portPos(g, s0, x0, y0, a0); portPos(g, s1, x1, y1, a1);
    float r = std::sqrt((x0 - G[g].x) * (x0 - G[g].x) + (y0 - G[g].y) * (y0 - G[g].y)); float d = a1 - a0; while (d > PI) d -= TAU; while (d < -PI) d += TAU;
    float mid = a0 + d * 0.5f; float cm = std::sin(mid); if (cm < 0 && std::fabs(d) < 1.6f * PI) d = d > 0 ? d - TAU : d + TAU;     // go via the bottom (sin > 0 in screen coords)
    int N = 18; for (int i = 1; i <= N; ++i) { float a = a0 + d * i / N; pAdd(p, G[g].x + std::cos(a) * r, G[g].y + std::sin(a) * r); }
}
inline void pRoute(Path& p, int ri, float d0, float d1) {                   // follow route ri from distance d0 to d1 (either direction)
    const Route& r = RT[ri]; float x, y, a; routeAt(r, d0, x, y, a); pAdd(p, x, y);
    if (d1 >= d0) { for (int i = 0; i < ROUTE_N; ++i) if (r.s[i] > d0 + 1 && r.s[i] < d1 - 1) pAdd(p, r.x[i], r.y[i]); }
    else { for (int i = ROUTE_N - 1; i >= 0; --i) if (r.s[i] < d0 - 1 && r.s[i] > d1 + 1) pAdd(p, r.x[i], r.y[i]); }
    routeAt(r, d1, x, y, a); pAdd(p, x, y);
}
inline void buildPath(Path& p, int from, int to) {
    p.n = 0; p.len = 0; for (int i = 0; i < MAXG; ++i) p.leave[i] = p.arrive[i] = 0;
    if (from < 0 || to < 0 || from >= nG || to >= nG) return;
    int side = parkSide(from); float x, y, a; portPos(from, side, x, y, a); pAdd(p, x, y); if (from == to) return;
    int cur = from, dir = to > from ? 1 : -1;
    while (cur != to) {
        int ex = dir > 0 ? 1 : 0; if (side != ex) pArc(p, cur, side, ex);
        p.leave[cur] = p.len; int ri = dir > 0 ? cur : cur - 1; const Route& r = RT[ri]; int nx = cur + dir;
        if (dir > 0) pRoute(p, ri, portR(cur), r.len - portR(nx)); else pRoute(p, ri, r.len - portR(cur), portR(nx));
        cur = nx; side = dir > 0 ? 0 : 1; p.arrive[cur] = p.len;
    }
    if (side != parkSide(to)) pArc(p, to, side, parkSide(to));
}
inline void pathAt(const Path& p, float d, float& x, float& y, float& ang) {
    if (p.n < 2) { x = p.n ? p.x[0] : 0; y = p.n ? p.y[0] : 0; ang = 0; return; }
    if (d < 0) d = 0; if (d > p.len) d = p.len; int i = 1; while (i < p.n - 1 && p.s[i] < d) ++i;
    float s0 = p.s[i - 1], s1 = p.s[i], f = s1 > s0 ? (d - s0) / (s1 - s0) : 0; x = p.x[i - 1] + (p.x[i] - p.x[i - 1]) * f; y = p.y[i - 1] + (p.y[i] - p.y[i - 1]) * f;
    int j0 = i - 3 < 0 ? 0 : i - 3, j1 = i + 2 >= p.n ? p.n - 1 : i + 2; ang = std::atan2(p.y[j1] - p.y[j0], p.x[j1] - p.x[j0]);
}

// ------------------------------------------------------------------ the spaceship, its engine glow and its thruster trail
struct Spark { float x, y, vx, vy, life, max, sz; Color c; };
const int NSPARK = 260; Spark SP[NSPARK]; int spHead = 0;
inline void emit(float x, float y, float vx, float vy, float life, float sz, Color c) { Spark& s = SP[spHead]; spHead = (spHead + 1) % NSPARK; s.x = x; s.y = y; s.vx = vx; s.vy = vy; s.life = s.max = life; s.sz = sz; s.c = c; }
inline void updateSparks(float dt) { for (int i = 0; i < NSPARK; ++i) { Spark& s = SP[i]; if (s.life <= 0) continue; s.life -= dt; s.x += s.vx * dt; s.y += s.vy * dt; s.vx *= 1 - 1.2f * dt; s.vy *= 1 - 1.2f * dt; } }
inline void clearSparks() { for (int i = 0; i < NSPARK; ++i) SP[i].life = 0; }
inline void drawSparks() {                                                              // world coordinates, additive
    fx::setBlend(B_ADD);
    for (int i = 0; i < NSPARK; ++i) { const Spark& s = SP[i]; if (s.life <= 0) continue; float k = s.life / s.max; fx::quadPx(fx::T_GLOW, s.x, s.y, s.sz * (0.5f + k) * 2.6f, s.sz * (0.5f + k) * 2.6f, 0, al(s.c, k * k * 0.85f), B_ADD); }
}
// the ship is drawn in SCREEN coordinates (x, y already through the camera) so its size does not grow with the camera zoom. len = length in px, ang = heading
inline void drawShip(float X, float Y, float ang, float len, float thrust, float flick, float fade) {
    float cs = std::cos(ang), sn = std::sin(ang), h = len * 0.5f;
    auto P = [&](float lx, float ly, float& ox, float& oy) { ox = X + (lx * cs - ly * sn) * h; oy = Y + (lx * sn + ly * cs) * h; };
    auto TRI = [&](float ax, float ay, float bx, float by, float cx, float cy, Color ca, Color cb, Color cc) { float x0, y0, x1, y1, x2, y2; P(ax, ay, x0, y0); P(bx, by, x1, y1); P(cx, cy, x2, y2);
        ca.a = (unsigned char)(ca.a * fade); cb.a = (unsigned char)(cb.a * fade); cc.a = (unsigned char)(cc.a * fade); fx::triScr(x0, y0, x1, y1, x2, y2, ca, cb, cc, B_ALPHA); };
    // engine flames first (behind the hull)
    float fl = (0.45f + 1.25f * thrust) * flick; Color hot = Color{255, 190, 90, 255}, core = Color{170, 235, 255, 255};
    fx::setBlend(B_ADD);
    for (int e = -1; e <= 1; e += 2) { float nx, ny; P(-0.84f, 0.085f * e, nx, ny);
        fx::quadScr(fx::T_GLOW, nx, ny, len * 0.34f * (0.5f + thrust), len * 0.34f * (0.5f + thrust), 0, al(hot, 0.45f * fade * flick), B_ADD);
        fx::quadScr(fx::T_FLAME, nx, ny, len * 0.5f * fl, len * 0.20f, ang + PI, al(hot, 0.95f * fade), B_ADD, len * 0.5f * fl);
        fx::quadScr(fx::T_FLAME, nx, ny, len * 0.30f * fl, len * 0.10f, ang + PI, al(core, 0.95f * fade), B_ADD, len * 0.30f * fl); }
    fx::setBlend(B_ALPHA);
    Color top = {214, 228, 248, 255}, bot = {128, 150, 190, 255}, mid = {238, 245, 255, 255}, wing = {96, 116, 160, 255}, wingT = {70, 200, 240, 255}, dark = {52, 62, 90, 255};
    TRI(0.12f, -0.20f, -0.72f, -1.00f, -0.62f, -0.27f, wing, wingT, wing); TRI(0.12f, 0.20f, -0.72f, 1.00f, -0.62f, 0.27f, bot, wingT, wing);          // wings
    TRI(0.30f, -0.19f, -0.42f, -0.55f, -0.50f, -0.26f, top, wing, wing); TRI(0.30f, 0.19f, -0.42f, 0.55f, -0.50f, 0.26f, bot, wing, wing);
    const float px[7] = {1.0f, 0.35f, -0.55f, -0.82f, -0.82f, -0.55f, 0.35f}, py[7] = {0, -0.20f, -0.27f, -0.13f, 0.13f, 0.27f, 0.20f};          // hull: a fan around the centre
    for (int i = 0; i < 7; ++i) { int j = (i + 1) % 7; Color ca = py[i] <= 0 ? top : bot, cb = py[j] <= 0 ? top : bot; if (i == 0) ca = mid; if (j == 0) cb = mid; TRI(0.0f, 0.0f, px[i], py[i], px[j], py[j], mid, ca, cb); }
    TRI(-0.82f, -0.17f, -0.95f, -0.12f, -0.82f, -0.03f, dark, dark, dark); TRI(-0.82f, 0.17f, -0.95f, 0.12f, -0.82f, 0.03f, dark, dark, dark);       // engine nozzles
    fx::setBlend(B_ADD); float cx2, cy2; P(0.34f, 0, cx2, cy2); fx::quadScr(fx::T_GLOW, cx2, cy2, len * 0.20f, len * 0.20f, 0, al(core, 0.9f * fade), B_ADD); fx::quadScr(fx::T_DOT, cx2, cy2, len * 0.09f, len * 0.09f, 0, al(Color{255, 255, 255, 255}, fade), B_ADD);   // cockpit light
    float wx, wy; P(-0.72f, -1.0f, wx, wy); fx::quadScr(fx::T_DOT, wx, wy, len * 0.07f, len * 0.07f, 0, al(Color{255, 80, 80, 255}, (0.4f + 0.6f * (std::sin(T * 6) > 0 ? 1.0f : 0.0f)) * fade), B_ADD);     // nav lights
    P(-0.72f, 1.0f, wx, wy); fx::quadScr(fx::T_DOT, wx, wy, len * 0.07f, len * 0.07f, 0, al(Color{80, 255, 120, 255}, (0.4f + 0.6f * (std::sin(T * 6 + 3) > 0 ? 1.0f : 0.0f)) * fade), B_ADD);
}

// ------------------------------------------------------------------ backdrop: gradient, drifting nebulae, three parallax star layers, shooting stars
const int NSL = 3, NSLAY = 150;
float SX[NSL][NSLAY], SY[NSL][NSLAY], SB[NSL][NSLAY]; bool starsInit = false;
inline void initStars() { Rn rn(31337u); for (int l = 0; l < NSL; ++l) for (int i = 0; i < NSLAY; ++i) { SX[l][i] = rn.f(); SY[l][i] = rn.f(); SB[l][i] = rn.f(); } starsInit = true; }
// vb = visible area, (camX, camY, zoom) = scene camera (parallax), warp 0..1 stretches stars into streaks (radial from (wx, wy) when dirX/dirY = 0, otherwise along that direction), tint = nebula colour
inline void backdrop(Rectangle vb, float camX, float camY, float zoom, float warp, float wx, float wy, float dirX, float dirY, Color tintA, Color tintB, float mouseX, float mouseY, float nebulaK = 1.0f) {
    if (!starsInit) initStars();
    float W = vb.width, H = vb.height; float cx0 = vb.x + W / 2, cy0 = vb.y + H / 2;
    fx::camScreen();
    fx::rectGrad(vb.x, vb.y, W, H, Color{3, 5, 16, 255}, Color{3, 5, 16, 255}, Color{9, 6, 26, 255}, Color{9, 6, 26, 255});
    float par = 1.0f + (zoom - 1) * 0.06f;                                                       // the far scenery moves a little when the camera does
    float offx = -(camX - cx0) * 0.03f - mouseX * 14, offy = -(camY - cy0) * 0.03f - mouseY * 9;
    static const float nx[7] = {0.12f, 0.80f, 0.45f, 0.92f, 0.22f, 0.62f, 0.05f}, ny[7] = {0.30f, 0.22f, 0.78f, 0.70f, 0.85f, 0.30f, 0.62f}, ns[7] = {0.85f, 0.75f, 0.95f, 0.7f, 0.65f, 0.55f, 0.6f};
    fx::setBlend(B_ADD);
    for (int i = 0; i < 7; ++i) { Color c = i % 2 ? tintA : tintB; float dx = 28 * std::sin(T * 0.05f + i * 1.7f), dy = 18 * std::cos(T * 0.04f + i);
        fx::quadScr(fx::T_CLOUD, vb.x + nx[i] * W + dx + offx * (1 + i % 3), vb.y + ny[i] * H + dy + offy * (1 + i % 3), W * ns[i] * 0.62f * par, W * ns[i] * 0.50f * par, i * 0.9f + T * 0.004f, al(c, (0.075f + 0.02f * (i % 3)) * nebulaK), B_ADD); }
    for (int l = 0; l < NSL; ++l) {
        float depth = 0.25f + 0.5f * l, drift = 1.5f + 3.0f * l, sz = 1.2f + 0.9f * l, pk = 0.012f + 0.03f * l;
        for (int i = 0; i < NSLAY; ++i) {
            if (l == 2 && i >= 70) continue;                                                      // fewer, bigger stars in the near layer
            float fx0 = SX[l][i] + T * drift / W - (camX - cx0) * pk / W * 2.0f * par - mouseX * 0.01f * depth, fy0 = SY[l][i] - (camY - cy0) * pk / H * 2.0f - mouseY * 0.008f * depth;
            fx0 -= std::floor(fx0); fy0 -= std::floor(fy0); float X = vb.x + fx0 * W, Y = vb.y + fy0 * H, tw = 0.55f + 0.45f * std::sin(T * (0.8f + 1.4f * SB[l][i]) + i * 1.3f);
            Color c = (i % 9 == 0) ? Color{255, 225, 170, 255} : ((i % 5 == 0) ? Color{170, 215, 255, 255} : Color{235, 240, 255, 255}); float br = (0.28f + 0.55f * SB[l][i]) * tw * (0.6f + 0.4f * l);
            if (warp > 0.02f) {                                                                   // warp: stars stretch into streaks
                float ddx, ddy; if (dirX != 0 || dirY != 0) { ddx = -dirX; ddy = -dirY; } else { ddx = X - wx; ddy = Y - wy; float dl = std::sqrt(ddx * ddx + ddy * ddy) + 0.001f; ddx /= dl; ddy /= dl; }
                float lenS = warp * (60 + 520 * (0.2f + SB[l][i]) * (0.4f + 0.6f * l)) ; Color head = al(c, sat(br * 1.8f + warp * 0.5f)), tailC = al(c, 0);
                fx::lineScr(X - ddx * lenS * 0.0f, Y - ddy * lenS * 0.0f, X - ddx * lenS, Y - ddy * lenS, sz * 0.8f + warp * 1.2f, head, tailC, B_ADD); if (dirX == 0 && dirY == 0) { fx::lineScr(X, Y, X + ddx * lenS * 0.15f, Y + ddy * lenS * 0.15f, sz * 0.6f, head, tailC, B_ADD); }
            } else if (l == 2 && i % 11 == 0) fx::quadScr(fx::T_STAR4, X, Y, 14 + 8 * tw, 14 + 8 * tw, 0, al(c, br * 0.9f), B_ADD);
            else fx::quadScr(fx::T_DOT, X, Y, sz * 2.6f, sz * 2.6f, 0, al(c, br), B_ADD);
        }
    }
    // shooting stars: one every ~6 s, each lasting ~0.7 s, in a random place and direction
    for (int k = 0; k < 2; ++k) { float per = 5.5f + k * 2.3f, ph = std::fmod(T + k * 3.1f, per), dur = 0.7f; int ep = (int)((T + k * 3.1f) / per); if (ph > dur) continue; float p = ph / dur;
        float ang = 0.35f + hash(ep * 7 + k) * 0.5f, sx = vb.x + W * (0.1f + 0.7f * hash(ep * 3 + k + 11)), sy = vb.y + H * (0.05f + 0.45f * hash(ep * 5 + k + 21)), sp = 700 * (0.8f + hash(ep + 9 * k));
        float hx = sx + std::cos(ang) * sp * ph, hy = sy + std::sin(ang) * sp * ph, tl = 170 * std::sin(p * PI); fx::lineScr(hx - std::cos(ang) * tl, hy - std::sin(ang) * tl, hx, hy, 2.2f, al(Color{200, 225, 255, 255}, 0), al(Color{255, 255, 255, 255}, 0.95f * std::sin(p * PI)), B_ADD);
        fx::quadScr(fx::T_GLOW, hx, hy, 18, 18, 0, al(Color{220, 235, 255, 255}, 0.8f * std::sin(p * PI)), B_ADD); }
}

// ------------------------------------------------------------------ planets (levels): sphere + surface + shadow + rim light + ring, all screen coordinates
struct PlanetLook { int surf; Color base, lite, atmo; bool ring; float ringTilt; };
inline PlanetLook planetLook(int act, int num, Color gA, Color gB) {                       // every level gets its own look, tinted by its galaxy
    PlanetLook p; int v = (act * 3 + num * 5 + (int)(hash(act * 31 + num) * 7)) % 4; p.surf = v;
    p.lite = mix(gA, Color{255, 255, 255, 255}, 0.28f); p.base = mix(gB, Color{10, 14, 30, 255}, 0.45f); p.atmo = mix(gA, Color{255, 255, 255, 255}, 0.15f);
    p.ring = hash(act * 17 + num * 3) < 0.78f; p.ringTilt = -0.55f + 1.1f * hash(act * 5 + num * 11); return p;
}
// state: 0 = locked (dark, cold), 1 = ready, 2 = cleared (tinted green / gold by `mark`). r = radius in px.
inline void drawPlanet(float X, float Y, float r, const PlanetLook& L, int state, Color mark, float glowK, float alpha, float spin) {
    Color base = L.base, lite = L.lite, atmo = L.atmo;
    if (state == 0) { base = Color{14, 18, 34, 255}; lite = Color{64, 76, 112, 255}; atmo = Color{90, 130, 220, 255}; }
    else if (state == 2) { base = mix(base, mark, 0.30f); lite = mix(lite, mark, 0.45f); atmo = mix(atmo, mark, 0.6f); }
    float rt = L.ringTilt; Color ringC = mix(atmo, Color{255, 255, 255, 255}, 0.3f); float ringA = state == 0 ? 0.30f : (state == 1 ? 0.80f : 0.65f);
    fx::setBlend(B_ADD);
    fx::quadScr(fx::T_GLOW, X, Y, r * 3.8f, r * 3.8f, 0, al(atmo, (state == 0 ? 0.05f : 0.20f + 0.22f * glowK) * alpha), B_ADD);               // atmosphere glow
    if (L.ring) fx::quadScr(fx::T_RINGB, X, Y, r * 2.15f, r * 2.15f * 0.30f, rt, al(ringC, ringA * alpha), B_ADD);                               // far half of the ring
    fx::setBlend(B_ALPHA);
    fx::quadScr(fx::T_DISC, X, Y, r, r, 0, al(base, alpha), B_ALPHA);
    fx::quadScr(fx::T_SURF0 + L.surf, X, Y, r, r, spin, al(lite, (state == 0 ? 0.30f : 0.95f) * alpha), B_ALPHA);                               // surface (slowly turns)
    fx::quadScr(fx::T_SHADE, X, Y, r, r, 0, al(Color{0, 0, 0, 255}, alpha), B_ALPHA);
    fx::setBlend(B_ADD); fx::quadScr(fx::T_RIM, X, Y, r * 1.04f, r * 1.04f, 0, al(atmo, (state == 0 ? 0.55f : 0.95f) * alpha), B_ADD);
    if (L.ring) fx::quadScr(fx::T_RINGF, X, Y, r * 2.15f, r * 2.15f * 0.30f, rt, al(ringC, ringA * 1.15f * alpha), B_ADD);                          // near half of the ring
}
// "TV static" noise inside a disc; re-rolled ~14 times a second
inline void staticNoise(float X, float Y, float r, int count, float alpha) {
    int seed = (int)(T * 14); fx::setBlend(B_ADD);
    for (int i = 0; i < count; ++i) { float a = hash(seed * 131 + i * 7) * TAU, d = std::sqrt(hash(seed * 71 + i * 13 + 5)) * r, k = hash(seed * 17 + i * 3 + 2); float sz = 1.5f + hash(i + 400) * 2.5f; fx::quadScr(fx::T_SOLID, X + std::cos(a) * d, Y + std::sin(a) * d * 0.95f, sz * 0.5f, sz * 0.5f * 0.7f, 0, al(Color{190, 205, 235, 255}, (0.10f + 0.40f * k * k) * alpha), B_ADD); }
}
inline void drawLock(float X, float Y, float s, Color c, float alpha) {                      // padlock icon (s = height in px)
    float bw = s * 0.74f, bh = s * 0.52f, by = Y + s * 0.04f; Color body = al(c, alpha), dk = al(Color{40, 14, 8, 255}, alpha);
    float sr = bw * 0.30f, sy = by - s * 0.04f; fx::setBlend(B_ADD); fx::quadScr(fx::T_GLOW, X, Y, s * 2.0f, s * 2.0f, 0, al(c, 0.18f * alpha), B_ADD); fx::setBlend(B_ALPHA);
    for (int i = 0; i < 12; ++i) { float a0 = PI + PI * i / 12, a1 = PI + PI * (i + 1) / 12; fx::lineScr(X + std::cos(a0) * sr, sy + std::sin(a0) * sr * 1.15f, X + std::cos(a1) * sr, sy + std::sin(a1) * sr * 1.15f, s * 0.11f, body, body, B_ALPHA); }   // shackle
    fx::lineScr(X - sr, sy, X - sr, by + 2, s * 0.11f, body, body, B_ALPHA); fx::lineScr(X + sr, sy, X + sr, by + 2, s * 0.11f, body, body, B_ALPHA);
    fx::rectScr(X - bw / 2, by, bw, bh, body); fx::quadScr(fx::T_DISC, X, by + bh * 0.38f, s * 0.07f, s * 0.07f, 0, dk, B_ALPHA); fx::rectScr(X - s * 0.025f, by + bh * 0.38f, s * 0.05f, bh * 0.38f, dk);
}
}  // namespace gx
