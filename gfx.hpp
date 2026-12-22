// gfx.hpp - Vault Heist presentation layer (SFML by default; raylib with -DUSE_RAYLIB). Depends on vault.hpp, never the other way round.
// Contains: palette, UI widgets, tween positions (PosMap), tree/heap layout, renderer,
// event-log animation controller (play / pause / step / scrub / replay).
#pragma once
#ifdef USE_RAYLIB
#include "raylib.h"
#else
#include "sfml_backend.hpp"
#endif
#include "vault.hpp"
#include <cstdio>
#include <cmath>
using namespace vh;
DS_DEFINE_ARRAY(FloatArray, float)
DS_DEFINE_ARRAY(CharArray, char)

// ------------------------------------------------------------------ window layout
const int WIN_W = 1280, WIN_H = 760;
const int HUD_H = 60, PANEL_X = 1000, BAR_Y = 704;
static float gPanelShift = 0;                     // how far the right-hand panel has slid out (0 = shown, 280 = hidden); the tree canvas grows into the space
inline Rectangle canvasRect() { return Rectangle{0, (float)HUD_H, PANEL_X + gPanelShift, (float)(BAR_Y - HUD_H)}; }
inline bool inCanvas(Vector2 p) { return CheckCollisionPointRec(p, canvasRect()); }

// ------------------------------------------------------------------ palette (colour is never the only signal)
const Color C_BG = {11, 13, 26, 255}, C_PANEL = {22, 26, 46, 255}, C_TXT = {236, 238, 250, 255},
            C_DIM = {142, 150, 184, 255}, C_GREEN = {82, 214, 128, 255}, C_YEL = {250, 210, 80, 255},
            C_RED = {240, 84, 92, 255}, C_BLUE = {92, 160, 255, 255}, C_GREY = {96, 100, 124, 255},
            C_GOLD = {255, 196, 64, 255}, C_NODE = {44, 52, 94, 255}, C_BTN = {48, 58, 108, 255},
            C_BTNH = {78, 98, 178, 255}, C_OFF = {32, 35, 54, 255},
            C_PANEL2 = {31, 36, 64, 255}, C_CYAN = {70, 218, 238, 255}, C_PURPLE = {150, 110, 255, 255}, C_EDGE = {88, 100, 150, 255};

#ifdef USE_RAYLIB
static Texture2D gRayTex[16]; static int gRayN = 0;
inline int LoadSprite(const char* p) { if (gRayN >= 16 || !FileExists(p)) return -1; gRayTex[gRayN] = LoadTexture(p); SetTextureFilter(gRayTex[gRayN], TEXTURE_FILTER_BILINEAR); return gRayN++; }
inline void DrawSprite(int id, float cx, float cy, float size, Color t) { if (id < 0 || id >= gRayN) return; Texture2D& tx = gRayTex[id]; DrawTexturePro(tx, {0, 0, (float)tx.width, (float)tx.height}, {cx - size / 2, cy - size / 2, size, size}, {0, 0}, 0, t); }
#endif
int gSkin[10] = {-1, -1, -1, -1, -1, -1, -1, -1, -1, -1};   // 0 = plain (blue) orb, 1..3 = shield orbs, 4..7 = orange warning frames, 8 = green "cleared" orb. -1 = art missing, circles are drawn instead
inline void loadSkins() { const char* f[10] = {"assets/orb_plain.png", "assets/orb_shield1.png", "assets/orb_shield2.png", "assets/orb_shield3.png", "assets/orb_warn1.png", "assets/orb_warn2.png", "assets/orb_warn3.png", "assets/orb_warn4.png", "assets/orb_clear.png", ""}; for (int i = 0; i < 9; ++i) gSkin[i] = LoadSprite(f[i]); }

// ------------------------------------------------------------------ node flags (set by the game logic / animator)
const int F_VISIT = 1, F_VISITED = 2, F_SKIP = 4, F_RESULT = 8, F_TARGET = 16, F_SEL = 32, F_BAD = 64, F_DONE = 128;
IntArray nflag;                                   // indexed by node id
inline int& flagOf(int id) { while ((int)nflag.size() <= id) nflag.push_back(0); return nflag[id]; }
inline void clearFlags() { for (size_t i = 0; i < nflag.size(); ++i) nflag[i] = 0; }
inline void flagSubtree(TreeNode* n, int f) { if (!n) return; flagOf(n->id) |= f; flagSubtree(n->left, f); flagSubtree(n->right, f); }

// ------------------------------------------------------------------ tweened positions
struct PosMap {
    FloatArray tx, ty, ax, ay; CharArray has;
    void ensure(int id) { while ((int)tx.size() <= id) { tx.push_back(0); ty.push_back(0); ax.push_back(0); ay.push_back(0); has.push_back(0); } }
    void target(int id, float x, float y, float fromX, float fromY) {
        ensure(id); tx[id] = x; ty[id] = y;
        if (!has[id]) { ax[id] = fromX; ay[id] = fromY; has[id] = 1; }
    }
    void step(float dt) {
        float k = 1.0f - std::exp(-12.0f * dt);
        for (size_t i = 0; i < tx.size(); ++i) if (has[i]) { ax[i] += (tx[i] - ax[i]) * k; ay[i] += (ty[i] - ay[i]) * k; }
    }
    void snapAll() { for (size_t i = 0; i < tx.size(); ++i) { ax[i] = tx[i]; ay[i] = ty[i]; } }
    void reset() { tx.clear(); ty.clear(); ax.clear(); ay.clear(); has.clear(); }
};
PosMap PM;                                        // tree nodes, keyed by node id
PosMap HM;                                        // heap tree-view, keyed by token id
PosMap AM;                                        // heap array-view, keyed by token id

static bool heapMode = false;                    // heap levels use the upper part of the canvas for the tree view
const float XSTEP = 56, YSTEP = 78, NR = 22;
static int gInIdx = 0; static float gMinX, gMaxX, gMinY, gMaxY;
static void layoutRec(TreeNode* n, int depth, TreeNode* par) {
    if (!n) return;
    layoutRec(n->left, depth + 1, n);
    float x = gInIdx * XSTEP, y = depth * YSTEP;
    float fx = x, fy = y;
    if (par) { PM.ensure(par->id); if (PM.has[par->id]) { fx = PM.ax[par->id]; fy = PM.ay[par->id]; } }
    PM.target(n->id, x, y, fx, fy);
    if (x < gMinX) gMinX = x; if (x > gMaxX) gMaxX = x; if (y < gMinY) gMinY = y; if (y > gMaxY) gMaxY = y;
    ++gInIdx;
    layoutRec(n->right, depth + 1, n);
}
inline void layoutTree(TreeNode* root) {         // LayoutEngine: x = inorder rank, y = depth
    heapMode = false; gInIdx = 0; gMinX = 1e9f; gMaxX = -1e9f; gMinY = 1e9f; gMaxY = -1e9f;
    if (root) PM.ensure(root->id);
    if (root && !PM.has[root->id]) { PM.target(root->id, 0, 0, 0, 0); }
    layoutRec(root, 0, nullptr);
    if (!root) { gMinX = gMaxX = gMinY = gMaxY = 0; }
}

// ------------------------------------------------------------------ camera
Camera2D cam = {{500, 380}, {0, 0}, 0, 1};
inline void fitCamera() {
    Rectangle c = canvasRect(); if (heapMode) c.height = 470;
    float w = gMaxX - gMinX + 120, h = gMaxY - gMinY + 160;
    float z = std::fmin(c.width / w, c.height / h);
    if (z > 1.3f) z = 1.3f; if (z < 0.1f) z = 0.1f;
    cam.zoom = z; cam.offset = {c.x + c.width / 2, c.y + c.height / 2};
    cam.target = {(gMinX + gMaxX) / 2, (gMinY + gMaxY) / 2};
}
static bool gPanning = false;
inline void updateCamera() {                     // wheel zoom (about the cursor) + drag background to pan
    Vector2 m = GetMousePosition();
    float w = GetMouseWheelMove();
    if (w != 0 && inCanvas(m)) {
        Vector2 before = GetScreenToWorld2D(m, cam);
        cam.zoom *= (w > 0) ? 1.12f : 0.89f;
        if (cam.zoom < 0.08f) cam.zoom = 0.08f; if (cam.zoom > 3.0f) cam.zoom = 3.0f;
        Vector2 after = GetScreenToWorld2D(m, cam);
        cam.target.x += before.x - after.x; cam.target.y += before.y - after.y;
    }
    if ((IsMouseButtonDown(MOUSE_BUTTON_RIGHT) || IsMouseButtonDown(MOUSE_BUTTON_MIDDLE)) && inCanvas(m)) {
        Vector2 d = GetMouseDelta(); cam.target.x -= d.x / cam.zoom; cam.target.y -= d.y / cam.zoom;
    }
}

// ------------------------------------------------------------------ small UI toolkit (immediate mode)
inline void txt(const char* s, float x, float y, int sz, Color c) { DrawText(s, (int)x, (int)y, sz, c); }
inline void txtC(const char* s, float cx, float cy, int sz, Color c) { int w = MeasureText(s, sz); DrawText(s, (int)(cx - w / 2), (int)(cy - sz / 2), sz, c); }
static bool gUiConsumed = false;                  // set when a button took this frame's click
// ---- style helpers (built only from the 6 basic draw calls, so they work on SFML and raylib alike)
inline Color lerpC(Color a, Color b, float t) { return Color{(unsigned char)(a.r + (b.r - a.r) * t), (unsigned char)(a.g + (b.g - a.g) * t), (unsigned char)(a.b + (b.b - a.b) * t), (unsigned char)(a.a + (b.a - a.a) * t)}; }
inline void gradV(Rectangle r, Color top, Color bot, int step = 4) {      // vertical gradient made of thin strips
    for (float y = 0; y < r.height; y += step) { float h = (y + step > r.height) ? r.height - y : (float)step; DrawRectangleRec({r.x, r.y + y, r.width, h}, lerpC(top, bot, (y + h / 2) / r.height)); }
}
inline void rrect(Rectangle r, float rad, Color c) {                       // filled rounded rectangle (non-overlapping parts, alpha safe)
    if (rad > r.height / 2) rad = r.height / 2; if (rad > r.width / 2) rad = r.width / 2; if (rad < 1) { DrawRectangleRec(r, c); return; }
    DrawRectangleRec({r.x + rad, r.y, r.width - 2 * rad, r.height}, c);
    DrawRectangleRec({r.x, r.y + rad, rad, r.height - 2 * rad}, c); DrawRectangleRec({r.x + r.width - rad, r.y + rad, rad, r.height - 2 * rad}, c);
    DrawRing({r.x + rad, r.y + rad}, 0, rad, 180, 270, 10, c); DrawRing({r.x + r.width - rad, r.y + rad}, 0, rad, 270, 360, 10, c);
    DrawRing({r.x + r.width - rad, r.y + r.height - rad}, 0, rad, 0, 90, 10, c); DrawRing({r.x + rad, r.y + r.height - rad}, 0, rad, 90, 180, 10, c);
}
inline void rrectLines(Rectangle r, float rad, float t, Color c) {         // rounded outline
    if (rad > r.height / 2) rad = r.height / 2; if (rad > r.width / 2) rad = r.width / 2;
    DrawRectangleRec({r.x + rad, r.y, r.width - 2 * rad, t}, c); DrawRectangleRec({r.x + rad, r.y + r.height - t, r.width - 2 * rad, t}, c);
    DrawRectangleRec({r.x, r.y + rad, t, r.height - 2 * rad}, c); DrawRectangleRec({r.x + r.width - t, r.y + rad, t, r.height - 2 * rad}, c);
    DrawRing({r.x + rad, r.y + rad}, rad - t, rad, 180, 270, 10, c); DrawRing({r.x + r.width - rad, r.y + rad}, rad - t, rad, 270, 360, 10, c);
    DrawRing({r.x + r.width - rad, r.y + r.height - rad}, rad - t, rad, 0, 90, 10, c); DrawRing({r.x + rad, r.y + r.height - rad}, rad - t, rad, 90, 180, 10, c);
}
inline void glow(Vector2 p, float r, Color c, int layers = 6, float strength = 0.16f) {   // soft halo: stacked translucent discs
    for (int i = layers; i >= 1; --i) DrawCircleV(p, r + i * 3.0f, Fade(c, strength * (layers - i + 1) / layers));
}
inline void cardBox(Rectangle r, const char* title, Color accent = C_GOLD) {              // translucent panel: soft shadow, glassy title strip, glowing accent border
    rrect({r.x + 2, r.y + 4, r.width, r.height}, 12, Color{0, 0, 0, 80});
    rrect(r, 12, Color{14, 19, 40, 228});
    gradV({r.x + 10, r.y + 2, r.width - 20, 26}, Color{50, 68, 118, 110}, Color{50, 68, 118, 0}, 2);
    DrawRectangleRec({r.x + 12, r.y + 27, 34, 2}, accent);
    rrectLines({r.x - 2, r.y - 2, r.width + 4, r.height + 4}, 14, 2, Fade(accent, 0.10f));
    rrectLines(r, 12, 1, Fade(accent, 0.55f));
    if (title && title[0]) txt(title, r.x + 12, r.y + 8, 13, accent);
}

// ---- circuitry backdrop: a fixed set of 45-degree traces with pads and slow data pulses running along them
struct CircuitTrace { float x[6], y[6], cum[6]; int n; float len, speed, phase; };
static CircuitTrace gTr[30]; static bool gTrInit = false;
static void initCircuits() {
    unsigned s = 20260612u; gTrInit = true;
    const float DX[8] = {1, 0.7071f, 0, -0.7071f, -1, -0.7071f, 0, 0.7071f}, DY[8] = {0, 0.7071f, 1, 0.7071f, 0, -0.7071f, -1, -0.7071f};
    for (int i = 0; i < 30; ++i) {
        CircuitTrace& t = gTr[i];
        s = s * 1664525u + 1013904223u; float x = (float)((s >> 8) % (WIN_W / 32)) * 32;
        s = s * 1664525u + 1013904223u; float y = (float)((s >> 8) % (WIN_H / 32)) * 32;
        s = s * 1664525u + 1013904223u; int dir = (int)((s >> 8) % 4) * 2;                 // start axis-aligned
        t.n = 1; t.x[0] = x; t.y[0] = y; t.cum[0] = 0; float cl = 0;
        for (int k = 1; k < 5; ++k) {
            s = s * 1664525u + 1013904223u; float len = (float)(2 + (s >> 8) % 5) * 32;
            s = s * 1664525u + 1013904223u; if (k > 1) dir = (dir + (((s >> 8) & 1) ? 1 : 7)) & 7;      // bend by 45 degrees
            x += DX[dir] * len; y += DY[dir] * len; cl += len;
            t.x[k] = x; t.y[k] = y; t.cum[k] = cl; t.n = k + 1;
        }
        t.len = cl; s = s * 1664525u + 1013904223u; t.speed = 26.0f + (float)((s >> 8) % 40);
        s = s * 1664525u + 1013904223u; t.phase = (float)((s >> 8) % 1000) / 1000.0f * (cl + 160);
    }
}
inline void drawCircuits(float tm) {
    if (!gTrInit) initCircuits();
    for (int i = 0; i < 30; ++i) {
        CircuitTrace& t = gTr[i];
        for (int k = 0; k + 1 < t.n; ++k) DrawLineEx({t.x[k], t.y[k]}, {t.x[k + 1], t.y[k + 1]}, 1.5f, Color{90, 140, 235, 17});
        DrawRing({t.x[0], t.y[0]}, 2.5f, 4.0f, 0, 360, 12, Color{90, 150, 245, 36}); DrawRing({t.x[t.n - 1], t.y[t.n - 1]}, 2.5f, 4.0f, 0, 360, 12, Color{90, 150, 245, 36});
        float d = std::fmod(tm * t.speed + t.phase, t.len + 160.0f);                    // pulse position; > len means it is resting off the trace
        for (int j = 0; j < 4; ++j) {                                                     // head (j = 0) and a short fading tail
            float dd = d - j * 8.0f; if (dd < 0 || dd > t.len) continue;
            int k = 0; while (k + 2 < t.n && dd > t.cum[k + 1]) ++k;
            float seg = t.cum[k + 1] - t.cum[k], u = seg > 0 ? (dd - t.cum[k]) / seg : 0;
            Vector2 p = {t.x[k] + (t.x[k + 1] - t.x[k]) * u, t.y[k] + (t.y[k + 1] - t.y[k]) * u};
            if (j == 0) { DrawCircleV(p, 5.5f, Color{70, 218, 238, 14}); DrawCircleV(p, 2.2f, Color{140, 240, 255, 95}); }
            else DrawCircleV(p, 1.6f, Color{100, 220, 255, (unsigned char)(62 - j * 15)});
        }
    }
}
inline void drawBackdrop(float t) {                // animated vault-night backdrop: gradient + grid + circuitry + drifting dust
    gradV({0, 0, (float)WIN_W, (float)WIN_H}, Color{8, 11, 26, 255}, Color{22, 16, 44, 255}, 6);
    for (int x = 0; x < WIN_W; x += 64) DrawRectangleRec({(float)x, 0, 1, (float)WIN_H}, Color{120, 150, 230, 15});
    for (int y = 0; y < WIN_H; y += 64) DrawRectangleRec({0, (float)y, (float)WIN_W, 1}, Color{120, 150, 230, 15});
    drawCircuits(t);
    for (int i = 0; i < 46; ++i) {
        float fx = std::fmod(i * 97.13f + 31.0f, 1.0f) , seed = (float)((i * 7919) % 1000) / 1000.0f;
        float x = std::fmod(seed * WIN_W + t * (6 + i % 5 * 3), (float)WIN_W), y = WIN_H - std::fmod(seed * 977.0f + t * (10 + i % 7 * 4) + fx * 50, (float)WIN_H);
        float tw = 0.35f + 0.35f * std::sin(t * 1.5f + i); DrawCircleV({x, y}, 1.0f + (i % 3) * 0.7f, Fade(i % 4 == 0 ? C_GOLD : C_CYAN, 0.20f * tw + 0.05f));
    }
}
inline bool button(Rectangle r, const char* label, bool enabled = true, Color base = C_BTN) {
    Vector2 m = GetMousePosition(); bool hot = enabled && CheckCollisionPointRec(m, r); bool down = hot && IsMouseButtonDown(MOUSE_BUTTON_LEFT);
    float off = down ? 1.0f : 0.0f; Rectangle q = {r.x, r.y + off, r.width, r.height};
    if (enabled) rrect({r.x, r.y + 3, r.width, r.height}, 7, Color{0, 0, 0, 90});                      // drop shadow
    Color top = !enabled ? C_OFF : (hot ? lerpC(C_BTNH, WHITE, 0.10f) : lerpC(base, WHITE, 0.08f)), bot = !enabled ? Color{26, 28, 44, 255} : (hot ? C_BTNH : lerpC(base, BLACK, 0.18f));
    rrect(q, 7, bot); rrect({q.x, q.y, q.width, q.height * 0.55f}, 7, top);
    rrectLines(q, 7, hot ? 2.0f : 1.0f, !enabled ? Color{58, 60, 80, 255} : (hot ? C_CYAN : Color{110, 122, 180, 255}));
    txtC(label, q.x + q.width / 2, q.y + q.height / 2, 14, enabled ? C_TXT : C_GREY);
    if (hot && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) { gUiConsumed = true; return true; }
    return false;
}
inline float wrapText(const char* s, float x, float y, float w, int sz, Color c, bool draw = true) {   // word wrap; returns the y below the last line (draw=false just measures)
    std::string line, word; float yy = y; std::string all = s; all += ' ';
    for (size_t i = 0; i < all.size(); ++i) {
        char ch = all[i];
        if (ch == ' ' || ch == '\n') {
            std::string t = line.empty() ? word : line + " " + word;
            if (MeasureText(t.c_str(), sz) > w && !line.empty()) { if (draw) txt(line.c_str(), x, yy, sz, c); yy += sz + 3; line = word; }
            else line = t;
            word.clear();
            if (ch == '\n') { if (draw) txt(line.c_str(), x, yy, sz, c); yy += sz + 3; line.clear(); }
        } else word += ch;
    }
    if (!line.empty()) { if (draw) txt(line.c_str(), x, yy, sz, c); yy += sz + 3; }
    return yy;
}

static std::string inputBuf;
inline void pollTyping(bool allowMinus = false) {
    int ch;
    while ((ch = GetCharPressed()) != 0) { if ((ch >= '0' && ch <= '9' && inputBuf.size() < 6) || (allowMinus && ch == '-' && inputBuf.empty())) inputBuf += (char)ch; }
    if (IsKeyPressed(KEY_BACKSPACE) && !inputBuf.empty()) inputBuf.pop_back();
}
inline bool inputValue(int& out) { long long v; if (inputBuf.empty() || !parseInt(inputBuf, v)) return false; out = (int)v; return true; }

// ------------------------------------------------------------------ animation controller (EventLog playback)
EventArray anim; int animIdx = 0; bool animPlaying = false; float animT = 0; float animSpeed = 1.0f;
struct LogLine { std::string s; char k; float t; }; DS_DEFINE_ARRAY(LogLineArray, LogLine)   // k: 'i' info, 'g' good, 'b' bad / penalty, 'e' event or hint; t = level clock (seconds) when logged
LogLineArray logLines; float gLevelClock = 0;
int hlVisit = -1, hlSwapA = -1, hlSwapB = -1, hlHeapifyIdx = -1, hlHeapSize = -1, hlExtract = -1;
IntArray hiddenIds;                               // nodes whose INSERT event has not played yet
struct Ghost { float x, y, t; }; DS_DEFINE_ARRAY(GhostArray, Ghost) GhostArray ghosts;
NodeArray byId;                              // id -> node (rebuilt after every operation)
std::string animCaption;
inline TreeNode* nodeById(int id) { return (id >= 0 && id < (int)byId.size()) ? byId[id] : nullptr; }
inline void rebuildIndex(const BinaryTree& t) {
    byId.clear(); NodeArray all = t.levelOrder();
    int mx = 0; for (size_t i = 0; i < all.size(); ++i) if (all[i]->id > mx) mx = all[i]->id;
    for (int i = 0; i <= mx; ++i) byId.push_back(nullptr);
    for (size_t i = 0; i < all.size(); ++i) byId[all[i]->id] = all[i];
}
inline bool isHidden(int id) { for (size_t i = 0; i < hiddenIds.size(); ++i) if (hiddenIds[i] == id) return true; return false; }
inline void unhide(int id) { for (size_t i = 0; i < hiddenIds.size(); ++i) if (hiddenIds[i] == id) { hiddenIds[i] = hiddenIds.back(); hiddenIds.pop_back(); return; } }

inline void logPush(const std::string& s, char kind = 'i') {
    LogLine l; l.s = s; l.k = kind; l.t = gLevelClock; logLines.push_back(l);
    if (logLines.size() > 400) { LogLineArray t; for (size_t i = 200; i < logLines.size(); ++i) t.push_back(logLines[i]); logLines = t; }
}

inline void applyEventVisual(const Event& e) {
    logPush(EventLog::describe(e));
    switch (e.type) {
        case Ev::VISIT: hlVisit = e.a; flagOf(e.a) |= F_VISITED; animCaption = "visit room"; break;
        case Ev::COMPARE: animCaption = e.c < 0 ? "key < room: go left" : (e.c > 0 ? "key > room: go right" : "key == room: found / duplicate"); break;
        case Ev::INSERT: unhide(e.a); flagOf(e.a) |= F_RESULT; animCaption = "new room grows in"; break;
        case Ev::UNLINK: { if (e.a >= 0 && e.a < (int)PM.tx.size() && PM.has[e.a]) { Ghost g = {PM.ax[e.a], PM.ay[e.a], 1.0f}; ghosts.push_back(g); } animCaption = "room unlinked"; break; }
        case Ev::SWAP_VALUE: flagOf(e.a) |= F_SEL; flagOf(e.b) |= F_RESULT; animCaption = "value swap with inorder successor"; break;
        case Ev::ROTATE: { const char* n[] = {"LL (right rotation)", "RR (left rotation)", "LR (left then right)", "RL (right then left)"}; animCaption = std::string("rotate ") + n[e.a & 3]; flagOf(e.b) |= F_TARGET; break; }
        case Ev::BALANCE_ALERT: flagOf(e.a) |= F_BAD; animCaption = "balance violated"; break;
        case Ev::HIGHLIGHT_SUBTREE: { TreeNode* n = nodeById(e.a); if (n) { if (e.b == H_SKIPPED) flagSubtree(n, F_SKIP); else if (e.b == H_RESULT) flagOf(e.a) |= F_RESULT; else flagOf(e.a) |= F_VISITED; } break; }
        case Ev::HEAP_SWAP: hlSwapA = e.a; hlSwapB = e.b; animCaption = "swap array cells " + std::to_string(e.a) + " and " + std::to_string(e.b); break;
        case Ev::HEAPIFY_START: hlHeapifyIdx = e.a; hlHeapSize = e.b; animCaption = "heapify from index " + std::to_string(e.a); break;
        case Ev::HEAPIFY_DONE: hlHeapifyIdx = e.a; animCaption = "heap property restored"; break;
        case Ev::EXTRACT_MAX: hlExtract = e.b; animCaption = "extract max = " + std::to_string(e.a); break;
        case Ev::MARK_SORTED: animCaption = "value " + std::to_string(e.b) + " moves to sorted region"; break;
        case Ev::HEAP_SIZE_CHANGE: animCaption = "heap size " + std::to_string(e.a) + " -> " + std::to_string(e.b); hlHeapSize = e.b; break;
        case Ev::HEAP_BUILD: animCaption = "build max heap (bottom-up)"; break;
        case Ev::HEAP_SORT_COMPLETE: animCaption = "HEAP SORT COMPLETE"; break;
        default: break;
    }
}
inline void resetVisualState() { hlVisit = hlSwapA = hlSwapB = hlHeapifyIdx = hlHeapSize = hlExtract = -1; animCaption.clear(); }
inline void startAnim(const EventLog& lg, bool keepFlags = false) {
    anim = lg.events; animIdx = 0; animT = 0; animPlaying = anim.size() > 0;
    resetVisualState(); ghosts.clear();
    if (!keepFlags) clearFlags();
    hiddenIds.clear();
    for (size_t i = 0; i < anim.size(); ++i) if (anim[i].type == Ev::INSERT) hiddenIds.push_back(anim[i].a);
}
inline void recomputeToIdx(int idx) {            // scrubbing: rebuild highlight state from events [0, idx)
    clearFlags(); resetVisualState(); hiddenIds.clear(); ghosts.clear();
    for (size_t i = 0; i < anim.size(); ++i) if (anim[i].type == Ev::INSERT) hiddenIds.push_back(anim[i].a);
    LogLineArray keep = logLines;
    for (int i = 0; i < idx && i < (int)anim.size(); ++i) applyEventVisual(anim[i]);
    logLines = keep;
    animIdx = idx;
}
inline void replayAnim() { if (anim.empty()) return; recomputeToIdx(0); animPlaying = true; animT = 0; }
inline bool animBusy() { return animPlaying && animIdx < (int)anim.size(); }
inline void updateAnim(float dt) {
    for (size_t i = 0; i < ghosts.size(); ++i) ghosts[i].t -= dt * 1.5f;
    if (animPlaying) {
        animT += dt * animSpeed;
        if (animT >= 0.42f) { animT = 0; if (animIdx < (int)anim.size()) { applyEventVisual(anim[animIdx]); ++animIdx; } if (animIdx >= (int)anim.size()) { animPlaying = false; hiddenIds.clear(); } }
    }
}
inline void animStepForward() { animPlaying = false; if (animIdx < (int)anim.size()) { applyEventVisual(anim[animIdx]); ++animIdx; } if (animIdx >= (int)anim.size()) hiddenIds.clear(); }
inline void animStepBack() { animPlaying = false; if (animIdx > 0) recomputeToIdx(animIdx - 1); }

// ------------------------------------------------------------------ renderer: trees
bool showBF = false, showSize = false, showHeight = false;
std::string overlayLabel[1];                      // unused placeholder to keep interface obvious
IntArray shownHeights;                            // heights typed by the player (Act 1.3), by node id (-1 = unknown)
inline int shownHeightOf(int id) { return (id < (int)shownHeights.size()) ? shownHeights[id] : -1; }

inline Vector2 nodePos(int id) { return Vector2{PM.ax[id], PM.ay[id]}; }
inline TreeNode* hitNode(const BinaryTree& t, Vector2 mouseScreen) {
    Vector2 w = GetScreenToWorld2D(mouseScreen, cam);
    NodeArray all = t.levelOrder();
    for (size_t i = 0; i < all.size(); ++i) {
        int id = all[i]->id; if (isHidden(id)) continue;
        float dx = w.x - PM.ax[id], dy = w.y - PM.ay[id];
        if (dx * dx + dy * dy <= (NR + 3) * (NR + 3)) return all[i];
    }
    return nullptr;
}
inline int pingFrame(int seed) {                 // ping-pong over the 3 shield frames: 1,2,3,2,1,2,3,2...
    int p = ((int)(GetTime() / 0.18) + seed) % 4; return 1 + (p == 3 ? 1 : p);
}
float gHintT = 0;                                 // seconds left of the hint overlay (bands / dashed subtree)
FloatArray gWrongT; IntArray gOrder;              // per node id: seconds left of the orange wrong-click flash / 1-based visit order (0 = not visited)
inline float& wrongOf(int id) { while ((int)gWrongT.size() <= id) gWrongT.push_back(0); return gWrongT[id]; }
inline int orderOf(int id) { return (id >= 0 && id < (int)gOrder.size()) ? gOrder[id] : 0; }
const float WRONG_DUR = 0.6f;
int gGlowId = -1;                                 // node that gets the animated "start here" glow (set by the level screen each frame)
inline unsigned hash2(unsigned a, unsigned b) { unsigned h = a * 2654435761u ^ (b + 0x9e3779b9u + (a << 6) + (a >> 2)); h ^= h >> 15; h *= 2246822519u; h ^= h >> 13; return h; }
inline float hashF(unsigned a, unsigned b) { return (float)(hash2(a, b) & 0xFFFF) / 65535.0f; }
inline void hueCols(int hue, Color& aura, Color& bolt, Color& core) {
    if (hue == 1) { aura = Color{60, 235, 150, 255}; bolt = Color{70, 255, 160, 255}; core = Color{215, 255, 230, 255}; }
    else if (hue == 2) { aura = Color{255, 150, 50, 255}; bolt = Color{255, 170, 60, 255}; core = Color{255, 240, 200, 255}; }
    else { aura = C_CYAN; bolt = Color{60, 200, 255, 255}; core = Color{215, 250, 255, 255}; }
}
inline void plasmaFx(float x, float y, int seed, float k, int hue = 0) {          // animated lightning filaments crackling inside an orb (k = intensity 0..1)
    if (cam.zoom < 0.25f || k <= 0) return;
    Color au, bo, co; hueCols(hue, au, bo, co);
    unsigned tick = (unsigned)(GetTime() * 10.0), slow = tick / 3; float R = NR - 3.0f; int nf = cam.zoom < 0.6f ? 2 : (cam.zoom < 0.8f ? 3 : 4);
    DrawCircleV({x, y}, NR * 0.78f, Fade(bo, 0.16f * k)); DrawCircleV({x, y}, NR * 0.45f, Fade(au, 0.14f * k));   // inner plasma core
    for (int f = 0; f < nf; ++f) {
        float a = hashF(seed * 7 + f, slow) * 6.2832f, px = x, py = y;
        for (int s = 1; s <= 5; ++s) {                                                   // jagged bolt from the core out to the glass
            float rr = R * s / 5.0f, aa = a + (hashF(seed * 13 + f * 5 + s, tick) - 0.5f) * 1.3f;
            float nx = x + std::cos(aa) * rr, ny = y + std::sin(aa) * rr;
            DrawLineEx({px, py}, {nx, ny}, 4.0f, Fade(bo, 0.13f * k));
            DrawLineEx({px, py}, {nx, ny}, 1.6f, Fade(co, 0.85f * k));
            px = nx; py = ny;
        }
        DrawCircleV({px, py}, 2.4f, Fade(au, 0.25f * k)); DrawCircleV({px, py}, 1.2f, Fade(WHITE, 0.95f * k));
    }
}
inline void nodeLabel(float x, float y, const char* s, bool dimText = false) {   // bold white number with a dark outline (and a faint plate) so it reads on any orb
    int sz = 16; Color ol = Color{2, 8, 22, 240}, fg = dimText ? Color{175, 180, 200, 255} : WHITE;
    DrawCircleV({x, y + 0.5f}, NR * 0.56f, Color{3, 10, 28, (unsigned char)(dimText ? 50 : 70)});
    const float ox[4] = {-1, 2, 0, 1}, oy[4] = {0, 0, -1, 1};
    for (int i = 0; i < 4; ++i) txtC(s, x + ox[i], y + oy[i], sz, ol);
    txtC(s, x, y, sz, fg); txtC(s, x + 1, y, sz, fg);                                  // drawn twice, 1px apart = bold
}
inline void nodeBody(float x, float y, Color fill, Color ring, float th, bool lit, int skin = 0, Color tint = WHITE, float fx = 1.0f, int hue = 0) {    // shared by trees and heaps (fx = 0 turns the glow/plasma off, e.g. skipped rooms)
    int sp = (skin >= 0 && skin < 10) ? gSkin[skin] : -1;
    DrawCircleV({x + 2, y + 5}, NR, Color{0, 0, 0, 90});                                  // soft shadow
    Color hA, hB, hC; hueCols(hue, hA, hB, hC);
    if (fx > 0) glow({x, y}, NR, lit ? ring : hA, 4, lit ? 0.22f : 0.07f * fx);        // aura: resting orbs glow faintly cyan
    if (sp >= 0) {                                                                         // art orb: state shown by glow, ring and tint
        DrawSprite(sp, x, y, NR * 2 + 16, tint);
        plasmaFx(x, y, (int)(x * 3.1f + y * 7.7f), skin == 0 ? fx : 0.8f * fx, hue);      // lightning in every orb (shield orbs a touch calmer)
        if (fx > 0) { DrawRing({x, y}, NR - 6, NR - 4, 200, 262, 16, Color{255, 255, 255, (unsigned char)(70 * fx)}); DrawCircleV({x - NR * 0.42f, y - NR * 0.5f}, 2.4f, Color{255, 255, 255, (unsigned char)(120 * fx)}); }   // glass highlight
        if (!(ring.r == C_EDGE.r && ring.g == C_EDGE.g && ring.b == C_EDGE.b)) DrawRing({x, y}, NR + 2, NR + 2 + th, 0, 360, 40, ring);
        return;
    }
    DrawCircleV({x, y}, NR, lerpC(fill, BLACK, 0.25f)); DrawCircleV({x, y - 1.5f}, NR - 2, fill);   // fallback: drawn circle
    DrawCircleV({x - NR * 0.28f, y - NR * 0.34f}, NR * 0.42f, Color{255, 255, 255, 22});
    DrawRing({x, y}, NR - th, NR, 0, 360, 40, ring);
}
inline void drawOneNode(TreeNode* n, bool hover) {
    int id = n->id, f = flagOf(id); float x = PM.ax[id], y = PM.ay[id];
    float wt = (id < (int)gWrongT.size()) ? gWrongT[id] : 0; bool wrong = wt > 0;           // wrong click: orange orb that shakes for WRONG_DUR seconds
    if (wrong) x += std::sin((WRONG_DUR - wt) * 75.0f) * 4.0f * (wt / WRONG_DUR);
    Color fill = C_NODE, ring = C_EDGE; float th = 2;
    if (f & F_VISITED) ring = C_BLUE;
    if (f & F_SKIP) { fill = C_GREY; ring = C_OFF; }
    if (f & F_RESULT) ring = C_GOLD;
    if (f & F_DONE) { fill = Color{34, 120, 78, 255}; ring = Color{60, 220, 140, 255}; }            // cleared = green
    if (f & F_VISIT || id == hlVisit) { fill = C_BLUE; th = 3; }
    if (f & F_TARGET) { ring = C_GOLD; th = 4; }
    if (f & F_SEL) { ring = WHITE; th = 4; }
    if (f & F_BAD) { ring = C_RED; th = 4; }
    if (wrong) { ring = Color{255, 150, 50, 255}; th = 3; }
    bool lit = (f & (F_VISIT | F_TARGET | F_SEL | F_BAD | F_RESULT)) || id == hlVisit || wrong;
    if (lit && !(f & F_SKIP)) { float pulse = 0.5f + 0.5f * std::sin((float)GetTime() * 5.0f); DrawRing({x, y}, NR + 4 + pulse * 3, NR + 5 + pulse * 3, 0, 360, 36, Fade(ring, 0.55f - 0.3f * pulse)); }
    if (id == gGlowId) {                                                                   // "start here" glow: pulsing halo + three spinning arcs
        float tm = (float)GetTime(), pl = 0.5f + 0.5f * std::sin(tm * 3.0f);
        glow({x, y}, NR + 2, C_CYAN, 6, 0.09f + 0.08f * pl);
        for (int k = 0; k < 3; ++k) { float a = tm * 80.0f + k * 120.0f; DrawRing({x, y}, NR + 8, NR + 10.5f, a, a + 70, 14, Fade(C_CYAN, 0.9f)); }
        DrawRing({x, y}, NR + 13, NR + 14, 0, 360, 40, Fade(WHITE, 0.10f + 0.12f * pl));
    }
    int skinId = wrong ? 4 + (int)((WRONG_DUR - wt) * 16.0f) % 4 : ((f & F_DONE) ? 8 : 0), hue = wrong ? 2 : ((f & F_DONE) ? 1 : 0);
    nodeBody(x, y, fill, ring, th, lit && !(f & F_SKIP), skinId, (f & F_SKIP) ? Color{110, 112, 130, 170} : (wrong ? WHITE : ((f & F_VISIT || id == hlVisit) ? Color{170, 210, 255, 255} : ((f & F_DONE) ? Color{215, 238, 224, 255} : WHITE))), (f & F_SKIP) ? 0.25f : 1.0f, hue);
    if (hover) DrawRing({x, y}, NR + 2, NR + 4, 0, 360, 40, C_CYAN);
    char b[16]; std::snprintf(b, sizeof b, "%d", n->value); nodeLabel(x, y, b, (f & F_SKIP) != 0);
    if (f & F_SKIP) txtC("x", x + NR, y - NR, 12, C_DIM);                    // non-colour cue: skipped
    if (f & F_TARGET) txtC("*", x, y - NR - 8, 16, C_GOLD);                  // non-colour cue: target
    if (f & F_BAD) txtC("!", x + NR, y - NR, 16, C_RED);                     // non-colour cue: violation
    if (wrong) { rrect({x + NR * 0.5f, y - NR - 8, 18, 18}, 9, Color{255, 150, 50, 255}); txtC("!", x + NR * 0.5f + 9, y - NR + 1, 14, BLACK); }          // non-colour cue: wrong click
    int ord = orderOf(id);
    if ((f & F_DONE) && ord > 0 && !wrong) {                                                // cleared: visit-order pill on the corner
        char o[8]; std::snprintf(o, sizeof o, "%d", ord); float w = (float)MeasureText(o, 10) + 10; if (w < 18) w = 18;
        Rectangle pr = {x + NR * 0.45f, y - NR - 9, w, 17};
        rrect({pr.x, pr.y + 1.5f, pr.width, pr.height}, 8, Color{0, 0, 0, 110}); rrect(pr, 8, Color{12, 56, 38, 255}); rrectLines(pr, 8, 1.5f, Color{90, 240, 160, 255});
        txtC(o, pr.x + w / 2, pr.y + 8.5f, 10, Color{210, 255, 230, 255});
    }
    float ly = y + NR + 9;
    if (showBF) {
        int bf = AVLTree::balanceFactor(n); bool bad = bf > 1 || bf < -1;
        char s[24]; std::snprintf(s, sizeof s, "bf %+d%s", bf, bad ? " !" : ""); txtC(s, x, ly, 11, bad ? C_RED : (bf == 0 ? C_GREEN : C_YEL)); ly += 11;
    }
    if (showHeight) { char s[16]; std::snprintf(s, sizeof s, "h=%d", AVLTree::h(n)); txtC(s, x, ly, 11, C_DIM); ly += 11; }
    if (showSize) { char s[16]; std::snprintf(s, sizeof s, "s=%d", AVLTree::sz(n)); txtC(s, x, ly, 11, C_DIM); ly += 11; }
    int sh = shownHeightOf(id); if (sh >= 0) { char s[16]; std::snprintf(s, sizeof s, "h=%d", sh); txtC(s, x, ly, 11, C_GREEN); }
}
inline void drawTreeScene(const BinaryTree& t, TreeNode* hover) {
    BeginScissorMode((int)canvasRect().x, (int)canvasRect().y, (int)canvasRect().width, (int)canvasRect().height);
    BeginMode2D(cam);
    NodeArray all = t.levelOrder();
    for (size_t i = 0; i < all.size(); ++i) {                                        // edges first
        TreeNode* n = all[i]; if (isHidden(n->id)) continue;
        TreeNode* ch[2] = {n->left, n->right};
        for (int k = 0; k < 2; ++k) if (ch[k] && !isHidden(ch[k]->id)) {
            bool sk = (flagOf(ch[k]->id) & F_SKIP) != 0;
            Vector2 A = {PM.ax[n->id], PM.ay[n->id]}, B = {PM.ax[ch[k]->id], PM.ay[ch[k]->id]};
            if (sk) { DrawLineEx(A, B, 1.5f, C_OFF); continue; }
            DrawLineEx(A, B, 10.0f, Color{50, 140, 255, 18}); DrawLineEx(A, B, 5.0f, Color{70, 170, 255, 44}); DrawLineEx(A, B, 2.2f, Color{125, 200, 255, 235});   // glowing conduit
            float ph = std::fmod((float)GetTime() * 0.45f + hashF(ch[k]->id, 3), 1.0f); Vector2 P = {A.x + (B.x - A.x) * ph, A.y + (B.y - A.y) * ph};         // energy pulse parent -> child
            DrawCircleV(P, 4.5f, Color{150, 230, 255, 38}); DrawCircleV(P, 2.0f, Color{225, 250, 255, 230});
        }
    }
    for (size_t i = 0; i < ghosts.size(); ++i) if (ghosts[i].t > 0) {
        DrawRing({ghosts[i].x, ghosts[i].y}, NR - 2, NR, 0, 360, 30, Fade(C_RED, ghosts[i].t));
        txtC("gone", ghosts[i].x, ghosts[i].y, 10, Fade(C_RED, ghosts[i].t));
    }
    for (size_t i = 0; i < all.size(); ++i) if (!isHidden(all[i]->id)) drawOneNode(all[i], all[i] == hover);
    EndMode2D(); EndScissorMode();
    if (hover) {                                                                      // tooltip
        int depth = (int)t.pathTo(hover).size() - 1; char s[5][48];
        std::snprintf(s[0], 48, "key %d  (id %d)", hover->value, hover->id);
        std::snprintf(s[1], 48, "height %d   depth %d", BinaryTree::heightOf(hover), depth);
        std::snprintf(s[2], 48, "balance factor %+d", AVLTree::balanceFactor(hover));
        std::snprintf(s[3], 48, "subtree size %d", AVLTree::sz(hover) > 0 ? AVLTree::sz(hover) : (int)t.preorder().size());
        Vector2 m = GetMousePosition(); float bx = m.x + 16, by = m.y + 12; if (bx > PANEL_X - 190) bx = m.x - 200;
        rrect({bx + 2, by + 3, 180, 74}, 8, Color{0, 0, 0, 90}); rrect({bx, by, 180, 74}, 8, Color{14, 16, 32, 245}); rrectLines({bx, by, 180, 74}, 8, 1, C_CYAN);
        for (int i = 0; i < 4; ++i) txt(s[i], bx + 8, by + 6 + i * 16, 13, C_TXT);
    }
}

// ------------------------------------------------------------------ renderer: max heap (tree view + array view)
IntArray tok;                                     // token id per heap index (so swaps can be animated)
int hSel = -1, hHintA = -1, hHintB = -1;
inline void heapLayout(const MaxHeap& H) {
    heapMode = true; int n = (int)H.a.size(); int L = 1; while ((1 << L) - 1 < n) ++L;
    float w = (float)(1 << (L - 1)) * 62.0f; if (w < 300) w = 300;
    gMinX = 0; gMaxX = w; gMinY = 0; gMaxY = (L - 1) * YSTEP;
    for (int i = 0; i < n; ++i) {
        int lv = 0; while ((1 << (lv + 1)) - 1 <= i) ++lv;
        int p = i - ((1 << lv) - 1); float x = (p + 0.5f) / (float)(1 << lv) * w, y = lv * YSTEP;
        HM.target(tok[i], x, y, x, y);
    }
    float cw = 48; if (n * cw > PANEL_X - 40) cw = (PANEL_X - 40.0f) / n; if (cw > 56) cw = 56;
    float x0 = (PANEL_X - n * cw) / 2;
    for (int i = 0; i < n; ++i) AM.target(tok[i], x0 + i * cw + cw / 2, 600, x0 + i * cw + cw / 2, 600);
}
inline float arrayCellW(int n) { float cw = 48; if (n * cw > PANEL_X - 40) cw = (PANEL_X - 40.0f) / n; if (cw > 56) cw = 56; return cw; }
inline int heapHitTree(const MaxHeap& H, Vector2 m) {
    Vector2 w = GetScreenToWorld2D(m, cam);
    for (int i = 0; i < (int)H.a.size(); ++i) { float dx = w.x - HM.ax[tok[i]], dy = w.y - HM.ay[tok[i]]; if (dx * dx + dy * dy <= (NR + 4) * (NR + 4)) return i; }
    return -1;
}
inline int heapHitArray(const MaxHeap& H, Vector2 m) {
    int n = (int)H.a.size(); float cw = arrayCellW(n), x0 = (PANEL_X - n * cw) / 2;
    if (m.y < 574 || m.y > 626) return -1;
    int i = (int)((m.x - x0) / cw); return (m.x >= x0 && i >= 0 && i < n) ? i : -1;
}
inline void drawHeapScene(const MaxHeap& H) {
    int n = (int)H.a.size(); bool sortedExists = H.heapSize < n;
    BeginScissorMode(0, HUD_H, PANEL_X, 480);
    BeginMode2D(cam);
    for (int i = 1; i < n; ++i) { int p = (i - 1) / 2; bool act = i < H.heapSize;
        DrawLineEx({HM.ax[tok[p]], HM.ay[tok[p]]}, {HM.ax[tok[i]], HM.ay[tok[i]]}, act ? 2.5f : 1.5f, act ? C_EDGE : C_OFF); }
    for (int i = 0; i < n; ++i) {
        float x = HM.ax[tok[i]], y = HM.ay[tok[i]]; bool act = i < H.heapSize;
        Color fill = act ? C_NODE : Color{28, 82, 56, 255}, ring = act ? C_EDGE : C_GREEN; float th = 2;
        if (i == 0 && act) ring = C_GOLD;
        if (i == hlSwapA || i == hlSwapB) { ring = C_YEL; th = 4; }
        if (i == hlHeapifyIdx && act) { ring = C_BLUE; th = 3; }
        if (i == hSel) { ring = WHITE; th = 4; }
        if (i == hHintA || i == hHintB) { ring = C_GOLD; th = 4; }
        bool lit = (i == 0 && act) || i == hlSwapA || i == hlSwapB || (i == hlHeapifyIdx && act) || i == hSel || i == hHintA || i == hHintB;
        nodeBody(x, y, fill, ring, th, lit, act ? 0 : pingFrame(i));      // sorted (stable) heap cells get the shield orb
        char b[16]; std::snprintf(b, sizeof b, "%d", H.a[i]); nodeLabel(x, y, b);
        if (act && i > 0 && H.a[(i - 1) / 2] < H.a[i]) txtC("!", x + NR, y - NR, 16, C_RED);   // violation marker
        if (i == 0 && act) txtC("MAX", x, y - NR - 9, 11, C_GOLD);
        if (!act) txtC("sorted", x, y + NR + 8, 10, C_GREEN);
    }
    EndMode2D(); EndScissorMode();
    // array view
    float cw = arrayCellW(n), x0 = (PANEL_X - n * cw) / 2;
    txt("ARRAY VIEW", 134, 534, 13, C_DIM);     // right of ARIA's portrait (bottom-left)
    if (H.heapSize > 0) {
        DrawRectangleLines((int)x0 - 2, 566, (int)(H.heapSize * cw) + 4, 68, C_BLUE);
        txt("ACTIVE HEAP", x0 + 4, 552, 12, C_BLUE);
    }
    if (sortedExists) {
        float sx = x0 + H.heapSize * cw;
        DrawRectangleLines((int)sx - 2, 566, (int)((n - H.heapSize) * cw) + 4, 68, C_GREEN);
        txt("SORTED REGION", sx + 4, 552, 12, C_GREEN);
    }
    for (int i = 0; i < n; ++i) {
        float cx = AM.ax[tok[i]], cy = AM.ay[tok[i]]; bool act = i < H.heapSize;
        Rectangle r = {cx - cw / 2 + 2, cy - 22, cw - 4, 44};
        rrect({r.x, r.y + 2, r.width, r.height}, 6, Color{0, 0, 0, 80}); rrect(r, 6, act ? C_NODE : Color{28, 82, 56, 255}); rrect({r.x, r.y, r.width, r.height * 0.45f}, 6, Color{255, 255, 255, 14});
        Color ol = act ? C_EDGE : C_GREEN; float th = 1;
        if (i == hlSwapA || i == hlSwapB) { ol = C_YEL; th = 3; }
        if (i == hSel) { ol = WHITE; th = 3; }
        if (i == hHintA || i == hHintB) { ol = C_GOLD; th = 3; }
        rrectLines(r, 6, th < 1.5f ? 1.0f : 2.5f, ol);
        char b[16]; std::snprintf(b, sizeof b, "%d", H.a[i]); txtC(b, cx, cy - 4, cw < 30 ? 9 : 14, C_TXT);
        if (cw >= 26) { std::snprintf(b, sizeof b, "[%d]", i); txtC(b, x0 + i * cw + cw / 2, 640, 10, C_DIM); }
    }
    char hs[64]; std::snprintf(hs, sizeof hs, "heap size = %d / %d", H.heapSize, n); txt(hs, PANEL_X - 190, 548, 13, C_TXT);
}
