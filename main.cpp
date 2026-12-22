// main.cpp - Vault Heist: The Living Vault. Screens, campaign map, sandbox, endless mode, save/load, leaderboard.
// Build:  g++ -std=c++17 -O2 main.cpp -o vaultheist -lraylib -lGL -lm -lpthread -ldl -lrt -lX11
#include "levels.hpp"

const int S_MENU = 0, S_MAP = 1, S_BRIEF = 2, S_LEVEL = 3, S_RESULT = 4, S_SANDBOX = 5, S_ENDLESS = 6, S_BOARD = 7, S_SETTINGS = 8, S_LEARN = 9, S_SYSTEM = 10, S_DEV = 11;
int screen = S_MENU;
static bool gQuit = false;
// ---- dev mode: password "!1234" (typed in the box opened from the main menu). While on, every act and level is open, and the Dev screen lists all 20 levels.
// Nothing is written to the save file, so normal progress is untouched; it switches off when the game closes or from the Dev screen.
static const char* const DEV_PASSWORD = "!1234";
static bool gDev = false, gPwOpen = false; static std::string pwBuf; static float pwShake = 0;
static bool levelOpen(int i) { return gDev || i == 0 || starsSaved[i - 1] > 0; }
// ---- Galaxy Map (galaxy.hpp / galaxy_flow.hpp): per-level best score + hooks. Raylib builds keep the classic maps (stubs below).
static int bestScore[128];
static void goMap();
static bool galaxyOn(); static void galaxyFrame(); static bool galaxyFlyNext(int curAct); static void galaxyResetProgress();
static std::string galaxySaveLine(); static void galaxyLoad(const std::string& s);

// ================================================================== save / load / leaderboard (section 8)
IntArray board;                                   // top scores, best first
std::string endlessSaved; int endlessSeed = 1;    // saved endless tree (preorder + null markers)
static void saveGame() {
    std::string s = "VAULTHEIST_SAVE 1\nstars " + std::to_string(LEVELS.size());
    for (size_t i = 0; i < LEVELS.size(); ++i) s += " " + std::to_string(starsSaved[i]);
    s += "\nseed " + std::to_string(endlessSeed) + "\nendless " + (endlessSaved.empty() ? std::string("-") : endlessSaved) + "\n";
    s += std::string("assist ") + (aria::assist ? "1" : "0") + "\nariaseen " + std::to_string(aria::seen) + "\n";
    s += galaxySaveLine();
    SaveFileText("save.txt", (char*)s.c_str());
    std::string b; for (size_t i = 0; i < board.size(); ++i) b += std::to_string(board[i]) + "\n";
    SaveFileText("leaderboard.txt", (char*)b.c_str());
}
static std::string lineWith(const std::string& s, const char* key) {
    size_t p = s.find(std::string(key) + " "); if (p == std::string::npos) return ""; size_t e = s.find('\n', p);
    return s.substr(p + std::string(key).size() + 1, e == std::string::npos ? std::string::npos : e - p - std::string(key).size() - 1);
}
static void loadGame() {
    for (int i = 0; i < 128; ++i) starsSaved[i] = 0;
    std::string s = readFileStr("save.txt");
    if (!s.empty()) {
        std::string st = lineWith(s, "stars"); size_t pos = 0; std::string t; long long v; int i = -1;
        while (nextTok(st, pos, t)) { if (i >= 0 && i < 128 && parseInt(t, v)) starsSaved[i] = (int)v; ++i; }
        std::string sd = lineWith(s, "seed"); if (parseInt(sd, v)) endlessSeed = (int)v;
        std::string en = lineWith(s, "endless"); if (en != "-") endlessSaved = en;
        std::string as = lineWith(s, "assist"); if (!as.empty()) aria::assist = as[0] != '0';
        std::string se = lineWith(s, "ariaseen"); if (parseInt(se, v)) aria::seen = (int)v;
    }
    galaxyLoad(s);
    std::string b = readFileStr("leaderboard.txt"); size_t pos = 0; std::string t; long long v; board.clear();
    while (nextTok(b, pos, t)) if (parseInt(t, v)) board.push_back((int)v);
}
static void boardAdd(int sc) {
    board.push_back(sc);
    for (size_t i = 1; i < board.size(); ++i) for (size_t j = i; j > 0 && board[j - 1] < board[j]; --j) swp(board[j - 1], board[j]);
    while (board.size() > 10) board.pop_back();
}

// ================================================================== shared look: helpers, HUD, panels, bottom bar
static float gDt = 1.0f / 60;
static float gT = 0;                              // seconds since start (drives all small animations)
static bool gFx = true;                           // background effects (Settings)
static float gResultT = 0;                        // seconds since the result screen opened
static float clampf(float v, float a, float b) { return v < a ? a : (v > b ? b : v); }
static Color actCol(int a) { return a == 1 ? C_CYAN : (a == 2 ? C_GREEN : (a == 3 ? C_PURPLE : Color{255, 150, 70, 255})); }
static const char* actName(int a) { return a == 1 ? "THE BLUEPRINT WING" : (a == 2 ? "THE SORTED WING" : (a == 3 ? "THE ARCHITECT'S WING" : "THE HEAP FORTRESS")); }
static const char* actTopic(int a) { return a == 1 ? "Binary Tree" : (a == 2 ? "BST" : (a == 3 ? "AVL" : "Max Heap & Heap Sort")); }
static void drawStar(float cx, float cy, float r, Color c) { DrawRing({cx, cy}, 0, r, -90, 270, 3, c); DrawRing({cx, cy}, 0, r, 90, 450, 3, c); }   // two triangles = a star badge
static int totalStars() { int s = 0; for (size_t i = 0; i < LEVELS.size(); ++i) s += starsSaved[i]; return s; }
static const char* rankName(int s) { return s >= 56 ? "Legend of the Living Vault" : (s >= 42 ? "Master Thief" : (s >= 27 ? "Vault Cracker" : (s >= 15 ? "Cat Burglar" : (s >= 6 ? "Lock Tinkerer" : "Pickpocket")))); }
static int rankNext(int s) { return s >= 56 ? 60 : (s >= 42 ? 56 : (s >= 27 ? 42 : (s >= 15 ? 27 : (s >= 6 ? 15 : 6)))); }
static float sh01(int n) { unsigned s = (unsigned)n * 2654435761u + 977u; s ^= s >> 15; s *= 2246822519u; s ^= s >> 13; return (float)(s & 0xFFFF) / 65535.0f; }
static void spaceBackdrop() {                     // deep-space scene: nebula, parallax starfield, shooting star, planet horizon, vignette
    const float W = (float)WIN_W, H = (float)WIN_H; Vector2 m = GetMousePosition(); float mx = (m.x - W / 2) / (W / 2), my = (m.y - H / 2) / (H / 2);
    gradV({0, 0, W, H}, Color{3, 4, 14, 255}, Color{10, 7, 28, 255}, 8);
    Color nc[5] = {{110, 40, 190, 255}, {20, 150, 180, 255}, {190, 50, 150, 255}, {50, 90, 210, 255}, {90, 40, 170, 255}};
    for (int k = 0; k < 5; ++k) {
        float bx = W * (0.10f + 0.2f * k) + 60 * std::sin(gT * 0.05f + k * 1.7f) - mx * 8 * (k % 3 + 1), by = H * (0.22f + 0.5f * sh01(k + 3)) + 40 * std::cos(gT * 0.04f + k) - my * 6;
        for (int j = 29; j >= 0; --j) DrawCircleV({bx + 30 * std::sin(j * 0.5f + k), by + 20 * std::cos(j * 0.37f + k * 2)}, 24.0f + j * 10, Fade(nc[k], 0.011f));
    }
    for (int i = 0; i < 230; ++i) {
        float layer = 0.3f + 0.7f * sh01(i + 500), x = std::fmod(sh01(i * 2) * W - mx * 14 * layer + W * 2, W), y = std::fmod(sh01(i * 2 + 1) * H - my * 9 * layer + H * 2, H);
        float tw = 0.5f + 0.5f * std::sin(gT * (0.8f + 2 * sh01(i + 9)) + i); Color sc = i % 9 == 0 ? C_GOLD : (i % 5 == 0 ? C_CYAN : WHITE); float a = 0.25f + 0.7f * tw * layer, sz = i % 7 == 0 ? 2.0f : 1.0f;
        DrawRectangleRec({x, y, sz, sz}, Fade(sc, a));
        if (i % 37 == 0) { float fl = 6 + 5 * tw; DrawRectangleRec({x - fl, y, fl * 2 + 1, 1}, Fade(sc, 0.35f * tw)); DrawRectangleRec({x, y - fl, 1, fl * 2 + 1}, Fade(sc, 0.35f * tw)); }
    }
    float ph = std::fmod(gT, 7.0f); if (ph < 0.8f) { int ep = (int)(gT / 7); float p = ph / 0.8f, sx = 100 + sh01(ep * 3) * 700, sy = 40 + sh01(ep * 3 + 1) * 200, hx = sx + 380 * p, hy = sy + 170 * p;
        for (int q = 0; q < 8; ++q) { float u0 = q / 8.0f, u1 = (q + 1) / 8.0f; DrawLineEx({hx - 90 * (1 - u0), hy - 40 * (1 - u0)}, {hx - 90 * (1 - u1), hy - 40 * (1 - u1)}, 1.5f, Fade(WHITE, u1 * (1 - p))); } }
    const float R = 1250, pcx = 640, pcy = H + R - 70;                                          // planet: dark body, rim-light and atmosphere glow
    for (int k = 14; k >= 0; --k) DrawRing({pcx, pcy}, R + k * 4, R + k * 4 + 4, 238, 302, 80, Fade(Color{70, 170, 255, 255}, 0.10f * std::pow(1 - k / 15.0f, 1.5f)));
    DrawRing({pcx, pcy}, 0, R, 238, 302, 80, Color{5, 8, 22, 255});
    for (int k = 0; k < 10; ++k) DrawRing({pcx, pcy}, R - k * 4 - 4, R - k * 4, 238, 302, 80, Fade(Color{60, 190, 230, 255}, 0.30f * std::pow(1 - k / 10.0f, 2.0f)));
    DrawRing({pcx, pcy}, R - 1.5f, R, 238, 302, 80, Color{150, 220, 255, 210});
    for (int i = 0; i < 34; ++i) { float an = (252 + sh01(i + 70) * 36) * 3.14159f / 180, rr = R - 6 - sh01(i + 71) * 44; DrawRectangleRec({pcx + std::cos(an) * rr, pcy + std::sin(an) * rr, 2, 1}, Fade(C_GOLD, 0.35f + 0.4f * std::sin(gT * 2 + i))); }
    for (int i = 0; i < 24; ++i) { float a = 0.75f * std::pow(1 - i / 24.0f, 2.2f); float in = i * 5.0f;                  // cosmic vignette
        DrawRectangleRec({in, in, W - 2 * in, 5}, Fade(BLACK, a)); DrawRectangleRec({in, H - in - 5, W - 2 * in, 5}, Fade(BLACK, a)); DrawRectangleRec({in, in, 5, H - 2 * in}, Fade(BLACK, a)); DrawRectangleRec({W - in - 5, in, 5, H - 2 * in}, Fade(BLACK, a)); }
}
static void backdrop() {                          // full-screen background used by every screen
    if (gFx) spaceBackdrop(); else gradV({0, 0, (float)WIN_W, (float)WIN_H}, Color{9, 11, 24, 255}, Color{22, 16, 40, 255}, 8);
}
static void drawMsgBar() {                        // the feedback line above the bottom bar
    if (msg.empty() || msgT <= 0 || msgByAria) return;
    rrect({10, 662, PANEL_X - 20, 38}, 10, Color{8, 10, 24, 238}); rrectLines({10, 662, PANEL_X - 20, 38}, 10, 1, Fade(msgC, 0.8f));
    wrapText(msg.c_str(), 24, 668, PANEL_X - 48, 13, msgC);
}
static void drawStarLit(float cx, float cy, float r, bool lit) {
    if (lit) { glow({cx, cy}, r * 0.8f, C_GOLD, 3, 0.16f); drawStar(cx, cy, r, C_GOLD); } else drawStar(cx, cy, r, Color{60, 64, 92, 255});
}
static void drawHud(const std::string& title, const std::string& obj, bool showAlarm) {
    gradV({0, 0, (float)WIN_W, (float)HUD_H}, Color{30, 38, 76, 255}, Color{14, 18, 38, 255}, 3);
    DrawRectangle(0, HUD_H - 2, WIN_W, 2, Color{70, 90, 150, 255});
    txt(title.c_str(), 16, 6, 18, C_GOLD);
    wrapText(obj.c_str(), 16, 29, 620, 12, C_TXT);
    if (showAlarm) {
        float frac = L.capacity > 0 ? (float)L.alarm / L.capacity : 0; if (frac > 1) frac = 1; bool danger = frac > 0.8f;
        Rectangle r = {660, 11, 310, 24}; Color c0 = danger ? Color{255, 150, 70, 255} : C_PURPLE, c1 = danger ? C_RED : C_CYAN;
        rrect({r.x, r.y + 2, r.width, r.height}, 11, Color{0, 0, 0, 90}); rrect(r, 11, Color{16, 20, 40, 255});
        float fw = r.width * frac;
        if (fw >= 24) {                                                                   // gradient fill: flat end caps + 3px strips in between
            rrect({r.x, r.y, fw, r.height}, 11, c0); rrect({r.x + fw - 24, r.y, 24, r.height}, 11, c1);
            for (float sx = r.x + 12; sx < r.x + fw - 12; sx += 3) { float w = (sx + 3 > r.x + fw - 12) ? r.x + fw - 12 - sx : 3.0f; DrawRectangleRec({sx, r.y, w, r.height}, lerpC(c0, c1, (sx - r.x) / fw)); }
            rrect({r.x + 3, r.y + 2, fw - 6, r.height * 0.38f}, 8, Color{255, 255, 255, 40});
        } else if (fw > 0) DrawRectangleRec({r.x, r.y + 4, fw, r.height - 8}, c0);
        rrectLines({r.x - 2, r.y - 2, r.width + 4, r.height + 4}, 13, 2, Fade(danger ? C_RED : C_CYAN, 0.14f));
        rrectLines(r, 11, 1.5f, danger ? C_RED : Color{120, 160, 230, 255});
        char b[64]; std::snprintf(b, sizeof b, "ALARM  %d / %d", L.alarm, L.capacity); txtC(b, r.x + r.width / 2 + 1, r.y + 12 + 1, 13, Color{0, 0, 0, 190}); txtC(b, r.x + r.width / 2, r.y + 12, 13, WHITE);
        if (L.capacity > 0 && L.optimal > 0) { float px = r.x + r.width * clampf((float)L.optimal / L.capacity, 0, 1); DrawRectangleRec({px - 1, r.y - 4, 2, r.height + 8}, Color{255, 255, 255, 230}); std::snprintf(b, sizeof b, "Par %d", L.optimal); txtC(b, px, r.y + r.height + 11, 10, C_TXT); }
        std::snprintf(b, sizeof b, "Score %d", scoreNow()); txt(b, 990, 6, 17, C_GOLD);
        std::snprintf(b, sizeof b, "Penalty: %d", L.penalties); txt(b, 990, 28, 12, L.penalties > 0 ? Color{255, 130, 130, 255} : C_DIM);
        std::snprintf(b, sizeof b, "Steps %d /%d Par", L.alarm, L.optimal); txt(b, 990, 42, 12, L.alarm > L.optimal ? C_YEL : C_DIM);
        int st = (L.won || L.failed) ? starsNow() : starsLive(); for (int i = 0; i < 3; ++i) drawStarLit(1190 + i * 30, 26, 11, i < st);
    }
}
static float logEntryH(const LogLine& l, bool stamps, float tw, float* gap) { *gap = 7; return wrapText(l.s.c_str(), 0, 0, stamps ? tw - 46 : tw, 11, C_TXT, false); }
static void drawEventPanel(int y0, bool stamps = false) {
    Rectangle pr = {PANEL_X + 6, (float)y0 + 4, (float)(WIN_W - PANEL_X - 12), (float)(BAR_Y - y0 - 10)};
    cardBox(pr, "EVENT LOG", C_CYAN);
    float tx = pr.x + 12, tw = pr.width - 24, top = pr.y + 38, bot = pr.y + pr.height - 8;
    if (!animCaption.empty()) top = wrapText(animCaption.c_str(), tx, top, tw, 12, C_YEL) + 4;
    int n = (int)logLines.size(), st = n; float used = 0, gap = 0;       // newest entries that fit; the list is top-aligned and scrolls off the oldest
    while (st > 0) { float h = logEntryH(logLines[st - 1], stamps, tw, &gap) + gap; if (used + h > bot - top) break; used += h; --st; }
    float y = top;
    for (int i = st; i < n; ++i) {
        const LogLine& l = logLines[i]; bool newest = i == n - 1;
        Color c = l.k == 'g' ? C_GREEN : (l.k == 'b' ? Color{255, 130, 130, 255} : (l.k == 'e' ? C_YEL : (newest ? C_TXT : Color{176, 184, 214, 255})));
        if (i > st) DrawRectangleRec({tx, y - 4, tw, 1}, Color{110, 130, 200, 22});
        float h;
        if (stamps) { int s = (int)l.t; char ts[16]; std::snprintf(ts, sizeof ts, "[%02d:%02d]", s / 60, s % 60); txt(ts, tx, y, 11, C_CYAN); h = wrapText(l.s.c_str(), tx + 46, y, tw - 46, 11, c); }
        else h = wrapText(l.s.c_str(), tx, y, tw, 11, c);
        y = h + 7;
    }
}
static float keycapW(const char* k) { float w = (float)MeasureText(k, 10) + 12; return w < 20 ? 20 : w; }
static float keycap(float x, float y, const char* k) {                                   // a small raised key; returns its width
    float w = keycapW(k), h = 20;
    rrect({x, y + 2, w, h}, 5, Color{0, 0, 0, 110}); rrect({x, y, w, h}, 5, Color{52, 64, 112, 255}); rrect({x, y, w, h * 0.55f}, 5, Color{82, 98, 156, 255});
    rrectLines({x, y, w, h}, 5, 1, Color{150, 170, 230, 255}); txtC(k, x + w / 2, y + h / 2, 10, C_TXT); return w;
}
static void drawBar(bool campaign) {
    gradV({0, (float)BAR_Y, (float)WIN_W, (float)(WIN_H - BAR_Y)}, Color{26, 32, 64, 255}, Color{14, 17, 34, 255}, 4);
    DrawRectangle(0, BAR_Y, WIN_W, 2, Color{70, 90, 150, 255});
    bool hasAnim = !anim.empty();                                                         // play / step / scrubber only appear when there is an animation to control
    if (button({16, 714, 58, 32}, "Undo")) { undoLast(); }
    if (button({78, 714, 60, 32}, "Replay")) { replayAnim(); }
    if (button({142, 714, 58, 32}, campaign ? "Reset" : "Clear")) { if (campaign) startLevel(curIdx); }
    if (campaign && button({204, 714, 58, 32}, "Hint")) { levelHint(); }
    if (campaign && button({266, 714, 58, 32}, "Guide")) { screen = S_BRIEF; }
    float ax = 0;                                                                        // room-colour key lives here for the traversal level; the play controls move right to make room
    if (campaign && curType == LT_TRAV) { ax = 72; const char* lt[3] = {"Idle", "Cleared", "Wrong"}; Color lc[3] = {C_CYAN, Color{60, 230, 140, 255}, Color{255, 150, 50, 255}};
        for (int i = 0; i < 3; ++i) { float ly = 709 + i * 14.0f; DrawCircleV({472.0f, ly + 6}, 4.5f, lc[i]); DrawRing({472.0f, ly + 6}, 4.5f, 6, 0, 360, 16, Fade(WHITE, 0.5f)); txt(lt[i], 482, ly, 10, C_DIM); } }
    char b[32]; txt("speed", 346, 711, 11, C_DIM); std::snprintf(b, sizeof b, "%.2fx", animSpeed); txt(b, 392, 711, 11, C_TXT);
    Rectangle sl = {346, 731, 100, 8}; rrect(sl, 4, C_OFF); float sw = sl.width * (animSpeed - 0.25f) / 3.75f; if (sw > 6) rrect({sl.x, sl.y, sw, 8}, 4, C_BLUE);
    glow({sl.x + sw, sl.y + 4}, 6, C_BLUE, 2, 0.2f); DrawCircleV({sl.x + sw, sl.y + 4}, 7, C_TXT); DrawCircleV({sl.x + sw, sl.y + 4}, 3, C_BLUE);
    if (IsMouseButtonDown(MOUSE_BUTTON_LEFT) && CheckCollisionPointRec(GetMousePosition(), {sl.x - 4, sl.y - 8, sl.width + 8, 24})) { animSpeed = 0.25f + 3.75f * (GetMouseX() - sl.x) / sl.width; if (animSpeed < 0.25f) animSpeed = 0.25f; if (animSpeed > 4) animSpeed = 4; }
    // keyboard shortcuts as key caps, right-aligned with a 16px margin (Space / arrows are listed only when an animation exists)
    const char* k1[8] = {"Space", "<", "Z", "H", "F", "Tab", "F11", "Esc"}; const char* k2[8] = {0, ">", 0, 0, 0, 0, 0, 0}; const char* lab[8] = {"play", "step", "undo", "hint", "fit", "panel", "full", "menu"};
    int first = hasAnim ? 0 : 2; float total = 0;
    for (int i = first; i < 8; ++i) total += keycapW(k1[i]) + (k2[i] ? 3 + keycapW(k2[i]) : 0) + 5 + MeasureText(lab[i], 10) + 14;
    float sx = WIN_W - 16 - (total - 14);
    for (int i = first; i < 8; ++i) {
        sx += keycap(sx, 722, k1[i]); if (k2[i]) { sx += 3; sx += keycap(sx, 722, k2[i]); }
        txt(lab[i], sx + 5, 727, 10, C_DIM); sx += 5 + MeasureText(lab[i], 10) + 14;
    }
    if (hasAnim) {
        float scx = 614 + ax, scw = (WIN_W - 16 - (total - 14)) - 24 - scx; if (scw < 60) scw = 60;
        if (button({466 + ax, 714, 62, 32}, animPlaying ? "Pause" : "Play")) { if (animIdx >= (int)anim.size()) replayAnim(); else animPlaying = !animPlaying; }
        if (button({532 + ax, 714, 34, 32}, "<")) animStepBack();
        if (button({570 + ax, 714, 34, 32}, ">")) animStepForward();
        Rectangle sc = {scx, 728, scw, 12}; rrect(sc, 6, C_OFF);
        float fw = sc.width * animIdx / (float)anim.size(); if (fw > 8) rrect({sc.x, sc.y, fw, 12}, 6, C_BLUE); DrawCircleV({sc.x + fw, sc.y + 6}, 7, C_TXT);
        if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT) && CheckCollisionPointRec(GetMousePosition(), {sc.x, sc.y - 6, sc.width, 24})) { int i = (int)((GetMouseX() - sc.x) / sc.width * (anim.size() + 1)); if (i > (int)anim.size()) i = (int)anim.size(); animPlaying = false; recomputeToIdx(i); }
        rrectLines(sc, 6, 1, Color{90, 100, 150, 255});
        std::snprintf(b, sizeof b, "event %d/%d", animIdx, (int)anim.size()); txt(b, scx, 711, 11, C_DIM);
    }
}

// ================================================================== level screen
struct Slot { int parent, side; float x, y; }; DS_DEFINE_ARRAY(SlotArray, Slot)
static SlotArray reconSlots() {
    SlotArray s; if (!T.root) { Slot r = {0, -1, cam.target.x, gMinY}; s.push_back(r); return s; }
    NodeArray all = T.levelOrder();
    for (size_t i = 0; i < all.size(); ++i) { TreeNode* n = all[i];
        if (!n->left) { Slot a = {n->id, 0, PM.ax[n->id] - 24, PM.ay[n->id] + 46}; s.push_back(a); }
        if (!n->right) { Slot a = {n->id, 1, PM.ax[n->id] + 24, PM.ay[n->id] + 46}; s.push_back(a); } }
    return s;
}
static int dragTok = -1;                          // reconstruct: index in tray being dragged
static void reconDrop(const Slot& sl, int val) {
    TreeNode* par = sl.parent ? nodeById(sl.parent) : nullptr; TreeNode* exp = nullptr;
    if (sl.parent == 0) exp = Hid.root; else if (par && sl.parent < (int)cmap.size() && cmap[sl.parent]) exp = sl.side == 0 ? cmap[sl.parent]->left : cmap[sl.parent]->right;
    if (!exp || exp->value != val) { penalize(1, 0, "That room does not belong in that slot"); return; }
    pushUndo(); TreeNode* nn = T.makeNode(val); nn->parent = par; if (!par) T.root = nn; else if (sl.side == 0) par->left = nn; else par->right = nn;
    while ((int)cmap.size() <= nn->id) cmap.push_back(nullptr); cmap[nn->id] = exp;
    IntArray k; bool removed = false; for (size_t i = 0; i < L.keys.size(); ++i) { if (!removed && L.keys[i] == val) { removed = true; continue; } k.push_back(L.keys[i]); } L.keys = k;
    flagOf(nn->id) |= F_DONE; stepAlarm(1); rebuildIndex(T); layoutTree(T.root);
    if (L.keys.empty() && BinaryTree::isSameTree(T.root, Hid.root)) nextRoundOrWin();
}
static bool panning = false;
static void levelInput() {
    Vector2 m = GetMousePosition(); bool busy = L.won || L.failed;
    if (IsKeyPressed(KEY_SPACE)) { if (animIdx >= (int)anim.size()) replayAnim(); else animPlaying = !animPlaying; }
    if (IsKeyPressed(KEY_RIGHT)) animStepForward();
    if (IsKeyPressed(KEY_LEFT)) animStepBack();
    if (IsKeyPressed(KEY_Z)) undoLast();
    if (IsKeyPressed(KEY_H) && curType != LT_HEIGHT && curType != LT_LCA) levelHint();
    if (IsKeyPressed(KEY_F)) { layoutAll(); fitCamera(); }
    if (IsKeyPressed(KEY_ESCAPE)) { goMap(); return; }
    if (IsKeyPressed(KEY_A)) aria::toggle();
    if (aria::click(m)) return;                  // ARIA (bubble, portrait, Assist chip) takes her own clicks
    if (busy) return;
    if (curType == LT_RECON) {
        if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) for (size_t i = 0; i < L.keys.size(); ++i) { Rectangle r = {20.0f + i * 48, 632, 42, 34}; if (CheckCollisionPointRec(m, r)) dragTok = (int)i; }
        if (IsMouseButtonReleased(MOUSE_BUTTON_LEFT) && dragTok >= 0) {
            int val = dragTok < (int)L.keys.size() ? L.keys[dragTok] : -1; dragTok = -1;
            if (val >= 0 && inCanvas(m)) { Vector2 w = GetScreenToWorld2D(m, cam); SlotArray sl = reconSlots(); int best = -1; float bd = 30 * 30;
                for (size_t i = 0; i < sl.size(); ++i) { float dx = w.x - sl[i].x, dy = w.y - sl[i].y; if (dx * dx + dy * dy < bd) { bd = dx * dx + dy * dy; best = (int)i; } }
                if (best >= 0) reconDrop(sl[best], val); }
        }
    }
    if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT) && inCanvas(m) && curType != LT_RECON) {
        if (isHeapLevel()) { int i = heapHitTree(H, m); if (i < 0) i = heapHitArray(H, m); if (i >= 0) heapClick(i); else panning = true; }
        else {
            TreeNode* n = hitNode(T, m);
            if (n) levelNodeClick(n);
            else { bool used = false;
                if (curType == LT_INSERT && L.phase == 0) { TreeNode* c = nodeById(L.a); if (c) { Vector2 w = GetScreenToWorld2D(m, cam);
                    for (int side = 0; side < 2; ++side) if (!(side == 0 ? c->left : c->right)) { float gx = PM.ax[c->id] + (side == 0 ? -26 : 26), gy = PM.ay[c->id] + 52; float dx = w.x - gx, dy = w.y - gy; if (dx * dx + dy * dy < 22 * 22) { insertGhostClick(side); used = true; } } } }
                if (!used) panning = true; }
        }
    }
    if (curType == LT_RECON && IsMouseButtonPressed(MOUSE_BUTTON_LEFT) && inCanvas(m) && dragTok < 0 && m.y < 620) panning = true;
    if (panning) { if (IsMouseButtonDown(MOUSE_BUTTON_LEFT)) { Vector2 d = GetMouseDelta(); cam.target.x -= d.x / cam.zoom; cam.target.y -= d.y / cam.zoom; } else panning = false; }
}
static void bboxRec(TreeNode* n, float& x0, float& y0, float& x1, float& y1) {
    if (!n) return; float x = PM.ax[n->id], y = PM.ay[n->id];
    if (x < x0) x0 = x; if (x > x1) x1 = x; if (y < y0) y0 = y; if (y > y1) y1 = y;
    bboxRec(n->left, x0, y0, x1, y1); bboxRec(n->right, x0, y0, x1, y1);
}
static void dashedLine(Vector2 a, Vector2 b, float off, Color c) {              // marching dashes
    float dx = b.x - a.x, dy = b.y - a.y, len = std::sqrt(dx * dx + dy * dy); if (len < 1) return; dx /= len; dy /= len;
    const float D = 11, G = 8; float p = -std::fmod(off, D + G);
    for (; p < len; p += D + G) { float s0 = p < 0 ? 0 : p, s1 = p + D > len ? len : p + D; if (s1 > s0) DrawLineEx({a.x + dx * s0, a.y + dy * s0}, {a.x + dx * s1, a.y + dy * s1}, 2.0f, c); }
}
static void drawTravHint() {                       // Hint (H) on the traversal level: show the rule on the graph itself, for ~4 seconds
    if (curType != LT_TRAV || gHintT <= 0 || L.won || L.failed || !T.root || L.pos >= (int)L.seq.size()) return;
    float el = 4.0f - gHintT, fade = clampf(gHintT / 0.8f, 0, 1) * clampf(el / 0.25f, 0, 1); int cr = L.round > 3 ? 3 : L.round;
    if (cr == 3) {                                  // level-order: depth bands light up tier by tier, top to bottom
        int h = BinaryTree::heightOf(T.root); float xa = gMinX - 150, xb = gMaxX + 150;
        for (int d = 0; d < h; ++d) {
            float cy = d * YSTEP, ph = el - d * 0.4f, act = (ph > 0 && ph < 0.9f) ? 1.0f : 0.0f;
            DrawRectangleRec({xa, cy - 36, xb - xa, 72}, Color{70, 218, 238, (unsigned char)((20 + 38 * act) * fade)});
            DrawRectangleRec({xa, cy - 36, xb - xa, 1.5f}, Color{110, 235, 255, (unsigned char)((60 + 100 * act) * fade)}); DrawRectangleRec({xa, cy + 35, xb - xa, 1.5f}, Color{110, 235, 255, (unsigned char)((60 + 100 * act) * fade)});
            char b[24]; std::snprintf(b, sizeof b, "TIER %d", d + 1); txt(b, xa + 8, cy - 8, 13, Fade(C_CYAN, (0.55f + 0.45f * act) * fade));
        }
    } else {                                        // pre / in / post: dashed outline around the subtree being walked
        TreeNode* nx = nodeById(L.seq[L.pos]); if (!nx) return; TreeNode* sub = nx->parent ? nx->parent : nx;
        float x0 = 1e9f, y0 = 1e9f, x1 = -1e9f, y1 = -1e9f; bboxRec(sub, x0, y0, x1, y1); float pad = NR + 18; x0 -= pad; y0 -= pad; x1 += pad; y1 += pad;
        Color c = Fade(C_CYAN, 0.75f * fade); float off = el * 26;
        dashedLine({x0, y0}, {x1, y0}, off, c); dashedLine({x1, y0}, {x1, y1}, off, c); dashedLine({x1, y1}, {x0, y1}, off, c); dashedLine({x0, y1}, {x0, y0}, off, c);
        DrawRectangleRec({x0, y0, x1 - x0, y1 - y0}, Color{70, 218, 238, (unsigned char)(14 * fade)});
        char b[64]; std::snprintf(b, sizeof b, "%s: %s", TRAV_NM[cr], TRAV_RULE[cr]); txtC(b, (x0 + x1) / 2, y0 - 10, 13, Fade(C_CYAN, fade));
    }
}
static void drawLevelWorld() {
    Vector2 m = GetMousePosition();
    if (isHeapLevel()) { drawHeapScene(H); return; }
    TreeNode* hov = (inCanvas(m) && dragTok < 0) ? hitNode(T, m) : nullptr;
    drawTreeScene(T, hov);
    BeginScissorMode((int)canvasRect().x, (int)canvasRect().y, (int)canvasRect().width, (int)canvasRect().height); BeginMode2D(cam);
    drawTravHint();
    if (curType == LT_INSERT && L.phase == 0) { TreeNode* c = nodeById(L.a);
        if (c) for (int side = 0; side < 2; ++side) if (!(side == 0 ? c->left : c->right)) { float gx = PM.ax[c->id] + (side == 0 ? -26 : 26), gy = PM.ay[c->id] + 52;
            DrawRing({gx, gy}, 12, 14, 0, 360, 24, C_GOLD); txtC(side == 0 ? "L" : "R", gx, gy, 12, C_GOLD); } }
    if (curType == LT_RECON) { SlotArray sl = reconSlots(); for (size_t i = 0; i < sl.size(); ++i) { DrawRing({sl[i].x, sl[i].y}, 12, 14, 0, 360, 24, C_GOLD);
        txtC(sl[i].parent == 0 ? "root" : (sl[i].side == 0 ? "L" : "R"), sl[i].x, sl[i].y, 10, C_GOLD); } }
    EndMode2D(); EndScissorMode();
    if (curType == LT_RECON) {
        DrawRectangle(0, 622, PANEL_X, 80, Color{22, 24, 40, 255}); txt("TOKENS (drag into a slot)", 20, 612, 11, C_DIM);
        for (size_t i = 0; i < L.keys.size(); ++i) { if ((int)i == dragTok) continue; Rectangle r = {20.0f + i * 48, 632, 42, 34}; DrawRectangleRec(r, C_BTN); DrawRectangleLinesEx(r, 1, C_DIM);
            char b[16]; std::snprintf(b, sizeof b, "%d", L.keys[i]); txtC(b, r.x + 21, r.y + 17, 14, C_TXT); }
        if (dragTok >= 0 && dragTok < (int)L.keys.size()) { char b[16]; std::snprintf(b, sizeof b, "%d", L.keys[dragTok]); DrawCircle((int)m.x, (int)m.y, 20, C_GOLD); txtC(b, m.x, m.y, 14, BLACK); }
    }
    if (curType == LT_HEIGHT || curType == LT_LCA) {
        bool need = (curType == LT_HEIGHT && (L.sel >= 0 || L.phase == 1)) || (curType == LT_LCA && L.phase == 1);
        if (need) { DrawRectangle(300, 640, 380, 40, Color{10, 10, 20, 240}); DrawRectangleLines(300, 640, 380, 40, C_GOLD); txt("answer:", 312, 652, 14, C_DIM); txt((inputBuf + "_").c_str(), 390, 650, 18, C_GOLD); txt("(Enter)", 560, 654, 12, C_DIM); }
    }
}
static StrArray splitSteps(const std::string& s) {
    StrArray o; std::string cur2;
    for (size_t i = 0; i <= s.size(); ++i) { if (i == s.size() || s[i] == '|') { if (!cur2.empty()) o.push_back(cur2); cur2.clear(); } else cur2 += s[i]; }
    return o;
}
static void drawCheck(float cx, float cy, float sz, Color c) { DrawLineEx({cx - sz * 0.55f, cy}, {cx - sz * 0.1f, cy + sz * 0.45f}, 3, c); DrawLineEx({cx - sz * 0.1f, cy + sz * 0.45f}, {cx + sz * 0.6f, cy - sz * 0.45f}, 3, c); }
// ================================================================== the right-hand DECK
// ONE panel that loops through four pages: Mission (& Traversal)  ->  Current Round  ->  Event Log  ->  Key Idea  ->  back to Mission.
// The footer button (or the tabs in the header) turn the page. The action buttons of a level (rotate, extract ...) live in a "Tools" dock
// that stays on screen on every page, so the log can be read while playing.
static int gDeckPage = 0; static float gDeckFlash = 0;       // gDeckFlash: 1 -> 0 sweep line after a page turn
static const char* const DECK_NAME[4] = {"MISSION", "CURRENT ROUND", "EVENT LOG", "KEY IDEA"};
static const char* const DECK_TAB[4] = {"Mission", "Round", "Log", "Idea"};
static const char* const DECK_NEXT[4] = {"Next: Current Round", "Next: Event Log", "Next: Key Idea", "Next: Mission"};
static void deckGo(int p) { gDeckPage = ((p % 4) + 4) % 4; gDeckFlash = 1.0f; }
static void chamfFill(Rectangle r, float c, Color col, bool botCut = true) {      // rectangle with the top-left corner (and optionally the bottom-right) cut at 45 degrees
    float x = r.x, y = r.y, w = r.width, h = r.height;
    DrawRectangleRec({x, y + c, w, h - c - (botCut ? c : 0)}, col);
    DrawTriangle({x + c, y}, {x + w, y}, {x + w, y + c}, col); DrawTriangle({x + c, y}, {x + w, y + c}, {x, y + c}, col);
    if (botCut) { DrawTriangle({x, y + h - c}, {x + w, y + h - c}, {x + w - c, y + h}, col); DrawTriangle({x, y + h - c}, {x + w - c, y + h}, {x, y + h}, col); }
}
static void chamfLines(Rectangle r, float c, float t, Color col) {
    float x = r.x, y = r.y, w = r.width, h = r.height;
    DrawLineEx({x + c, y}, {x + w, y}, t, col); DrawLineEx({x + w, y}, {x + w, y + h - c}, t, col); DrawLineEx({x + w, y + h - c}, {x + w - c, y + h}, t, col);
    DrawLineEx({x + w - c, y + h}, {x, y + h}, t, col); DrawLineEx({x, y + h}, {x, y + c}, t, col); DrawLineEx({x, y + c}, {x + c, y}, t, col);
}
static void deckChevron(float cx, float cy, int d, Color c) { DrawLineEx({cx - 3.0f * d, cy - 6}, {cx + 3.0f * d, cy}, 2.2f, c); DrawLineEx({cx + 3.0f * d, cy}, {cx - 3.0f * d, cy + 6}, 2.2f, c); }
static bool deckButton(Rectangle r, const char* label, Color ac, bool primary, int arrow, bool en = true) {
    Vector2 m = GetMousePosition(); bool hot = en && CheckCollisionPointRec(m, r), down = hot && IsMouseButtonDown(MOUSE_BUTTON_LEFT);
    Rectangle q = {r.x, r.y + (down ? 1.0f : 0.0f), r.width, r.height};
    Color bg = !en ? Color{22, 27, 48, 255} : (primary ? (hot ? lerpC(ac, WHITE, 0.28f) : ac) : (hot ? Color{46, 60, 108, 255} : Color{28, 36, 70, 255}));
    Color fg = !en ? C_GREY : (primary ? Color{8, 12, 26, 255} : (hot ? WHITE : C_TXT));
    if (en && !primary) chamfLines(q, 7, 1, hot ? ac : Color{80, 96, 150, 255});
    chamfFill(q, 7, bg, false);
    if (label && label[0]) { txt(label, q.x + 14, q.y + q.height / 2 - 7, 14, fg); if (arrow) deckChevron(q.x + q.width - 16, q.y + q.height / 2, arrow, fg); }
    else if (arrow) deckChevron(q.x + q.width / 2, q.y + q.height / 2, arrow, fg);
    if (hot && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) { gUiConsumed = true; return true; }
    return false;
}
static void segBar(float x, float y, float w, float h, int n, int done, Color on, Color off) {       // n equal cells, the first `done` lit
    if (n <= 0) return; float gap = 2, cw = (w - (n - 1) * gap) / n;
    if (cw < 5) { DrawRectangleRec({x, y, w, h}, off); DrawRectangleRec({x, y, w * clampf((float)done / n, 0, 1), h}, on); return; }
    for (int i = 0; i < n; ++i) DrawRectangleRec({x + i * (cw + gap), y, cw, h}, i < done ? on : off);
}
static void deckTile(float x, float y, float w, const char* label, const char* val, Color vc, Color ac) {
    chamfFill({x, y, w, 44}, 8, Color{20, 27, 54, 255}, false); DrawRectangleRec({x, y + 12, 2, 32}, Fade(ac, 0.8f));
    txt(label, x + 10, y + 7, 10, C_DIM); txt(val, x + 10, y + 22, 16, vc);
}
static void deckStats(float x, float y, float cw, Color ac) {
    float w = (cw - 12) / 3; char b[32];
    std::snprintf(b, sizeof b, "%d / %d", L.alarm, L.capacity); deckTile(x, y, w, "ALARM", b, L.capacity > 0 && L.alarm > L.capacity * 0.8f ? C_RED : C_TXT, ac);
    std::snprintf(b, sizeof b, "%d", L.penalties); deckTile(x + w + 6, y, w, "PENALTIES", b, L.penalties > 0 ? Color{255, 130, 130, 255} : C_TXT, ac);
    std::snprintf(b, sizeof b, "%d", L.hints); deckTile(x + 2 * (w + 6), y, w, "HINTS", b, L.hints > 0 ? C_YEL : C_TXT, ac);
}
static void deckSection(const char* label, float x, float y, float w, Color ac) { txt(label, x, y, 11, ac); DrawRectangleRec({x + MeasureText(label, 11) + 8, y + 6, w - MeasureText(label, 11) - 8, 1}, Fade(ac, 0.28f)); }

// ---- page 0: mission. Traversal level = the four patrols; every other level = goal + how-to-play stepper + key idea
static float deckMissionTrav(float x, float y, float cw, float bot, Color ac) {
    y = wrapText("Click the rooms in the order the guards patrol. Finish all four rounds.", x, y, cw, 12, C_TXT) + 10;
    float pulse = 0.5f + 0.5f * std::sin(gT * 3.0f);
    for (int i = 0; i < 4; ++i) {
        bool done = i < L.round || L.won, act = (i == L.round) && !L.won; Rectangle r = {x, y, cw, 50};
        chamfFill(r, 10, act ? Color{24, 58, 88, 255} : (done ? Color{20, 34, 58, 255} : Color{17, 23, 46, 255}), false);
        chamfLines(r, 10, act ? 2.0f : 1.0f, act ? Fade(ac, 0.55f + 0.4f * pulse) : (done ? Color{70, 130, 110, 255} : Color{48, 58, 96, 255}));
        Rectangle nb = {r.x + 10, r.y + 9, 32, 32}; DrawRectangleRec(nb, act ? C_GOLD : (done ? Color{50, 110, 90, 255} : Color{34, 42, 76, 255}));
        char n[4]; std::snprintf(n, sizeof n, "%d", i + 1); txtC(n, nb.x + 16, nb.y + 16, 16, act ? BLACK : (done ? WHITE : C_GREY));
        txt(TRAV_UP[i], r.x + 52, r.y + 9, 15, act ? C_GOLD : (done ? C_TXT : C_GREY));
        txt(act ? "in play now" : TRAV_RULE[i], r.x + 52, r.y + 29, 11, act ? ac : C_DIM);
        if (done) drawCheck(r.x + r.width - 22, r.y + 24, 13, C_GREEN);
        y += 58;
    }
    (void)bot; return y;
}
static float deckMissionGeneric(float x, float y, float cw, float bot, Color ac) {
    std::string goal = cur.goal.empty() ? cur.brief : cur.goal;
    y = wrapText(goal.c_str(), x, y, cw, 12, C_TXT) + 12;
    StrArray st = splitSteps(cur.steps); int ns = (int)st.size();
    if (ns > 0) {
        if (gStep >= ns) gStep = ns - 1; if (gStep < 0) gStep = 0;
        deckSection("HOW TO PLAY", x, y + 3, cw - 84, ac);
        char b[24]; std::snprintf(b, sizeof b, "%d/%d", gStep + 1, ns); txtC(b, x + cw - 56, y + 11, 11, C_DIM);
        if (deckButton({x + cw - 44, y, 20, 22}, "", ac, false, -1, gStep > 0)) --gStep;
        if (deckButton({x + cw - 20, y, 20, 22}, "", ac, false, 1, gStep < ns - 1)) ++gStep;
        y += 30; float th = 0; for (int i = 0; i < ns; ++i) { float h = wrapText(st[i].c_str(), 0, 0, cw - 52, 12, C_TXT, false); if (h > th) th = h; }
        float bh = th + 24; if (bh < 80) bh = 80;
        chamfFill({x, y, cw, bh}, 10, Color{18, 25, 50, 255}, false); DrawRectangleRec({x, y + 10, 3, bh - 10}, ac);
        DrawCircleV({x + 24, y + 22}, 11, ac); std::snprintf(b, sizeof b, "%d", gStep + 1); txtC(b, x + 24, y + 22, 13, BLACK);
        wrapText(st[gStep].c_str(), x + 44, y + 12, cw - 52, 12, C_TXT); y += bh + 14;
    }
    (void)bot;
    return y;
}
// ---- page 1: current round
static float deckRound(float x, float y, float cw, float bot, Color ac) {
    (void)bot; bool trav = curType == LT_TRAV; char b[96];
    int rounds = trav ? 4 : (L.rounds > 0 ? L.rounds : 1), cr = L.won ? rounds - 1 : (L.round > rounds - 1 ? rounds - 1 : L.round);
    txt("ROUND", x, y, 11, C_CYAN); std::snprintf(b, sizeof b, "%d", cr + 1); txt(b, x, y + 14, 44, C_GOLD);
    float nw = (float)MeasureText(b, 44); std::snprintf(b, sizeof b, "/ %d", rounds); txt(b, x + nw + 8, y + 36, 20, C_DIM);
    if (trav) { txt(TRAV_UP[cr], x + 104, y + 24, 17, C_TXT); txt(TRAV_RULE[cr], x + 104, y + 46, 11, C_DIM); }
    else if (rounds > 1) { txt(L.won ? "all rounds done" : "in progress", x + 104, y + 36, 12, C_DIM); }
    y += 70;
    if (rounds > 1) { segBar(x, y, cw, 8, rounds, L.won ? rounds : cr, C_GREEN, Color{34, 42, 76, 255}); y += 20; }
    if (trav) {
        int total = (int)L.seq.size(), left = total - L.pos; if (left < 0) left = 0; if (L.won) left = 0;
        deckSection("ROOMS IN THIS PATROL", x, y, cw, ac); y += 20; segBar(x, y, cw, 10, total, L.won ? total : L.pos, ac, Color{34, 42, 76, 255}); y += 16;
        std::snprintf(b, sizeof b, "%d done  -  %d remaining", total - left, left); txt(b, x, y, 12, C_TXT); y += 28;
        std::string nx;
        if (L.won) nx = "All four patrols predicted. Vault cracked!";
        else if (L.pos == 0) nx = (L.seq.size() && T.root && L.seq[0] == T.root->id) ? std::string("Start at the glowing root room, then follow: ") + TRAV_RULE[cr] + "." : std::string("Find the first room of this patrol: ") + TRAV_RULE[cr] + ".";
        else { TreeNode* last = nodeById(L.seq[L.pos - 1]); nx = "Last room: " + std::to_string(last ? last->value : 0) + ". Rule: " + TRAV_RULE[cr] + "."; }
        float nh = wrapText(nx.c_str(), 0, 0, cw - 22, 12, C_YEL, false);
        chamfFill({x, y, cw, nh + 34}, 10, Color{20, 30, 58, 255}, false); DrawRectangleRec({x, y + 10, 3, nh + 24}, C_YEL);
        txt("NEXT ROOM EXPECTED", x + 14, y + 8, 10, C_CYAN); wrapText(nx.c_str(), x + 14, y + 22, cw - 22, 12, C_YEL); y += nh + 46;
    } else {
        std::string now = (curType == LT_RECON) ? std::string("Drag a number token from the tray into a gold slot. Both lists are in the top bar.") : objective();
        float nh = wrapText(now.c_str(), 0, 0, cw - 22, 12, C_YEL, false);
        chamfFill({x, y, cw, nh + 34}, 10, Color{20, 30, 58, 255}, false); DrawRectangleRec({x, y + 10, 3, nh + 24}, C_YEL);
        txt("DO THIS NOW", x + 14, y + 8, 10, C_CYAN); wrapText(now.c_str(), x + 14, y + 22, cw - 22, 12, C_YEL); y += nh + 46;
    }
    deckSection("LEVEL STATUS", x, y, cw, ac); y += 20; deckStats(x, y, cw, ac); y += 58;
    if (!logLines.empty()) {
        const LogLine& l = logLines[logLines.size() - 1]; Color c = l.k == 'g' ? C_GREEN : (l.k == 'b' ? Color{255, 130, 130, 255} : (l.k == 'e' ? C_YEL : C_TXT));
        deckSection("LATEST EVENT", x, y, cw, ac); y += 20; y = wrapText(l.s.c_str(), x + 2, y, cw - 4, 12, c) + 4;
    }
    return y;
}
// ---- page 3: key idea (+ the rules / star goals worth remembering)
static float deckIdea(float x, float y, float cw, float bot, Color ac) {
    (void)bot; std::string tip = cur.tip.empty() ? std::string("No key idea for this level. Open the Guide for the full briefing.") : cur.tip;
    float th = wrapText(tip.c_str(), 0, 0, cw - 30, 14, C_TXT, false);
    chamfFill({x, y, cw, th + 30}, 12, Color{22, 31, 62, 255}, false); DrawRectangleRec({x, y + 12, 3, th + 18}, ac);
    wrapText(tip.c_str(), x + 16, y + 14, cw - 30, 14, C_TXT); y += th + 46;
    if (curType == LT_TRAV) {
        deckSection("THE FOUR PATROLS", x, y, cw, ac); y += 22;
        for (int i = 0; i < 4; ++i) { txt(TRAV_UP[i], x + 2, y, 13, C_GOLD); txt(TRAV_RULE[i], x + 110, y + 1, 12, C_DIM); y += 22; }
        y += 10;
    }
    deckSection("STAR GOALS", x, y, cw, ac); y += 22; char b[160];
    const char* sl[3] = {"3 stars", "2 stars", "1 star"}; int par = L.optimal;
    std::snprintf(b, sizeof b, "%d steps or fewer, no penalties, no hints.", par); const char* tx[3] = {b, 0, "Crack the vault before the alarm fills."}; char b2[160];
    std::snprintf(b2, sizeof b2, "Up to %d steps with at most 1 penalty.", (par * 5) / 4); tx[1] = b2;
    for (int i = 0; i < 3; ++i) { drawStar(x + 8, y + 8, 7, i == 2 ? Color{190, 150, 60, 255} : C_GOLD); txt(sl[i], x + 22, y, 12, C_GOLD); y = wrapText(tx[i], x + 22, y + 16, cw - 24, 11, C_DIM) + 8; }
    return y;
}
// ---- page 2: event log, drawn as a timeline (time stamp | rail with a dot per event | text)
static void deckLog(float x, float top, float w, float bot, Color ac) {
    char b[32]; int n = (int)logLines.size(); std::snprintf(b, sizeof b, "%d event%s", n, n == 1 ? "" : "s"); deckSection(b, x, top, w, ac); top += 22;
    if (!animCaption.empty()) top = wrapText(animCaption.c_str(), x, top, w, 12, C_YEL) + 8;
    const float tw = w - 60; int st = n; float used = 0;
    while (st > 0) { float h = wrapText(logLines[st - 1].s.c_str(), 0, 0, tw, 11, C_TXT, false) + 9; if (used + h > bot - top) break; used += h; --st; }
    float y = top, firstY = -1, lastY = 0;
    for (int i = st; i < n; ++i) {
        const LogLine& l = logLines[i]; bool newest = i == n - 1;
        Color c = l.k == 'g' ? C_GREEN : (l.k == 'b' ? Color{255, 130, 130, 255} : (l.k == 'e' ? C_YEL : (newest ? C_TXT : Color{176, 184, 214, 255})));
        if (firstY < 0) firstY = y + 6; lastY = y + 6;
        int s = (int)l.t; char ts[16]; std::snprintf(ts, sizeof ts, "%02d:%02d", s / 60, s % 60); txt(ts, x, y, 11, C_DIM);
        float h = wrapText(l.s.c_str(), x + 60, y, tw, 11, c);
        y = h + 9;
    }
    if (firstY >= 0 && lastY > firstY) DrawRectangleRec({x + 46, firstY, 1.5f, lastY - firstY}, Fade(ac, 0.35f));
    y = top; for (int i = st; i < n; ++i) {
        const LogLine& l = logLines[i]; Color dc = l.k == 'g' ? C_GREEN : (l.k == 'b' ? C_RED : (l.k == 'e' ? C_YEL : C_CYAN)); bool newest = i == n - 1;
        DrawCircleV({x + 46.7f, y + 6}, newest ? 4.5f : 3.0f, dc); if (newest) DrawRing({x + 46.7f, y + 6}, 6, 7.5f, 0, 360, 16, Fade(dc, 0.5f));
        y = wrapText(l.s.c_str(), 0, 0, tw, 11, C_TXT, false) + 9 + y;   // measure only (text already drawn above)
    }
    if (n == 0) txt("Nothing has happened yet.", x, top, 12, C_DIM);
}
// ---- tools dock: the level's action buttons, shown under every page
static float deckDockH() {
    float h = 0;
    if (curType == LT_MIRROR) h = 28; else if (curType == LT_DELETE) h = 62; else if (curType == LT_SINGLE) h = 48; else if (curType == LT_DOUBLE) h = 78;
    else if (curType == LT_PREDICT) h = 48; else if (isHeapLevel()) h = (curType != LT_HBUILD && curType != LT_HREPAIR ? 34.0f : 0.0f) + 42;
    return h > 0 ? h + 38 : 0;
}
static void deckTools(float x, float y, float pw) {
    float w = (pw - 10) / 2, h = 28;
    if (curType == LT_MIRROR) { if (button({x, y, pw, h}, "Auto mirror (counts as hint)")) mirrorAuto(); }
    if (curType == LT_DELETE) { if (button({x, y, w, h}, "Leaf")) deleteCasePick(0); if (button({x + w + 10, y, w, h}, "One child")) deleteCasePick(1); if (button({x, y + 34, pw, h}, "Two children (successor)")) deleteCasePick(2); }
    if (curType == LT_SINGLE || curType == LT_DOUBLE) {
        if (button({x, y, w, h}, "Rotate Left")) rotateButton(true); if (button({x + w + 10, y, w, h}, "Rotate Right")) rotateButton(false);
        if (curType == LT_DOUBLE) { txt("Identify the case first:", x, y + 34, 11, C_DIM); const char* n[] = {"LL", "RR", "LR", "RL"}; float bw = (pw - 12) / 4;
            for (int i = 0; i < 4; ++i) if (button({x + i * (bw + 4), y + 50, bw, 26}, n[i], L.phase == 0)) identifyCase(i); }
        else txt("Click a room to pick the pivot.", x, y + 34, 11, C_DIM);
    }
    if (curType == LT_PREDICT) { txt("Predict the rotation for the next insert:", x, y - 2, 11, C_DIM); const char* n[] = {"None", "LL", "RR", "LR", "RL"}; float bw = (pw - 16) / 5;
        for (int i = 0; i < 5; ++i) if (button({x + i * (bw + 4), y + 16, bw, h}, n[i], L.phase == 0)) predictPick(i == 0 ? -1 : i - 1); }
    if (isHeapLevel()) {
        if (curType != LT_HBUILD && curType != LT_HREPAIR) { if (button({x, y, pw, h}, "Extract Max")) heapExtract(); y += 34; }
        txt("Click two cells (array or tree) to swap.", x, y, 11, C_DIM); txt("Swap a parent with its LARGER child.", x, y + 14, 11, C_DIM);
        txt("! marks a violation; labels mark ACTIVE / SORTED.", x, y + 28, 11, C_DIM);
    }
}
static void drawDeck() {
    Color ac = actCol(cur.act); const float c = 16;
    Rectangle r = {PANEL_X + 6, (float)HUD_H + 6, (float)(WIN_W - PANEL_X - 12), (float)(BAR_Y - 6 - HUD_H - 6)};
    const float hh = 66, fh = 46; float cx = r.x + 16, cw = r.width - 32;
    if (gDeckFlash > 0) { gDeckFlash -= gDt / 0.45f; if (gDeckFlash < 0) gDeckFlash = 0; }
    // frame: shadow, steel body, header block, outline, accent notch on the top edge
    chamfFill({r.x + 3, r.y + 5, r.width, r.height}, c, Color{0, 0, 0, 100});
    chamfFill(r, c, Color{11, 15, 32, 250});
    chamfFill({r.x + 1, r.y + 1, r.width - 2, hh}, c - 1, Color{20, 28, 58, 255}, false);
    chamfLines({r.x - 2, r.y - 2, r.width + 4, r.height + 4}, c + 1, 3, Fade(ac, 0.10f)); chamfLines(r, c, 1.5f, Fade(ac, 0.75f));
    DrawRectangleRec({r.x + c + 10, r.y, 56, 3}, ac);
    // header: page title, page counter, the three tabs
    bool trav = curType == LT_TRAV; const char* title = (gDeckPage == 0 && trav) ? "MISSION & TRAVERSAL" : DECK_NAME[gDeckPage];
    txt(title, cx, r.y + 13, 17, WHITE); char pc[16]; std::snprintf(pc, sizeof pc, "%d / 4", gDeckPage + 1); txt(pc, r.x + r.width - 16 - MeasureText(pc, 11), r.y + 18, 11, C_DIM);
    float tw3 = (cw - 9) / 4; Vector2 m = GetMousePosition();
    for (int i = 0; i < 4; ++i) {
        Rectangle t = {cx + i * (tw3 + 3), r.y + 38, tw3, 22}; bool on = i == gDeckPage, hot = CheckCollisionPointRec(m, t) && !on;
        DrawRectangleRec(t, on ? ac : (hot ? Color{44, 58, 104, 255} : Color{27, 35, 68, 255})); txtC(DECK_TAB[i], t.x + t.width / 2, t.y + 11, 11, on ? Color{8, 12, 26, 255} : (hot ? WHITE : C_DIM));
        if (hot && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) { gUiConsumed = true; deckGo(i); }
    }
    if (gDeckFlash > 0) { float k = 1 - gDeckFlash * gDeckFlash; DrawRectangleRec({r.x + 1, r.y + hh - 1, (r.width - 2) * k, 3}, Fade(WHITE, gDeckFlash)); }
    // footer: back + next (the loop)
    float fy = r.y + r.height - fh; DrawRectangleRec({r.x + 14, fy, r.width - 28, 1}, Fade(ac, 0.28f));
    if (deckButton({r.x + 14, fy + 8, 32, 30}, "", ac, false, -1)) deckGo(gDeckPage - 1);
    if (deckButton({r.x + 52, fy + 8, r.width - 52 - 22, 30}, DECK_NEXT[gDeckPage], ac, true, 1)) deckGo(gDeckPage + 1);
    // tools dock
    float dock = deckDockH(), bodyTop = r.y + hh + 14, bodyBot = fy - 8 - dock;
    if (dock > 0) { float dy = fy - 4 - dock; DrawRectangleRec({r.x + 14, dy, r.width - 28, 1}, Fade(ac, 0.28f)); txt("TOOLS", cx, dy + 9, 11, ac); deckTools(cx, dy + 30, cw); }
    // body
    if (gDeckPage == 0) { if (trav) deckMissionTrav(cx, bodyTop, cw, bodyBot, ac); else deckMissionGeneric(cx, bodyTop, cw, bodyBot, ac); }
    else if (gDeckPage == 1) deckRound(cx, bodyTop, cw, bodyBot, ac);
    else if (gDeckPage == 2) deckLog(cx, bodyTop, cw, bodyBot, ac);
    else deckIdea(cx, bodyTop, cw, bodyBot, ac);
}
// ---- the right-hand column (Mission / Traversal Center + Event Log) slides out to the right and back. Tab key or the little tab on its edge.
static bool gPanelOpen = true; static float gPanelT = 0;     // gPanelT: 0 = shown, 1 = hidden (animated)
static void drawSidePanels() {
    float target = gPanelOpen ? 0.0f : 1.0f;
    if (gPanelT != target) { gPanelT += (target > gPanelT ? 1.0f : -1.0f) * gDt / 0.32f; if (gPanelT < 0) gPanelT = 0; if (gPanelT > 1) gPanelT = 1; if (std::fabs(gPanelT - target) < 0.001f) gPanelT = target; fitCamera(); }
    float e = gPanelT * gPanelT * (3 - 2 * gPanelT), shift = e * (WIN_W - PANEL_X) ; gPanelShift = shift;
    BeginMode2D(Camera2D{{shift, 0}, {0, 0}, 0, 1}); SetMouseOffset((int)-shift, 0);
    if (shift < WIN_W - PANEL_X - 1) drawDeck();
    Rectangle tab = {(float)PANEL_X - 24, (float)HUD_H + 8, 24, 70}; bool hot = CheckCollisionPointRec(GetMousePosition(), tab);       // handle on the panel's left edge
    rrect({tab.x + 2, tab.y + 3, tab.width, tab.height}, 8, Color{0, 0, 0, 90}); rrect(tab, 8, hot ? Color{60, 80, 140, 255} : Color{30, 38, 74, 255}); rrectLines(tab, 8, hot ? 2.0f : 1.0f, hot ? C_CYAN : Color{110, 122, 180, 255});
    float cx = tab.x + 12, cy = tab.y + 35, d = gPanelOpen ? 1.0f : -1.0f;                                                                   // chevron: > hides, < shows
    DrawLineEx({cx - 3 * d, cy - 8}, {cx + 3 * d, cy}, 2.5f, hot ? WHITE : C_TXT); DrawLineEx({cx + 3 * d, cy}, {cx - 3 * d, cy + 8}, 2.5f, hot ? WHITE : C_TXT);
    if (hot && IsMouseButtonPressed(MOUSE_BUTTON_LEFT) && !gUiConsumed) { gUiConsumed = true; gPanelOpen = !gPanelOpen; }
    EndMode2D(); SetMouseOffset(0, 0);
    if (IsKeyPressed(KEY_TAB)) gPanelOpen = !gPanelOpen;
}
static void levelFrame() {
    aria::active = true; aria::layout(curType == LT_RECON ? 52.0f : 0.0f, isHeapLevel() ? 560.0f : 634.0f);
    if (!L.won && !L.failed) gLevelClock += gDt;
    for (size_t i = 0; i < gWrongT.size(); ++i) if (gWrongT[i] > 0) gWrongT[i] -= gDt;
    if (gHintT > 0) gHintT -= gDt;
    gOrder.clear(); if (curType == LT_TRAV) for (int i = 0; i < L.pos && i < (int)L.seq.size(); ++i) { int id = L.seq[i]; while ((int)gOrder.size() <= id) gOrder.push_back(0); gOrder[id] = i + 1; }
    gGlowId = (curType == LT_TRAV && !L.won && !L.failed && L.pos == 0 && L.seq.size() && T.root && L.seq[0] == T.root->id) ? T.root->id : -1;
    updateCamera(); levelUpdate(gDt); updateAnim(gDt);
    if (isHeapLevel()) { heapLayout(H); HM.step(gDt); AM.step(gDt); } else { PM.ensure(0); layoutTree(T.root); PM.step(gDt); }
    levelInput();
    if (L.won || L.failed) { if (L.won && cur.type.size() && starsSaved[curIdx] < starsNow()) { starsSaved[curIdx] = starsNow(); } if (L.won && curIdx >= 0 && curIdx < 128 && scoreNow() > bestScore[curIdx]) bestScore[curIdx] = scoreNow(); saveGame(); screen = S_RESULT; gResultT = 0; }
    backdrop(); drawLevelWorld();
    char t[96]; std::snprintf(t, sizeof t, "Act %d - Level %d: %s", cur.act, cur.num, cur.title.c_str());
    drawHud(t, objective(), true); drawSidePanels(); drawMsgBar(); drawBar(true);
    aria::frame(gDt, L.alarm, L.capacity, L.optimal, L.won || L.failed, L.alarm + 31 * L.pos + 977 * L.phase + 7919 * L.round + 104729 * L.penalties + 13 * L.sel);
    aria::draw(gT);
    if (aria::dirty) { saveGame(); aria::dirty = false; }
}
static void drawConfetti(float t) {
    for (int i = 0; i < 90; ++i) {
        float seed = (float)((i * 7919) % 1000) / 1000.0f; float x = seed * WIN_W + std::sin(t * 2 + i) * 24, y = -20 + std::fmod(t * (110 + (i % 7) * 26) + seed * 900, 820.0f);
        Color c = (i % 4 == 0) ? C_GOLD : ((i % 4 == 1) ? C_CYAN : ((i % 4 == 2) ? C_GREEN : C_PURPLE));
        DrawRectangleRec({x, y, 6, 10}, Fade(c, 0.85f));
    }
}
static void resultScreen() {
    gResultT += gDt; float tt = gResultT; gGlowId = -1;
    backdrop(); drawLevelWorld(); drawHud("Result", L.won ? "Level complete!" : "ALARM FULL - the guards arrived", true);
    DrawRectangle(0, HUD_H, WIN_W, WIN_H - HUD_H, Color{0, 0, 0, 175});
    if (L.won && gFx) drawConfetti(tt);
    Color ac = L.won ? C_GOLD : C_RED; float slide = clampf(tt / 0.35f, 0, 1); slide = 1 - (1 - slide) * (1 - slide);
    Rectangle r = {290, 74 + (1 - slide) * 40, 700, 590}; float ox = 0;
    rrect({r.x + 3, r.y + 5, r.width, r.height}, 16, Color{0, 0, 0, 120}); rrect(r, 16, C_PANEL); gradV({r.x + 1, r.y + 1, r.width - 2, 110}, Color{44, 48, 86, 255}, C_PANEL, 3); rrectLines(r, 16, 2, ac);
    float cx = r.x + r.width / 2, y0 = r.y;
    char b[160]; std::snprintf(b, sizeof b, "ACT %d  -  LEVEL %d  -  %s", cur.act, cur.num, cur.title.c_str()); txtC(b, cx, y0 + 24, 12, actCol(cur.act));
    txtC(L.won ? "VAULT CRACKED" : "CAUGHT!", cx, y0 + 62, 38, ac);
    int st = L.won ? starsNow() : 0;
    for (int i = 0; i < 3; ++i) { float k = clampf((tt - 0.35f - i * 0.3f) / 0.3f, 0, 1); float sc = k < 1 ? k * 1.35f : 1.0f; float sx = cx - 70 + i * 70; float sy = y0 + 128;
        if (i < st) { if (k > 0) { glow({sx, sy}, 22 * sc, C_GOLD, 4, 0.18f); drawStar(sx, sy, 26 * sc, C_GOLD); } else drawStar(sx, sy, 26, Color{50, 54, 80, 255}); } else drawStar(sx, sy, 26, Color{50, 54, 80, 255}); }
    int sc = scoreNow(); const char* grade = !L.won ? "F" : (st == 3 && sc >= 900 ? "S" : (st == 3 ? "A" : (st == 2 ? "B" : "C")));
    float gx = r.x + 90, gy = y0 + 130; DrawCircleV({gx, gy}, 44, Color{14, 18, 38, 255}); DrawRing({gx, gy}, 40, 44, 0, 360, 48, ac); txtC(grade, gx, gy - 2, 44, ac); txtC("GRADE", gx, gy + 58, 11, C_DIM);
    float ex = clampf(L.alarm > 0 ? (float)L.optimal / L.alarm : 1.0f, 0, 1); int effp = (int)(ex * 100);
    std::snprintf(b, sizeof b, "%d%%", effp); txtC(b, r.x + r.width - 90, gy - 2, 36, ex > 0.8f ? C_GREEN : (ex > 0.5f ? C_YEL : C_RED)); txtC("EFFICIENCY", r.x + r.width - 90, gy + 58, 11, C_DIM);
    float cw = 150, cy = y0 + 214; const char* lab[4] = {"STEPS", "PENALTIES", "HINTS", "BONUS"}; char val[4][32];
    std::snprintf(val[0], 32, "%d  (par %d)", L.alarm, L.optimal); std::snprintf(val[1], 32, "%d  (-%d pts)", L.penalties, L.penaltyPts); std::snprintf(val[2], 32, "%d", L.hints); std::snprintf(val[3], 32, "+%d", L.bonus);
    for (int i = 0; i < 4; ++i) { Rectangle c = {r.x + 24 + i * (cw + 12), cy, cw, 54}; rrect(c, 10, Color{14, 18, 38, 255}); rrectLines(c, 10, 1, Color{60, 70, 112, 255}); txtC(lab[i], c.x + cw / 2, c.y + 14, 10, C_DIM); txtC(val[i], c.x + cw / 2, c.y + 35, 15, C_TXT); }
    float shown = sc * clampf(tt / 1.2f, 0, 1); std::snprintf(b, sizeof b, "SCORE  %d", (int)shown); txtC(b, cx, y0 + 304, 30, C_GOLD);
    Rectangle bar = {r.x + 60, y0 + 330, r.width - 120, 10}; rrect(bar, 5, C_OFF); float bw = bar.width * clampf(shown / 1000.0f, 0, 1); if (bw > 10) rrect({bar.x, bar.y, bw, 10}, 5, C_GOLD);
    float ty = y0 + 356;
    if (!cur.tip.empty()) { float th = wrapText(cur.tip.c_str(), 0, 0, r.width - 70, 12, C_TXT, false); rrect({r.x + 24, ty, r.width - 48, th + 26}, 10, Color{12, 22, 40, 255}); rrectLines({r.x + 24, ty, r.width - 48, th + 26}, 10, 1, C_CYAN);
        txt("KEY IDEA", r.x + 38, ty + 6, 10, C_CYAN); wrapText(cur.tip.c_str(), r.x + 38, ty + 20, r.width - 76, 12, C_TXT); ty += th + 36; }
    if (L.won && !cur.outro.empty()) { float oh = wrapText(cur.outro.c_str(), 0, 0, r.width - 70, 11, C_YEL, false); rrect({r.x + 24, ty, r.width - 48, oh + 10}, 10, Color{32, 26, 14, 255}); wrapText(cur.outro.c_str(), r.x + 38, ty + 6, r.width - 76, 11, C_YEL); }
    if (button({r.x + 40, r.y + r.height - 56, 140, 42}, "Retry")) { startLevel(curIdx); screen = S_LEVEL; gDeckPage = 0; }
    bool actDone = L.won && curIdx + 1 < (int)LEVELS.size() && LEVELS[curIdx + 1].act != cur.act && galaxyOn();       // last level of an Act: the next step is a flight to the next galaxy
    if (L.won && curIdx + 1 < (int)LEVELS.size() && button({r.x + 200, r.y + r.height - 56, actDone ? 250.0f : 200.0f, 42}, actDone ? "Fly to next galaxy >" : "Next level >", true, Color{40, 110, 80, 255})) {
        if (actDone && galaxyFlyNext(cur.act)) {} else { startLevel(curIdx + 1); screen = S_BRIEF; } }
    if (button({r.x + r.width - 220, r.y + r.height - 56, 180, 42}, galaxyOn() ? "Galaxy map" : "Campaign map")) goMap();
    (void)ox; if (IsKeyPressed(KEY_ESCAPE)) goMap();
}

static void endlessStart(bool resume);
static void sbReset(int mode);
// ================================================================== menu, campaign map, briefing, learn
static void txtSp(const char* s, float x, float y, int sz, float sp, Color c) {         // letter-spaced text (each letter placed from the measured width of the text before it, so spacing stays even)
    std::string pre; for (int i = 0; s[i]; ++i) { pre += s[i]; char one[2] = {s[i], 0}; if (s[i] != ' ') DrawText(one, (int)(x + MeasureText(pre.c_str(), sz) - MeasureText(one, sz) + i * sp), (int)y, sz, c); }
}
static float txtSpW(const char* s, int sz, float sp) { int n = (int)std::strlen(s); return n ? MeasureText(s, sz) + (n - 1) * sp : 0; }
static void menuShade() {                         // dark on the left (where the text is), clear on the right, soft fade at the bottom
    for (int x = 0; x < WIN_W; x += 8) { float f = 1.0f - clampf(x / 960.0f, 0, 1); f *= f; DrawRectangleRec({(float)x, 0, 8, (float)WIN_H}, Color{5, 7, 16, (unsigned char)(35 + 195 * f)}); }
    gradV({0, WIN_H - 180.0f, (float)WIN_W, 180}, Color{5, 7, 16, 0}, Color{5, 7, 16, 175}, 4);
}
static float gMenuHot[10];                        // 0..1 hover amount per menu row (smoothed)
static void pwModal();
static void menuScreen() {
    if (gPwOpen) gUiConsumed = true;                                 // the password box swallows clicks meant for the menu
    if (VideoReady()) { VideoDraw(gT, true, WHITE); menuShade(); } else backdrop();      // no frames found -> the old animated backdrop
    const float X = 96;
    txtSp("A DATA STRUCTURES GAME", X, 112, 12, 4, C_DIM);
    txtSp("VAULT", X + 3, 136, 66, 7, Color{0, 0, 0, 120}); txtSp("HEIST", X + 3 + txtSpW("VAULT", 66, 7) + 26, 136, 66, 7, Color{0, 0, 0, 120});
    txtSp("VAULT", X, 133, 66, 7, C_TXT); txtSp("HEIST", X + txtSpW("VAULT", 66, 7) + 26, 133, 66, 7, C_GOLD);
    float pulse = 0.5f + 0.5f * std::sin(gT * 2.0f);
    DrawRectangleRec({X, 224, 64, 2}, Fade(C_GOLD, 0.55f + 0.35f * pulse)); txtSp("THE LIVING VAULT", X, 240, 15, 7, Color{200, 170, 100, 255});

    const char* nm[10]; const char* sb[10]; int act[10]; int n = 0;
    nm[n] = "Campaign";      sb[n] = "4 acts, 20 levels";       act[n++] = S_SYSTEM;
    nm[n] = "Endless mode";  sb[n] = "AVL survival";            act[n++] = S_ENDLESS;
    if (!endlessSaved.empty()) { nm[n] = "Resume endless run"; sb[n] = "pick up where you left off"; act[n++] = 100; }
    nm[n] = "Sandbox";       sb[n] = "free-form editor";        act[n++] = S_SANDBOX;
    nm[n] = "Learn";         sb[n] = "cheat sheets";            act[n++] = S_LEARN;
    nm[n] = "Leaderboard";   sb[n] = "best scores";             act[n++] = S_BOARD;
    nm[n] = "Settings";      sb[n] = "speed, effects";          act[n++] = S_SETTINGS;
    nm[n] = "Dev mode";      sb[n] = gDev ? "level select (unlocked)" : "password protected"; act[n++] = S_DEV;
    nm[n] = "Quit";          sb[n] = "";                        act[n++] = -1;
    Vector2 mp = GetMousePosition();
    for (int i = 0; i < n; ++i) {
        Rectangle hit = {X - 18, 300.0f + i * 46, 470, 42}; bool hot = CheckCollisionPointRec(mp, hit);
        gMenuHot[i] += ((hot ? 1.0f : 0.0f) - gMenuHot[i]) * clampf(gDt * 14, 0, 1); float h = gMenuHot[i];
        if (h > 0.01f) { rrect(hit, 8, Fade(C_GOLD, 0.10f * h)); DrawRectangleRec({hit.x, hit.y + 21 - 14 * h, 3, 28 * h}, C_GOLD); }
        Color base = act[i] < 0 ? Color{150, 156, 184, 255} : Color{214, 218, 238, 255};
        txt(nm[i], X + 12 * h, hit.y + 7, 23, lerpC(base, C_GOLD, h));
        if (h > 0.05f && sb[i][0]) txt(sb[i], X + 270, hit.y + 15, 12, Fade(C_DIM, h));
        if (hot && IsMouseButtonPressed(MOUSE_BUTTON_LEFT) && !gUiConsumed) {
            gUiConsumed = true;
            if (act[i] < 0) gQuit = true;
            else if (act[i] == 100) { screen = S_ENDLESS; endlessStart(true); }
            else if (act[i] == S_DEV) { if (gDev) screen = S_DEV; else { gPwOpen = true; pwBuf.clear(); pwShake = 0; } }
            else { screen = act[i]; if (act[i] == S_ENDLESS) endlessStart(false); if (act[i] == S_SANDBOX) sbReset(1); }
        }
    }
    int ts = totalStars(), mx = (int)LEVELS.size() * 3; char b[64];                       // rank, bottom right
    float rx = WIN_W - 96.0f; const char* rn = rankName(ts); txt(rn, rx - MeasureText(rn, 15), 656, 15, C_GOLD);
    DrawRectangleRec({rx - 220, 684, 220, 3}, Color{255, 255, 255, 40}); DrawRectangleRec({rx - 220, 684, 220 * clampf(mx > 0 ? (float)ts / mx : 0, 0, 1), 3}, C_GOLD);
    std::snprintf(b, sizeof b, "%d / %d stars", ts, mx); txt(b, rx - MeasureText(b, 12), 694, 12, C_DIM);
    txtSp("trees  /  BST  /  AVL  /  Max Heap  /  Heap Sort", X, 714, 11, 2, Color{150, 156, 184, 200});
    pwModal();
}
static void pwModal() {                                            // password box for dev mode: type, Enter = unlock, Esc = cancel
    if (!gPwOpen) return;
    int ch; while ((ch = GetCharPressed()) != 0) if (ch >= 33 && ch < 127 && pwBuf.size() < 16) pwBuf += (char)ch;
    if (IsKeyPressed(KEY_BACKSPACE) && !pwBuf.empty()) pwBuf.pop_back();
    if (IsKeyPressed(KEY_ESCAPE)) { gPwOpen = false; pwBuf.clear(); return; }
    if (IsKeyPressed(KEY_ENTER)) { if (pwBuf == DEV_PASSWORD) { gDev = true; gPwOpen = false; pwBuf.clear(); screen = S_DEV; return; } pwShake = 0.5f; pwBuf.clear(); }
    if (pwShake > 0) pwShake -= gDt;
    DrawRectangleRec({0, 0, (float)WIN_W, (float)WIN_H}, Color{3, 4, 12, 200});
    float sx = pwShake > 0 ? std::sin(pwShake * 60.0f) * 8.0f * (pwShake / 0.5f) : 0.0f; Rectangle r = {440 + sx, 280, 400, 190};
    cardBox(r, "DEV MODE", pwShake > 0 ? C_RED : C_GOLD);
    txtC("Enter the password to unlock every level", r.x + r.width / 2, r.y + 52, 13, C_TXT);
    Rectangle f = {r.x + 40, r.y + 78, r.width - 80, 40}; rrect(f, 8, Color{6, 8, 20, 255}); rrectLines(f, 8, 1.5f, pwShake > 0 ? C_RED : C_CYAN);
    std::string dots; for (size_t i = 0; i < pwBuf.size(); ++i) dots += "*  "; if (std::fmod(gT, 1.0f) < 0.5f) dots += "_";
    txtC(dots.c_str(), f.x + f.width / 2, f.y + 20, 20, C_TXT);
    txtC(pwShake > 0 ? "wrong password" : "Enter = unlock    Esc = cancel", r.x + r.width / 2, r.y + 150, 12, pwShake > 0 ? C_RED : C_DIM);
}
static float gMapHot[128]; static Vector2 gMapPos[128];        // per level: hover amount (smoothed) and node centre
static int gGo = -1; static float gGoT = 0;                    // level the player just clicked + seconds of click ripple played
static Vector2 polyAt(const Vector2* p, int n, float t) {       // point at fraction t (0..1) along a polyline
    float len[8], tot = 0; for (int i = 0; i + 1 < n; ++i) { float dx = p[i + 1].x - p[i].x, dy = p[i + 1].y - p[i].y; len[i] = std::sqrt(dx * dx + dy * dy); tot += len[i]; }
    float d = t * tot; for (int i = 0; i + 1 < n; ++i) { if (d <= len[i] || i + 2 == n) { float f = len[i] > 0 ? clampf(d / len[i], 0, 1) : 0; return {p[i].x + (p[i + 1].x - p[i].x) * f, p[i].y + (p[i + 1].y - p[i].y) * f}; } d -= len[i]; }
    return p[0];
}
static void bracket(float x, float y, float dx, float dy, float len, float th, Color c) {   // L-shaped corner mark; dx, dy = +1/-1 point inward
    DrawRectangleRec({dx > 0 ? x : x - len, dy > 0 ? y : y - th, len, th}, c); DrawRectangleRec({dx > 0 ? x : x - th, dy > 0 ? y : y - len, th, len}, c);
}
static void starFx(float cx, float cy, float r, bool earned) {  // 5-point star: faint outline when not earned, faceted metallic gold when earned
    Vector2 v[10]; for (int i = 0; i < 10; ++i) { float a = (-90 + i * 36) * 3.14159265f / 180, rr = (i % 2 == 0) ? r : r * 0.45f; v[i] = {cx + std::cos(a) * rr, cy + std::sin(a) * rr}; }
    if (earned) { DrawCircleV({cx, cy}, r * 1.5f, Fade(C_GOLD, 0.10f));
        for (int i = 0; i < 10; ++i) DrawTriangle({cx, cy}, v[i], v[(i + 1) % 10], i % 2 ? lerpC(C_GOLD, BLACK, 0.18f) : lerpC(C_GOLD, WHITE, 0.45f)); }
    for (int i = 0; i < 10; ++i) DrawLineEx(v[i], v[(i + 1) % 10], 1.0f, earned ? Color{255, 240, 170, 230} : Color{84, 92, 126, 210});
}
// ================================================================== campaign map: planetary orbs, glass panels, vignette
static float hash01(int n) { unsigned s = (unsigned)n * 2654435761u + 12345u; s ^= s >> 13; s *= 1274126177u; s ^= s >> 16; return (float)(s & 0xFFFF) / 65535.0f; }
static void ringArc(Vector2 c, float a, float b, float tilt, float t0, float t1, float th, Color col) {   // part of a tilted ellipse = orbital ring
    const int N = 26; float ct = std::cos(tilt), st = std::sin(tilt); Vector2 prev = {0, 0};
    for (int i = 0; i <= N; ++i) { float t = t0 + (t1 - t0) * i / N, ex = a * std::cos(t), ey = b * std::sin(t);
        Vector2 p = {c.x + ex * ct - ey * st, c.y + ex * st + ey * ct}; if (i) DrawLineEx(prev, p, th, col); prev = p; }
}
static void discHQ(Vector2 p, float r, Color c) { if (r > 150) DrawRing(p, 0, r, 0, 360, (int)(r / 2.5f), c); else DrawCircleV(p, r, c); }   // smooth edge for the huge horizon planet
static void planetPal(int act, Color& dark, Color& lit, Color& atmo) {   // one world per act: ice / terraformed metal / neon gas giant / volcanic
    if (act == 1) { dark = Color{26, 74, 104, 255}; lit = Color{224, 251, 255, 255}; atmo = Color{140, 235, 255, 255}; }
    else if (act == 2) { dark = Color{12, 28, 74, 255}; lit = Color{128, 180, 242, 255}; atmo = Color{90, 160, 255, 255}; }
    else if (act == 3) { dark = Color{32, 10, 66, 255}; lit = Color{198, 134, 255, 255}; atmo = Color{170, 90, 255, 255}; }
    else { dark = Color{46, 12, 6, 255}; lit = Color{255, 178, 74, 255}; atmo = Color{255, 130, 40, 255}; }
}
// state: 0 = locked (steel), 1 = playable now, 2 = cleared (tinted by 'mark': emerald or gold)
static void drawPlanet(Vector2 c, float r, int act, int seed, int state, Color mark, float pulse, float hov, bool withRing = true) {
    const float PI = 3.14159265f; Color dk, lt, at; planetPal(act, dk, lt, at);
    if (state == 0) { dk = Color{4, 6, 13, 255}; lt = Color{40, 50, 82, 255}; at = Color{90, 150, 255, 255}; }               // dark matter: nearly black, cold-blue rim only
    else if (state == 2) { dk = lerpC(dk, mark, 0.35f); lt = lerpC(lt, mark, 0.50f); at = lerpC(at, mark, 0.70f); }
    const float lx = -0.66f, ly = -0.75f;                                    // direction towards the distant star (upper left)
    const float lightDeg = std::atan2(ly, lx) * 180.0f / PI;                 // about -131 degrees
    float tilt = -0.38f + 0.16f * std::sin(gT * 0.12f + seed), ra = r * 1.85f, rb = r * 0.44f;
    float sat = gT * (0.7f + 0.1f * (seed % 3)) + seed * 1.3f;               // little satellite running along the ring
    Color ringC = lerpC(at, WHITE, 0.35f); float ringA = state == 1 ? 0.55f + 0.30f * pulse : 0.42f + 0.25f * hov;
    // -- atmosphere
    if (!withRing) { for (int i = 6; i >= 1; --i) discHQ(c, r + i * 3.0f, Fade(at, 0.10f * (7 - i) / 6)); } else glow(c, r, at, state == 0 ? 3 : 5, state == 0 ? 0.04f + 0.05f * hov : (state == 1 ? 0.16f + 0.08f * pulse : 0.12f) + 0.08f * hov);
    // -- far half of the orbital ring (passes behind the planet)
    if (state != 0 && withRing) { ringArc(c, ra, rb, tilt, PI, 2 * PI, 3.0f, Fade(ringC, ringA * 0.14f)); ringArc(c, ra, rb, tilt, PI, 2 * PI, 1.2f, Fade(ringC, ringA * 0.55f));
        if (std::sin(sat) < 0) { float ct = std::cos(tilt), st = std::sin(tilt), ex = ra * std::cos(sat), ey = rb * std::sin(sat); DrawCircleV({c.x + ex * ct - ey * st, c.y + ex * st + ey * ct}, 2.0f, Fade(WHITE, 0.55f)); } }
    // -- sphere: a stack of shrinking discs drifting towards the light = radial gradient, dark limb on the far side
    discHQ(c, r + 1.0f, Fade(lerpC(dk, at, 0.30f), 0.95f)); discHQ(c, r, dk);
    const int N = 16;
    for (int k = 1; k < N; ++k) { float f = (float)k / (N - 1), rk = r * (1.0f - 0.84f * f), off = (r - rk) * 0.80f;
        discHQ({c.x + lx * off, c.y + ly * off}, rk, lerpC(dk, lt, std::pow(f, 0.85f))); }
    // -- surface texture (clipped to the disc with chords)
    auto chH = [&](float dy, float th, Color col) { float ya = (dy < 0 ? -dy : dy) + th * 0.5f; float q = r * r - ya * ya; if (q <= 1) return; float hw = std::sqrt(q) - 0.5f; DrawLineEx({c.x - hw, c.y + dy}, {c.x + hw, c.y + dy}, th, col); };
    auto chV = [&](float dx, Color col) { float q = r * r - dx * dx; if (q <= 1) return; float hh = std::sqrt(q) - 0.5f; DrawLineEx({c.x + dx, c.y - hh}, {c.x + dx, c.y + hh}, 1, col); };
    if (state == 0) { for (int i = -2; i <= 2; ++i) chH(i * r * 0.36f, 1, Color{110, 150, 220, 14}); }
    else if (act == 1) {                                                     // icy world: slow wireframe globe + frost glints
        for (int i = -3; i <= 3; ++i) chH(i * r * 0.25f, 1, Fade(WHITE, 0.16f));
        for (int m = 0; m < 4; ++m) chV(r * 0.95f * std::sin(gT * 0.22f + m * PI / 4), Fade(WHITE, 0.16f));
        for (int q = 0; q < 3; ++q) { float lam = hash01(seed * 7 + q) * 6.28f + gT * 0.2f, la = (hash01(seed * 13 + q) - 0.5f) * 1.8f; if (std::cos(lam) > 0.15f) DrawCircleV({c.x + r * 0.8f * std::cos(la) * std::sin(lam), c.y + r * 0.8f * std::sin(la)}, 1.4f, Fade(WHITE, 0.7f)); } }
    else if (act == 2) {                                                     // terraformed metal: plating grid + green continents
        for (int i = -2; i <= 2; ++i) chH(i * r * 0.38f, 1, Color{190, 215, 255, 30});
        for (int m = 0; m < 5; ++m) chV(r * 0.95f * std::sin(gT * 0.18f + m * PI / 5), Color{190, 215, 255, 30});
        for (int q = 0; q < 4; ++q) { float lam = hash01(seed * 5 + q) * 6.28f + gT * 0.18f, la = (hash01(seed * 11 + q) - 0.5f) * 1.7f, cl = std::cos(lam); if (cl > 0.1f) DrawCircleV({c.x + r * 0.82f * std::cos(la) * std::sin(lam), c.y + r * 0.82f * std::sin(la)}, r * (0.16f + 0.10f * hash01(seed + q)) * cl, Color{96, 214, 160, 80}); } }
    else if (act == 3) {                                                     // gas giant: neon bands that shimmer
        static const Color bandC[3] = {Color{255, 90, 220, 255}, Color{90, 225, 255, 255}, Color{160, 110, 255, 255}};
        for (int b = 0; b < 7; ++b) { float dy = -r * 0.80f + b * r * 0.267f, th = r * (0.10f + 0.05f * hash01(seed + b)); chH(dy, th, Fade(bandC[b % 3], 0.17f + 0.08f * std::sin(gT * 1.2f + b + seed))); } }
    else {                                                                   // volcanic: lava pools rotate into view, dark crust lines
        for (int i = -2; i <= 2; ++i) chH(i * r * 0.36f, 1, Color{20, 4, 0, 70});
        for (int q = 0; q < 6; ++q) { float lam = hash01(seed * 3 + q) * 6.28f + gT * 0.17f, la = (hash01(seed * 17 + q) - 0.5f) * 1.9f, cl = std::cos(lam);
            if (cl > 0.1f) { Vector2 p = {c.x + r * 0.84f * std::cos(la) * std::sin(lam), c.y + r * 0.84f * std::sin(la)}; float sz = r * (0.09f + 0.10f * hash01(seed + q * 5)) * cl;
                DrawCircleV(p, sz * 2.0f, Fade(Color{255, 80, 20, 255}, 0.28f)); DrawCircleV(p, sz, Color{255, 214, 110, 235}); } } }
    // -- terminator (shadow side) and rim light (star side)
    for (int j = 0; j < 4; ++j) DrawRing(c, r * (1.0f - 0.085f * (j + 1)), r, lightDeg + 180 - 85, lightDeg + 180 + 85, r > 150 ? 90 : 24, Color{2, 4, 12, (unsigned char)(state == 0 ? 60 : 28)});
    DrawRing(c, r - 1.6f, r, lightDeg - 75, lightDeg + 75, r > 150 ? 90 : 24, state == 0 ? Fade(Color{120, 185, 255, 255}, 0.80f) : Fade(lerpC(lt, WHITE, 0.5f), 0.60f));
    if (state != 0) DrawCircleV({c.x + lx * r * 0.45f, c.y + ly * r * 0.45f}, r * 0.17f, Fade(WHITE, 0.10f));
    // -- near half of the ring (in front of the planet) + satellite
    if (state != 0 && withRing) { ringArc(c, ra, rb, tilt, 0, PI, 3.0f, Fade(ringC, ringA * 0.14f)); ringArc(c, ra, rb, tilt, 0, PI, 1.4f, Fade(ringC, ringA * 0.95f));
        if (std::sin(sat) >= 0) { float ct = std::cos(tilt), st = std::sin(tilt), ex = ra * std::cos(sat), ey = rb * std::sin(sat); Vector2 sp = {c.x + ex * ct - ey * st, c.y + ex * st + ey * ct}; DrawCircleV(sp, 4.5f, Fade(at, 0.25f)); DrawCircleV(sp, 2.0f, Fade(WHITE, 0.95f)); }
        if (hov > 0.05f) for (int q = 1; q <= 14; ++q) { float th = sat - q * 0.10f, ct = std::cos(tilt), st = std::sin(tilt), ex = ra * std::cos(th), ey = rb * std::sin(th);       // hover: particle trail along the orbit
            if (std::sin(th) >= 0) DrawCircleV({c.x + ex * ct - ey * st, c.y + ex * st + ey * ct}, 2.2f - q * 0.12f, Fade(lerpC(at, WHITE, 0.6f), hov * (1.0f - q / 15.0f) * 0.9f)); } }
}
// ---- atomic nucleus node (level map): humming core + three spinning electron rings; locked = dim, unstable core inside a containment shield
static void drawNucleus(Vector2 c, float r, int act, int seed, int state, Color mark, float pulse, float hov, float surge) {
    const float PI = 3.14159265f; Color col = actCol(act); if (state == 2) col = lerpC(col, mark, 0.65f);
    if (state == 0) {
        bool fl = hash01((int)(gT * 14) + seed * 31) < 0.10f; Color dim = Color{80, 104, 160, 255};
        glow(c, r * 0.45f, dim, 4, fl ? 0.14f : 0.05f);
        DrawCircleV(c, r * (0.30f + 0.03f * hash01((int)(gT * 20) + seed)), Color{22, 30, 56, 255}); DrawCircleV(c, r * 0.19f, Color{70, 92, 150, (unsigned char)(fl ? 230 : 120)});
        if (fl) { float an = hash01((int)(gT * 14) + seed * 7) * 6.28f; Vector2 p = c;                                    // static crackle
            for (int k = 0; k < 4; ++k) { an += (hash01((int)(gT * 14) * 13 + k + seed) - 0.5f) * 1.6f; Vector2 q = {p.x + std::cos(an) * r * 0.26f, p.y + std::sin(an) * r * 0.26f}; DrawLineEx(p, q, 1.5f, Fade(Color{190, 215, 255, 255}, 0.9f)); p = q; } }
        DrawRing(c, r - 1.5f, r, 0, 360, 56, Color{110, 150, 235, 120}); DrawRing(c, r * 0.80f - 1, r * 0.80f, 0, 360, 48, Color{110, 150, 235, 42});     // containment shield
        for (int i = -2; i <= 2; ++i) { float d = i * r * 0.36f, hw = std::sqrt(r * r - d * d) - 1; DrawLineEx({c.x - hw, c.y + d}, {c.x + hw, c.y + d}, 1, Color{110, 150, 235, 30}); DrawLineEx({c.x + d, c.y - hw}, {c.x + d, c.y + hw}, 1, Color{110, 150, 235, 30}); }
        return;
    }
    float hum = 1.0f + 0.07f * std::sin(gT * 3.2f + seed) + 0.04f * std::sin(gT * 7.3f + seed * 2.0f), sg = (surge - 1.0f) / 10.0f;     // sg: 0..1 while the zoom-in surge plays
    float rc = r * 0.46f * hum * (1.0f + 0.5f * sg), spin = (1.0f + 1.6f * hov) * surge;
    glow(c, r * 0.9f, col, 7, 0.07f + 0.04f * pulse + 0.07f * hov + 0.10f * sg);
    for (int k = 0; k < 3; ++k) {                                                                                             // electron paths at different angles and speeds
        float tilt = gT * (0.55f + 0.25f * k) * spin * (k == 1 ? -1.0f : 1.0f) + k * PI / 3, a = r * 1.12f, b = r * (0.28f + 0.20f * std::fabs(std::sin(gT * 0.7f * spin + k + seed)));
        Color rc2 = lerpC(col, WHITE, 0.4f); ringArc(c, a, b, tilt, 0, 2 * PI, 3.2f, Fade(col, 0.10f)); ringArc(c, a, b, tilt, 0, 2 * PI, 1.3f, Fade(rc2, state == 2 ? 0.55f : 0.75f));
        float th = gT * (2.2f + 0.8f * k) * spin + seed + k * 2.1f, ct = std::cos(tilt), st = std::sin(tilt), ex = a * std::cos(th), ey = b * std::sin(th); Vector2 e = {c.x + ex * ct - ey * st, c.y + ex * st + ey * ct};
        DrawCircleV(e, 6, Fade(col, 0.28f)); DrawCircleV(e, 2.6f, WHITE); }
    DrawCircleV(c, rc * 1.25f, Fade(col, 0.22f)); DrawCircleV(c, rc, lerpC(col, BLACK, 0.30f));                                // the nucleus: layered bright core
    for (int q = 1; q <= 5; ++q) DrawCircleV({c.x - rc * 0.05f * q, c.y - rc * 0.05f * q}, rc * (1.0f - q * 0.16f), lerpC(col, WHITE, q * 0.16f));
}
static void mapGlassPanel(Rectangle z, Color ac) {                  // frosted "security sub-sector" panel behind one act row
    rrect({z.x, z.y + 3, z.width, z.height}, 10, Color{0, 0, 0, 22});
    rrect(z, 10, Color{8, 14, 32, 38});
    gradV({z.x + 8, z.y + 2, z.width - 16, 34}, Color{140, 190, 255, 20}, Color{140, 190, 255, 0}, 2);      // glassy sheen along the top edge
    DrawRectangleRec({z.x + 12, z.y + 1, z.width - 24, 1}, Color{200, 230, 255, 26});
    if (z.height > 200) {                                                                                   // micro etching: faint hex grid, only in the quiet top/bottom bands
        const float hs = 26, hw2 = hs * 1.7320508f, hh = hs * 1.5f; float cmid = z.y + z.height / 2;
        for (int row = 0; row * hh < z.height; ++row) { float hy = z.y + 14 + row * hh; if (hy > z.y + z.height - 12 || std::fabs(hy - cmid) < 150) continue;
            for (int col = 0; col * hw2 < z.width; ++col) { float hx = z.x + 10 + col * hw2 + (row & 1 ? hw2 / 2 : 0); if (hx > z.x + z.width - 12) continue;
                float edge = std::fabs(hy - cmid) < 190 ? 0.5f : 1.0f; unsigned char al = (unsigned char)((7 + 12 * hash01(row * 97 + col)) * edge); Color hc = Color{110, 200, 230, al}; Vector2 v[4];
                for (int k = 0; k < 4; ++k) { float an = (30 + 60 * k) * 3.14159f / 180; v[k] = {hx + std::cos(an) * hs, hy + std::sin(an) * hs}; }
                DrawLineEx(v[0], v[1], 1, hc); DrawLineEx(v[1], v[2], 1, hc); DrawLineEx(v[2], v[3], 1, hc); } } }
    for (int i = 0; i < 12; ++i) { float f = 1.0f - i / 12.0f; Color k = Color{2, 4, 12, (unsigned char)(46 * f * f)};         // inner vignette: corners of the glass go darker
        DrawRectangleRec({z.x + 6 + i * 8, z.y + 6, 8, z.height - 12}, k); DrawRectangleRec({z.x + z.width - 14 - i * 8, z.y + 6, 8, z.height - 12}, k);
        DrawRectangleRec({z.x + 6, z.y + 6 + i * 5, z.width - 12, 5}, k); DrawRectangleRec({z.x + 6, z.y + z.height - 11 - i * 5, z.width - 12, 5}, k); }
    rrectLines({z.x - 1, z.y - 1, z.width + 2, z.height + 2}, 11, 2, Color{40, 220, 255, 22});               // neon edge glow
    rrectLines(z, 10, 1, Color{60, 215, 245, 175});                                                         // thin, sharp cyan neon border
    Color bc = Fade(ac, 0.45f); float o = 3;                                                                // corner brackets just outside the glass
    bracket(z.x - o, z.y - o, 1, 1, 14, 1, bc); bracket(z.x + z.width + o, z.y - o, -1, 1, 14, 1, bc);
    bracket(z.x - o, z.y + z.height + o, 1, -1, 14, 1, bc); bracket(z.x + z.width + o, z.y + z.height + o, -1, -1, 14, 1, bc);
}
static void mapCorners() {                                         // curved-glass corners: opaque quarter-masks
    const float CR = 36; Color k = Color{2, 3, 8, 255};
    for (int y = 0; y < (int)CR; ++y) { float dx = CR - std::sqrt(CR * CR - (CR - y) * (CR - y));
        DrawRectangleRec({0, (float)y, dx, 1}, k); DrawRectangleRec({WIN_W - dx, (float)y, dx, 1}, k); DrawRectangleRec({0, WIN_H - 1.0f - y, dx, 1}, k); DrawRectangleRec({WIN_W - dx, WIN_H - 1.0f - y, dx, 1}, k); }
}
static void mapOverlay() {                                          // whole-screen finish: CRT scanlines + edge vignette (centre stays lit like a terminal)
    for (int y = 0; y < WIN_H; y += 3) DrawRectangleRec({0, (float)y, (float)WIN_W, 1}, Color{0, 0, 0, 15});
    const int N = 24; const float VW = 320, VH = 200, sw = VW / N, sh = VH / N;
    for (int i = 0; i < N; ++i) { float f = 1.0f - (float)i / N; Color v = Color{2, 4, 12, (unsigned char)(64 * f * f)};
        DrawRectangleRec({i * sw, 0, sw, (float)WIN_H}, v); DrawRectangleRec({WIN_W - (i + 1) * sw, 0, sw, (float)WIN_H}, v);
        DrawRectangleRec({0, i * sh, (float)WIN_W, sh}, v); DrawRectangleRec({0, WIN_H - (i + 1) * sh, (float)WIN_W, sh}, v); }
}
static void mapBackdrop(Vector2 mp) {                           // LAYER 0 - space only: video planet + nebula, star field, out-of-focus asteroids (no ghost node graphics)
    if (VideoReady()) { VideoDraw(gT, true, WHITE); DrawRectangleRec({0, 0, (float)WIN_W, (float)WIN_H}, Color{5, 7, 16, 165}); } else backdrop();
    float px = (mp.x - WIN_W / 2.0f) / WIN_W, py = (mp.y - WIN_H / 2.0f) / WIN_H;                       // -0.5 .. 0.5, drives the parallax
    static const float nx[3] = {300, 960, 640}, ny[3] = {580, 190, 700}, nr[3] = {270, 250, 210}; static const Color nc[3] = {{110, 70, 230, 255}, {60, 200, 235, 255}, {160, 80, 210, 255}};
    for (int n = 0; n < 3; ++n) { Vector2 c = {nx[n] + 70 * std::sin(gT * 0.06f + n * 2.0f) - px * 28 * (n + 1), ny[n] + 36 * std::cos(gT * 0.05f + n) - py * 18 * (n + 1)};
        for (int k = 0; k < 9; ++k) DrawCircleV(c, nr[n] * (1.0f - k * 0.10f), Fade(nc[n], 0.016f)); }
    for (int i = 0; i < 4; ++i) { float cx = std::fmod(gT * (5.0f + i * 1.5f) + i * 430.0f, WIN_W + 700.0f) - 350, cyy = 140 + i * 170 + 40 * std::sin(gT * 0.07f + i * 1.9f);   // slow violet gas clouds drifting across
        for (int k = 0; k < 7; ++k) discHQ({cx - px * 20, cyy}, 320 * (1.0f - k * 0.11f), Color{120, 70, 220, 3}); }
    { float ox = 640 - px * 24, oy = 300;                                                                // cold-blue god rays from the big planet + low haze
      for (int i = 0; i < 7; ++i) for (int L = 0; L < 3; ++L) { float an = (90 + (i - 3) * 15 + 4 * std::sin(gT * 0.15f + i * 1.3f)) * 3.14159f / 180, hw = (2.6f + L * 0.6f) * 3.14159f / 180, len = 1000.0f - L * 330.0f;
          Color rc = Color{120, 175, 255, (unsigned char)(3 + (int)(2 * (1 + std::sin(gT * 0.4f + i * 1.7f))))};
          const float d0 = 200;                                                                                  // rays start as a band, not a point (no bright apex)
          Vector2 n0 = {ox + std::cos(an - hw) * d0, oy + std::sin(an - hw) * d0}, n1 = {ox + std::cos(an + hw) * d0, oy + std::sin(an + hw) * d0}, f0 = {ox + std::cos(an - hw) * len, oy + std::sin(an - hw) * len}, f1 = {ox + std::cos(an + hw) * len, oy + std::sin(an + hw) * len};
          DrawTriangle(n0, f0, f1, rc); DrawTriangle(n0, f1, n1, rc); }
      gradV({0, 340, (float)WIN_W, 420}, Color{90, 150, 255, 0}, Color{90, 150, 255, 26}, 6); }
    static float sx[170], sy[170]; static float db[16][4]; static bool init = false;
    if (!init) { init = true; unsigned s = 77123u; auto rnd = [&]() { s = s * 1664525u + 1013904223u; return (float)((s >> 8) & 0xFFFF) / 65535.0f; };
        for (int i = 0; i < 170; ++i) { sx[i] = rnd() * WIN_W; sy[i] = rnd() * WIN_H; }
        for (int i = 0; i < 16; ++i) { db[i][0] = rnd() * (WIN_W + 120); db[i][1] = rnd() * WIN_H; db[i][2] = 6 + rnd() * 24; db[i][3] = 3 + rnd() * 9; } }
    for (int i = 0; i < 170; ++i) { float d = 6.0f + (i % 4) * 7.0f; float x = std::fmod(sx[i] + gT * (1.5f + (i % 3)) - px * d + 4.0f * WIN_W, (float)WIN_W), y = std::fmod(sy[i] - py * d + 4.0f * WIN_H, (float)WIN_H);
        float tw = 0.35f + 0.35f * std::sin(gT * 1.3f + i); DrawRectangleRec({x, y, i % 5 == 0 ? 2.0f : 1.2f, i % 5 == 0 ? 2.0f : 1.2f}, Color{200, 215, 255, (unsigned char)(210 * tw)}); }
    for (int i = 0; i < 16; ++i) { float r = db[i][2], x = std::fmod(db[i][0] - gT * db[i][3] - px * r * 2.5f + 3.0f * (WIN_W + 120), WIN_W + 120.0f) - 60, y = db[i][1] - py * r * 1.5f;
        DrawCircleV({x, y}, r * 1.3f, Color{140, 125, 110, 6}); DrawCircleV({x, y}, r, Color{140, 125, 110, (unsigned char)(10 + (i % 4) * 5)}); }
    float by = std::fmod(gT * 70.0f, WIN_H + 120.0f) - 120; gradV({0, by, (float)WIN_W, 120}, Color{140, 190, 255, 0}, Color{140, 190, 255, 16}, 4);   // slow scan band
}
static int gAct = 1;                                          // act whose 5-level map is open (tier 2)
static int gWarp = -1; static float gWarpT = 0, gArr = 0;      // tier 1 -> 2 warp: act being entered, seconds played; arrival flash left
static int actFirst(int a) { for (size_t i = 0; i < LEVELS.size(); ++i) if (LEVELS[i].act == a) return (int)i; return -1; }
static bool actUnlocked(int a) { int f = actFirst(a); return f >= 0 && (gDev || f == 0 || starsSaved[f - 1] > 0); }
static void mapScreen() {
    Vector2 mp = GetMousePosition(); const float X = 56; float pulse = 0.5f + 0.5f * std::sin(gT * 3.0f); bool busy = gGo >= 0;
    mapBackdrop(mp);
    // ---- header panel: title, rank + progress, menu button
    Rectangle hp = {X - 20, 14, 1204, 72}; rrect({hp.x + 2, hp.y + 4, hp.width, hp.height}, 14, Color{0, 0, 0, 90}); rrect(hp, 14, Color{10, 16, 34, 150});
    gradV({hp.x + 8, hp.y + 2, hp.width - 16, 26}, Color{80, 100, 170, 60}, Color{80, 100, 170, 0}, 2); rrectLines({hp.x - 1, hp.y - 1, hp.width + 2, hp.height + 2}, 15, 2, Color{40, 220, 255, 22}); rrectLines(hp, 14, 1, Color{60, 215, 245, 170});
    if (gAct < 1 || gAct > 4) gAct = 1;
    Color actC = actCol(gAct); char b[96];
    Rectangle back = {X - 6, 28, 236, 44}; bool bh = !busy && CheckCollisionPointRec(mp, back);                          // back button, top-left; every HUD item is centred on y = 50
    rrect(back, 8, Fade(C_CYAN, bh ? 0.16f : 0.06f)); rrectLines(back, 8, 1, bh ? C_CYAN : Color{70, 150, 175, 200}); bracket(back.x - 3, back.y - 3, 1, 1, 8, 2, Fade(C_CYAN, 0.8f)); bracket(back.x + back.width + 3, back.y + back.height + 3, -1, -1, 8, 2, Fade(C_CYAN, 0.8f));
    txtC("< BACK TO SYSTEM MAP", back.x + back.width / 2, back.y + back.height / 2, 14, bh ? WHITE : C_CYAN);
    int dn = 0, tt = 0, sg = 0; for (size_t i = 0; i < LEVELS.size(); ++i) if (LEVELS[i].act == gAct) { ++tt; if (starsSaved[i] > 0) ++dn; sg += starsSaved[i]; }
    std::snprintf(b, sizeof b, "ACT %d", gAct); txtSp(b, 316, 21, 30, 6, actC);
    std::snprintf(b, sizeof b, "%s  -  %s  (%d/%d cleared, %d stars)", actName(gAct), actTopic(gAct), dn, tt, sg); txt(b, 316, 58, 11, C_DIM);
    int ts = totalStars(), mxs = (int)LEVELS.size() * 3; float fr = clampf(mxs > 0 ? (float)ts / mxs : 0, 0, 1);
    txt(rankName(ts), 720, 27, 16, C_GOLD); DrawRectangleRec({720, 53, 240, 5}, Color{255, 255, 255, 36}); DrawRectangleRec({718, 51, 240 * fr + 4, 9}, Fade(C_GOLD, 0.16f));
    DrawRectangleRec({720, 53, 240 * fr, 5}, C_GOLD); DrawRectangleRec({720, 53, 240 * fr, 1}, Fade(WHITE, 0.55f));
    std::snprintf(b, sizeof b, "%d / %d stars", ts, mxs); txt(b, 976, 48, 12, C_DIM);
    Rectangle mb = {hp.x + hp.width - 126, 30, 106, 40}; bool mh = !busy && CheckCollisionPointRec(mp, mb);
    rrect(mb, 8, Fade(C_GOLD, mh ? 0.14f : 0.0f)); rrectLines(mb, 8, 1, mh ? C_GOLD : Color{120, 130, 180, 160}); txtC("MENU", mb.x + mb.width / 2, mb.y + mb.height / 2, 14, mh ? C_GOLD : C_TXT);
    if (!busy && ((bh && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) || IsKeyPressed(KEY_ESCAPE))) { gGo = -1; screen = S_SYSTEM; return; }
    if (!busy && mh && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) { gGo = -1; screen = S_MENU; return; }
    { Color ac0 = actCol(gAct); DrawRectangleRec({0, 0, (float)WIN_W, (float)WIN_H}, Fade(ac0, 0.05f));                // close-up of this act's world: tinted sky + planet horizon
      drawPlanet({640, 1430}, 840, gAct, 7, 1, C_GREEN, 0.5f, 0, false); discHQ({640, 1430}, 844, Color{4, 6, 14, 160}); }

    // each act has its own node shape (vertical offsets): zigzag = tree, staircase = BST, V = rotation, peak = heap
    static const float DY[4][5] = {{0, -30, 28, -30, 28}, {32, 16, 0, -16, -32}, {-30, 6, 30, 6, -30}, {30, 8, -30, 8, 30}};
    const float NX0 = 200, NDX = 220, R = 46, PH = 440; const Color AMBER = {255, 176, 64, 255};
    float gz = busy ? clampf(gGoT / 0.95f, 0, 1) : 0; gz = gz * gz * (3 - 2 * gz);
    if (busy) BeginMode2D(Camera2D{gMapPos[gGo], gMapPos[gGo], 0, 1.0f + 8.0f * gz * gz});
    for (int a = gAct; a <= gAct; ++a) {
        float y = 140.0f, cy = y + PH / 2; Color ac = actCol(a); float rx = WIN_W - X;
        mapGlassPanel({X - 20, y - 3, 1204, PH}, ac);                                                       // LAYER 1: glass panel + conduits
        float zx = X - 20, zw = 1204;                                                                       // reticle
        DrawRing({zx + zw - 22, cy}, 5, 6, 0, 360, 24, Fade(ac, 0.22f)); DrawRectangleRec({zx + zw - 32, cy, 20, 1}, Fade(ac, 0.22f)); DrawRectangleRec({zx + zw - 22, cy - 10, 1, 20}, Fade(ac, 0.22f));
        char t[96];
        std::snprintf(t, sizeof t, "ROUTE://0x%02X   SEC_SYS_v2.4", 0x70 + a * 3); txt(t, rx - 6 - MeasureText(t, 10), y + PH - 26, 10, Color{150, 160, 200, 70});
        int idx[5]; Vector2 pos[5]; int cnt = 0;
        for (size_t i = 0; i < LEVELS.size() && cnt < 5; ++i) if (LEVELS[i].act == a) { idx[cnt] = (int)i; pos[cnt] = {NX0 + cnt * NDX, cy + DY[a - 1][cnt] * 2.4f}; gMapPos[i] = pos[cnt]; ++cnt; }
        for (int k = 1; k < cnt; ++k) {                                 // conduits: dashed = locked, amber pulse = in progress, solid green = cleared
            bool open = levelOpen(idx[k]), clr = starsSaved[idx[k]] > 0; Vector2 A = pos[k - 1], B = pos[k];
            Vector2 P[4] = {A, {A.x + (B.x - A.x) * 0.3f, A.y}, {B.x - (B.x - A.x) * 0.3f, B.y}, B};
            for (int s2 = 0; s2 < 3; ++s2) DrawLineEx(P[s2], P[s2 + 1], open ? 8 : 5, Color{0, 0, 0, (unsigned char)(open ? 110 : 55)});   // shadow so the line reads against the planet
            if (!open) { float L = 0; for (int s2 = 0; s2 < 3; ++s2) L += std::hypot(P[s2 + 1].x - P[s2].x, P[s2 + 1].y - P[s2].y);
                float off = std::fmod(gT * 9.0f, 13.0f);                                                  // dashes march left -> right
                for (float d = off - 13; d < L; d += 13) { float d0 = d < 0 ? 0 : d, d1 = d + 6 > L ? L : d + 6; if (d1 > d0) { DrawLineEx(polyAt(P, 4, d0 / L), polyAt(P, 4, d1 / L), 4, Color{0, 0, 0, 120}); DrawLineEx(polyAt(P, 4, d0 / L), polyAt(P, 4, d1 / L), 2, Color{130, 140, 176, 205}); } }
                for (int j = 0; j < 2; ++j) { float tt = std::fmod(gT * 0.16f + j * 0.5f + k * 0.23f + a * 0.11f, 1.0f); Vector2 q = polyAt(P, 4, tt);   // dim packets still probing the locked line
                    DrawCircleV(q, 5, Fade(C_CYAN, 0.07f)); DrawCircleV(q, 1.8f, Color{170, 200, 240, 150}); }
                continue; }
            Color lc = clr ? C_GREEN : AMBER; float al = clr ? 0.9f : 0.45f + 0.45f * pulse;
            for (int s2 = 0; s2 < 3; ++s2) { DrawLineEx(P[s2], P[s2 + 1], 8, Fade(lc, 0.10f * (clr ? 1.0f : al))); DrawLineEx(P[s2], P[s2 + 1], 2.5f, Fade(lc, al)); }
            for (int j = 0; j < 3; ++j) { float sp = clr ? 0.22f : 0.45f, tt = std::fmod(gT * sp + j / 3.0f + k * 0.17f, 1.0f);         // light packets flowing along the conduit
                for (int tr = 0; tr < 3; ++tr) { Vector2 q = polyAt(P, 4, std::fmod(tt - tr * 0.014f + 1.0f, 1.0f)); DrawCircleV(q, tr == 0 ? 2.4f : 1.8f - tr * 0.4f, Fade(WHITE, tr == 0 ? 0.95f : 0.5f - tr * 0.2f)); }
                DrawCircleV(polyAt(P, 4, tt), 5, Fade(lc, 0.22f)); }
        }
        for (int k = 0; k < cnt; ++k) {
            int i = idx[k]; Vector2 c = pos[k]; bool unlocked = levelOpen(i), cleared = starsSaved[i] > 0, active = unlocked && !cleared;
            float dist = std::hypot(mp.x - c.x, mp.y - c.y); bool hot = !busy && unlocked && dist <= R + 8;
            gMapHot[i] += (((!busy && dist <= R + 8) ? 1.0f : 0.0f) - gMapHot[i]) * clampf(gDt * 14, 0, 1); float h = gMapHot[i], r = R + 2 * h;
            if (active && std::fmod(gT + i * 1.7f, 5.0f) < 0.14f) { float j = std::fmod(std::floor(gT * 40) * 37.0f, 5.0f) - 2.0f; c.x += j;    // micro-glitch every few seconds
                DrawRing({c.x - 4, c.y}, r - 1.5f, r, 0, 360, 40, Fade(C_RED, 0.6f)); DrawRing({c.x + 4, c.y}, r - 1.5f, r, 0, 360, 40, Fade(C_CYAN, 0.6f)); }
            char nb[16]; std::snprintf(nb, sizeof nb, "%d", LEVELS[i].num);
            int pst = !unlocked ? 0 : (cleared ? 2 : 1); Color core = starsSaved[i] >= 3 ? C_GOLD : C_GREEN;      // LAYER 2: orbs on top of everything
            if (active) {                                                                                      // current objective: pulsing cyan aura + sonar rings
                glow(c, r + 30, C_CYAN, 8, 0.05f + 0.03f * pulse); glow(c, r + 4, C_CYAN, 6, 0.16f + 0.14f * pulse);
                DrawRing(c, r + 8, r + 9.5f, 0, 360, 48, Fade(C_CYAN, 0.30f + 0.50f * pulse));
                for (int j = 0; j < 2; ++j) { float ph = std::fmod(gT * 0.8f + j * 0.5f, 1.0f); DrawRing(c, r + 10 + ph * 18, r + 11.5f + ph * 18, 0, 360, 48, Fade(C_CYAN, 0.6f * (1 - ph))); }
            }
            if (cleared && unlocked) for (int q = 0; q < 12; ++q) { float an = (gT * 20 + q * 30) * 3.14159f / 180; DrawLineEx({c.x + std::cos(an) * (r + 5), c.y + std::sin(an) * (r + 5)}, {c.x + std::cos(an) * (r + 9), c.y + std::sin(an) * (r + 9)}, 2, Fade(core, 0.55f)); }
            float surge = (busy && gGo == i) ? 1.0f + 10.0f * clampf(gGoT / 0.95f, 0, 1) : 1.0f;
            drawNucleus(c, r, a, i + 1, pst, core, pulse, h, surge);
            if (unlocked) {
                Color nc = Color{4, 12, 28, 255}; txtC(nb, c.x, c.y, 22, nc);                                              // number sits on the bright core
                if (cleared) { Vector2 bp = {c.x + r * 0.62f, c.y - r * 0.62f}; Color dk = Color{6, 22, 14, 255};                                       // glowing check badge
                    DrawCircleV(bp, 12, Fade(core, 0.28f)); DrawCircleV(bp, 9, core);
                    DrawLineEx({bp.x - 4.0f, bp.y + 0.2f}, {bp.x - 1.2f, bp.y + 3.2f}, 2.4f, dk); DrawLineEx({bp.x - 1.2f, bp.y + 3.2f}, {bp.x + 4.4f, bp.y - 3.0f}, 2.4f, dk); }
                rrect({c.x - 32, c.y + R + 10, 64, 18}, 9, Color{10, 14, 30, 150}); rrectLines({c.x - 32, c.y + R + 10, 64, 18}, 9, 1, Fade(cleared ? core : ac, 0.25f));       // little platform for the stars
                for (int q = 0; q < 3; ++q) starFx(c.x + (q - 1) * 19, c.y + R + 19, 6.0f, q < starsSaved[i]);
            } else {
                txtC(nb, c.x, c.y - r - 12, 13, Color{120, 150, 205, 235});
                Color st = Color{236, 138, 84, 245}; float fk = hash01((int)(gT * 14) + i * 31) < 0.10f ? 1.4f : 1.0f;     // warning padlock locked in the middle of the shield
                DrawCircleV({c.x, c.y + 4}, 22, Fade(Color{255, 100, 50, 255}, 0.07f * fk)); DrawCircleV({c.x, c.y + 4}, 14, Fade(Color{255, 120, 60, 255}, 0.10f * fk));
                DrawRing({c.x, c.y - 1}, 5.5f, 8.0f, 180, 360, 14, st); rrect({c.x - 10, c.y - 1, 20, 15}, 3, st); DrawCircleV({c.x, c.y + 6}, 2.4f, Color{70, 24, 14, 255});
            }
            if (hot && IsMouseButtonPressed(MOUSE_BUTTON_LEFT) && !gUiConsumed) { gUiConsumed = true; gGo = i; gGoT = 0; }
        }
    }
    if (busy) EndMode2D();
    mapOverlay();
    int ti = -1; float tb = 0.03f; for (size_t i = 0; i < LEVELS.size() && i < 128; ++i) if (gMapHot[i] > tb) { tb = gMapHot[i]; ti = (int)i; }
    if (ti >= 0 && !busy) {                                             // data-terminal tooltip next to the hovered node
        float al = tb; const float W = 296; Vector2 c = gMapPos[ti]; bool unl = levelOpen(ti); Color ac = actCol(LEVELS[ti].act);
        std::string goal = LEVELS[ti].goal.empty() ? LEVELS[ti].brief : LEVELS[ti].goal;
        float h1 = wrapText(LEVELS[ti].title.c_str(), 0, 0, W - 28, 15, C_TXT, false), h2 = wrapText(goal.c_str(), 0, 0, W - 28, 12, C_TXT, false), H = 12 + 16 + h1 + 6 + h2 + 12 + 1 + 10 + 18 + 18 + 18 + 18 + 22 + 12;
        float tx = c.x + R + 22; if (tx + W > WIN_W - 20) tx = c.x - R - 22 - W; float ty = clampf(c.y - H / 2, 96, 716 - H); Rectangle rc = {tx, ty, W, H};
        DrawLineEx({tx > c.x ? c.x + R + 2 : c.x - R - 2, c.y}, {tx > c.x ? tx : tx + W, c.y}, 1, Fade(ac, 0.6f * al));
        rrect({rc.x + 2, rc.y + 5, rc.width, rc.height}, 10, Color{0, 0, 0, (unsigned char)(100 * al)}); rrect(rc, 10, Color{8, 12, 28, (unsigned char)(240 * al)});
        gradV({rc.x + 8, rc.y + 2, rc.width - 16, 22}, Color{70, 90, 150, (unsigned char)(70 * al)}, Color{70, 90, 150, 0}, 2); rrectLines(rc, 10, 1, Fade(ac, 0.65f * al));
        bracket(rc.x - 3, rc.y - 3, 1, 1, 9, 2, Fade(ac, al)); bracket(rc.x + rc.width + 3, rc.y + rc.height + 3, -1, -1, 9, 2, Fade(ac, al));
        char lv[48]; std::snprintf(lv, sizeof lv, "> NODE %d.%d", LEVELS[ti].act, LEVELS[ti].num); txtSp(lv, rc.x + 14, rc.y + 12, 11, 2, Fade(ac, al));
        float yy = wrapText(LEVELS[ti].title.c_str(), rc.x + 14, rc.y + 28, W - 28, 15, Fade(C_TXT, al)); yy = wrapText(goal.c_str(), rc.x + 14, yy + 6, W - 28, 12, Fade(Color{196, 202, 226, 255}, al));
        DrawRectangleRec({rc.x + 14, yy + 10, W - 28, 1}, Fade(ac, 0.3f * al));
        const char* stt = !unl ? "LOCKED" : (starsSaved[ti] > 0 ? "CLEARED" : "READY"); Color sc = !unl ? C_GREY : (starsSaved[ti] > 0 ? C_GREEN : AMBER);
        txt("STATUS", rc.x + 14, yy + 20, 11, Fade(C_DIM, al)); txt(stt, rc.x + 84, yy + 20, 11, Fade(sc, al));
        txt("BEST", rc.x + 14, yy + 38, 11, Fade(C_DIM, al)); if (unl) for (int q = 0; q < 3; ++q) starFx(rc.x + 94 + q * 18, yy + 45, 6, q < starsSaved[ti]); else txt("-- / --", rc.x + 84, yy + 38, 11, Fade(C_GREY, al));
        char pt[64]; { std::string tp = LEVELS[ti].type; size_t m = 0; for (size_t q = 0; q < tp.size() && m < 40; ++q) { char ch = tp[q]; if (ch == '_') ch = ' '; else if (ch >= 'a' && ch <= 'z') ch = (char)(ch - 32); pt[m++] = ch; } pt[m] = 0; }
        txt("STRUCT", rc.x + 14, yy + 56, 11, Fade(C_DIM, al)); txt(actTopic(LEVELS[ti].act), rc.x + 84, yy + 56, 11, Fade(C_TXT, al));
        txt("PROTOCOL", rc.x + 14, yy + 74, 11, Fade(C_DIM, al)); txt(pt, rc.x + 84, yy + 74, 11, Fade(ac, al));
        Rectangle tr = {rc.x + 14, yy + 96, W - 28, 4}; DrawRectangleRec(tr, Fade(Color{255, 255, 255, 255}, 0.08f * al));                  // animated scan bar
        float sp = std::fmod(gT * 0.8f, 1.0f), sw2 = 70; float sx0 = tr.x - sw2 + (tr.width + sw2) * sp, a0b = sx0 < tr.x ? tr.x : sx0, a1b = sx0 + sw2 > tr.x + tr.width ? tr.x + tr.width : sx0 + sw2;
        if (a1b > a0b) DrawRectangleRec({a0b, tr.y, a1b - a0b, tr.height}, Fade(unl ? ac : C_GREY, 0.85f * al));
    }
    // ---- bottom status bar
    Rectangle sb = {0, 724, (float)WIN_W, 36}; DrawRectangleRec(sb, Color{6, 8, 18, 215}); gradV({0, sb.y - 7, (float)WIN_W, 7}, Color{60, 220, 255, 0}, Color{60, 220, 255, 34}, 1); DrawRectangleRec({0, sb.y, (float)WIN_W, 1}, Fade(C_CYAN, 0.85f));
    std::snprintf(b, sizeof b, "> VAULT NETWORK // ONLINE%s", std::fmod(gT, 1.0f) < 0.5f ? "_" : " "); txt(b, X, sb.y + 11, 11, Fade(C_CYAN, 0.85f));
    txtC("hover a node for details   -   click an open node to play   -   Esc: menu", WIN_W / 2.0f, sb.y + 18, 11, Color{150, 158, 190, 230});
    int clearedN = 0; for (size_t i = 0; i < LEVELS.size(); ++i) if (starsSaved[i] > 0) ++clearedN; std::snprintf(b, sizeof b, "NODES CLEARED  %d / %d", clearedN, (int)LEVELS.size()); txt(b, WIN_W - X - MeasureText(b, 11), sb.y + 11, 11, C_DIM);
    Color fc = Fade(C_CYAN, 0.45f); bracket(10, 10, 1, 1, 26, 2, fc); bracket(WIN_W - 10.0f, 10, -1, 1, 26, 2, fc); bracket(10, 714, 1, -1, 26, 2, fc); bracket(WIN_W - 10.0f, 714, -1, -1, 26, 2, fc);   // screen frame
    mapCorners();
    if (busy) {                                                         // zoom-in: radial motion blur + shockwaves + flash, then open the level
        gGoT += gDt; Vector2 c = gMapPos[gGo]; float t = clampf(gGoT / 0.95f, 0, 1), e = t * t * (3 - 2 * t); Color wc2 = lerpC(WHITE, actCol(LEVELS[gGo].act), 0.45f);
        for (int i = 0; i < 56; ++i) { float an = (i * 360.0f / 56 + 6 * std::sin(i * 2.3f)) * 3.14159f / 180, r0 = 50 + 650 * e * (0.3f + 0.7f * hash01(i)), len = 20 + 520 * e * hash01(i + 70);
            DrawLineEx({c.x + std::cos(an) * r0, c.y + std::sin(an) * r0}, {c.x + std::cos(an) * (r0 + len), c.y + std::sin(an) * (r0 + len)}, 1.2f + 2.0f * hash01(i + 9), Fade(wc2, 0.60f * e)); }
        for (int j = 0; j < 3; ++j) { float ph = clampf(gGoT / 0.7f - j * 0.16f, 0, 1); if (ph > 0 && ph < 1) DrawRing(c, R + ph * ph * 1000, R + 4 + 14 * ph + ph * ph * 1000, 0, 360, 96, Fade(j == 0 ? WHITE : wc2, 0.85f * (1 - ph))); }
        float fl = clampf((t - 0.62f) / 0.38f, 0, 1); DrawRectangleRec({0, 0, (float)WIN_W, (float)WIN_H}, Fade(Color{210, 240, 255, 255}, fl));
        if (t >= 1.0f) { int g = gGo; gGo = -1; gArr = 0.6f; startLevel(g); screen = S_BRIEF; }
    }
}


// ================================================================== tier 1: the system map (4 worlds, warp into one)
static float gSysHot[4];
static void systemScreen() {
    Vector2 mp = GetMousePosition(); const float X = 56; float pulse = 0.5f + 0.5f * std::sin(gT * 3.0f); bool warping = gWarp >= 0; char b[96];
    mapBackdrop(mp);
    static const float PX[4] = {200, 493, 787, 1080}, PY[4] = {430, 330, 330, 430}; const float PR = 62;
    Vector2 wc = warping ? Vector2{PX[gWarp - 1], PY[gWarp - 1]} : Vector2{640, 380}; float we = 0, wt = 0;
    if (warping) { gWarpT += gDt; wt = clampf(gWarpT / 0.85f, 0, 1); we = wt * wt * (3 - 2 * wt); BeginMode2D(Camera2D{wc, wc, 0, 1.0f + 7.0f * we * we}); }
    // ---- orbit trails: lit + flowing when the next world is open, dashed + dim while it is locked
    for (int k = 0; k < 3; ++k) {
        Vector2 A = {PX[k], PY[k]}, B2 = {PX[k + 1], PY[k + 1]}; Vector2 P[4] = {A, {A.x + 120, A.y - 90}, {B2.x - 120, B2.y - 90}, B2};
        bool open = actUnlocked(k + 2); float L = 0; for (int s2 = 0; s2 < 3; ++s2) L += std::hypot(P[s2 + 1].x - P[s2].x, P[s2 + 1].y - P[s2].y);
        Vector2 q[16]; for (int i = 0; i < 16; ++i) { float t = i / 15.0f, u = 1 - t; q[i] = {u * u * u * A.x + 3 * u * u * t * P[1].x + 3 * u * t * t * P[2].x + t * t * t * B2.x, u * u * u * A.y + 3 * u * u * t * P[1].y + 3 * u * t * t * P[2].y + t * t * t * B2.y}; }
        float off = std::fmod(gT * 9.0f, 13.0f);
        for (int i = 0; i < 15; ++i) {
            if (open) { DrawLineEx(q[i], q[i + 1], 7, Color{0, 0, 0, 110}); DrawLineEx(q[i], q[i + 1], 9, Fade(actCol(k + 2), 0.10f)); DrawLineEx(q[i], q[i + 1], 2.5f, Fade(actCol(k + 2), 0.75f)); }
            else if (((i + (int)(off / 6.5f)) & 1) == 0) { DrawLineEx(q[i], q[i + 1], 4, Color{0, 0, 0, 120}); DrawLineEx(q[i], q[i + 1], 2, Color{130, 140, 176, 195}); } }
        for (int j = 0; j < 3; ++j) { float tt = std::fmod(gT * (open ? 0.20f : 0.10f) + j / 3.0f + k * 0.21f, 1.0f); float ft = tt * 15; int i0 = (int)ft; if (i0 > 14) i0 = 14; float f = ft - i0;
            Vector2 p = {q[i0].x + (q[i0 + 1].x - q[i0].x) * f, q[i0].y + (q[i0 + 1].y - q[i0].y) * f};
            DrawCircleV(p, 6, Fade(open ? actCol(k + 2) : C_CYAN, open ? 0.25f : 0.08f)); DrawCircleV(p, open ? 2.6f : 1.8f, open ? Fade(WHITE, 0.95f) : Color{170, 200, 240, 150}); }
    }
    // ---- the four worlds
    int hotAct = -1;
    for (int a = 1; a <= 4; ++a) {
        Vector2 c = {PX[a - 1], PY[a - 1] + 6 * std::sin(gT * 0.6f + a)}; Color ac = actCol(a); bool unl = actUnlocked(a);
        int tot = 0, done = 0, stars = 0; for (size_t i = 0; i < LEVELS.size(); ++i) if (LEVELS[i].act == a) { ++tot; if (starsSaved[i] > 0) ++done; stars += starsSaved[i]; }
        bool complete = tot > 0 && done == tot; int pst = !unl ? 0 : (complete ? 2 : 1); Color mark = stars >= tot * 3 ? C_GOLD : C_GREEN;
        float dist = std::hypot(mp.x - c.x, mp.y - c.y); bool hot = !warping && dist <= PR + 14;
        gSysHot[a - 1] += ((hot ? 1.0f : 0.0f) - gSysHot[a - 1]) * clampf(gDt * 12, 0, 1); float h = gSysHot[a - 1], r = PR * (1.0f + 0.06f * h);
        if (unl && !complete) { glow(c, r + 6, ac, 7, 0.10f + 0.07f * pulse); for (int j = 0; j < 2; ++j) { float ph = std::fmod(gT * 0.5f + j * 0.5f, 1.0f); DrawRing(c, r + 14 + ph * 34, r + 15.5f + ph * 34, 0, 360, 64, Fade(ac, 0.55f * (1 - ph))); } }
        drawPlanet(c, r, a, a * 3, pst, mark, pulse, h);
        if (!unl) {                                                                                  // floating padlock hologram
            float by = c.y - r - 34 + 4 * std::sin(gT * 1.6f + a); Color hc = Color{236, 138, 84, 235};
            DrawCircleV({c.x, by + 8}, 26, Fade(Color{255, 120, 60, 255}, 0.08f)); DrawRing({c.x, by}, 8, 11, 180, 360, 16, hc); rrect({c.x - 15, by, 30, 22}, 4, hc); DrawCircleV({c.x, by + 9}, 3, Color{70, 24, 14, 255});
            for (int y = 0; y < 26; y += 4) DrawRectangleRec({c.x - 22, by - 10 + y, 44, 1}, Color{255, 190, 150, 28});
            DrawRing({c.x, by + 6}, 25, 26, 0, 360, 40, Fade(hc, 0.35f)); }
        std::snprintf(b, sizeof b, "ACT %d", a); { float tw = txtSpW(b, 14, 3); txtSp(b, c.x - tw / 2, c.y + PR + 29, 14, 3, unl ? ac : Color{110, 116, 146, 255}); }
        const char* nmx = actName(a); txtC(nmx, c.x, c.y + PR + 60, 15, unl ? C_TXT : Color{120, 126, 154, 255}); txtC(actTopic(a), c.x, c.y + PR + 80, 12, C_DIM);
        Rectangle bar = {c.x - 70, c.y + PR + 98, 140, 4}; DrawRectangleRec(bar, Color{255, 255, 255, 34}); if (tot) DrawRectangleRec({bar.x, bar.y, bar.width * done / tot, bar.height}, unl ? (complete ? mark : ac) : C_GREY);
        std::snprintf(b, sizeof b, "%d/%d CLEARED", done, tot); txt(b, c.x - 70, c.y + PR + 110, 11, unl ? C_TXT : C_DIM);
        std::snprintf(b, sizeof b, "%d/%d", stars, tot * 3); txt(b, c.x + 70 - MeasureText(b, 11), c.y + PR + 110, 11, unl ? C_GOLD : C_DIM); starFx(c.x + 70 - MeasureText(b, 11) - 10, c.y + PR + 116, 5.5f, stars > 0);
        if (hot && unl) hotAct = a;
        if (hot && unl && IsMouseButtonPressed(MOUSE_BUTTON_LEFT) && !gUiConsumed) { gUiConsumed = true; gWarp = a; gWarpT = 0; }
    }
    if (warping) EndMode2D();
    mapOverlay();
    // ---- header + status bar (screen space)
    Rectangle hp = {X - 20, 14, 1204, 72}; rrect({hp.x + 2, hp.y + 4, hp.width, hp.height}, 14, Color{0, 0, 0, 90}); rrect(hp, 14, Color{10, 16, 34, 150});
    gradV({hp.x + 8, hp.y + 2, hp.width - 16, 26}, Color{80, 100, 170, 60}, Color{80, 100, 170, 0}, 2); rrectLines({hp.x - 1, hp.y - 1, hp.width + 2, hp.height + 2}, 15, 2, Color{40, 220, 255, 22}); rrectLines(hp, 14, 1, Color{60, 215, 245, 170});
    txtSp("CAMPAIGN", X, 24, 34, 6, C_TXT); DrawRectangleRec({X, 64, 48, 2}, C_GOLD); txt("SYSTEM MAP  //  choose a sector", X + 250, 44, 12, Color{150, 160, 200, 160});
    int ts = totalStars(), mxs = (int)LEVELS.size() * 3;
    txt(rankName(ts), 640, 24, 16, C_GOLD); DrawRectangleRec({640, 54, 280, 5}, Color{255, 255, 255, 36}); { float fr2 = clampf(mxs > 0 ? (float)ts / mxs : 0, 0, 1); DrawRectangleRec({638, 52, 280 * fr2 + 4, 9}, Fade(C_GOLD, 0.16f)); DrawRectangleRec({640, 54, 280 * fr2, 5}, C_GOLD); DrawRectangleRec({640, 54, 280 * fr2, 1}, Fade(WHITE, 0.55f)); }
    std::snprintf(b, sizeof b, "%d / %d stars", ts, mxs); txt(b, 934, 49, 12, C_DIM);
    Rectangle back = {hp.x + hp.width - 126, 30, 106, 40}; bool bh = !warping && CheckCollisionPointRec(mp, back);
    rrect(back, 8, Fade(C_GOLD, bh ? 0.14f : 0.0f)); rrectLines(back, 8, 1, bh ? C_GOLD : Color{120, 130, 180, 160}); txtC("< MENU", back.x + back.width / 2, back.y + back.height / 2, 14, bh ? C_GOLD : C_TXT);
    if (!warping && ((bh && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) || IsKeyPressed(KEY_ESCAPE))) { screen = S_MENU; return; }
    Rectangle sb = {0, 724, (float)WIN_W, 36}; DrawRectangleRec(sb, Color{6, 8, 18, 215}); gradV({0, sb.y - 7, (float)WIN_W, 7}, Color{60, 220, 255, 0}, Color{60, 220, 255, 34}, 1); DrawRectangleRec({0, sb.y, (float)WIN_W, 1}, Fade(C_CYAN, 0.85f));
    std::snprintf(b, sizeof b, "> VAULT NETWORK // SYSTEM MAP%s", std::fmod(gT, 1.0f) < 0.5f ? "_" : " "); txt(b, X, sb.y + 11, 11, Fade(C_CYAN, 0.85f));
    txtC(hotAct > 0 ? "click to warp into this sector" : "click an unlocked world to warp in   -   Esc: menu", WIN_W / 2.0f, sb.y + 18, 11, Color{150, 158, 190, 230});
    int clearedN = 0; for (size_t i = 0; i < LEVELS.size(); ++i) if (starsSaved[i] > 0) ++clearedN; std::snprintf(b, sizeof b, "NODES CLEARED  %d / %d", clearedN, (int)LEVELS.size()); txt(b, WIN_W - X - MeasureText(b, 11), sb.y + 11, 11, C_DIM);
    Color fc = Fade(C_CYAN, 0.45f); bracket(10, 10, 1, 1, 26, 2, fc); bracket(WIN_W - 10.0f, 10, -1, 1, 26, 2, fc); bracket(10, 714, 1, -1, 26, 2, fc); bracket(WIN_W - 10.0f, 714, -1, -1, 26, 2, fc);
    mapCorners();
    if (warping) {                                                                                  // warp streaks racing out of the chosen world, then a flash into the level map
        Color wc2 = actCol(gWarp);
        for (int i = 0; i < 44; ++i) { float an = (i * 360.0f / 44 + 7 * std::sin(i * 3.1f)) * 3.14159f / 180, r0 = 40 + 700 * we * (0.4f + 0.6f * hash01(i)), len = 30 + 420 * we * hash01(i + 50);
            DrawLineEx({wc.x + std::cos(an) * r0, wc.y + std::sin(an) * r0}, {wc.x + std::cos(an) * (r0 + len), wc.y + std::sin(an) * (r0 + len)}, 1.5f + 1.5f * hash01(i + 9), Fade(lerpC(WHITE, wc2, 0.5f), 0.65f * we)); }
        float fl = clampf((wt - 0.65f) / 0.35f, 0, 1); DrawRectangleRec({0, 0, (float)WIN_W, (float)WIN_H}, Fade(Color{200, 230, 255, 255}, fl));
        if (wt >= 1.0f) { gAct = gWarp; gWarp = -1; gArr = 0.6f; gGo = -1; screen = S_MAP; }
    }
}

#ifndef USE_RAYLIB
#include "galaxy_flow.hpp"
static bool galaxyOn() { return gx::on; }
#else
static bool galaxyOn() { return false; } static void galaxyFrame() {} static bool galaxyFlyNext(int) { return false; } static void galaxyResetProgress() {}
static std::string galaxySaveLine() { return ""; } static void galaxyLoad(const std::string&) {}
#endif
static void goMap() { if (curIdx >= 0 && curIdx < (int)LEVELS.size()) gAct = LEVELS[curIdx].act; screen = S_MAP; }

// ================================================================== briefing: the open engineer's notebook (see briefing.hpp / notebook.hpp)
#include "briefing.hpp"
// ================================================================== dev screen: every level, always open
static void devScreen() {
    backdrop(); Vector2 m = GetMousePosition();
    gradV({0, 0, (float)WIN_W, 70}, Color{40, 20, 20, 255}, Color{16, 12, 24, 255}, 3); DrawRectangle(0, 68, WIN_W, 2, C_RED);
    txt("DEV MODE  //  LEVEL SELECT", 24, 12, 26, C_GOLD); txt("every act and level is unlocked while dev mode is on (nothing is saved). Click a level to open its briefing.", 24, 46, 12, C_DIM);
    const float cw = 296, ch = 100, gx = 12, x0 = 24, y0 = 92;
    for (int a = 1; a <= 4; ++a) {
        float x = x0 + (a - 1) * (cw + gx); Color ac = actCol(a); char b[96];
        std::snprintf(b, sizeof b, "ACT %d  %s", a, actTopic(a)); txt(b, x, y0 - 18, 14, ac);
        int row = 0;
        for (size_t i = 0; i < LEVELS.size(); ++i) {
            if (LEVELS[i].act != a) continue; Rectangle r = {x, y0 + row * (ch - 14) + row * 4, cw, ch - 18}; ++row;
            bool hot = CheckCollisionPointRec(m, r); bool natural = (i == 0) || starsSaved[i - 1] > 0;
            rrect({r.x + 2, r.y + 3, r.width, r.height}, 9, Color{0, 0, 0, 90}); rrect(r, 9, hot ? Color{44, 54, 98, 255} : Color{22, 27, 50, 255}); rrectLines(r, 9, hot ? 2.0f : 1.0f, hot ? ac : Color{70, 80, 130, 255});
            std::snprintf(b, sizeof b, "%d.%d", LEVELS[i].act, LEVELS[i].num); txt(b, r.x + 12, r.y + 8, 20, ac);
            txt(LEVELS[i].title.c_str(), r.x + 62, r.y + 10, 15, C_TXT);
            std::string tp = LEVELS[i].type; for (size_t q = 0; q < tp.size(); ++q) if (tp[q] == '_') tp[q] = ' ';
            txt(tp.c_str(), r.x + 62, r.y + 34, 11, C_DIM); txt(natural ? "open normally" : "locked normally", r.x + 62, r.y + 50, 11, natural ? C_GREEN : Color{236, 138, 84, 255});
            for (int q = 0; q < 3; ++q) drawStarLit(r.x + r.width - 56 + q * 18, r.y + r.height - 14, 6, q < starsSaved[i]);
            if (hot && IsMouseButtonPressed(MOUSE_BUTTON_LEFT) && !gUiConsumed) { gUiConsumed = true; startLevel((int)i); screen = S_BRIEF; return; }
        }
    }
    if (button({24, 706, 120, 40}, "< Menu") || IsKeyPressed(KEY_ESCAPE)) screen = S_MENU;
    if (button({156, 706, 200, 40}, "Campaign map", true, Color{40, 110, 80, 255})) { gAct = 1; screen = S_SYSTEM; }
    if (button({WIN_W - 224.0f, 706, 200, 40}, "Turn dev mode off", true, Color{120, 50, 50, 255})) { gDev = false; screen = S_MENU; }
}
struct LearnCard { const char* t; const char* b; };
static const LearnCard LEARN[4][6] = {
 {{"Preorder: node, left, right", "Visit the room first, then the whole left subtree, then the right. The first value is always the root."},
  {"Inorder: left, node, right", "In a BST this lists keys in sorted order. With preorder or postorder it rebuilds the exact tree."},
  {"Postorder: left, right, node", "Children before parent: safe for deleting or mirroring. The LAST value is the root."},
  {"Level-order", "Row by row from the root using a queue (breadth-first). Memory is the width of the widest row."},
  {"Height and diameter", "height = 1 + max(left, right), a leaf is 1. Diameter (edges) = max over nodes of (left height + right height)."},
  {"LCA and mirror", "LCA = first shared ancestor. Path = depth(a) + depth(b) - 2 x depth(lca). Mirror swaps children after both subtrees are done."}},
 {{"The BST rule", "At every node: left keys < node < right keys. Inorder gives sorted keys. This game rejects duplicates."},
  {"Search  O(h)", "Compare, then go left or right. Never look at both sides. Balanced tree: O(log n). Degenerate chain: O(n)."},
  {"Insert  O(h)", "Search until you fall off the tree, then hang the new leaf there. Nothing else moves."},
  {"Delete: three cases", "Leaf: remove. One child: the child takes its place. Two children: copy the inorder successor up, then delete it."},
  {"Range query  O(h + k)", "Skip the left subtree if node <= lo, skip the right subtree if node >= hi. Only the k answers are collected."},
  {"Degenerate trees", "Sorted insertions make a chain of height n, so every operation costs O(n). Self-balancing trees fix this."}},
 {{"Balance factor", "bf = height(left) - height(right). AVL keeps every node at -1, 0 or +1: height stays about 1.44 log2 n."},
  {"LL and RR", "Left-left heavy: rotate right at the pivot. Right-right heavy: rotate left. One O(1) rotation keeps BST order."},
  {"LR and RL", "Zig-zag. LR: rotate left at the child, then right at the pivot. RL: rotate right at the child, then left at the pivot."},
  {"Insert versus delete", "After an insert one rebalance (single or double) is enough. A delete may rotate at every level on the way up: O(log n)."},
  {"Order statistics", "Store subtree size in every node. select(k): k <= size(left) go left; k = size(left)+1 found; else go right with k - size(left) - 1."},
  {"Why AVL?", "Search, insert and delete are all guaranteed O(log n), even for sorted input that wrecks a plain BST."}},
 {{"Max-heap rule", "Every parent is >= its children. It is a complete tree stored in an array, so no pointers are needed."},
  {"Array indexes", "Parent of i = (i - 1) / 2.  Children = 2i + 1 and 2i + 2.  The last non-leaf is n / 2 - 1."},
  {"Sift-down", "Swap the value with its LARGER child until it fits. O(log n). Used after the root is replaced."},
  {"Sift-up", "Swap with the parent while bigger. Used after inserting at the end of the array. O(log n)."},
  {"Build heap  O(n)", "Sift down from index n/2 - 1 to 0. Most nodes are near the leaves and barely move, so the total is linear."},
  {"Heap sort  O(n log n)", "Build a max-heap, then n times: swap root with the last active element, shrink the heap, sift down. In place."}}};
static int learnAct = 1;
static void learnScreen() {
    backdrop(); txtC("LEARN THE CONCEPTS", 640, 36, 30, C_GOLD); txtC("Quick reference for everything the campaign tests. Pick an act.", 640, 66, 13, C_DIM);
    for (int a = 1; a <= 4; ++a) { char b[48]; std::snprintf(b, sizeof b, "Act %d  %s", a, actTopic(a)); if (button({60.0f + (a - 1) * 296, 92, 280, 38}, b, true, learnAct == a ? Color{70, 80, 150, 255} : C_BTN)) learnAct = a; }
    Color ac = actCol(learnAct); for (int i = 0; i < 6; ++i) { Rectangle r = {60.0f + (i % 2) * 596, 150.0f + (i / 2) * 170, 570, 156};
        rrect({r.x + 2, r.y + 4, r.width, r.height}, 12, Color{0, 0, 0, 80}); rrect(r, 12, C_PANEL); rrectLines(r, 12, 1, Color{70, 80, 124, 255}); DrawRectangleRec({r.x, r.y + 14, 4, r.height - 28}, ac);
        txt(LEARN[learnAct - 1][i].t, r.x + 22, r.y + 16, 18, ac); wrapText(LEARN[learnAct - 1][i].b, r.x + 22, r.y + 54, r.width - 44, 14, C_TXT); }
    if (button({20, 16, 100, 34}, "< Menu") || IsKeyPressed(KEY_ESCAPE)) screen = S_MENU;
}

// ================================================================== sandbox (free-form tree / heap editor)
int sbMode = 1;                                   // 0 Binary, 1 BST, 2 AVL, 3 MaxHeap
std::string sbA = "25", sbB = "60"; int sbField = 0; int sbSel1 = -1, sbSel2 = -1; bool sbAuto = true;
static void sbRefresh(bool refit = false) { if (sbMode == 3) { heapLayout(H); } else { rebuildIndex(T); layoutTree(T.root); } if (refit) fitCamera(); }
static void sbReset(int mode) {
    sbMode = mode; resetTree(T); T.autoBalance = (mode == 2) && sbAuto; curType = (mode == 3) ? LT_HBUILD : 0; clearFlags(); PM.reset(); HM.reset(); AM.reset();
    anim.clear(); animPlaying = false; hiddenIds.clear(); ghosts.clear(); logLines.clear(); undoStack.clear(); resetVisualState(); sbSel1 = sbSel2 = -1; hSel = -1;
    showBF = (mode == 2); showHeight = (mode == 2); showSize = (mode == 2); H = MaxHeap(); tok.clear(); L = LS(); L.capacity = 999; cur = LevelDef(); msg.clear();
    shownHeights.clear();
    Rng r(5 + mode);
    if (mode == 3) { genHeapArray(H.a, 9, r, false); H.heapSize = 9; initTokens(); fitCamera(); gMaxX = 600; gMaxY = 3 * YSTEP; fitCamera(); }
    else if (mode == 0) { T.deserialize(randomTreeString(9, r)); sbRefresh(); PM.snapAll(); fitCamera(); }
    else { IntArray v = distinctVals(9, r, 99); for (int i = 0; i < 9; ++i) T.insert(v[i]); T.log.clear(); sbRefresh(); PM.snapAll(); fitCamera(); }
}
static int valA() { long long v; return parseInt(sbA, v) ? (int)v : 0; }
static int valB() { long long v; return parseInt(sbB, v) ? (int)v : 0; }
static void sbTreeOpStart() { pushUndo(); T.log.clear(); clearFlags(); }
static void sbTreeOpEnd(const std::string& m) { startAnim(T.log); rebuildIndex(T); layoutTree(T.root); setMsg(m, C_TXT); }
static void sbTraversal(int kind) {
    pushUndo(); NodeArray o = kind == 0 ? T.preorderIter() : kind == 1 ? T.inorderIter() : kind == 2 ? T.postorderIter() : T.levelOrder();
    EventLog lg; for (size_t i = 0; i < o.size(); ++i) lg.add(Ev::VISIT, o[i]->id); startAnim(lg);
    std::string s; for (size_t i = 0; i < o.size(); ++i) s += std::to_string(o[i]->value) + " "; const char* nm[] = {"preorder", "inorder", "postorder", "level-order"}; setMsg(std::string(nm[kind]) + ": " + s, C_GOLD);
}
static void sbHeapStart() { pushUndo(); H.log.clear(); clearFlags(); hSel = -1; hHintA = hHintB = -1; }
static void sbHeapEnd(const std::string& m) { applyHeapLog(); setMsg(m, C_TXT); heapLayout(H); }
static void sandboxButtons() {
    cardBox({PANEL_X + 6, HUD_H + 6, (float)(WIN_W - PANEL_X - 12), 384}, "OPERATIONS", C_GREEN);
    float x = PANEL_X + 14, y = HUD_H + 36, w = 128, h = 26; const char* mn[] = {"Binary", "BST", "AVL", "MaxHeap"};
    for (int i = 0; i < 4; ++i) if (button({x + i * 65, y, 62, h}, mn[i], true, sbMode == i ? Color{70, 100, 190, 255} : C_BTN)) sbReset(i);
    y += 34; Rectangle fa = {x, y, 90, 24}, fb = {x + 134, y, 90, 24}; txt("A", x - 1, y - 11, 10, C_DIM); txt("B", x + 133, y - 11, 10, C_DIM);
    rrect(fa, 6, sbField == 0 ? C_BTNH : C_OFF); rrect(fb, 6, sbField == 1 ? C_BTNH : C_OFF); txt(sbA.c_str(), fa.x + 6, fa.y + 5, 14, C_TXT); txt(sbB.c_str(), fb.x + 6, fb.y + 5, 14, C_TXT);
    if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) { Vector2 m = GetMousePosition(); if (CheckCollisionPointRec(m, fa)) sbField = 0; if (CheckCollisionPointRec(m, fb)) sbField = 1; }
    int ch; std::string& f = sbField == 0 ? sbA : sbB; while ((ch = GetCharPressed()) != 0) { if (ch >= '0' && ch <= '9' && f.size() < 5) f += (char)ch; } if (IsKeyPressed(KEY_BACKSPACE) && !f.empty()) f.pop_back();
    y += 34; int col = 0;
    #define BTN(label) (button({x + (col % 2) * (w + 6), y + (col / 2) * 31, w, h}, label) ? (++col, true) : (++col, false))
    if (sbMode == 3) {
        if (BTN("Insert A")) { sbHeapStart(); if (H.heapSize != (int)H.a.size()) { setMsg("Heap has a sorted region: reset first", C_RED); } else { int id = 0; for (size_t i = 0; i < tok.size(); ++i) if (tok[i] >= id) id = tok[i] + 1; tok.push_back(id); H.insert(valA()); heapLayout(H); sbHeapEnd("inserted " + sbA); } }
        if (BTN("Extract Max")) { sbHeapStart(); if (H.heapSize > 0) { int v = H.extractMax(true); sbHeapEnd("extracted " + std::to_string(v)); } }
        if (BTN("Build Max Heap")) { sbHeapStart(); H.heapSize = (int)H.a.size(); H.buildMaxHeap(); sbHeapEnd("bottom-up build"); }
        if (BTN("Heapify at A")) { sbHeapStart(); int i = valA(); if (i >= 0 && i < H.heapSize) { H.heapify(i); sbHeapEnd("heapify(" + std::to_string(i) + ")"); } }
        if (BTN("Heap Sort")) { sbHeapStart(); H.heapSort(); sbHeapEnd("heap sort complete"); }
        if (BTN("Random array (A)")) { int n = valA(); if (n < 1) n = 8; if (n > 200) n = 200; Rng r((unsigned long long)GetTime() * 1000 + 7); sbReset(3); genHeapArray(H.a, n, r, false); H.heapSize = n; initTokens(); gMaxX = (float)(1 << ((int)std::log2(n) + 1)) * 26; fitCamera(); }
        if (BTN("Sorted input (A)")) { int n = valA(); if (n < 1) n = 8; if (n > 200) n = 200; sbReset(3); H.a.clear(); for (int i = 1; i <= n; ++i) H.a.push_back(i); H.heapSize = n; initTokens(); fitCamera(); }
        if (BTN("Save")) { std::string s = H.serialize(); SaveFileText("sandbox_save.txt", (char*)s.c_str()); setMsg("saved heap to sandbox_save.txt", C_GREEN); }
        if (BTN("Load")) { std::string s = readFileStr("sandbox_save.txt"); if (H.deserialize(s)) { initTokens(); setMsg("loaded", C_GREEN); } else setMsg("load failed", C_RED); }
        if (BTN("Validate")) { StrArray e = Validator::heap(H); setMsg(e.empty() ? "heap valid (Validator passed)" : e[0], e.empty() ? C_GREEN : C_RED); }
    } else {
        if (sbMode == 0) {
            if (BTN("Preorder")) sbTraversal(0); if (BTN("Inorder")) sbTraversal(1); if (BTN("Postorder")) sbTraversal(2); if (BTN("Level-order")) sbTraversal(3);
            if (BTN("Height / diameter")) setMsg("height " + std::to_string(T.height()) + " (rooms), diameter " + std::to_string(T.diameter()) + " (edges)", C_GOLD);
            if (BTN("Mirror")) { pushUndo(); T.mirror(); rebuildIndex(T); layoutTree(T.root); setMsg("mirrored", C_TXT); }
            if (BTN("LCA of 2 selected")) { TreeNode* a = nodeById(sbSel1); TreeNode* b = nodeById(sbSel2); if (a && b) { TreeNode* l = T.lca(a, b); clearFlags(); if (l) flagOf(l->id) |= F_RESULT; flagOf(a->id) |= F_SEL; flagOf(b->id) |= F_SEL; setMsg("LCA = " + std::to_string(l->value), C_GOLD); } else setMsg("click two rooms first", C_YEL); }
            if (BTN("Rebuild from pre+in")) { BinaryTree R; IntArray pre = BinaryTree::values(T.preorder()), in = BinaryTree::values(T.inorder()); bool ok = R.buildPreIn(pre, in); pushUndo(); std::string s = R.serialize(); resetTree(T); T.deserialize(s); rebuildIndex(T); layoutTree(T.root); setMsg(ok ? "rebuilt from preorder + inorder" : "rebuild failed (duplicate values?)", ok ? C_GREEN : C_RED); }
            if (BTN("Random tree (A nodes)")) { int n = valA(); if (n < 1) n = 8; if (n > 60) n = 60; Rng r((unsigned long long)GetTime() * 1000 + 3); sbReset(0); resetTree(T); T.deserialize(randomTreeString(n, r)); sbRefresh(true); }
        } else {
            if (BTN("Insert A")) { sbTreeOpStart(); bool ok = T.insert(valA()); sbTreeOpEnd(ok ? "inserted " + sbA : "duplicate key rejected"); if (!ok) setMsg("Duplicate " + sbA + " rejected", C_YEL); }
            if (BTN("Delete A")) { sbTreeOpStart(); bool ok = T.erase(valA()); sbTreeOpEnd(ok ? "deleted " + sbA : "key not found"); }
            if (BTN("Search A")) { sbTreeOpStart(); TreeNode* n = T.search(valA()); sbTreeOpEnd(n ? "found" : "not found"); if (n) flagOf(n->id) |= F_RESULT; }
            if (BTN("Range [A,B]")) { sbTreeOpStart(); NodeArray r = T.rangeQuery(valA(), valB()); std::string s; for (size_t i = 0; i < r.size(); ++i) s += std::to_string(r[i]->value) + " "; sbTreeOpEnd("range: " + s); }
            if (BTN("Min / Max")) { TreeNode* a = BST::findMin(T.root); TreeNode* b = BST::findMax(T.root); if (a && b) { clearFlags(); flagOf(a->id) |= F_RESULT; flagOf(b->id) |= F_RESULT; setMsg("min " + std::to_string(a->value) + "  max " + std::to_string(b->value), C_GOLD); } }
            if (BTN("Successor of A")) { TreeNode* n = T.successor(valA()); clearFlags(); if (n) flagOf(n->id) |= F_RESULT; setMsg(n ? "successor " + std::to_string(n->value) : "none", C_GOLD); }
            if (BTN("Predecessor of A")) { TreeNode* n = T.predecessor(valA()); clearFlags(); if (n) flagOf(n->id) |= F_RESULT; setMsg(n ? "predecessor " + std::to_string(n->value) : "none", C_GOLD); }
            if (BTN("k-th smallest (A)")) { TreeNode* n = sbMode == 2 ? T.kth(valA()) : T.kthSmallest(valA()); clearFlags(); if (n) flagOf(n->id) |= F_RESULT; setMsg(n ? "k-th = " + std::to_string(n->value) : "k out of range", C_GOLD); }
            if (BTN("LCA of A and B")) { TreeNode* l = T.lcaBST(valA(), valB()); clearFlags(); if (l) flagOf(l->id) |= F_RESULT; setMsg(l ? "LCA = " + std::to_string(l->value) : "empty tree", C_GOLD); }
            if (sbMode == 2) {
                if (BTN("Rank of A")) setMsg("rank(A) = " + std::to_string(T.rank(valA())) + " keys <= A", C_GOLD);
                if (BTN("Count in [A,B]")) setMsg("count = " + std::to_string(T.countInRange(valA(), valB())), C_GOLD);
                if (BTN("Rotate left @sel")) { TreeNode* n = nodeById(sbSel1); if (n) { sbTreeOpStart(); bool ok = T.rotateAt(n, true); sbTreeOpEnd(ok ? "rotated left" : "cannot rotate"); } }
                if (BTN("Rotate right @sel")) { TreeNode* n = nodeById(sbSel1); if (n) { sbTreeOpStart(); bool ok = T.rotateAt(n, false); sbTreeOpEnd(ok ? "rotated right" : "cannot rotate"); } }
                if (BTN(sbAuto ? "Auto-balance: ON" : "Auto-balance: OFF")) { sbAuto = !sbAuto; T.autoBalance = sbAuto; }
                if (BTN("Validate")) { StrArray e = Validator::tree(T, true, true); setMsg(e.empty() ? "valid BST + AVL (Validator passed)" : e[0], e.empty() ? C_GREEN : C_RED); }
            } else if (BTN("Validate")) { StrArray e = Validator::tree(T, true, false); setMsg(e.empty() ? "valid BST (Validator passed)" : e[0], e.empty() ? C_GREEN : C_RED); }
            if (BTN("Random tree (A nodes)")) { int n = valA(); if (n < 1) n = 10; if (n > 150) n = 150; Rng r((unsigned long long)GetTime() * 1000 + 11); int mode = sbMode; sbReset(mode); resetTree(T); T.autoBalance = (mode == 2) && sbAuto; IntArray v = distinctVals(n, r, 999); for (int i = 0; i < n; ++i) T.insert(v[i]); T.log.clear(); sbRefresh(true); PM.snapAll(); }
            if (BTN("Sorted 1..A (degenerate)")) { int n = valA(); if (n < 1) n = 10; if (n > 150) n = 150; int mode = sbMode; sbReset(mode); resetTree(T); T.autoBalance = (mode == 2) && sbAuto; for (int i = 1; i <= n; ++i) T.insert(i); T.log.clear(); sbRefresh(true); PM.snapAll(); }
        }
        if (BTN("Save")) { std::string s = T.serialize(); SaveFileText("sandbox_save.txt", (char*)s.c_str()); setMsg("saved to sandbox_save.txt", C_GREEN); }
        if (BTN("Load")) { std::string s = readFileStr("sandbox_save.txt"); pushUndo(); resetTree(T); T.autoBalance = (sbMode == 2) && sbAuto; bool ok = T.deserialize(s); sbRefresh(true); PM.snapAll(); setMsg(ok ? "loaded (height/size recomputed)" : "load failed", ok ? C_GREEN : C_RED); }
        if (BTN("Clear")) { pushUndo(); resetTree(T); T.autoBalance = (sbMode == 2) && sbAuto; sbRefresh(); }
    }
    #undef BTN
}
static void sandboxFrame() {
    updateCamera(); updateAnim(gDt);
    if (sbMode == 3) { heapLayout(H); HM.step(gDt); AM.step(gDt); } else { PM.ensure(0); layoutTree(T.root); PM.step(gDt); }
    if (IsKeyPressed(KEY_ESCAPE)) { screen = S_MENU; return; }
    if (IsKeyPressed(KEY_SPACE)) { if (animIdx >= (int)anim.size()) replayAnim(); else animPlaying = !animPlaying; }
    if (IsKeyPressed(KEY_RIGHT)) animStepForward(); if (IsKeyPressed(KEY_LEFT)) animStepBack(); if (IsKeyPressed(KEY_Z)) undoLast(); if (IsKeyPressed(KEY_F)) { layoutAll(); fitCamera(); }
    Vector2 m = GetMousePosition();
    if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT) && inCanvas(m)) {
        if (sbMode == 3) { int i = heapHitTree(H, m); if (i < 0) i = heapHitArray(H, m); if (i >= 0) { if (hSel < 0) hSel = i; else if (hSel == i) hSel = -1; else { int a = hSel, b = i; hSel = -1; int p = a < b ? a : b, c = a < b ? b : a;
            if (c < H.heapSize && (c - 1) / 2 == p && c > 0) { pushUndo(); H.log.clear(); H.swapAt(p, c); applyHeapLog(); setMsg("manual swap of parent/child", C_TXT); } else setMsg("only a parent and its child can swap", C_YEL); } } else panning = true; }
        else { TreeNode* n = hitNode(T, m); if (n) { if (sbSel1 >= 0) flagOf(sbSel1) &= ~F_SEL; if (sbSel2 >= 0) flagOf(sbSel2) &= ~F_SEL; sbSel2 = sbSel1; sbSel1 = n->id; flagOf(sbSel1) |= F_SEL; if (sbSel2 >= 0) flagOf(sbSel2) |= F_SEL; } else panning = true; }
    }
    if (panning) { if (IsMouseButtonDown(MOUSE_BUTTON_LEFT)) { Vector2 d = GetMouseDelta(); cam.target.x -= d.x / cam.zoom; cam.target.y -= d.y / cam.zoom; } else panning = false; }
    backdrop();
    if (sbMode == 3) drawHeapScene(H); else drawTreeScene(T, inCanvas(m) ? hitNode(T, m) : nullptr);
    drawHud("Sandbox - free-form editor", "Pick a structure, type values in A / B, press an operation. Everything animates from the event log. Click rooms to select (rotation pivot, LCA).", false);
    if (!msg.empty()) { msgT = 3; drawMsgBar(); }
    sandboxButtons(); drawEventPanel(HUD_H + 396); drawBar(false);
    if (button({PANEL_X - 90, 8, 80, 28}, "Menu")) screen = S_MENU;
}

// ================================================================== endless mode (AVL survival)
int endOps = 0; float endTimer = 0, endInterval = 6, endSurvived = 0; bool endDead = false; Rng endRng(1);
static void endlessStart(bool resume) {
    sbReset(2); sbAuto = false; T.autoBalance = false; endOps = 0; endInterval = 6; endTimer = endInterval; endSurvived = 0; endDead = false; curType = 0; L = LS(); L.capacity = 999;
    bool loaded = false;
    if (resume && !endlessSaved.empty()) { resetTree(T); if (T.deserialize(endlessSaved) && Validator::tree(T, true, true).empty()) loaded = true; }
    if (!loaded) { endlessSeed = (int)(GetTime() * 1000) % 100000 + 1; endRng = Rng(endlessSeed); resetTree(T); IntArray v = distinctVals(14, endRng, 99); T.autoBalance = true; for (int i = 0; i < 14; ++i) T.insert(v[i]); T.autoBalance = false; }
    else endRng = Rng(endlessSeed + 77);
    T.log.clear(); sbRefresh(true); PM.snapAll(); showBF = true; showHeight = true; showSize = false; msg.clear(); cur.title = "Endless";
}
static void endlessOp() {
    T.log.clear(); NodeArray all = T.inorder(); bool ins = all.size() < 10 || endRng.range(0, 99) < 60;
    if (ins) { int k; do { k = endRng.range(1, 99); } while (T.search(k)); T.log.clear(); T.insert(k); setMsg("incoming: insert " + std::to_string(k), C_YEL); }
    else { int k = all[endRng.range(0, (int)all.size() - 1)]->value; T.log.clear(); T.erase(k); setMsg("incoming: delete " + std::to_string(k), C_YEL); }
    startAnim(T.log); rebuildIndex(T); layoutTree(T.root); ++endOps; endInterval = endInterval * 0.93f; if (endInterval < 1.8f) endInterval = 1.8f; endTimer = endInterval;
    endlessSaved = T.serialize();
}
static void endlessFrame() {
    updateCamera(); updateAnim(gDt); PM.ensure(0); layoutTree(T.root); PM.step(gDt); Vector2 m = GetMousePosition();
    if (IsKeyPressed(KEY_ESCAPE)) { endlessSaved = endDead ? std::string() : T.serialize(); saveGame(); screen = S_MENU; return; }
    if (!endDead) {
        endSurvived += gDt; endTimer -= gDt;
        if (endTimer <= 0) { if (!T.isBalanced()) { endDead = true; int sc = endOps * 100 + (int)endSurvived; boardAdd(sc); endlessSaved.clear(); saveGame(); setMsg("The tree was unbalanced when the next operation arrived! Score " + std::to_string(sc), C_RED); } else endlessOp(); }
        if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT) && inCanvas(m)) { TreeNode* n = hitNode(T, m); if (n) { if (sbSel1 >= 0) flagOf(sbSel1) &= ~F_SEL; sbSel1 = n->id; flagOf(n->id) |= F_SEL; } else panning = true; }
    }
    if (panning) { if (IsMouseButtonDown(MOUSE_BUTTON_LEFT)) { Vector2 d = GetMouseDelta(); cam.target.x -= d.x / cam.zoom; cam.target.y -= d.y / cam.zoom; } else panning = false; }
    backdrop(); drawTreeScene(T, inCanvas(m) ? hitNode(T, m) : nullptr);
    drawHud("Endless - survival (AVL repair)", "Insert/delete operations keep arriving, faster each time. Select a room and rotate to keep every balance factor within +-1 BEFORE the timer ends.", false);
    cardBox({PANEL_X + 6, HUD_H + 6, (float)(WIN_W - PANEL_X - 12), 326}, "SURVIVAL", C_RED);
    char b[96]; std::snprintf(b, sizeof b, "Operations survived: %d", endOps); txt(b, PANEL_X + 10, HUD_H + 40, 16, C_GOLD);
    std::snprintf(b, sizeof b, "Time: %.1f s   Score: %d", endSurvived, endOps * 100 + (int)endSurvived); txt(b, PANEL_X + 10, HUD_H + 62, 14, C_TXT);
    float frac = endInterval > 0 ? endTimer / endInterval : 0; if (frac < 0) frac = 0; DrawRectangle(PANEL_X + 10, HUD_H + 94, 260, 18, C_OFF); DrawRectangle(PANEL_X + 10, HUD_H + 94, (int)(260 * frac), 18, T.isBalanced() ? C_GREEN : C_RED); DrawRectangleLines(PANEL_X + 10, HUD_H + 94, 260, 18, C_DIM);
    txt(T.isBalanced() ? "tree BALANCED - safe" : "tree UNBALANCED - fix it!", PANEL_X + 12, HUD_H + 118, 13, T.isBalanced() ? C_GREEN : C_RED);
    if (!endDead) { if (button({PANEL_X + 10, HUD_H + 150, 125, 32}, "Rotate Left") && nodeById(sbSel1)) { T.log.clear(); T.rotateAt(nodeById(sbSel1), true); startAnim(T.log); rebuildIndex(T); layoutTree(T.root); }
        if (button({PANEL_X + 145, HUD_H + 150, 125, 32}, "Rotate Right") && nodeById(sbSel1)) { T.log.clear(); T.rotateAt(nodeById(sbSel1), false); startAnim(T.log); rebuildIndex(T); layoutTree(T.root); } }
    else { if (button({PANEL_X + 10, HUD_H + 150, 125, 32}, "Play again")) endlessStart(false); }
    wrapText("Red badge = |balance factor| > 1 (shown with '!'). Select the pivot room, then rotate. Progress is saved when you leave with Esc.", PANEL_X + 10, HUD_H + 200, 262, 12, C_DIM);
    if (!msg.empty()) { msgT = 3; drawMsgBar(); }
    drawEventPanel(HUD_H + 340); drawBar(false);
    if (button({PANEL_X - 90, 8, 80, 28}, "Menu")) { endlessSaved = endDead ? std::string() : T.serialize(); saveGame(); screen = S_MENU; }
}

// ================================================================== leaderboard & settings
static void boardScreen() {
    backdrop(); txtC("LEADERBOARD", 640, 52, 32, C_GOLD); txtC("Endless mode - best runs saved in leaderboard.txt", 640, 84, 13, C_DIM);
    if (board.empty()) { txtC("No scores yet - survive a few operations in Endless mode!", 640, 240, 16, C_DIM); }
    for (size_t i = 0; i < board.size() && i < 10; ++i) {
        Rectangle r = {400, 120.0f + i * 54, 480, 46}; Color mc = i == 0 ? C_GOLD : (i == 1 ? Color{200, 206, 220, 255} : (i == 2 ? Color{205, 127, 70, 255} : C_BTN));
        rrect({r.x + 2, r.y + 3, r.width, r.height}, 10, Color{0, 0, 0, 80}); rrect(r, 10, C_PANEL); rrectLines(r, 10, 1, i < 3 ? mc : Color{70, 80, 124, 255});
        DrawCircleV({r.x + 26, r.y + 23}, 16, mc); char b[32]; std::snprintf(b, sizeof b, "%d", (int)i + 1); txtC(b, r.x + 26, r.y + 23, 16, i < 3 ? BLACK : C_TXT);
        std::snprintf(b, sizeof b, "%d", board[i]); txt(b, r.x + 66, r.y + 11, 22, i == 0 ? C_GOLD : C_TXT); txt("points", r.x + r.width - 70, r.y + 17, 12, C_DIM); }
    if (button({20, 16, 100, 34}, "< Menu") || IsKeyPressed(KEY_ESCAPE)) screen = S_MENU;
}
static void settingsScreen() {
    backdrop(); txtC("SETTINGS", 640, 52, 32, C_GOLD);
    Rectangle c1 = {160, 100, 460, 330}; cardBox(c1, "GAME", C_GOLD);
    char b[64]; std::snprintf(b, sizeof b, "Animation speed: %.2fx", animSpeed); txt(b, c1.x + 24, c1.y + 50, 16, C_TXT);
    if (button({c1.x + 24, c1.y + 80, 60, 34}, "-")) { animSpeed -= 0.25f; if (animSpeed < 0.25f) animSpeed = 0.25f; } if (button({c1.x + 94, c1.y + 80, 60, 34}, "+")) { animSpeed += 0.25f; if (animSpeed > 4) animSpeed = 4; }
    if (button({c1.x + 24, c1.y + 134, 260, 40}, gFx ? "Background effects: ON" : "Background effects: OFF")) gFx = !gFx;
    if (button({c1.x + 24, c1.y + 184, 260, 40}, "Toggle fullscreen (F11)")) ToggleFullscreen();
    if (button({c1.x + 24, c1.y + 244, 260, 40}, "Reset campaign progress", true, Color{110, 40, 48, 255})) { for (int i = 0; i < 128; ++i) starsSaved[i] = 0; aria::seen = 0; galaxyResetProgress(); saveGame(); }
    if (button({c1.x + 24, c1.y + 288, 260, 32}, "Clear leaderboard", true, Color{110, 40, 48, 255})) { board.clear(); saveGame(); }
    Rectangle c2 = {660, 100, 460, 330}; cardBox(c2, "CONTROLS", C_CYAN);
    const char* k[] = {"Left click", "Drag a token", "Mouse wheel", "Right / middle drag", "Space", "Left / Right", "Z", "H", "F", "Digits + Enter", "Esc", "A"};
    const char* d[] = {"select a room / answer / press a button", "drop into a slot (Act 1, level 2)", "zoom about the cursor", "pan the view", "play / pause the animation", "step the animation back / forward", "undo", "hint, spoken by ARIA (caps at 2 stars)", "fit the tree to the screen", "type an answer", "back to the menu", "turn ARIA Assist on / off (in a level)"};
    for (int i = 0; i < 12; ++i) { txt(k[i], c2.x + 24, c2.y + 42 + i * 23.0f, 13, C_GOLD); txt(d[i], c2.x + 170, c2.y + 42 + i * 23.0f, 12, C_TXT); }
    Rectangle c4 = {660, 450, 460, 150}; cardBox(c4, "ARIA ASSIST", C_CYAN);
    if (button({c4.x + 24, c4.y + 46, 200, 40}, aria::assist ? "Assist: ON" : "Assist: OFF")) { aria::assist = !aria::assist; aria::has = false; aria::qn = 0; saveGame(); }
    if (button({c4.x + 236, c4.y + 46, 200, 40}, "Replay ARIA's how-to")) { aria::seen = 0; saveGame(); }
    wrapText("ARIA walks you through each level, warns you when the alarm climbs and shows hints in her speech bubble. Hints (H) still cap a level at 2 stars; her tips are free.", c4.x + 24, c4.y + 98, c4.width - 48, 12, C_DIM);
    Rectangle c3 = {160, 450, 460, 150}; cardBox(c3, "GALAXY MAP", C_PURPLE);
#ifndef USE_RAYLIB
    if (button({c3.x + 24, c3.y + 46, 260, 40}, galaxyOn() ? "Galaxy map: ON" : "Galaxy map: OFF (classic maps)")) { gx::on = !gx::on; saveGame(); }
    if (button({c3.x + 24, c3.y + 96, 260, 40}, sfx::enabled() ? "Sound + music: ON  (M)" : "Sound + music: OFF  (M)")) { sfx::enabled() = !sfx::enabled(); saveGame(); }
#else
    txt("Galaxy map needs the SFML build.", c3.x + 24, c3.y + 56, 14, C_DIM);
#endif
    if (button({20, 16, 100, 34}, "< Menu") || IsKeyPressed(KEY_ESCAPE)) screen = S_MENU;
}

// ================================================================== frame dispatch + screenshot scenarios
static void frame() {
    gT += gDt; aria::active = false;
    if (IsKeyPressed(KEY_F11)) ToggleFullscreen();
    if (screen != S_LEVEL && screen != S_RESULT) { gOrder.clear(); gHintT = 0; gWrongT.clear(); gDeckPage = 0; }
    BeginDrawing();
    gUiConsumed = false;
#ifndef USE_RAYLIB
    sfx::initStep(); sfx::musicTarget(0); sfx::engine(0);          // Galaxy Map sound: built a little each frame at start-up; the galaxy screens raise the music / engine levels again
#endif
    if (screen == S_MENU) menuScreen(); else if (screen == S_SYSTEM) { if (galaxyOn()) galaxyFrame(); else systemScreen(); } else if (screen == S_MAP) { if (galaxyOn()) galaxyFrame(); else mapScreen(); } else if (screen == S_BRIEF) briefScreen();
    else if (screen == S_LEVEL) levelFrame(); else if (screen == S_RESULT) resultScreen(); else if (screen == S_SANDBOX) sandboxFrame();
    else if (screen == S_DEV) devScreen(); else if (screen == S_LEARN) learnScreen(); else if (screen == S_ENDLESS) endlessFrame(); else if (screen == S_BOARD) boardScreen(); else if (screen == S_SETTINGS) settingsScreen();
#ifndef USE_RAYLIB
    sfx::tick(gDt);
    bgm::update(gDt, (screen == S_LEVEL || screen == S_RESULT) ? bgm::MISSION : bgm::MENU);   // Interstellar everywhere, "Time" during node levels
#endif
    if (gDev) { rrect({WIN_W / 2.0f - 44, 0, 88, 14}, 5, Color{150, 40, 40, 215}); txtC("DEV MODE", WIN_W / 2.0f, 7, 10, WHITE); }   // small badge on every screen while dev mode is on
    if (gArr > 0) { DrawRectangleRec({0, 0, (float)WIN_W, (float)WIN_H}, Fade(Color{200, 230, 255, 255}, 0.9f * gArr / 0.6f)); gArr -= gDt; }   // flash that fades out after a warp / zoom-in
    EndDrawing();
}
static void runFrames(int n) { for (int i = 0; i < n; ++i) { frame(); } }
static void shot(const char* path) { runFrames(2); TakeScreenshot(path); }

// Scenario runner used for the report screenshots: ./vaultheist --shot <name> <out.png>
static void sbSetTree(int mode, const char* keys) {
    sbReset(mode); resetTree(T); T.autoBalance = false; std::string s = keys; size_t pos = 0; std::string t;
    while (nextTok(s, pos, t)) T.insert(std::atoi(t.c_str())); T.log.clear(); sbRefresh(true); PM.snapAll();
}
static int shotScenario(const std::string& name, const char* out) {
    screen = S_SANDBOX; sbAuto = false;
    if (name == "menu") { screen = S_MENU; shot(out); return 0; }
#ifndef USE_RAYLIB
    if (name.rfind("gx_", 0) == 0) {                           // Galaxy Map scenarios: gx_map, gx_hover<n>, gx_enter_<pct>, gx_exit_<pct>, gx_planets<act>, gx_travel_<pct>, gx_denied_<pct>, gx_recharge
        gx::freeze = true; gx::on = true; for (int i = 0; i < 128; ++i) starsSaved[i] = 0; for (int i = 0; i < 6; ++i) starsSaved[i] = i % 2 ? 3 : 2; gx::annLoaded = true; gx::announced = 3; gx::shipAt = 1;
        if (name == "gx_flowtest") {                          // self-test of the whole interaction: click a galaxy -> cinematic -> planets -> level -> back -> locked attempt -> next-act flight
            auto click = [&]() { sfb::S().mPressed[0] = true; frame(); sfb::S().mPressed[0] = false; };
            auto until = [&](int m, int maxF) { int n = 0; while (gx::mode != m && n < maxF) { frame(); ++n; } return n; };
            int fails = 0; auto check = [&](bool ok, const char* what) { std::printf("%s  %s\n", ok ? "PASS" : "FAIL", what); if (!ok) ++fails; };
            gx::freeze = false; screen = S_SYSTEM; gx::mode = gx::M_MAP; gAct = 1; runFrames(20); check(screen == S_SYSTEM && gx::mode == gx::M_MAP, "starts on the galaxy map");
            SetMousePosition((int)gx::G[0].x, (int)gx::G[0].y); runFrames(3); check(gx::sel == 0, "hover selects galaxy 1");
            SetMousePosition((int)gx::G[1].x, (int)gx::G[1].y); runFrames(3); check(gx::sel == 1, "hover selects galaxy 2 (ship is there)");
            click(); check(gx::mode == gx::M_ENTER, "click on unlocked galaxy starts the zoom-in"); int n = until(gx::M_PLANETS, 600);
            std::printf("     zoom-in took %d frames (%.2fs)\n", n, n / 60.0f); check(gx::mode == gx::M_PLANETS && screen == S_MAP && gAct == 2, "zoom-in ends on the planet screen of act 2");
            runFrames(40); SetMousePosition((int)gx::PX[1], (int)gx::PY[1]); runFrames(3); click(); check(screen == S_BRIEF && curIdx == 6, "click on level 2 planet starts level (briefing)");
            goMap(); runFrames(3); check(screen == S_MAP && gx::mode == gx::M_PLANETS, "back from level lands on the planet screen");
            sfb::S().keyPressed[KEY_ESCAPE] = true; frame(); sfb::S().keyPressed[KEY_ESCAPE] = false; check(gx::mode == gx::M_EXIT, "Esc on planets starts the zoom-out"); n = until(gx::M_MAP, 600);
            std::printf("     zoom-out took %d frames\n", n); check(gx::mode == gx::M_MAP && screen == S_SYSTEM, "zoom-out ends on the galaxy map");
            SetMousePosition((int)gx::G[2].x, (int)gx::G[2].y); runFrames(3); click(); check(gx::mode == gx::M_DENIED, "click on locked galaxy starts the fuel-insufficient sequence");
            sfb::S().keyPressed[KEY_SPACE] = true; frame(); sfb::S().keyPressed[KEY_SPACE] = false; n = until(gx::M_MAP, 900); check(gx::mode == gx::M_MAP && gx::shipAt == 1, "locked attempt skipped with Space, ship still at galaxy 2");
            SetMousePosition((int)gx::G[0].x, (int)gx::G[0].y); runFrames(3); click(); check(gx::mode == gx::M_TRAVEL && gx::tgt == 0, "click on another unlocked galaxy: the ship flies there first");
            n = until(gx::M_ENTER, 900); check(gx::shipAt == 0 && gx::mode == gx::M_ENTER, "arrival then galaxy entry"); n = until(gx::M_PLANETS, 900); check(gx::mode == gx::M_PLANETS && gAct == 1, "ends on act 1 planets");
            gx::mode = gx::M_PLANETS; startLevel(4); gAct = 1; for (int i = 0; i < 5; ++i) starsSaved[i] = 3; screen = S_RESULT; L.won = true; gx::mode = gx::M_MAP; check(galaxyFlyNext(1) && gx::mode == gx::M_TRAVEL, "after the last level of act 1: fly to the next galaxy");
            n = until(gx::M_PLANETS, 1500); std::printf("     travel+enter took %d frames (%.1fs)\n", n, n / 60.0f); check(gx::shipAt == 1 && gx::mode == gx::M_PLANETS && gAct == 2, "flight ends in act 2 planets");
            std::printf("%d failures\n", fails); return fails; }
        if (name == "gx_perf") {                               // frame cost of the map and of the zoom-in (software GL in a sandbox is much slower than a real GPU)
            gx::freeze = true; screen = S_SYSTEM; gx::mode = gx::M_MAP; runFrames(10); double t0 = GetTime(); for (int i = 0; i < 120; ++i) frame(); double t1 = GetTime();
            gx::mode = gx::M_ENTER; gx::tgt = 1; gx::u = 0.3f; for (int i = 0; i < 120; ++i) frame(); double t2 = GetTime(); gx::on = false; screen = S_SYSTEM; runFrames(5); double t3 = GetTime(); for (int i = 0; i < 120; ++i) frame(); double t4 = GetTime(); std::printf("classic system map: %.2f ms/frame\n", (t4 - t3) * 1000 / 120); gx::on = true;
            std::printf("map: %.2f ms/frame (%d draw calls, %d quads)   zoom-in: %.2f ms/frame (%d draw calls, %d quads)\n", (t1 - t0) * 1000 / 120, fx::S().drawCalls, fx::S().quads, (t2 - t1) * 1000 / 120, fx::S().drawCalls, fx::S().quads); return 0; }
        std::string k = name.substr(3); int pc = 0; size_t us = k.find('_'); if (us != std::string::npos) pc = std::atoi(k.c_str() + us + 1); float uu = pc / 100.0f; screen = S_SYSTEM; gx::mode = gx::M_MAP; gAct = 1;
        if (k.rfind("hover", 0) == 0) { gx::sel = std::atoi(k.c_str() + 5); }
        else if (k.rfind("enter", 0) == 0) { gx::tgt = 1; gx::mode = gx::M_ENTER; gx::u = uu; }
        else if (k.rfind("exit", 0) == 0) { gx::tgt = 1; gx::mode = gx::M_EXIT; gx::u = uu; screen = S_MAP; }
        else if (k.rfind("planets", 0) == 0) { gAct = std::atoi(k.c_str() + 7); if (gAct < 1) gAct = 2; screen = S_MAP; gx::sel = gAct - 1; gx::psel = 1; }
        else if (k.rfind("travel", 0) == 0) { gx::shipAt = 0; gx::tgt = 1; gx::fromG = 0; gx::mode = gx::M_TRAVEL; gx::u = uu; gx::thenEnter = false; }
        else if (k.rfind("denied", 0) == 0) { gx::shipAt = 1; gx::tgt = 3; gx::mode = gx::M_DENIED; gx::u = uu; gx::dur = 6.2f; }
        else if (k.rfind("recharge", 0) == 0) { gx::announced = 1; gx::rechargeIdx = 1; gx::rechargeT = 1.8f; gx::sel = 1; }
        runFrames(k.rfind("planets", 0) == 0 ? 40 : 4); gx::u = uu; if (k.rfind("recharge", 0) == 0) gx::rechargeT = 1.8f; runFrames(1); gx::u = uu; shot(out); return 0; }
#endif
    if (name == "system") { screen = S_SYSTEM; shot(out); return 0; }
    if (name == "map") { screen = S_MAP; shot(out); return 0; }
    if (name.rfind("act", 0) == 0 && name.size() == 4) { gAct = std::atoi(name.c_str() + 3); screen = S_MAP; shot(out); return 0; }
    if (name == "learn") { screen = S_LEARN; learnAct = 3; shot(out); return 0; }
    if (name == "settings") { screen = S_SETTINGS; shot(out); return 0; }
    if (name == "board") { board.clear(); for (int v : {5230, 3110, 2200, 1800, 900}) board.push_back(v); screen = S_BOARD; shot(out); return 0; }
    if (name.rfind("brief", 0) == 0) {                         // brief<level>[_<spread>][_e early / _h hover a room / _x exiting]
        int i = std::atoi(name.c_str() + 5); startLevel(i); screen = S_BRIEF; runFrames(2);
        size_t u = name.find('_'); std::string opt = u == std::string::npos ? "" : name.substr(u + 1);
        if (!opt.empty() && opt[0] >= '0' && opt[0] <= '2') { nbSlide = opt[0] - '0'; nbEnsure(nbSlide); }
        if (opt.find('e') != std::string::npos) runFrames(150); else runFrames(420);
        if (opt.find('h') != std::string::npos) { SetMousePosition(480, 300); runFrames(3); }
        if (opt.find('x') != std::string::npos) { nbExit = 0; runFrames(36); }
        shot(out); return 0; }
    if (name.rfind("deck", 0) == 0) {                         // deck<level>_<page>: level screen with the right-hand panel turned to page 0 / 1 / 2
        int i = std::atoi(name.c_str() + 4); size_t u = name.find('_'); int pg = u == std::string::npos ? 0 : std::atoi(name.c_str() + u + 1);
        startLevel(i); screen = S_LEVEL; runFrames(10);
        if (curType == LT_TRAV) { for (int k = 0; k < 4; ++k) levelNodeClick(nodeById(L.seq[L.pos])); }
        runFrames(30); gDeckPage = pg; runFrames(40); shot(out); return 0; }
    if (name.rfind("aria", 0) == 0) {                         // ariaintro<level>[_frames] | ariahint<level>_<presses> | ariawarn<level> | ariaoff<level>
        std::string k = name.substr(4); int i = std::atoi(k.c_str() + (k.rfind("intro", 0) == 0 ? 5 : k.rfind("hint", 0) == 0 ? 4 : k.rfind("warn", 0) == 0 ? 4 : 3)); size_t u = k.find('_'); int n = u == std::string::npos ? 0 : std::atoi(k.c_str() + u + 1);
        aria::seen = 0; if (k.rfind("off", 0) == 0) aria::assist = false;
        startLevel(i); screen = S_LEVEL; runFrames(20 + (k.rfind("intro", 0) == 0 ? n : 0));
        if (k.rfind("hint", 0) == 0) { for (int p = 0; p < (n ? n : 1); ++p) { levelHint(); runFrames(40); } }
        if (k.rfind("warn", 0) == 0) { L.alarm = (L.capacity * 8 + 9) / 10; runFrames(40); }
        if (k.rfind("off", 0) == 0) { levelHint(); runFrames(30); }
        runFrames(20); shot(out); return 0; }
    if (name == "levelhide") { startLevel(0); screen = S_LEVEL; runFrames(10); gPanelOpen = false; runFrames(40); shot(out); return 0; }
    if (name == "dev") { gDev = true; screen = S_DEV; shot(out); return 0; }
    if (name == "devpw") { screen = S_MENU; gPwOpen = true; pwBuf = "!12"; shot(out); return 0; }
    if (name.rfind("result", 0) == 0) { int i = std::atoi(name.c_str() + 6); startLevel(i); screen = S_LEVEL; runFrames(10); L.won = true; L.alarm = L.optimal + 3; L.bonus = 20; screen = S_RESULT; gResultT = 0; runFrames(200); shot(out); return 0; }
    if (name.rfind("level", 0) == 0) { int i = std::atoi(name.c_str() + 5); startLevel(i); screen = S_LEVEL; runFrames(30); shot(out); return 0; }
    if (name == "trav4") {                                    // Act 1 level 1 with rounds 1-3 done, round 4 (level-order) active, one wrong click made
        startLevel(0); screen = S_LEVEL; runFrames(10);
        for (int r = 0; r < 3; ++r) { while (L.round == r && !L.won) levelNodeClick(nodeById(L.seq[L.pos])); runFrames(2); }
        levelNodeClick(nodeById(L.seq[4])); runFrames(40); shot(out); return 0; }
    if (name == "travwrong") { startLevel(0); screen = S_LEVEL; runFrames(10); levelNodeClick(nodeById(L.seq[0])); levelNodeClick(nodeById(L.seq[1])); levelNodeClick(nodeById(L.seq[5])); runFrames(8); shot(out); return 0; }
    if (name.rfind("travhint", 0) == 0) { int r = std::atoi(name.c_str() + 8); startLevel(0); screen = S_LEVEL; runFrames(10);
        for (int k = 0; k < r; ++k) { while (L.round == k && !L.won) levelNodeClick(nodeById(L.seq[L.pos])); runFrames(2); }
        levelNodeClick(nodeById(L.seq[0])); levelNodeClick(nodeById(L.seq[1])); levelHint(); runFrames(r == 3 ? 100 : 50); shot(out); return 0; }
    if (name == "travwin") {                                  // play Act 1 level 1 to the end: exercises round progress, win, result screen
        startLevel(0); screen = S_LEVEL; runFrames(10);
        for (int r = 0; r < 4; ++r) { while (L.round == r && !L.won) levelNodeClick(nodeById(L.seq[L.pos])); runFrames(2); }
        runFrames(120); shot(out); return 0; }
    if (name.rfind("play", 0) == 0) {                        // level screen after a few correct moves
        int i = std::atoi(name.c_str() + 4); startLevel(i); screen = S_LEVEL; runFrames(10);
        if (curType == LT_TRAV) { for (int k = 0; k < 4; ++k) levelNodeClick(nodeById(L.seq[L.pos])); }
        if (curType == LT_SEARCH) { for (int k = 0; k < 2; ++k) { TreeNode* c = nodeById(L.a); searchClick(L.target < c->value ? c->left : c->right); } }
        if (curType == LT_RANGE) { levelNodeClick(T.root); }
        runFrames(40); shot(out); return 0; }
    if (name == "bst") { sbSetTree(1, "50 30 70 20 40 60 80 35 45"); sbA = "42"; sbTreeOpStart(); T.insert(42); sbTreeOpEnd("inserted 42"); runFrames(120); shot(out); return 0; }
    if (name == "bstdel") { sbSetTree(1, "50 30 70 20 40 60 80 35 45"); sbTreeOpStart(); T.erase(30); sbTreeOpEnd("deleted 30 (two children)"); runFrames(60); shot(out); return 0; }
    if (name == "bstrange") { sbSetTree(1, "50 30 70 20 40 60 80 35 45"); sbTreeOpStart(); T.rangeQuery(36, 62); sbTreeOpEnd("range [36,62]"); runFrames(400); shot(out); return 0; }
    if (name == "degenerate") { sbReset(1); for (int i = 1; i <= 12; ++i) T.insert(i); T.log.clear(); sbRefresh(true); PM.snapAll(); shot(out); return 0; }
    if (name.rfind("rot", 0) == 0) {                         // rotLL rotRR rotLR rotRL: before (unbalanced) -> after (rotated)
        std::string k = name.substr(3); bool after = name.size() > 5; if (after) k = k.substr(0, 2);
        const char* keys = k == "LL" ? "30 20 10" : k == "RR" ? "10 20 30" : k == "LR" ? "30 10 20" : "10 30 20";
        sbSetTree(2, keys); sbAuto = false; T.autoBalance = false; showBF = true; showHeight = true; showSize = false;
        if (!after) { rebuildIndex(T); layoutTree(T.root); PM.snapAll(); fitCamera(); shot(out); return 0; }
        TreeNode* z = T.root;
        if (k == "LL") { sbTreeOpStart(); T.rotateAt(z, false); }
        else if (k == "RR") { sbTreeOpStart(); T.rotateAt(z, true); }
        else if (k == "LR") { sbTreeOpStart(); T.rotateAt(z->left, true); sbTreeOpEnd("LR step 1: left rotate at child"); runFrames(40); z = T.root; T.log.clear(); T.rotateAt(z, false); }
        else { sbTreeOpStart(); T.rotateAt(z->right, false); sbTreeOpEnd("RL step 1: right rotate at child"); runFrames(40); z = T.root; T.log.clear(); T.rotateAt(z, true); }
        sbTreeOpEnd("rotation " + k + " complete"); runFrames(300); shot(out); return 0; }
    if (name == "avlauto") { sbSetTree(2, "50 30 70 20 40 60 80"); sbReset(2); sbAuto = true; T.autoBalance = true; for (int k : {10, 20, 30, 40, 50, 60, 70, 80, 90}) T.insert(k); T.log.clear(); sbRefresh(true); PM.snapAll(); shot(out); return 0; }
    if (name == "kth") { sbReset(2); sbAuto = true; T.autoBalance = true; for (int i = 1; i <= 15; ++i) T.insert(i * 3); T.log.clear(); sbRefresh(true); PM.snapAll(); TreeNode* n = T.kth(5); flagOf(n->id) |= F_RESULT; setMsg("5th smallest = " + std::to_string(n->value) + " (size-guided O(log n) walk)", C_GOLD); shot(out); return 0; }
    if (name.rfind("heap", 0) == 0) {
        sbReset(3); H.a = IntArray{4, 10, 3, 5, 1, 8, 9, 2, 7, 6}; H.heapSize = 10; initTokens(); fitCamera(); gMaxX = 600; fitCamera();
        if (name == "heap0") { shot(out); return 0; }
        if (name == "heapbuild") { sbHeapStart(); H.buildMaxHeap(); sbHeapEnd("bottom-up build"); runFrames(60 * 6); shot(out); return 0; }
        if (name == "heapbuilt") { sbHeapStart(); H.buildMaxHeap(); sbHeapEnd("build complete"); runFrames(60 * 40); shot(out); return 0; }
        H.buildMaxHeap(); H.log.clear();
        if (name == "heapify") { H.a[0] = 1; sbHeapStart(); H.heapify(0); sbHeapEnd("heapify(0) after the root was replaced by 1"); runFrames(60 * 3); shot(out); return 0; }
        if (name == "heapextract") { sbHeapStart(); H.extractMax(true); sbHeapEnd("extract max"); runFrames(60 * 3); shot(out); return 0; }
        if (name == "heapextract2") { for (int i = 0; i < 3; ++i) { H.log.clear(); H.extractMax(true); } H.log.clear(); sbHeapStart(); H.extractMax(true); sbHeapEnd("extract max (4th)"); runFrames(60 * 40); shot(out); return 0; }
        if (name == "heapsorted") { sbHeapStart(); H.heapSort(); sbHeapEnd("HEAP SORT COMPLETE - ascending"); runFrames(60 * 120); shot(out); return 0; }
    }
    return 1;
}

int main(int argc, char** argv) {
#ifndef USE_RAYLIB
    if (argc >= 4 && std::string(argv[1]) == "--shot") sfb::S().autoFit = false;      // screenshots stay 1:1
#endif
    SetConfigFlags(FLAG_MSAA_4X_HINT); InitWindow(WIN_W, WIN_H, "Vault Heist: The Living Vault"); SetTargetFPS(60); SetExitKey(KEY_NULL);
#ifndef USE_RAYLIB
    if (const char* ws = std::getenv("VH_WIN")) { int w = 0, h = 0; if (std::sscanf(ws, "%dx%d", &w, &h) == 2 && w > 200 && h > 200) sfb::S().win.setSize(sf::Vector2u((unsigned)w, (unsigned)h)); }   // test other window shapes: VH_WIN=1920x1080
    if (argc >= 3 && std::string(argv[1]) == "--dump-audio") { sfx::init(); return sfx::dumpWavs(argv[2]) ? 0 : 1; }
#endif
    loadSkins(); VideoOpen("assets/menu", 24); loadLevels(); loadGame();
    if (argc >= 4 && std::string(argv[1]) == "--shot") { SetTargetFPS(0); gDt = 1.0f / 60; int r = shotScenario(argv[2], argv[3]); CloseWindow(); return r; }
    while (!WindowShouldClose() && !gQuit) { gDt = GetFrameTime(); if (gDt > 0.1f) gDt = 0.1f; frame();
        if (screen == S_ENDLESS && !endDead && false) {} }
    saveGame(); CloseWindow(); return 0;
}
