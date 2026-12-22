// galaxy_flow.hpp - Galaxy Map GAME FLOW: the state machine (map / zoom-in / planets / zoom-out / travel / locked attempt), input, HUD, fuel gauge,
// tooltips, sounds and save/load of the Galaxy Map state. The pictures themselves come from galaxy.hpp (+ sfml_fx.hpp); sounds from sfml_audio.hpp.
// Included from main.cpp right after systemScreen(), so it can use the game's own helpers (LEVELS, starsSaved, levelOpen, actUnlocked, startLevel, txt, rrect ...).
//
// Screens: the game's old S_SYSTEM (campaign map) becomes the Galaxy Map and the old S_MAP (the 5 levels of an act) becomes the planet screen.
// Because the rest of the game still just sets `screen = S_SYSTEM / S_MAP`, nothing else had to change. All of this can be switched off in Settings (classic maps come back).
#pragma once
#include "sfml_audio.hpp"
#include "galaxy.hpp"

namespace gx {
const int M_MAP = 0, M_ENTER = 1, M_PLANETS = 2, M_EXIT = 3, M_TRAVEL = 4, M_DENIED = 5;
bool on = true, freeze = false;                              // on = Galaxy Map enabled (Settings). freeze = screenshot helper: do not advance the cinematics
int mode = M_MAP, shipAt = 0, sel = 0, tgt = 0, fromG = 0, psel = 0, rechargeIdx = -1, hotPrev = -1, phot = -1;
bool thenEnter = false, skipping = false, inited = false, annLoaded = false, keyNav = false;
float u = 0, dur = 3.6f, skipK = 1, planetsIn = 1, rechargeT = 99, uPrev = 0, msgT = 0, headAng = 0, lastMX = -9999, lastMY = -9999, flame = 1, denyShake = 0, lockMsgT = 99;
float shipX = 0, shipY = 0, shipThrust = 0.1f, shipFade = 1, shipLen = 44, shipSpeed = 0;
unsigned announced = 0;
Path P;
float PX[16], PY[16], PR[16], PS[16];                        // planet screen positions / radius / appear scale (last drawn frame; used for hit tests and labels)
char lockMsg[96] = "";

struct ActInfo { int tot, done, stars, best, first; };
inline int nActs() { int m = 1; for (size_t i = 0; i < LEVELS.size(); ++i) if (LEVELS[i].act > m) m = LEVELS[i].act; return m > MAXG ? MAXG : m; }
inline ActInfo info(int act) { ActInfo a = {0, 0, 0, 0, -1}; for (size_t i = 0; i < LEVELS.size(); ++i) if (LEVELS[i].act == act) { if (a.first < 0) a.first = (int)i; ++a.tot; if (starsSaved[i] > 0) ++a.done; a.stars += starsSaved[i]; a.best += bestScore[i]; } return a; }
inline bool unlocked(int g) { return actUnlocked(g + 1); }
inline int frontier() { int f = 0; for (int g = 0; g < nG; ++g) if (unlocked(g)) f = g; return f; }
inline const char* gName(int g) { const char* n = G[g].st.name; return n[0] ? n : "UNCHARTED SECTOR"; }
inline const char* gTopic(int g) { const char* n = G[g].st.topic; return n[0] ? n : "New challenges"; }
inline float fuelOf(int hop) { if (gDev || unlocked(hop + 1)) return 1; ActInfo a = info(hop + 1); return a.tot ? (float)a.done / a.tot : 0; }   // hop i = from galaxy i to i+1; fuel = share of act i+1 cleared
inline unsigned unlockedMask() { unsigned m = 0; for (int g = 0; g < nG; ++g) if (actUnlocked(g + 1) && !gDev) m |= 1u << g; return m; }
inline float bump(float x, float a, float b, float fi, float fo) { return ease((x - a) / fi) * (1 - ease((x - (b - fo)) / fo)); }   // 0 before a, 1 between, 0 after b
inline float dxy(float a, float b, float c, float d) { return std::sqrt((a - c) * (a - c) + (b - d) * (b - d)); }
inline bool crossed(float a) { return uPrev < a && u >= a; }

// ------------------------------------------------------------------ layout: all galaxies on ONE screen, whatever the window shape (recomputed every frame)
inline void layout(Rectangle vb) {
    int n = nActs();
    if (n != nG) { nG = n; for (int i = 0; i < nG; ++i) { buildGalaxy(G[i], i + 1); G[i].lock = unlocked(i) ? 0.0f : 1.0f; } }
    int rows = n <= 5 ? 1 : (n <= 10 ? 2 : 3), per = (n + rows - 1) / rows;
    float x0 = vb.x + vb.width * 0.10f, x1 = vb.x + vb.width * 0.90f, top = vb.y + 118, bot = vb.y + vb.height - 78, H = bot - top, spX = per > 1 ? (x1 - x0) / (per - 1) : 0, rowH = H / rows;
    float R = std::fmin(per > 1 ? spX * 0.29f : 130.0f, std::fmin(rowH * (rows == 1 ? 0.23f : 0.24f), 135.0f)); if (R < 24) R = 24;
    for (int i = 0; i < n; ++i) {
        int r = i / per, c = i % per; if (r & 1) c = per - 1 - c; float zig = (i & 1) ? 1.0f : -1.0f;
        G[i].x = per > 1 ? x0 + c * spX : (x0 + x1) / 2; G[i].R = R * G[i].st.size;
        G[i].y = top + rowH * (r + 0.5f) + (rows == 1 ? zig * H * 0.07f : zig * rowH * 0.04f) - R * 0.30f;
    }
    for (int i = 0; i < n - 1; ++i) buildRoute(RT[i], G[i], G[i + 1]);
    int f = frontier(); if (shipAt > f) shipAt = f; if (shipAt < 0) shipAt = 0; if (sel >= n) sel = n - 1; if (tgt >= n) tgt = n - 1;
}
inline int pickGalaxy(float mx, float my) { for (int i = 0; i < nG; ++i) { float dx = mx - G[i].x, dy = my - G[i].y; if (dx * dx + dy * dy <= G[i].R * G[i].R * 1.5f) return i; } return -1; }

// ------------------------------------------------------------------ starting the cinematics
inline void startEnter(int g) { tgt = g; mode = M_ENTER; u = 0; uPrev = 0; dur = 3.6f; screen = S_SYSTEM; gAct = g + 1; sel = g; sfx::play(sfx::S_WHOOSH, 0.8f); sfx::play(sfx::S_WARP, 0.7f); }
inline void startExit() { mode = M_EXIT; u = 1; uPrev = 1; dur = 3.0f; skipping = false; sfx::play(sfx::S_WHOOSH, 0.8f); }
inline void triggerRecharge(int g) { rechargeIdx = g; rechargeT = 0; announced |= 1u << g; sfx::play(sfx::S_CHIME, 0.9f); sfx::play(sfx::S_PING, 0.6f); saveGame(); }
inline void startTravel(int to, bool enter) {
    if (to == shipAt) { if (enter) startEnter(to); return; }
    fromG = shipAt; tgt = to; thenEnter = enter; mode = M_TRAVEL; u = 0; uPrev = 0; screen = S_SYSTEM; clearSparks();
    int hops = to > fromG ? to - fromG : fromG - to; dur = 4.4f + 1.3f * (hops - 1); if (dur > 8) dur = 8; sel = to; sfx::play(sfx::S_IGNITE, 0.9f);
    if (!gDev && !(announced & (1u << to))) triggerRecharge(to);               // the unlock celebration plays while the ship warms up
}
inline void startDenied(int g) {
    fromG = shipAt; tgt = g; mode = M_DENIED; u = 0; uPrev = 0; dur = 6.2f; sel = g; denyShake = 0; clearSparks(); sfx::play(sfx::S_IGNITE, 0.9f);
}
inline void selectGalaxy(int g) { sfx::play(sfx::S_CLICK, 0.8f); if (unlocked(g)) { if (g == shipAt) startEnter(g); else startTravel(g, true); } else startDenied(g); }

// ------------------------------------------------------------------ the scene (everything is a pure function of the cinematic progress, so playing it backwards gives the zoom-out)
struct Cam { float cx, cy, z, shx, shy; };
inline void drawRoutes(float alpha) {
    for (int i = 0; i < nG - 1; ++i) {
        bool open = unlocked(i + 1); const Route& r = RT[i]; Color ca = open ? G[i].st.a : grey(G[i].st.a, 0.85f), cb = open ? G[i + 1].st.a : grey(G[i + 1].st.a, 0.85f);
        if (open) for (int k = 0; k < ROUTE_N - 1; ++k) fx::line(r.x[k], r.y[k], r.x[k + 1], r.y[k + 1], 5, al(mix(ca, cb, (float)k / ROUTE_N), 0.09f * alpha), al(mix(ca, cb, (float)(k + 1) / ROUTE_N), 0.09f * alpha), B_ADD);
        float sp = 16, off = std::fmod(T * (open ? 16.0f : 5.0f), sp);
        for (float d = off; d < r.len; d += sp) { float x, y, a; routeAt(r, d, x, y, a); float f = d / r.len, e = ease(d / 46) * ease((r.len - d) / 46); Color c = mix(ca, cb, f);
            fx::quadPx(fx::T_DOT, x, y, open ? 5.0f : 3.4f, open ? 5.0f : 3.4f, 0, al(c, (open ? 0.85f : 0.38f) * e * alpha), B_ADD);
            if (open) fx::quadPx(fx::T_GLOW, x, y, 15, 15, 0, al(c, 0.20f * e * alpha), B_ADD); }
        if (open) for (int j = 0; j < 2; ++j) { float d = std::fmod(T * 55.0f + j * r.len * 0.5f, r.len), x, y, a; routeAt(r, d, x, y, a); fx::quadPx(fx::T_GLOW, x, y, 26, 26, 0, al(Color{255, 255, 255, 255}, 0.55f * alpha), B_ADD); }
    }
}
inline void planetLayout(Rectangle vb, int K, float t, float scale) {
    float maxRy = (vb.height - 300) * 0.5f; if (maxRy < 110) maxRy = 110; float asp = vb.width / vb.height * 0.95f; if (asp < 1.3f) asp = 1.3f; if (asp > 2.2f) asp = 2.2f;
    float cx = vb.x + vb.width / 2, cy = vb.y + 118 + (vb.height - 118 - 70) * 0.5f;
    for (int k = 0; k < K; ++k) { float ry = K > 1 ? maxRy * (0.40f + 0.60f * k / (K - 1)) : maxRy * 0.6f, rx = ry * asp, th = -1.2f + k * 2.399f + t * 0.05f;
        PX[k] = cx + rx * std::cos(th); PY[k] = cy + ry * std::sin(th); PR[k] = 31 * scale; }
}
inline int actLevels(int act, int* idx) { int k = 0; for (size_t i = 0; i < LEVELS.size() && k < 16; ++i) if (LEVELS[i].act == act) idx[k++] = (int)i; return k; }
inline Color gMark(int i) { return starsSaved[i] >= 3 ? Color{255, 210, 90, 255} : Color{90, 235, 150, 255}; }

inline void drawPlanetsScene(Rectangle vb, int g, float uu, float sc) {
    int idx[16]; int K = actLevels(g + 1, idx); if (!K) return; Galaxy& ga = G[g]; float cx = vb.x + vb.width / 2, cy = vb.y + 118 + (vb.height - 118 - 70) * 0.5f;
    float appear = ease((uu - 0.50f) / 0.5f); if (appear <= 0) return; planetLayout(vb, K, T, sc);
    float maxRy = (vb.height - 300) * 0.5f; if (maxRy < 110) maxRy = 110; float asp = vb.width / vb.height * 0.95f; if (asp < 1.3f) asp = 1.3f; if (asp > 2.2f) asp = 2.2f;
    fx::camScreen(); fx::setBlend(B_ADD);
    for (int k = 0; k < K; ++k) { float ry = K > 1 ? maxRy * (0.40f + 0.60f * k / (K - 1)) : maxRy * 0.6f;       // orbit lines
        fx::ellipse(cx, cy, ry * asp * appear, ry * appear, 0, 0, TAU, 72, 1.2f, al(ga.st.a, 0.16f * appear), al(ga.st.a, 0.16f * appear), B_ADD); }
    float sunK = backOut(sat((uu - 0.50f) / 0.22f)); float sr = 40 * sc * sunK;                                // the star at the middle
    fx::quadScr(fx::T_GLOW, cx, cy, sr * 4.6f, sr * 4.6f, 0, al(ga.st.b, 0.30f * appear), B_ADD); fx::quadScr(fx::T_GLOW, cx, cy, sr * 2.4f, sr * 2.4f, 0, al(ga.st.a, 0.55f * appear), B_ADD);
    fx::quadScr(fx::T_GLOW, cx, cy, sr * 1.0f, sr * 1.0f, 0, al(Color{255, 255, 255, 255}, 0.85f * appear), B_ADD); fx::quadScr(fx::T_STAR4, cx, cy, sr * 2.2f, sr * 2.2f, T * 0.2f, al(ga.st.c, 0.6f * appear), B_ADD);
    int nextK = -1; for (int k = 0; k < K; ++k) if (levelOpen(idx[k]) && starsSaved[idx[k]] == 0) { nextK = k; break; }
    for (int k = 0; k < K; ++k) {
        float tk = backOut(sat(((uu - 0.55f) / 0.45f) * (1 + 0.04f * K) - k * 0.04f)); PS[k] = tk; if (tk <= 0.001f) continue;
        float fx0 = lerp(cx, PX[k], easeOut(sat(tk))), fy0 = lerp(cy, PY[k], easeOut(sat(tk))); PX[k] = fx0; PY[k] = fy0;
        int i = idx[k]; bool op = levelOpen(i), done = starsSaved[i] > 0; bool hot = (k == phot); float r = PR[k] * tk * (1 + 0.12f * (hot ? 1.0f : 0.0f));
        if (k == nextK) for (int j = 0; j < 2; ++j) { float ph = std::fmod(T * 0.6f + j * 0.5f, 1.0f); fx::ellipse(fx0, fy0, r * (1.5f + ph * 1.1f), r * (1.5f + ph * 1.1f), 0, 0, TAU, 40, 1.6f, al(ga.st.a, 0.6f * (1 - ph) * appear), al(ga.st.a, 0.6f * (1 - ph) * appear), B_ADD); }
        PlanetLook pl = planetLook(g + 1, LEVELS[i].num, ga.st.a, ga.st.b);
        drawPlanet(fx0, fy0, r, pl, !op ? 0 : (done ? 2 : 1), gMark(i), hot ? 1.0f : 0.4f + 0.3f * std::sin(T * 2 + k), appear, T * 0.12f + k);
        if (hot) fx::ellipse(fx0, fy0, r * 1.55f, r * 1.55f, 0, 0, TAU, 40, 1.6f, al(Color{255, 255, 255, 255}, 0.8f * appear), al(Color{255, 255, 255, 255}, 0.8f * appear), B_ADD);
        if (!op) drawLock(fx0, fy0, r * 0.95f, Color{236, 138, 84, 255}, 0.95f * appear);
    }
}

inline void drawScene(Rectangle vb, Cam& cam, float uu, int A, bool restMap) {
    float vcx = vb.x + vb.width / 2, vcy = vb.y + vb.height / 2; float oA = 1 - ease(uu / 0.28f), aA = 1 - ease((uu - 0.50f) / 0.12f);
    float tk = ease((uu - 0.4f) / 0.4f); Color nA = Color{60, 110, 255, 255}, nB = Color{170, 60, 220, 255}; if (A >= 0 && A < nG) { nA = mix(nA, G[A].st.a, tk); nB = mix(nB, G[A].st.b, tk); }
    Vector2 mp = GetMousePosition(); float mx = (mp.x - vcx) / vb.width, my = (mp.y - vcy) / vb.height;
    float warp = 0, wx = vcx, wy = vcy, dx = 0, dy = 0;
    if (mode == M_ENTER || mode == M_EXIT) warp = ease((uu - 0.06f) / 0.30f) * (1 - ease((uu - 0.60f) / 0.30f));
    if (mode == M_TRAVEL || mode == M_DENIED) { warp = shipSpeed * (mode == M_TRAVEL ? 0.55f : 0.40f); dx = std::cos(headAng); dy = std::sin(headAng); if (mode == M_DENIED && u > 0.5f) { dx = -dx; dy = -dy; } }
    backdrop(vb, cam.cx, cam.cy, cam.z, warp, wx, wy, dx, dy, nA, nB, mx, my, 1.0f);
    fx::setCam(cam.cx, cam.cy, cam.z, vcx + cam.shx, vcy + cam.shy);
    drawRoutes(oA);
    for (int i = 0; i < nG; ++i) { float a = (i == A && (mode == M_ENTER || mode == M_EXIT || mode == M_PLANETS)) ? aA : oA; if (a > 0.01f) { float sK = (i == A) ? -1.0f : 1.0f; drawGalaxy(G[i], a, sK < 0 ? -1.0f : 1.0f); } }
    // unlock effect: green rings spreading from the galaxy that just got fuel
    if (rechargeIdx >= 0 && rechargeT < 3.0f) { Galaxy& g = G[rechargeIdx]; for (int j = 0; j < 3; ++j) { float ph = sat((rechargeT - 0.9f - j * 0.28f) / 1.4f); if (ph > 0 && ph < 1) fx::ellipse(g.x, g.y, g.R * (1.1f + ph * 1.6f), g.R * (1.1f + ph * 1.6f), 0, 0, TAU, 56, 3.0f, al(Color{90, 255, 150, 255}, 0.8f * (1 - ph) * oA), al(Color{90, 255, 150, 255}, 0.8f * (1 - ph) * oA), B_ADD); }
        fx::quad(fx::T_GLOW, g.x, g.y, g.R * 3.4f, g.R * 3.4f, 0, al(Color{90, 255, 150, 255}, 0.28f * bump(rechargeT, 0.8f, 2.6f, 0.3f, 1.2f) * oA), B_ADD); }
    // keyboard / hover focus ring
    if (mode == M_MAP && sel >= 0 && sel < nG) { Galaxy& g = G[sel]; Color c = g.lock > 0.5f ? Color{255, 150, 100, 255} : Color{200, 240, 255, 255}; float pr = 0.5f + 0.5f * std::sin(T * 4);
        for (int k = 0; k < 4; ++k) { float a0 = k * PI / 2 + T * 0.4f; fx::ellipse(g.x, g.y, g.R * 1.42f, g.R * 1.42f, 0, a0, a0 + 0.9f, 12, 2.2f, al(c, 0.55f + 0.35f * pr), al(c, 0.55f + 0.35f * pr), B_ADD); } }
    // locked galaxies: padlock + static noise
    for (int i = 0; i < nG; ++i) if (G[i].lock > 0.02f && oA > 0.01f) { float X, Y; fx::toScreen(G[i].x, G[i].y, X, Y); float rs = G[i].R * cam.z; staticNoise(X, Y, rs * 0.95f, 70, G[i].lock * oA * 0.9f);
        drawLock(X, Y - rs * 0.08f + 3 * std::sin(T * 1.6f + i), rs * 0.46f, Color{236, 138, 84, 255}, G[i].lock * oA * (0.8f + 0.2f * std::sin(T * 5 + i))); fx::setBlend(B_ADD); }
    drawSparks();
    // ship (screen-space so it does not grow with the camera zoom)
    if (shipFade > 0.01f) { float X, Y; fx::toScreen(shipX, shipY, X, Y); float k = (mode == M_TRAVEL || mode == M_DENIED) ? 1.0f + 0.45f * ease(sat(cam.z - 1)) : 1.0f;
        float jx = 0, jy = 0; if (mode == M_DENIED && denyShake > 0) { int n = (int)(T * 45); jx = (hash(n) - 0.5f) * 7 * denyShake; jy = (hash(n + 99) - 0.5f) * 7 * denyShake; }
        float flick = denyShake > 0.05f ? (hash((int)(T * 22)) < 0.5f ? 0.25f : 1.0f) : 0.85f + 0.15f * std::sin(T * 47);
        drawShip(X + jx, Y + jy, headAng, shipLen * k, shipThrust, flick, shipFade); }
    // planets of the entered galaxy
    if (A >= 0 && (mode == M_ENTER || mode == M_EXIT || mode == M_PLANETS)) { float sc = vb.height / 760.0f; if (sc < 0.8f) sc = 0.8f; if (sc > 1.25f) sc = 1.25f; drawPlanetsScene(vb, A, uu, sc); }
    fx::camScreen();
    if ((mode == M_ENTER || mode == M_EXIT) && A >= 0) { float f = sat(1 - std::fabs(uu - 0.52f) / 0.13f); f = f * f * (3 - 2 * f); Color fc = mix(Color{255, 255, 255, 255}, G[A].st.c, 0.28f); fx::setBlend(B_ALPHA); fx::rectScr(vb.x, vb.y, vb.width, vb.height, al(fc, f * 0.95f)); }
    if (mode == M_DENIED) {                                                                                       // red alarm: pulsing wash + edge glow
        float w = bump(u, 0.28f, 0.64f, 0.03f, 0.05f), pulse = 0.5f + 0.5f * std::sin((u - 0.28f) * dur * 8.8f); Color rc = Color{255, 30, 30, 255}; float a = w * (0.05f + 0.13f * pulse);
        fx::rectScr(vb.x, vb.y, vb.width, vb.height, al(rc, a)); float e = 170;
        fx::rectGrad(vb.x, vb.y, e, vb.height, al(rc, a * 3), al(rc, 0), al(rc, 0), al(rc, a * 3)); fx::rectGrad(vb.x + vb.width - e, vb.y, e, vb.height, al(rc, 0), al(rc, a * 3), al(rc, a * 3), al(rc, 0));
        fx::rectGrad(vb.x, vb.y, vb.width, e, al(rc, a * 3), al(rc, a * 3), al(rc, 0), al(rc, 0)); fx::rectGrad(vb.x, vb.y + vb.height - e, vb.width, e, al(rc, 0), al(rc, 0), al(rc, a * 3), al(rc, a * 3)); }
    fx::flush(); (void)restMap;
}

// ------------------------------------------------------------------ HUD
inline void pill(float cx, float cy, const char* s, Color c, float a) { int w = MeasureText(s, 10) + 18; Rectangle r = {cx - w / 2.0f, cy - 9, (float)w, 18}; rrect(r, 9, Fade(c, 0.16f * a)); rrectLines(r, 9, 1, Fade(c, 0.85f * a)); txtC(s, cx, cy, 10, Fade(c, a)); }
inline bool gbtn(Rectangle r, const char* s, Color c, float a) {
    Vector2 m = GetMousePosition(); bool h = a > 0.9f && CheckCollisionPointRec(m, r); rrect(r, 8, Fade(c, (h ? 0.20f : 0.07f) * a)); rrectLines(r, 8, 1, Fade(h ? c : mix(c, Color{90, 100, 150, 255}, 0.5f), a)); txtC(s, r.x + r.width / 2, r.y + r.height / 2, 14, Fade(h ? Color{255, 255, 255, 255} : c, a));
    if (h && IsMouseButtonPressed(MOUSE_BUTTON_LEFT) && !gUiConsumed) { gUiConsumed = true; return true; } return false;
}
inline void panel(Rectangle hp, float a) { rrect({hp.x + 2, hp.y + 4, hp.width, hp.height}, 14, Fade(Color{0, 0, 0, 90}, a)); rrect(hp, 14, Fade(Color{10, 16, 34, 150}, a)); gradV({hp.x + 8, hp.y + 2, hp.width - 16, 26}, Fade(Color{80, 100, 170, 60}, a), Fade(Color{80, 100, 170, 0}, a), 2); rrectLines(hp, 14, 1, Fade(Color{60, 215, 245, 170}, a)); }
inline void fuelGauge(float x, float y, float w, float a) {
    if (nG < 2) return; int hops = nG - 1; float tot = 0; for (int i = 0; i < hops; ++i) tot += fuelOf(i); int pct = (int)(100.0f * tot / hops + 0.5f);
    bool rech = rechargeIdx >= 0 && rechargeT < 2.8f; float rf = rech ? bump(rechargeT, 0.8f, 2.8f, 0.2f, 0.8f) : 0, alarm = mode == M_DENIED ? bump(u, 0.28f, 0.7f, 0.03f, 0.05f) * (std::sin(u * dur * 9) > 0 ? 1.0f : 0.25f) : 0;
    char b[40]; txt("SHIP FUEL", x, y, 11, Fade(rf > 0.1f ? Color{120, 255, 170, 255} : Color{150, 200, 230, 255}, a)); std::snprintf(b, sizeof b, "%d%%", pct); txt(b, x + w - MeasureText(b, 11), y, 11, Fade(Color{200, 225, 245, 255}, a));
    float sw = (w - (hops - 1) * 4) / hops; int fr = frontier();
    for (int i = 0; i < hops; ++i) { float f = fuelOf(i); Rectangle s = {x + i * (sw + 4), y + 17, sw, 12}; rrect(s, 3, Fade(Color{255, 255, 255, 30}, a));
        bool full = f >= 0.999f; Color c = full ? Color{90, 235, 150, 255} : Color{70, 200, 255, 255}; if (rech && i + 1 == rechargeIdx) c = mix(c, Color{200, 255, 220, 255}, rf);
        if (f > 0.01f) rrect({s.x, s.y, s.width * f, s.height}, 3, Fade(c, a)); rrectLines(s, 3, 1, Fade(i == fr && !full && alarm > 0 ? Color{255, 70, 60, 255} : Color{110, 130, 170, 255}, a * (i == fr && alarm > 0 ? 0.4f + 0.6f * alarm : 0.6f)));
        if (rech && i + 1 == rechargeIdx) rrect({s.x - 2, s.y - 2, s.width + 4, s.height + 4}, 5, Fade(Color{90, 255, 150, 255}, 0.28f * rf * a)); }
}
inline void headerMap(Rectangle vb, float a) {
    Rectangle hp = {vb.x + 36, vb.y + 14, vb.width - 72, 72}; panel(hp, a); const float X = hp.x + 20; char b[96];
    txtSp("GALAXY MAP", X, 24 + vb.y, 34, 6, Fade(C_TXT, a)); DrawRectangleRec({X, vb.y + 64, 48, 2}, Fade(C_GOLD, a)); txt("choose a galaxy to enter", X + 330, vb.y + 44, 12, Fade(Color{150, 160, 200, 160}, a));
    Rectangle mb = {hp.x + hp.width - 126, vb.y + 30, 106, 40}; if (gbtn(mb, "< MENU", C_GOLD, a)) { screen = S_MENU; return; }
    int ts = totalStars(), mxs = (int)LEVELS.size() * 3; float fr = clampf(mxs > 0 ? (float)ts / mxs : 0, 0, 1); float rx = mb.x - 300;
    txt(rankName(ts), rx, vb.y + 24, 16, Fade(C_GOLD, a)); DrawRectangleRec({rx, vb.y + 54, 190, 5}, Fade(Color{255, 255, 255, 36}, a)); DrawRectangleRec({rx, vb.y + 54, 190 * fr, 5}, Fade(C_GOLD, a));
    std::snprintf(b, sizeof b, "%d / %d stars", ts, mxs); txt(b, rx + 200, vb.y + 49, 12, Fade(C_DIM, a));
    float gx0 = X + 560, gx1 = rx - 40; if (gx1 - gx0 > 120) fuelGauge(gx0, vb.y + 32, gx1 - gx0 > 360 ? 360 : gx1 - gx0, a);
}
inline void tooltip(Rectangle vb, bool vert, float ax, float ay, float ar, const char* head, Color hc, const char* sub, const char* body, const char* l1, const char* l2, const char* l3, Color c3) {
    float w = 290; char b[8]; (void)b; float bh = body && body[0] ? wrapText(body, 0, 0, w - 28, 11, C_TXT, false) : 0; float h = 58 + (bh > 0 ? bh + 6 : 0) + 20 * ((l1 ? 1 : 0) + (l2 ? 1 : 0) + (l3 ? 1 : 0)) + 8;
    float x = ax + ar + 22; if (x + w > vb.x + vb.width - 12) x = ax - ar - 22 - w; float y = ay - h / 2;
    if (vert) { float vx = ax - w / 2; if (vx < vb.x + 12) vx = vb.x + 12; if (vx + w > vb.x + vb.width - 12) vx = vb.x + vb.width - 12 - w;
        float up = ay - ar * 1.45f - h - 8, dn = ay + ar * 1.07f + 72;                            // above the galaxy, else below its label, else beside it
        if (up >= vb.y + 98) { x = vx; y = up; } else if (dn + h <= vb.y + vb.height - 48) { x = vx; y = dn; } }
    if (y < vb.y + 98) y = vb.y + 98; if (y + h > vb.y + vb.height - 48) y = vb.y + vb.height - 48 - h; Rectangle r = {x, y, w, h};
    rrect({r.x + 3, r.y + 5, r.width, r.height}, 12, Color{0, 0, 0, 120}); rrect(r, 12, Color{8, 12, 28, 236}); rrectLines(r, 12, 1.5f, Fade(hc, 0.85f)); rrect({r.x, r.y, 4, r.height}, 2, hc);
    txt(head, r.x + 16, r.y + 12, 15, hc); txt(sub, r.x + 16, r.y + 34, 11, C_DIM); float yy = r.y + 56;
    if (bh > 0) { wrapText(body, r.x + 14, yy, w - 28, 11, C_TXT); yy += bh + 6; }
    if (l1) { txt(l1, r.x + 16, yy, 12, C_TXT); yy += 20; } if (l2) { txt(l2, r.x + 16, yy, 12, C_GOLD); yy += 20; } if (l3) { txt(l3, r.x + 16, yy, 12, c3); }
}
inline void drawWarning(float cx, float cy, float s, float a) {                         // vector warning triangle (the font has no emoji)
    Color c = Fade(Color{255, 70, 55, 255}, a); DrawTriangle({cx, cy - s}, {cx - s * 1.1f, cy + s * 0.8f}, {cx + s * 1.1f, cy + s * 0.8f}, c);
    DrawTriangle({cx, cy - s * 0.62f}, {cx - s * 0.72f, cy + s * 0.62f}, {cx + s * 0.72f, cy + s * 0.62f}, Fade(Color{30, 8, 8, 255}, a)); DrawRectangleRec({cx - s * 0.09f, cy - s * 0.25f, s * 0.18f, s * 0.5f}, c); DrawRectangleRec({cx - s * 0.09f, cy + s * 0.36f, s * 0.18f, s * 0.14f}, c);
}

// ------------------------------------------------------------------ one frame of the whole Galaxy Map
inline void frameAll() {
    float dt = gDt; T = gT; char b[160]; BeginFullView(); Rectangle vb = ViewBounds(); fx::frameBegin(vb); layout(vb);
    if (!fx::S().ok) fx::init();
    if (!inited) { inited = true; if (!annLoaded) announced = unlockedMask(); sel = shipAt; for (int i = 0; i < nG; ++i) G[i].lock = unlocked(i) ? 0.0f : 1.0f; }
    // ---- keep the mode in step with the game's `screen` (other parts of the game just set screen = S_SYSTEM / S_MAP)
    if (screen == S_MAP && (mode == M_MAP)) { mode = M_PLANETS; tgt = gAct - 1; if (tgt < 0 || tgt >= nG) tgt = 0; u = 1; planetsIn = 0; psel = 0; }
    if (screen == S_MAP && mode == M_PLANETS && tgt != gAct - 1 && gAct >= 1 && gAct <= nG) tgt = gAct - 1;
    if (screen == S_SYSTEM && mode == M_PLANETS) { mode = M_MAP; u = 0; sel = tgt; }
    bool cine = mode == M_ENTER || mode == M_EXIT || mode == M_TRAVEL || mode == M_DENIED; bool escUsed = false;
    // ---- cinematic progress (Space / Esc = skip: the speed ramps up smoothly instead of cutting)
    uPrev = u;
    if (cine) {
        if (IsKeyPressed(KEY_SPACE) || IsKeyPressed(KEY_ESCAPE)) { skipping = true; escUsed = true; }
        skipK = skipping ? (skipK + dt * 36 > 12 ? 12 : skipK + dt * 36) : 1.0f; if (!freeze) u += (mode == M_EXIT ? -1 : 1) * dt * skipK / dur;
        if (mode == M_ENTER && u >= 1) { u = 1; mode = M_PLANETS; screen = S_MAP; planetsIn = 0.4f; skipping = false; skipK = 1; sfx::play(sfx::S_PING, 0.5f); }
        else if (mode == M_EXIT && u <= 0) { u = 0; mode = M_MAP; screen = S_SYSTEM; sel = tgt; skipping = false; skipK = 1; }
        else if (mode == M_TRAVEL && u >= 1) { u = 1; shipAt = tgt; saveGame(); G[tgt].burst = 1; if (thenEnter) startEnter(tgt); else { mode = M_MAP; skipping = false; skipK = 1; } }
        else if (mode == M_DENIED && u >= 1) { u = 1; mode = M_MAP; skipping = false; skipK = 1; }
        cine = mode == M_ENTER || mode == M_EXIT || mode == M_TRAVEL || mode == M_DENIED;
    }
    if (mode == M_MAP || mode == M_PLANETS) { skipping = false; skipK = 1; }
    // ---- galaxy animation state
    Vector2 mp = GetMousePosition(); bool moved = std::fabs(mp.x - lastMX) + std::fabs(mp.y - lastMY) > 0.5f; lastMX = mp.x; lastMY = mp.y;
    for (int i = 0; i < nG; ++i) { Galaxy& g = G[i]; float ht = (mode == M_MAP && i == sel) ? 1.0f : 0.0f; g.hot += (ht - g.hot) * clampf(dt * 8, 0, 1);
        float lt = unlocked(i) ? 0.0f : 1.0f; if (rechargeIdx == i && rechargeT < 0.9f) lt = 1; g.lock += (lt - g.lock) * clampf(dt * (lt < g.lock ? 3.0f : 6.0f), 0, 1);
        float boost = 1 + 2.5f * g.hot; if ((mode == M_ENTER || mode == M_EXIT) && i == tgt) boost += 7 * sat(u / 0.5f); g.spinAng += dt * g.st.spin * boost; g.burst -= dt * 0.8f; if (g.burst < 0) g.burst = 0; }
    if (rechargeIdx >= 0) { rechargeT += dt; if (rechargeT > 4) rechargeIdx = -1; }
    if (mode == M_MAP && rechargeIdx < 0 && !gDev) for (int i = 1; i < nG; ++i) if (unlocked(i) && !(announced & (1u << i))) { triggerRecharge(i); break; }
    // ---- input in the map
    if (mode == M_MAP) {
        int hov = moved ? pickGalaxy(mp.x, mp.y) : -1; if (hov >= 0 && hov != sel) { sel = hov; keyNav = false; }
        if (IsKeyPressed(KEY_LEFT) || IsKeyPressed(KEY_UP)) { sel = (sel + nG - 1) % nG; keyNav = true; } if (IsKeyPressed(KEY_RIGHT) || IsKeyPressed(KEY_DOWN)) { sel = (sel + 1) % nG; keyNav = true; }
        if (sel != hotPrev) { sfx::play(sfx::S_HOVER, 0.45f); hotPrev = sel; }
        bool click = IsMouseButtonPressed(MOUSE_BUTTON_LEFT) && !gUiConsumed && pickGalaxy(mp.x, mp.y) == sel && sel >= 0 && mp.y > vb.y + 100;
        if (click || IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_KP_ENTER)) selectGalaxy(sel);
        if (IsKeyPressed(KEY_ESCAPE) && !escUsed) { screen = S_MENU; }
    }
    if (IsKeyPressed(KEY_M)) { sfx::enabled() = !sfx::enabled(); saveGame(); }
    // ---- ship kinematics
    Cam cam = {vb.x + vb.width / 2, vb.y + vb.height / 2, 1, 0, 0}; float uu = mode == M_PLANETS ? 1.0f : (mode == M_MAP || mode == M_TRAVEL || mode == M_DENIED ? 0.0f : u);
    shipLen = clampf(G[0].R * 0.50f, 32, 60); float sx0, sy0; parkPos(shipAt, sx0, sy0); float bob = 4 * std::sin(T * 1.7f);
    shipX = sx0; shipY = sy0 + bob; headAng += (-0.12f + 0.07f * std::sin(T * 1.1f) - headAng) * clampf(dt * 5, 0, 1); shipThrust = 0.14f + 0.04f * std::sin(T * 3); shipSpeed = 0; shipFade = 1; float kc = 0; denyShake = 0;
    if (mode == M_ENTER || mode == M_EXIT || mode == M_PLANETS) { shipFade = shipAt == tgt ? 1 - ease(uu / 0.2f) : 1 - ease(uu / 0.28f); }
    if (mode == M_TRAVEL || mode == M_DENIED) {
        int to = tgt; if (mode == M_DENIED) { to = frontier() + 1; if (to >= nG) to = nG - 1; } buildPath(P, shipAt, to);
        float d = 0, tf = 0; float wantHead = headAng; float x, y, a;
        if (mode == M_TRAVEL) {
            float ph = sat((u - 0.14f) / 0.72f); d = P.len * ease(ph); shipSpeed = 6 * ph * (1 - ph) / 1.5f; kc = bump(u, 0.0f, 1.0f, 0.14f, 0.14f);
            tf = u < 0.14f ? ease(u / 0.14f) * 0.5f : 0.5f + 0.5f * shipSpeed; if (u > 0.86f) tf = lerp(0.5f, 0.15f, ease((u - 0.86f) / 0.14f)) * (0.3f + shipSpeed);
            pathAt(P, d, x, y, a); wantHead = a; shipX = x; shipY = y + (u < 0.14f ? bob * (1 - u / 0.14f) : 0) + (u > 0.97f ? bob * 0.5f : 0);
            if (crossed(0.14f)) sfx::play(sfx::S_WHOOSH, 0.9f); if (crossed(0.90f)) { sfx::play(sfx::S_CHIME, 0.8f); }
        } else {
            float D = lerp(P.leave[frontier()], P.arrive[frontier() + 1 < nG ? frontier() + 1 : frontier()], 0.5f); if (D < 1) D = P.len * 0.4f; kc = bump(u, 0.0f, 1.0f, 0.12f, 0.12f);
            float sput = bump(u, 0.25f, 0.50f, 0.04f, 0.10f);
            if (u < 0.56f) { d = D * ease((u - 0.07f) / 0.33f); shipSpeed = u < 0.07f ? 0 : 6 * sat((u - 0.07f) / 0.33f) * (1 - sat((u - 0.07f) / 0.33f)) / 1.5f; } else { float ph = sat((u - 0.56f) / 0.36f); d = D * (1 - ease(ph)); shipSpeed = 0.5f * 6 * ph * (1 - ph) / 1.5f; }
            pathAt(P, d, x, y, a); float turn = ease((u - 0.46f) / 0.12f); wantHead = a + PI * turn; shipX = x; shipY = y + bob * (u < 0.07f || u > 0.9f ? 1.0f : 0.3f);
            tf = u < 0.07f ? ease(u / 0.07f) * 0.6f : (u < 0.25f ? 0.7f : (u < 0.46f ? 0.75f * (1 - ease((u - 0.25f) / 0.21f)) * (hash((int)(T * 16)) < 0.4f ? 0.15f : 1.0f) : (u < 0.56f ? 0.08f : 0.35f)));
            denyShake = sput; if (u >= 0.28f && u < 0.64f) { /* alarm */ }
            if (crossed(0.25f)) sfx::play(sfx::S_SPUTTER, 1.0f); if (crossed(0.38f)) sfx::play(sfx::S_SPUTTER, 0.8f, 0.85f); if (crossed(0.28f)) sfx::play(sfx::S_ALARM, 0.9f); if (crossed(0.34f)) sfx::play(sfx::S_DENIED, 0.9f);
            if (u > 0.5f && u < 0.54f) denyShake = 0.4f; shipX += 0; }
        float dh = wantHead - headAng; while (dh > PI) dh -= TAU; while (dh < -PI) dh += TAU; headAng += dh * clampf(dt * (mode == M_DENIED ? 6.0f : 9.0f), 0, 1); shipThrust = tf; shipFade = 1;
        float zoom = lerp(1.0f, 1.9f, ease(kc)); cam.z = zoom; cam.cx = lerp(vb.x + vb.width / 2, shipX, ease(kc)); cam.cy = lerp(vb.y + vb.height / 2, shipY, ease(kc));
        float amp = (mode == M_TRAVEL ? 3.5f * shipSpeed : 2.5f * denyShake) * ease(kc); int n = (int)(T * 50); cam.shx = (hash(n) - 0.5f) * 2 * amp; cam.shy = (hash(n + 17) - 0.5f) * 2 * amp;
        sfx::engine(mode == M_TRAVEL ? 0.25f + 0.75f * shipThrust : 0.2f + 0.5f * shipThrust);
    } else sfx::engine(0);
    // ---- engine particles (world space, so the trail stays behind in the world)
    if (shipFade > 0.2f && shipThrust > 0.12f && !freeze) { float zz = cam.z; int cnt = (int)(shipThrust * dt * 160 + hash((int)(T * 60)) ); float cs = std::cos(headAng), sn = std::sin(headAng);
        for (int k = 0; k < cnt; ++k) { float e = (k & 1) ? 1.0f : -1.0f; float bx = shipX - cs * shipLen * 0.46f / zz - sn * e * shipLen * 0.085f / zz, by = shipY - sn * shipLen * 0.46f / zz + cs * e * shipLen * 0.085f / zz;
            float sp = 30 + 70 * shipThrust; emit(bx, by, -cs * sp + (hash((int)(T * 91) + k) - 0.5f) * 30, -sn * sp + (hash((int)(T * 73) + k * 3) - 0.5f) * 30, 0.45f + 0.5f * hash((int)(T * 57) + k), 5 + 5 * shipThrust, k % 3 ? Color{255, 170, 80, 255} : Color{120, 220, 255, 255}); } }
    updateSparks(dt);
    if (cine && mode != M_TRAVEL && mode != M_DENIED) { float w = ease((u - 0.06f) / 0.30f) * (1 - ease((u - 0.60f) / 0.30f)); cam.z = std::pow(16.0f, easeInOut(sat(u / 0.62f))); float kk = ease(u / 0.35f); cam.cx = lerp(vb.x + vb.width / 2, G[tgt].x, kk); cam.cy = lerp(vb.y + vb.height / 2, G[tgt].y, kk); int n = (int)(T * 50); cam.shx = (hash(n) - 0.5f) * 10 * w; cam.shy = (hash(n + 5) - 0.5f) * 10 * w;
        if (mode == M_ENTER && crossed(0.50f)) sfx::play(sfx::S_BOOM, 0.8f); if (mode == M_EXIT && uPrev > 0.52f && u <= 0.52f) sfx::play(sfx::S_BOOM, 0.7f); }
    else if (mode == M_PLANETS) { cam.z = std::pow(16.0f, 1.0f); cam.cx = G[tgt].x; cam.cy = G[tgt].y; }
    sfx::musicTarget(0.55f);
    // ---- draw
    int A = (mode == M_ENTER || mode == M_EXIT || mode == M_PLANETS) ? tgt : -1; if (mode == M_TRAVEL || mode == M_DENIED) A = -1;
    drawScene(vb, cam, uu, A, mode == M_MAP);
    // ---- labels under the galaxies (UI pass, screen positions come from the camera)
    float labA = mode == M_MAP || mode == M_TRAVEL || mode == M_DENIED ? 1.0f : 1 - ease(uu / 0.2f);
    if (labA > 0.01f && (mode == M_MAP || cine)) for (int i = 0; i < nG; ++i) {
        float X, Y; fx::toScreen(G[i].x, G[i].y, X, Y); float R = G[i].R * cam.z * (1 + 0.09f * G[i].hot), ly = Y + R * 1.28f + 4 * std::sin(T * 1.2f + i); ActInfo ai = info(i + 1); bool un = unlocked(i), comp = ai.tot > 0 && ai.done == ai.tot;
        if (X < vb.x - 80 || X > vb.x + vb.width + 80 || ly > vb.y + vb.height + 80 || ly < vb.y - 80) continue;
        Color ac = un ? G[i].st.a : Color{150, 156, 184, 255}; std::snprintf(b, sizeof b, "ACT %d", i + 1); float tw = txtSpW(b, 13, 3); txtSp(b, X - tw / 2, ly, 13, 3, Fade(ac, labA)); txtC(gName(i), X, ly + 28, 14, Fade(un ? C_TXT : Color{130, 136, 164, 255}, labA));
        pill(X, ly + 50, comp ? "COMPLETED" : (un ? "UNLOCKED" : "LOCKED"), comp ? Color{255, 210, 90, 255} : (un ? Color{80, 220, 255, 255} : Color{236, 138, 84, 255}), labA);
    }
    // ---- HUD + tooltips
    float hudA = mode == M_MAP ? 1.0f : (mode == M_ENTER || mode == M_EXIT ? 1 - ease(uu / 0.2f) : (mode == M_TRAVEL || mode == M_DENIED ? 0.6f : 0.0f));
    if (hudA > 0.01f) { headerMap(vb, hudA); if (screen == S_MENU) { EndFullView(); return; } }
    if (mode == M_MAP && sel >= 0) {
        int g = sel; float X = G[g].x, Y = G[g].y; ActInfo ai = info(g + 1); bool un = unlocked(g), comp = ai.tot > 0 && ai.done == ai.tot; char l1[64], l2[64], l3[96], hd[64];
        std::snprintf(hd, sizeof hd, "ACT %d: %s", g + 1, gName(g)); std::snprintf(l1, sizeof l1, "Levels cleared: %d / %d      Stars: %d / %d", ai.done, ai.tot, ai.stars, ai.tot * 3);
        if (ai.best > 0) std::snprintf(l2, sizeof l2, "Best score: %d", ai.best); else std::snprintf(l2, sizeof l2, "Best score: --");
        if (un) std::snprintf(l3, sizeof l3, comp ? "COMPLETED - click to revisit" : "UNLOCKED - click to enter"); else { int pa = g; ActInfo pi = info(pa); std::snprintf(l3, sizeof l3, "LOCKED - clear Act %d to refuel (%d / %d)", pa, pi.done, pi.tot); }
        const char* bl = G[g].st.blurb[0] ? G[g].st.blurb : "A new sector of the vault network."; tooltip(vb, true, X, Y, G[g].R * 1.2f, hd, un ? G[g].st.a : Color{236, 138, 84, 255}, gTopic(g), bl, l1, l2, l3, un ? Color{80, 220, 255, 255} : Color{236, 138, 84, 255});
    }
    // locked-attempt message
    if (mode == M_DENIED) {
        float a = bump(u, 0.34f, 0.88f, 0.05f, 0.08f); if (a > 0.01f) { float w = 660, h = 104, cx = vb.x + vb.width / 2, cy = vb.y + vb.height * 0.80f; Rectangle r = {cx - w / 2, cy - h / 2, w, h}; float pl = 0.5f + 0.5f * std::sin(T * 9);
            rrect({r.x + 3, r.y + 6, r.width, r.height}, 14, Fade(Color{0, 0, 0, 140}, a)); rrect(r, 14, Fade(Color{40, 8, 10, 235}, a)); rrectLines(r, 14, 2, Fade(Color{255, 70, 60, 255}, a * (0.6f + 0.4f * pl)));
            drawWarning(r.x + 56, cy, 24, a); txt("FUEL INSUFFICIENT.", r.x + 108, cy - 28, 28, Fade(Color{255, 110, 95, 255}, a)); txt("Complete the previous Act to refuel your ship.", r.x + 108, cy + 12, 17, Fade(Color{255, 225, 215, 255}, a)); }
    }
    if (rechargeIdx >= 0 && rechargeT > 0.8f && rechargeT < 3.6f) { float a = bump(rechargeT, 0.8f, 3.6f, 0.3f, 0.6f); float cx = vb.x + vb.width / 2, cy = vb.y + 118; pill(cx, cy, "FUEL RECHARGED", Color{110, 255, 170, 255}, a); std::snprintf(b, sizeof b, "ACT %d  %s  UNLOCKED", rechargeIdx + 1, gName(rechargeIdx)); txtC(b, cx, cy + 24, 12, Fade(Color{190, 255, 215, 255}, a)); }
    // ---- planets screen UI
    if (mode == M_PLANETS || ((mode == M_ENTER || mode == M_EXIT) && uu > 0.8f)) {
        float pa = mode == M_PLANETS ? 1.0f : ease((uu - 0.8f) / 0.2f); if (mode == M_PLANETS) { planetsIn += dt * 2.0f; if (planetsIn > 1) planetsIn = 1; pa *= planetsIn < 1 ? planetsIn : 1.0f; }
        int g = tgt; int idx[16]; int K = actLevels(g + 1, idx); ActInfo ai = info(g + 1); Rectangle hp = {vb.x + 36, vb.y + 14, vb.width - 72, 72}; panel(hp, pa);
        Rectangle back = {hp.x + 14, vb.y + 28, 300, 44}; if (gbtn(back, "< BACK TO GALAXY MAP", C_CYAN, pa) && mode == M_PLANETS) startExit();
        std::snprintf(b, sizeof b, "ACT %d", g + 1); txtSp(b, back.x + 330, vb.y + 21, 30, 6, Fade(G[g].st.a, pa)); std::snprintf(b, sizeof b, "%s  -  %s  (%d/%d cleared, %d stars)", gName(g), gTopic(g), ai.done, ai.tot, ai.stars); txt(b, back.x + 330, vb.y + 58, 11, Fade(C_DIM, pa));
        Rectangle mb = {hp.x + hp.width - 126, vb.y + 30, 106, 40}; if (gbtn(mb, "MENU", C_GOLD, pa) && mode == M_PLANETS) { screen = S_MENU; mode = M_MAP; u = 0; EndFullView(); return; }
        phot = -1; if (mode == M_PLANETS) { for (int k = 0; k < K; ++k) { float dx = mp.x - PX[k], dy = mp.y - PY[k]; if (moved && dx * dx + dy * dy <= PR[k] * PR[k] * 2.2f) { phot = k; psel = k; keyNav = false; } }
            if (IsKeyPressed(KEY_LEFT) || IsKeyPressed(KEY_UP)) { psel = (psel + K - 1) % K; keyNav = true; } if (IsKeyPressed(KEY_RIGHT) || IsKeyPressed(KEY_DOWN)) { psel = (psel + 1) % K; keyNav = true; }
            if (psel >= 0 && psel < K && (keyNav || (moved ? phot >= 0 : false) || (phot < 0 && false))) phot = psel;
            if (phot < 0 && !keyNav) { for (int k = 0; k < K; ++k) { float dx = mp.x - PX[k], dy = mp.y - PY[k]; if (dx * dx + dy * dy <= PR[k] * PR[k] * 2.2f) phot = k; } }
            if (IsKeyPressed(KEY_ESCAPE) && !escUsed) startExit(); }
        for (int k = 0; k < K; ++k) { if (PS[k] < 0.5f) continue; int i = idx[k]; bool op = levelOpen(i); std::snprintf(b, sizeof b, "LEVEL %d", LEVELS[i].num); txtC(b, PX[k], PY[k] + PR[k] * 1.55f + 8, 12, Fade(op ? C_TXT : Color{130, 136, 164, 255}, pa));
            if (op) for (int q = 0; q < 3; ++q) starFx(PX[k] + (q - 1) * 17, PY[k] + PR[k] * 1.55f + 26, 5.5f, q < starsSaved[i]); }
        if (mode == M_PLANETS && phot >= 0 && phot < K) {
            int i = idx[phot]; bool op = levelOpen(i); char h2[96], s2[64], l1[64], l2[64], l3[64]; std::snprintf(h2, sizeof h2, "LEVEL %d: %s", LEVELS[i].num, LEVELS[i].title.c_str()); std::snprintf(s2, sizeof s2, "ACT %d  -  %s", g + 1, LEVELS[i].type.c_str());
            std::snprintf(l1, sizeof l1, "Stars: %d / 3", starsSaved[i]); if (bestScore[i] > 0) std::snprintf(l2, sizeof l2, "Best score: %d", bestScore[i]); else std::snprintf(l2, sizeof l2, "Best score: --");
            std::snprintf(l3, sizeof l3, "%s", !op ? "LOCKED - clear the previous level" : (starsSaved[i] > 0 ? "CLEARED - click to play again" : "READY - click to play"));
            tooltip(vb, false, PX[phot], PY[phot], PR[phot] * 1.4f, h2, G[g].st.a, s2, LEVELS[i].goal.c_str(), l1, l2, l3, op ? Color{80, 235, 150, 255} : Color{236, 138, 84, 255});
            if (!escUsed && !gUiConsumed && (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_KP_ENTER) || (IsMouseButtonPressed(MOUSE_BUTTON_LEFT) && (dxy(mp.x, mp.y, PX[phot], PY[phot]) <= PR[phot] * 1.5f)))) {
                if (op) { sfx::play(sfx::S_CLICK, 0.8f); startLevel(i); screen = S_BRIEF; gArr = 0.6f; } else { sfx::play(sfx::S_DENIED, 0.7f); } }
        }
    }
    // ---- bottom status bar
    { float ba = hudA > 0.01f ? hudA : (mode == M_PLANETS ? 1.0f : 0.0f); Rectangle sb = {vb.x, vb.y + vb.height - 36, vb.width, 36}; DrawRectangleRec(sb, Fade(Color{6, 8, 18, 215}, ba)); DrawRectangleRec({sb.x, sb.y, sb.width, 1}, Fade(C_CYAN, 0.85f * ba));
      std::snprintf(b, sizeof b, "> VAULT NETWORK // GALAXY MAP%s", std::fmod(T, 1.0f) < 0.5f ? "_" : " "); txt(b, sb.x + 56, sb.y + 11, 11, Fade(C_CYAN, 0.85f * ba));
      const char* hint = cine ? "Space / Esc: skip" : (mode == M_PLANETS ? "click a planet to start the level   -   arrows + Enter   -   Esc: back to the galaxy map" : "click a galaxy or use the arrow keys + Enter   -   M: sound on/off   -   Esc: menu");
      txtC(hint, sb.x + sb.width / 2, sb.y + 18, 11, Fade(Color{150, 158, 190, 230}, ba)); std::snprintf(b, sizeof b, "SOUND %s", sfx::enabled() ? "ON" : "OFF"); txt(b, sb.x + sb.width - 56 - MeasureText(b, 11), sb.y + 11, 11, Fade(C_DIM, ba)); }
    EndFullView();
}
}  // namespace gx

// ------------------------------------------------------------------ hooks used by main.cpp
static void galaxyFrame() { gx::frameAll(); }
static bool galaxyFlyNext(int curAct) {                  // after the last level of an Act: fly to the next galaxy (and enter it). Returns false if there is none.
    int g = curAct;                                      // galaxy index of act curAct+1
    if (!gx::on || g >= gx::nActs() || !actUnlocked(g + 1)) return false;
    gx::nG = 0; gx::shipAt = curAct - 1 < 0 ? 0 : curAct - 1; screen = S_SYSTEM; gx::mode = gx::M_MAP; gx::inited = true; gx::layout(ViewBounds()); gx::shipAt = curAct - 1; gx::startTravel(g, true); return true;
}
static std::string galaxySaveLine() {
    std::string s = "galaxy " + std::to_string(gx::on ? 1 : 0) + " " + std::to_string(gx::shipAt) + " " + std::to_string(gx::announced) + " " + std::to_string(sfx::enabled() ? 1 : 0) + "\nbest " + std::to_string(LEVELS.size());
    for (size_t i = 0; i < LEVELS.size(); ++i) s += " " + std::to_string(bestScore[i]); return s + "\n";
}
static void galaxyLoad(const std::string& s) {
    for (int i = 0; i < 128; ++i) bestScore[i] = 0;
    std::string g = lineWith(s, "galaxy"); size_t pos = 0; std::string t; long long v; int k = 0;
    while (nextTok(g, pos, t)) { if (parseInt(t, v)) { if (k == 0) gx::on = v != 0; else if (k == 1) gx::shipAt = (int)v; else if (k == 2) { gx::announced = (unsigned)v; gx::annLoaded = true; } else if (k == 3) sfx::enabled() = v != 0; } ++k; }
    std::string bs = lineWith(s, "best"); pos = 0; int i = -1; while (nextTok(bs, pos, t)) { if (i >= 0 && i < 128 && parseInt(t, v)) bestScore[i] = (int)v; ++i; }
}
static void galaxyResetProgress() { gx::shipAt = 0; gx::announced = 1; gx::annLoaded = true; gx::inited = false; for (int i = 0; i < 128; ++i) bestScore[i] = 0; }
