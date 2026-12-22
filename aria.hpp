// aria.hpp - ARIA, the tactical hologram assistant (ported from Orbit Defender).
// She lives bottom-left of every campaign level, talks in a speech bubble and is switched on/off with the Assist option
// (chip under her, key A, or Settings). Assist ON: level walkthrough, alarm warnings, idle nudges, feedback read out loud, hints in her bubble.
// Assist OFF: the game behaves exactly as before (feedback line + hint in the message bar). Depends only on gfx.hpp.
#pragma once
#include "gfx.hpp"
#include <string>

namespace aria {

// ---- her portrait: 22 x 15 braille cells (2 x 4 dots each), decoded to bit masks. Bit b: dot (DC[b], DR[b]) of the cell.
static const unsigned char ART[15][22] = {
    {0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x24,0xC4,0x00,0x00,0x00,0x00,0x00},
    {0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x08,0x47,0x00,0x00,0x00,0x00},
    {0x00,0x00,0x00,0x00,0x00,0x80,0xE4,0xF4,0xF6,0xF6,0xF6,0xF6,0xF6,0xE6,0xE4,0x44,0x0A,0x00,0x00,0x00,0x00,0x00},
    {0x00,0x26,0xE4,0xF6,0xFE,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xF7,0xC4,0x00,0x00,0x00,0x00},
    {0x00,0x00,0xFC,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xF7,0x40,0x00,0x00},
    {0x00,0xF8,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xE7,0x00,0x00},
    {0xE0,0xFF,0xFF,0xFF,0x7F,0xBB,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xBF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0x67,0x00},
    {0x09,0xB9,0xFF,0xFF,0x93,0xFA,0x7F,0x1F,0x1B,0x1B,0xBB,0xFF,0xFC,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xC7,0x00},
    {0x00,0xB8,0xFF,0xFF,0x09,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x08,0x80,0xFF,0x7F,0x3F,0xBF,0xFF,0xFF,0xFF,0x00},
    {0x40,0x08,0xFF,0xFF,0x40,0x00,0x00,0x20,0x04,0x00,0x00,0x00,0x00,0xB8,0xFF,0xD7,0x0F,0xAA,0xFF,0xFF,0xFF,0x47},
    {0x00,0x80,0x48,0xFF,0xF7,0xE4,0xC4,0xC0,0x00,0x00,0x00,0x80,0xE4,0xFF,0xFF,0xF7,0xFE,0xFF,0xFF,0xFF,0xFF,0xE7},
    {0x00,0x18,0x09,0xB9,0xFF,0xFF,0xFF,0xFF,0xFF,0x47,0x00,0xB8,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF},
    {0x00,0x00,0x00,0xFE,0xFF,0xFF,0x1F,0x7F,0x1F,0x41,0x04,0x1A,0x09,0x00,0x18,0xBF,0xFF,0xFF,0xFF,0xFF,0xFF,0x47},
    {0x00,0x00,0x00,0xFF,0x1F,0x01,0x08,0x09,0x01,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x19,0x7F,0x3F,0x0F,0x3F,0x03},
    {0x00,0x00,0x00,0x5C,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x18,0x44,0x00,0x00,0x00}
};
static const unsigned char MOUTH[4][2] = {{0x20, 0x04}, {0xB0, 0x46}, {0x30, 0x06}, {0x20, 0x04}};   // row 9, columns 7-8 move while she talks
static const signed char DC[8] = {0, 0, 0, 1, 1, 1, 0, 1}, DR[8] = {0, 1, 2, 0, 1, 2, 3, 3};

static bool assist = true;          // the Assist option (saved)
static int seen = 0;                // bit t (1..20) = the how-to for level type t was told; bit 30 = greeting + controls told (saved)
static bool active = false;         // true while a campaign level is on screen (only then does setMsg reach her)
static bool dirty = false;          // something saved changed: main.cpp calls saveGame()

// kinds: 0 tip (cyan), 1 hint (gold), 2 warning (orange, she looks angry), 3 good news (pink, she looks happy)
struct Say { std::string s; int kind = 0; float dur = 5; };
static Say cur; static bool has = false; static float tShow = 0, gapT = 0;
static Say q[8]; static int qn = 0;
static Rectangle bubR = {0, 0, 0, 0};
static Rectangle HOLO_R = {14, 476, 110, 150}, CHIP_R = {14, 636, 104, 20}; static float lift = 0, bubBot = 634;   // lift: she rises when the level has its own tray bottom-left (reconstruct tokens)
inline void layout(float l, float bot) { lift = l; bubBot = bot - l; HOLO_R.y = 476 - l; CHIP_R.y = 636 - l; }   // bot: lowest y her bubble may reach
// per-level state
static int hintN = 0, hintsHere = 0, reds = 0, lastSig = -1; static float idle = 0; static bool fHalf, f80, fPar, fTwo;

inline float cl(float v, float lo, float hi) { return v < lo ? lo : (v > hi ? hi : v); }
inline bool same(Color a, Color b) { return a.r == b.r && a.g == b.g && a.b == b.b; }
inline float durOf(const std::string& s) { float d = 2.6f + s.size() * 0.055f; return d < 4 ? 4.0f : (d > 12 ? 12.0f : d); }
inline int barCount(const std::string& s) { if (s.empty()) return 0; int n = 1; for (size_t i = 0; i < s.size(); ++i) if (s[i] == '|') ++n; return n; }
inline std::string barPart(const std::string& s, int k) {          // k-th piece of "a|b|c"
    size_t a = 0; for (int i = 0; i < k; ++i) { a = s.find('|', a); if (a == std::string::npos) return ""; ++a; }
    size_t e = s.find('|', a); return s.substr(a, e == std::string::npos ? std::string::npos : e - a);
}
inline void pop() { if (qn <= 0) { has = false; return; } cur = q[0]; for (int i = 1; i < qn; ++i) q[i - 1] = q[i]; --qn; has = true; tShow = 0; }
inline void say(const std::string& s, int kind = 0, int mode = 0) {   // mode 0 = queue behind what she is saying, 1 = interrupt and drop the queue, 2 = interrupt and keep the queue
    if (!assist || s.empty()) return;
    if (has && cur.s == s) return;
    Say n; n.s = s; n.kind = kind; n.dur = durOf(s);
    if (mode == 0) { if (!has && gapT <= 0 && qn == 0) { cur = n; has = true; tShow = 0; } else if (qn < 8) q[qn++] = n; return; }
    if (mode == 1) qn = 0;
    cur = n; has = true; tShow = 0;
}
inline void skip() { has = false; gapT = 0.12f; }
inline void toggle() {
    assist = !assist; dirty = true; has = false; qn = 0; gapT = 0;
    if (assist) say("Assist is ON. I will walk you through each vault, warn you about the alarm and answer when you press H.", 3, 1);
}
inline bool onMsg(const std::string& s, Color c) {                  // called by setMsg: the game's feedback line becomes her speech. Returns true if she took it over
    if (!assist || !active || s.empty()) return false;
    if (same(c, C_RED)) { say(s, 2, 1); if (++reds == 2) say("Two slips already. If you are unsure, press H for a hint. It caps this level at 2 stars, but a clear is better than a fail.", 0, 0); return true; }
    if (same(c, C_GOLD)) { std::string t = s; if (t.rfind("Hint: ", 0) == 0) t = t.substr(6); if (!t.empty() && t[0] >= 'a' && t[0] <= 'z') t[0] = (char)(t[0] - 32); say(t, 1, 1);
        if (++hintsHere == 1) say("Heads up: any hint caps this level at 2 stars. Press H again for a deeper hint.", 0, 0); return true; }
    if (same(c, C_GREEN)) { say(s, 3, 2); return true; }
    if (same(c, C_YEL)) { say(s, 0, 2); return true; }
    return false;
}
inline void levelStart(int type, const std::string& goal, const std::string& steps, const std::string& tip) {
    has = false; qn = 0; gapT = 0; tShow = 0; idle = 0; lastSig = -1; fHalf = f80 = fPar = fTwo = false; reds = 0; hintsHere = 0; hintN = 0;
    if (!assist) return;
    if (!(seen & (1 << 30))) {
        say("Welcome, thief. I am ARIA, your tactical hologram. I will talk you through every vault.");
        say("Controls: mouse wheel zooms, drag the background to pan, F fits the tree to the screen, Z undoes your last move, Space plays or pauses the replay.");
        say("The alarm bar at the top fills with every step and every slip. Stay near the Par mark and avoid penalties to earn 3 stars.");
        seen |= 1 << 30; dirty = true;
    }
    if (!goal.empty()) say("Mission: " + goal);
    if (type > 0 && !(seen & (1 << type))) {
        int n = barCount(steps);
        for (int k = 0; k < n; ++k) say("Step " + std::to_string(k + 1) + " of " + std::to_string(n) + ": " + barPart(steps, k));
        if (!tip.empty()) say("Key idea: " + tip);
        say("Press H any time and I will give you a hint. I will also warn you when the alarm climbs. Click me to skip a message.");
        seen |= 1 << type; dirty = true;
    } else say("Need a refresher? The Guide button has the full steps, and H gives a hint.");
}
inline void frame(float dt, int alarm, int cap, int opt, bool done, int sig) {   // timers + automatic warnings (all free: only the H key costs a star)
    if (has) { tShow += dt; if (tShow > cur.dur) { has = false; gapT = 0.25f; } }
    else { if (gapT > 0) gapT -= dt; if (gapT <= 0 && qn > 0) pop(); }
    if (!assist || done) return;
    if (sig != lastSig) { lastSig = sig; if (idle > 0) idle = 0; } else idle += dt;
    if (!fHalf && cap > 0 && alarm * 2 >= cap) { fHalf = true; say("The alarm is at half. Slow down and read the top bar before each click.", 0, 2); }
    if (!fPar && opt > 0 && alarm > opt) { fPar = true; say("You passed Par, so 3 stars are gone. Stay within 1.25 times Par and under 2 penalties to keep 2 stars.", 0, 2); }
    if (!fTwo && opt > 0 && alarm * 4 > opt * 5) { fTwo = true; say("Two stars are out of reach now. Just crack the vault before the alarm fills.", 0, 2); }
    if (!f80 && cap > 0 && alarm * 10 >= cap * 8) { f80 = true; say("Alarm at 80 percent! A couple more mistakes and the guards arrive. Press H if you need help.", 2, 1); }
    if (idle > 30) { idle = -30; say("Stuck? Press H for a hint (it caps this level at 2 stars). The Guide button has the full steps.", 0, 0); }
}
inline bool click(Vector2 m) {                                      // returns true if ARIA took the click (so the vault underneath does not get it)
    if (!IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) return false;
    if (CheckCollisionPointRec(m, CHIP_R)) { toggle(); return true; }
    if (!assist) return false;
    if (CheckCollisionPointRec(m, HOLO_R)) { if (has) skip(); else say("I am here. Press H (or the Hint button) and I will help. Click my bubble to skip a message.", 0, 1); return true; }
    return false;
}

// ---- drawing
inline void drawHolo(float T) {
    const float P = 2.5f, X = HOLO_R.x, Y = HOLO_R.y, W = 44 * P, Hh = 60 * P;
    int mood = has ? (cur.kind == 2 ? 2 : (cur.kind == 3 ? 1 : 0)) : 0;
    Color col = mood == 1 ? Color{255, 194, 220, 255} : (mood == 2 ? Color{255, 154, 168, 255} : Color{143, 244, 255, 255});
    float bob = has ? std::sin(T * 11) * 1.4f : std::sin(T * 2.1f) * 3.0f;
    float ph = std::fmod(T, 4.0f) / 4.0f, fa = (ph > 0.92f && ph < 0.995f) ? 0.45f + 0.4f * std::sin(T * 70) : 1.0f; if (fa < 0.3f) fa = 0.3f;   // the old hologram flicker
    float cx = X + W / 2, cy = Y + Hh / 2 + bob; glow({cx, cy}, 78, col, 4, 0.035f * fa);
    int mi = (int)(T * 7.5f) % 4;
    for (int r = 0; r < 15; ++r) for (int c = 0; c < 22; ++c) {
        unsigned char m = ART[r][c]; if (has && r == 9 && (c == 7 || c == 8)) m = MOUTH[mi][c - 7]; if (!m) continue;
        for (int b = 0; b < 8; ++b) if (m & (1 << b)) DrawRectangleRec({X + (c * 2 + DC[b]) * P, Y + bob + (r * 4 + DR[b]) * P, P * 0.82f, P * 0.82f}, Fade(col, 0.88f * fa));
    }
    for (float yy = Y + bob; yy < Y + bob + Hh; yy += 3.5f) DrawRectangleRec({X, yy, W, 1}, Fade(BLACK, 0.08f));   // scanlines
    float b0 = Y + Hh + 6; DrawRectangleRec({cx - 48, b0, 96, 2}, Fade(col, 0.5f * fa)); DrawRectangleRec({cx - 32, b0 + 4, 64, 2}, Fade(col, 0.32f * fa)); DrawRectangleRec({cx - 18, b0 + 8, 36, 2}, Fade(col, 0.18f * fa));
    if (has) { float a = -0.5f * std::fabs(std::sin(T * 4.5f)); Vector2 p0 = {X + W - 2, Y + Hh * 0.5f + bob}, p1 = {p0.x + 13 * std::cos(a - 0.9f), p0.y + 13 * std::sin(a - 0.9f)};   // little waving hand
        DrawLineEx(p0, p1, 2.5f, Fade(col, 0.9f)); DrawCircleV(p1, 3.5f, Fade(col, 0.9f)); }
}
inline Color kindCol(int k) { return k == 1 ? Color{255, 216, 107, 255} : (k == 2 ? Color{255, 150, 90, 255} : (k == 3 ? Color{255, 158, 196, 255} : Color{79, 232, 255, 255})); }
inline void drawBubble() {
    if (!has) { bubR = {0, 0, 0, 0}; return; }
    float a = cl(tShow / 0.2f, 0, 1) * cl((cur.dur - tShow) / 0.3f, 0, 1); if (a <= 0.01f) return;
    Color kc = kindCol(cur.kind); const int SZ = 13;
    float bw = (float)MeasureText(cur.s.c_str(), SZ) + 26; if (bw > 330) bw = 330; if (bw < 150) bw = 150;
    float th = wrapText(cur.s.c_str(), 0, 0, bw - 26, SZ, C_TXT, false), bh = th + 30 + (qn > 0 ? 14 : 0);
    float bx = HOLO_R.x + HOLO_R.width + 14, by = 500 - lift; if (by + bh > bubBot) by = bubBot - bh; if (by < HUD_H + 8) by = HUD_H + 8;
    bubR = {bx, by, bw, bh};
    float ty = cl(HOLO_R.y + 92, by + 14, by + bh - 14);                                                    // tail points at her mouth
    rrect({bx + 2, by + 3, bw, bh}, 12, Fade(BLACK, 0.35f * a)); rrect(bubR, 12, Color{5, 15, 35, (unsigned char)(235 * a)});
    DrawTriangle({bx + 1, ty - 7}, {bx + 1, ty + 7}, {bx - 10, ty}, Fade(kc, 0.9f * a)); DrawTriangle({bx + 2, ty - 5}, {bx + 2, ty + 5}, {bx - 7, ty}, Color{5, 15, 35, (unsigned char)(255 * a)});
    rrectLines({bx - 1, by - 1, bw + 2, bh + 2}, 13, 3, Fade(kc, 0.16f * a)); rrectLines(bubR, 12, 1.5f, Fade(kc, a));
    const char* lab = cur.kind == 1 ? "ARIA - hint" : (cur.kind == 2 ? "ARIA - careful" : (cur.kind == 3 ? "ARIA - nice" : "ARIA - tip"));
    txt(lab, bx + 13, by + 7, 10, Fade(kc, 0.85f * a)); wrapText(cur.s.c_str(), bx + 13, by + 22, bw - 26, SZ, Fade(C_TXT, a));
    if (qn > 0) { char b[40]; std::snprintf(b, sizeof b, "click ARIA: next  (%d more)", qn); txt(b, bx + 13, by + bh - 17, 10, Fade(C_DIM, a)); }
}
inline void drawChip() {
    Vector2 m = GetMousePosition(); bool hot = CheckCollisionPointRec(m, CHIP_R); Color c = assist ? C_CYAN : C_DIM;
    rrect(CHIP_R, 10, hot ? Color{34, 48, 92, 240} : Color{14, 20, 44, 225}); rrectLines(CHIP_R, 10, 1.3f, Fade(c, hot ? 1.0f : 0.8f));
    txtC(assist ? "Assist ON  (A)" : "Assist OFF  (A)", CHIP_R.x + CHIP_R.width / 2, CHIP_R.y + CHIP_R.height / 2, 11, assist ? C_CYAN : C_DIM);
}
inline void draw(float T) { if (assist) { drawHolo(T); drawBubble(); } drawChip(); }

}  // namespace aria
