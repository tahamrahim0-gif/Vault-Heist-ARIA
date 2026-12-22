// sfml_fx.hpp - batched sprite renderer for the Galaxy Map (glows, stars, dust, planets, ships, streaks).
// Why it exists: the game's normal draw calls make one SFML shape per call. A galaxy is hundreds of glowing particles, so here
// everything is a textured quad pushed into ONE vertex buffer that is drawn in a single call (it only flushes when the blend mode changes).
// All textures are generated in code at start-up (no image files needed). Works with SFML 2.x and 3.x. No std::vector / <algorithm> / enums.
#pragma once
#include "sfml_backend.hpp"

namespace fx {
// ---- atlas tiles (a 4 x 4 grid of 256 px tiles)
const int T_SOLID = 0, T_GLOW = 1, T_DOT = 2, T_STAR4 = 3, T_RING = 4, T_DISC = 5, T_SHADE = 6, T_RIM = 7,
          T_RINGB = 8, T_RINGF = 9, T_SURF0 = 10, T_SURF1 = 11, T_SURF2 = 12, T_SURF3 = 13, T_CLOUD = 14, T_FLAME = 15;
const int B_ALPHA = 0, B_ADD = 1;                       // blend modes: normal alpha, or additive (light adds up: glows, stars, flames)
const int TILE = 256, ATLAS = 1024, MAXV = 6 * 7000;
const float PI = 3.14159265f;

// ------------------------------------------------------------------ small maths helpers used by the texture generators
inline float sat(float x) { return x < 0 ? 0 : (x > 1 ? 1 : x); }
inline float smooth(float a, float b, float x) { float t = sat((x - a) / (b - a)); return t * t * (3 - 2 * t); }
inline float hash2(int x, int y, int sd) {
    unsigned h = (unsigned)x * 374761393u + (unsigned)y * 668265263u + (unsigned)sd * 2246822519u; h = (h ^ (h >> 13)) * 1274126177u; h ^= h >> 16;
    return (float)(h & 0xFFFFFF) / 16777215.0f;
}
inline float vnoise(float x, float y, int sd) {          // smooth value noise 0..1
    int ix = (int)std::floor(x), iy = (int)std::floor(y); float fx = x - ix, fy = y - iy; fx = fx * fx * (3 - 2 * fx); fy = fy * fy * (3 - 2 * fy);
    float a = hash2(ix, iy, sd), b = hash2(ix + 1, iy, sd), c = hash2(ix, iy + 1, sd), d = hash2(ix + 1, iy + 1, sd);
    return a + (b - a) * fx + (c - a) * fy + (a - b - c + d) * fx * fy;
}
inline float fbm(float x, float y, int sd, int oct = 5) {
    float s = 0, a = 0.5f, n = 0; for (int i = 0; i < oct; ++i) { s += a * vnoise(x, y, sd + i * 17); n += a; x = x * 2.03f + 7.3f; y = y * 2.03f - 3.1f; a *= 0.5f; }
    return s / n;
}

// ------------------------------------------------------------------ one texel of a tile. (u, v) run -1..+1 over the tile, centre = 0. Output colour is white (or black for shadows); alpha carries the shape
inline void texel(int tile, float u, float v, float& r, float& g, float& b, float& a) {
    r = g = b = 1.0f; a = 0; float d = std::sqrt(u * u + v * v);
    float disc = sat((0.985f - d) / 0.014f), nz = d < 1 ? std::sqrt(1 - d * d) : 0;
    const float lx = -0.55f, ly = -0.62f, lz = 0.56f; float ll = std::sqrt(lx * lx + ly * ly + lz * lz); float lam = (u * lx + v * ly + nz * lz) / ll;
    switch (tile) {
    case T_SOLID: a = 1; break;
    case T_GLOW: { float k = sat(1 - d); a = 0.9f * k * k + 0.1f * std::pow(k, 6.0f); } break;
    case T_DOT: a = sat((std::exp(-d * d * 14) * 0.85f + std::exp(-d * d * 3.5f) * 0.22f) * sat((1 - d) * 4)); break;
    case T_STAR4: { float core = std::exp(-d * d * 40), s1 = std::exp(-std::fabs(v) * 26) * std::pow(sat(1 - std::fabs(u)), 2.2f), s2 = std::exp(-std::fabs(u) * 26) * std::pow(sat(1 - std::fabs(v)), 2.2f);
        a = sat(core * 0.95f + (s1 + s2) * 0.85f + 0.25f * std::exp(-d * d * 8)); } break;
    case T_RING: { float q = (d - 0.9f) / 0.035f; a = sat((std::exp(-q * q) + 0.06f * smooth(0, 0.9f, d) * (d < 0.9f ? 1.0f : 0.0f)) * sat((1 - d) * 20)); } break;
    case T_DISC: a = disc; break;
    case T_SHADE: { r = g = b = 0; float t = smooth(0.30f, -0.32f, lam) * 0.93f + (1 - nz) * (1 - nz) * 0.30f; a = sat(t) * disc; } break;
    case T_RIM: { float rim = std::pow(1 - nz, 3.2f), lit = smooth(-0.25f, 0.65f, lam), hx = u + 0.36f, hy = v + 0.40f; a = sat(rim * lit * 1.15f + std::exp(-(hx * hx + hy * hy) * 9) * 0.16f) * disc; } break;
    case T_RINGB: case T_RINGF: {                                   // ring seen as an ellipse squashed later by scaling; back half and front half are separate tiles so the planet can sit between them
        float band = 0.52f + 0.48f * std::sin(d * 150 + fbm(d * 30, 3, 5, 3) * 6), ring = smooth(0.60f, 0.635f, d) * smooth(0.965f, 0.93f, d);
        float gap = (d > 0.775f && d < 0.805f) ? 0.12f : 1.0f; float aa = ring * (0.30f + 0.70f * band) * gap;
        float w = smooth(0.035f, -0.035f, v); a = aa * (tile == T_RINGB ? w : 1 - w); } break;
    case T_SURF0: { float y = v + 0.10f * (fbm(u * 3, v * 3, 11) - 0.5f) * 2, band = 0.5f + 0.5f * std::sin(y * 21 + fbm(u * 2, v * 4, 13) * 4) , b2 = 0.5f + 0.5f * std::sin(y * 47 + 2);
        float sx = u - 0.35f, sy = v - 0.22f, storm = std::exp(-(sx * sx * 30 + sy * sy * 90)); a = disc * sat(0.10f + 0.62f * band * (0.6f + 0.4f * b2) + 0.35f * storm); } break;
    case T_SURF1: { float h = fbm(u * 4, v * 4, 21), c = 0;
        for (int k = 0; k < 20; ++k) { float cx = hash2(k, 1, 33) * 1.7f - 0.85f, cy = hash2(k, 2, 33) * 1.7f - 0.85f, cr = 0.06f + 0.14f * hash2(k, 3, 33) * hash2(k, 4, 33); float dx = u - cx, dy = v - cy, dd = std::sqrt(dx * dx + dy * dy);
            c += 0.5f * smooth(cr, cr * 0.6f, dd) + 0.45f * std::exp(-((dd - cr) / (cr * 0.12f)) * ((dd - cr) / (cr * 0.12f))); }
        a = disc * sat(0.18f + 0.55f * h + 0.35f * sat(c)); } break;
    case T_SURF2: { float px = u * 4.2f, py = v * 4.2f; int ix = (int)std::floor(px), iy = (int)std::floor(py); float f1 = 9, f2 = 9;
        for (int j = -1; j <= 1; ++j) for (int i = -1; i <= 1; ++i) { float cx = ix + i + hash2(ix + i, iy + j, 41), cy = iy + j + hash2(ix + i, iy + j, 42), dx = px - cx, dy = py - cy, dd = std::sqrt(dx * dx + dy * dy); if (dd < f1) { f2 = f1; f1 = dd; } else if (dd < f2) f2 = dd; }
        float edge = smooth(0.14f, 0.0f, f2 - f1); a = disc * sat(0.10f + 0.9f * edge + 0.25f * (fbm(u * 5, v * 5, 43) - 0.3f)); } break;
    case T_SURF3: { float qx = fbm(u * 2.2f, v * 2.2f, 51), qy = fbm(u * 2.2f + 5, v * 2.2f + 1, 52); float q = fbm(u * 2.6f + qx * 2.4f, v * 2.6f + qy * 2.4f, 53); a = disc * sat(0.08f + 0.95f * smooth(0.30f, 0.80f, q)); } break;
    case T_CLOUD: { float k = sat(1 - d); a = sat(std::pow(k, 1.5f) * (0.30f + 1.10f * fbm(u * 2.6f + 5, v * 2.6f + 9, 61))); } break;
    case T_FLAME: { float x = (u + 1) * 0.5f, w = 0.50f * std::pow(sat(1 - x), 0.75f) + 0.035f, q = v / w; a = sat(std::exp(-q * q * 2.2f) * std::pow(sat(1 - x), 1.2f) * smooth(0.0f, 0.04f, x) * 1.1f); } break;
    default: break;
    }
}

// ------------------------------------------------------------------ batch state
struct State {
    sf::Texture atlas; bool ok = false; float u0[16], v0[16], u1[16], v1[16];
    sf::Vertex v[MAXV]; int n = 0; int blend = B_ALPHA;
    float cx = 0, cy = 0, zoom = 1, sx = 0, sy = 0;           // camera: screen = (world - c) * zoom + s
    float vx0 = 0, vy0 = 0, vx1 = 1280, vy1 = 760;           // visible rectangle (quads outside it are skipped)
    int drawCalls = 0, quads = 0;                              // statistics for the last frame
};
inline State& S() { static State s; return s; }
inline sf::Vertex mk(float x, float y, sf::Color c, float tu, float tv) { sf::Vertex q; q.position = sf::Vector2f(x, y); q.color = c; q.texCoords = sf::Vector2f(tu, tv); return q; }

inline bool init() {                                       // builds the atlas once (about 40 ms)
    State& s = S(); if (s.ok) return true;
    sf::Image img;
#if SFB3
    img.resize(sf::Vector2u(ATLAS, ATLAS), sf::Color(255, 255, 255, 0));
#else
    img.create(ATLAS, ATLAS, sf::Color(255, 255, 255, 0));
#endif
    for (int t = 0; t < 16; ++t) {
        int ox = (t % 4) * TILE, oy = (t / 4) * TILE;
        for (int y = 0; y < TILE; ++y) for (int x = 0; x < TILE; ++x) {
            float u = ((x + 0.5f) / TILE) * 2 - 1, v = ((y + 0.5f) / TILE) * 2 - 1, r, g, b, a; texel(t, u, v, r, g, b, a);
            sf::Color c((unsigned char)(sat(r) * 255 + 0.5f), (unsigned char)(sat(g) * 255 + 0.5f), (unsigned char)(sat(b) * 255 + 0.5f), (unsigned char)(sat(a) * 255 + 0.5f));
#if SFB3
            img.setPixel(sf::Vector2u((unsigned)(ox + x), (unsigned)(oy + y)), c);
#else
            img.setPixel((unsigned)(ox + x), (unsigned)(oy + y), c);
#endif
        }
        float inset = 0.5f; s.u0[t] = ox + inset; s.v0[t] = oy + inset; s.u1[t] = ox + TILE - inset; s.v1[t] = oy + TILE - inset;
    }
    if (!s.atlas.loadFromImage(img)) return false;
    s.atlas.setSmooth(true); s.ok = true; return true;
}

inline void flush() {                                      // draws everything queued so far (one call), keeps the current blend mode
    State& s = S(); if (s.n == 0 || !s.ok) { s.n = 0; return; }
    sf::RenderStates rs; rs.texture = &s.atlas;
#if SFB3
    rs.blendMode = s.blend == B_ADD ? sf::BlendAdd : sf::BlendAlpha;
#else
    rs.blendMode = s.blend == B_ADD ? sf::BlendAdd : sf::BlendAlpha;
#endif
    sfb::T().draw(s.v, (std::size_t)s.n, sf::PrimitiveType::Triangles, rs); ++s.drawCalls; s.n = 0;
}
inline void frameBegin(Rectangle view) { State& s = S(); s.drawCalls = 0; s.quads = 0; s.n = 0; s.blend = B_ALPHA; s.vx0 = view.x; s.vy0 = view.y; s.vx1 = view.x + view.width; s.vy1 = view.y + view.height; }
inline void setBlend(int b) { State& s = S(); if (s.blend != b) { flush(); s.blend = b; } }
inline void setCam(float cx, float cy, float zoom, float sx, float sy) { State& s = S(); s.cx = cx; s.cy = cy; s.zoom = zoom; s.sx = sx; s.sy = sy; }
inline void camScreen() { setCam(0, 0, 1, 0, 0); }          // identity: coordinates are screen coordinates
inline void toScreen(float x, float y, float& X, float& Y) { State& s = S(); X = (x - s.cx) * s.zoom + s.sx; Y = (y - s.cy) * s.zoom + s.sy; }
inline sf::Color scol(Color c, float k = 1.0f) { return sf::Color(c.r, c.g, c.b, (unsigned char)(c.a * (k < 0 ? 0 : (k > 1 ? 1 : k)))); }

// ---- push primitives. Positions in WORLD units go through the camera; "Px" sizes are screen pixels (not scaled by the zoom)
inline void pushTri(float x0, float y0, float x1, float y1, float x2, float y2, sf::Color c0, sf::Color c1, sf::Color c2, int tile, float tu0, float tv0, float tu1, float tv1, float tu2, float tv2, int blend) {
    State& s = S(); if (!s.ok) return; if (s.blend != blend) { flush(); s.blend = blend; } if (s.n + 3 > MAXV) flush();
    s.v[s.n++] = mk(x0, y0, c0, tu0, tv0); s.v[s.n++] = mk(x1, y1, c1, tu1, tv1); s.v[s.n++] = mk(x2, y2, c2, tu2, tv2); (void)tile;
}
inline void quadScr(int tile, float X, float Y, float hw, float hh, float rot, Color c, int blend, float anchorX = 0) {   // centre in screen px, half sizes in px; anchorX shifts the rotation pivot along the quad's own x axis (flames)
    State& s = S(); if (!s.ok || c.a == 0) return;
    float rad = (hw > hh ? hw : hh) * 1.42f + std::fabs(anchorX); if (X + rad < s.vx0 || X - rad > s.vx1 || Y + rad < s.vy0 || Y - rad > s.vy1) return;
    if (s.blend != blend) { flush(); s.blend = blend; } if (s.n + 6 > MAXV) flush();
    float cs = std::cos(rot), sn = std::sin(rot); X += cs * anchorX; Y += sn * anchorX; sf::Color k(c.r, c.g, c.b, c.a);
    float ax[4] = {-hw, hw, hw, -hw}, ay[4] = {-hh, -hh, hh, hh}, px[4], py[4];
    for (int i = 0; i < 4; ++i) { px[i] = X + ax[i] * cs - ay[i] * sn; py[i] = Y + ax[i] * sn + ay[i] * cs; }
    float u0 = s.u0[tile], v0 = s.v0[tile], u1 = s.u1[tile], v1 = s.v1[tile];
    s.v[s.n++] = mk(px[0], py[0], k, u0, v0); s.v[s.n++] = mk(px[1], py[1], k, u1, v0); s.v[s.n++] = mk(px[2], py[2], k, u1, v1);
    s.v[s.n++] = mk(px[0], py[0], k, u0, v0); s.v[s.n++] = mk(px[2], py[2], k, u1, v1); s.v[s.n++] = mk(px[3], py[3], k, u0, v1); ++s.quads;
}
inline void quad(int tile, float x, float y, float w, float h, float rot, Color c, int blend, float anchorX = 0) {         // world position, world size (scaled by the camera zoom)
    State& s = S(); float X, Y; toScreen(x, y, X, Y); quadScr(tile, X, Y, w * 0.5f * s.zoom, h * 0.5f * s.zoom, rot, c, blend, anchorX * s.zoom);
}
inline void quadPx(int tile, float x, float y, float wPx, float hPx, float rot, Color c, int blend, float anchorPx = 0) {     // world position, size in screen px
    float X, Y; toScreen(x, y, X, Y); quadScr(tile, X, Y, wPx * 0.5f, hPx * 0.5f, rot, c, blend, anchorPx);
}
inline void lineScr(float x0, float y0, float x1, float y1, float wPx, Color c0, Color c1, int blend) {                     // straight band between two screen points, colour fades c0 -> c1
    State& s = S(); if (!s.ok) return; float dx = x1 - x0, dy = y1 - y0, len = std::sqrt(dx * dx + dy * dy); if (len < 0.01f) return;
    float mnx = x0 < x1 ? x0 : x1, mxx = x0 < x1 ? x1 : x0, mny = y0 < y1 ? y0 : y1, mxy = y0 < y1 ? y1 : y0;
    if (mxx + wPx < s.vx0 || mnx - wPx > s.vx1 || mxy + wPx < s.vy0 || mny - wPx > s.vy1) return;
    if (s.blend != blend) { flush(); s.blend = blend; } if (s.n + 6 > MAXV) flush();
    float nx = -dy / len * wPx * 0.5f, ny = dx / len * wPx * 0.5f; float u = (s.u0[T_SOLID] + s.u1[T_SOLID]) * 0.5f, v = (s.v0[T_SOLID] + s.v1[T_SOLID]) * 0.5f;
    sf::Color a(c0.r, c0.g, c0.b, c0.a), b(c1.r, c1.g, c1.b, c1.a);
    s.v[s.n++] = mk(x0 + nx, y0 + ny, a, u, v); s.v[s.n++] = mk(x1 + nx, y1 + ny, b, u, v); s.v[s.n++] = mk(x1 - nx, y1 - ny, b, u, v);
    s.v[s.n++] = mk(x0 + nx, y0 + ny, a, u, v); s.v[s.n++] = mk(x1 - nx, y1 - ny, b, u, v); s.v[s.n++] = mk(x0 - nx, y0 - ny, a, u, v); ++s.quads;
}
inline void line(float x0, float y0, float x1, float y1, float wPx, Color c0, Color c1, int blend) { float X0, Y0, X1, Y1; toScreen(x0, y0, X0, Y0); toScreen(x1, y1, X1, Y1); lineScr(X0, Y0, X1, Y1, wPx, c0, c1, blend); }
inline void triScr(float x0, float y0, float x1, float y1, float x2, float y2, Color c0, Color c1, Color c2, int blend) {
    State& s = S(); float u = (s.u0[T_SOLID] + s.u1[T_SOLID]) * 0.5f, v = (s.v0[T_SOLID] + s.v1[T_SOLID]) * 0.5f;
    pushTri(x0, y0, x1, y1, x2, y2, sf::Color(c0.r, c0.g, c0.b, c0.a), sf::Color(c1.r, c1.g, c1.b, c1.a), sf::Color(c2.r, c2.g, c2.b, c2.a), T_SOLID, u, v, u, v, u, v, blend);
}
inline void tri(float x0, float y0, float x1, float y1, float x2, float y2, Color c0, Color c1, Color c2, int blend) {
    float X0, Y0, X1, Y1, X2, Y2; toScreen(x0, y0, X0, Y0); toScreen(x1, y1, X1, Y1); toScreen(x2, y2, X2, Y2); triScr(X0, Y0, X1, Y1, X2, Y2, c0, c1, c2, blend);
}
inline void rectGrad(float x, float y, float w, float h, Color tl, Color tr, Color br, Color bl) {                          // screen-space gradient rectangle
    triScr(x, y, x + w, y, x + w, y + h, tl, tr, br, B_ALPHA); triScr(x, y, x + w, y + h, x, y + h, tl, br, bl, B_ALPHA);
}
inline void rectScr(float x, float y, float w, float h, Color c, int blend = B_ALPHA) { rectGrad(x, y, w, h, c, c, c, c); (void)blend; }
inline void ellipse(float cx, float cy, float rx, float ry, float rot, float a0, float a1, int segs, float wPx, Color c0, Color c1, int blend) {   // polyline arc of an ellipse (orbits, rings); colour fades c0 -> c1 along the arc
    float cs = std::cos(rot), sn = std::sin(rot), px = 0, py = 0;
    for (int i = 0; i <= segs; ++i) { float t = a0 + (a1 - a0) * i / segs, ex = rx * std::cos(t), ey = ry * std::sin(t), x = cx + ex * cs - ey * sn, y = cy + ex * sn + ey * cs;
        if (i) { float k = (float)i / segs, k0 = (float)(i - 1) / segs; Color ca = {c0.r, c0.g, c0.b, (unsigned char)(c0.a + (c1.a - c0.a) * k0)}, cb = {c0.r, c0.g, c0.b, (unsigned char)(c0.a + (c1.a - c0.a) * k)}; line(px, py, x, y, wPx, ca, cb, blend); }
        px = x; py = y; }
}
}  // namespace fx
