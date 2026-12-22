// briefing.hpp - the level briefing drawn as an open engineer's notebook on a wooden desk (replaces the old holographic slideshow).
// Included by main.cpp at the place where the old briefing used to be, so it can use the game's globals (cur, L, gT, gDt, starsSaved ...).
//
//   * three spreads, flip with < > / the page dots / Left-Right keys:   0 = key idea + how to play,  1 = mission profile (opens here),  2 = scoring
//   * static page content is drawn once into an off-screen layer (a page has thousands of pencil strokes); only the
//     patrol route, the hover highlights, the pager and the bottom bar are drawn live every frame
//   * the patrol route is drawn "in real time" by a little pencil; hovering a room highlights its field note (and the other way round)
//   * Start Level: the notebook zooms in a little and fades to black, then the level begins
#pragma once
#include "notebook.hpp"

// ------------------------------------------------------------------ state
static int nbScene = -2, nbLay[3] = {-2, -2, -2}, nbBarLay = -2;      // generated desk+paper texture, three spread layers, bottom-bar layer (-2 = not made yet, -1 = failed)
static bool nbDirty[3] = {true, true, true}, nbBarDirty = true;
static int nbLevelDrawn = -1;                                           // level the cached pages belong to
static int nbSlide = 1, nbPrev = -1, nbDir = 1;                         // current spread, outgoing spread, flip direction
static float nbSlideT = 1, nbBoot = 0, nbLast = -10, nbExit = -1, nbRouteT = 0;
static Rectangle nbNoteR[7]; static bool nbNoteOk = false;              // hit boxes of the field-note lines (filled while the mission spread is drawn)
static const char* const NB_ROOM[7] = {"CENTRAL ATRIUM", "WEST OFFICE", "EAST OFFICE", "ARCHIVE", "SERVER ROOM", "CONTROL ROOM", "MAIN VAULT"};
static const int NB_PRE[7] = {1, 2, 5, 3, 4, 6, 7};                      // preorder number of each room (root, west, east, archive, server, control, vault)
static const int NB_NOTE_ROOM[7] = {0, 1, 3, 4, 2, 5, 6};                // field note n (preorder n+1) belongs to this room
static const char* const NB_NOTE[7] = {"1  ATRIUM - root, patrol starts", "2  WEST OFFICE - left branch", "3  ARCHIVE - west, left leaf", "4  SERVER ROOM - west, right leaf",
                                       "5  EAST OFFICE - right branch", "6  CONTROL ROOM - east, left leaf", "7  MAIN VAULT - east, right leaf"};
static float nbBase(int k) { return nb::RULE0 + nb::PITCH * k - 4; }     // baseline of the k-th ruled line (text sits on the blue rules)
static float nbEase(float t) { t = nb::cl(t, 0, 1); return t * t * (3 - 2 * t); }

static void nbRooms(Rectangle* r) {                                      // floor plan: root, two offices, four leaf rooms (binary tree, 7 nodes)
    r[0] = {268, 130, 160, 86}; r[1] = {148, 268, 150, 86}; r[2] = {398, 268, 150, 86};
    const float lx[4] = {108, 233, 359, 484}; for (int i = 0; i < 4; ++i) r[3 + i] = {lx[i], 422, 104, 86};
}
struct NbHop { Vector2 a, c, b; };
static void nbHops(NbHop* h) {                                           // the guard's preorder walk 1->2->3->4->5->6->7 as six freehand curves, kept off the tree arrows
    h[0] = {{268, 186}, {184, 196}, {176, 266}}; h[1] = {{160, 356}, {128, 392}, {138, 420}}; h[2] = {{172, 510}, {222, 556}, {262, 510}};
    h[3] = {{324, 420}, {334, 340}, {396, 330}}; h[4] = {{420, 356}, {398, 390}, {398, 420}}; h[5] = {{436, 510}, {480, 556}, {520, 510}};
}
static Vector2 nbBez(const NbHop& h, float t) { float u = 1 - t; return {u * u * h.a.x + 2 * u * t * h.c.x + t * t * h.b.x, u * u * h.a.y + 2 * u * t * h.c.y + t * t * h.b.y}; }

// ------------------------------------------------------------------ page content (static: drawn once per level into a layer)
static void nbHeaders() {
    char t[96]; std::snprintf(t, sizeof t, "SEC_BRIEFING // ACT [%d] : LVL [%d.%d]", cur.act, cur.act, cur.num);
    nb::penText(t, 100, nbBase(0), 17, 0.92f, 11); nb::penText(t, 684, nbBase(0), 17, 0.92f, 12);
    nb::hexagon(1126, 52, 58, 17, 1.7f, 0.86f, 13); nb::penTextC("ENCRYPTED", 1126, 57, 14, 0.92f, 14, 0);
}
static void nbRoomBox(int i, const Rectangle& r) {
    float cx = r.x + r.width / 2; nb::rect(r, 1.9f, 0.88f, 40 + i, 5);
    int sz = 15; while (sz > 11 && nb::penW(NB_ROOM[i], sz) > r.width - 14) --sz; nb::penTextC(NB_ROOM[i], cx, r.y + 25, sz, 0.92f, 50 + i, 0);
    float iy = r.y + 55;
    switch (i) { case 0: nb::iconCamera(cx, iy, 60); break; case 1: nb::iconKey(cx, iy, 61); break; case 2: nb::iconMonitor(cx, iy, 62); break; case 3: nb::iconCabinet(cx, iy, 63); break;
        case 4: nb::iconServer(cx, iy, 64); break; case 5: nb::iconPanel(cx, iy, 65); break; default: nb::iconSafe(cx, iy, 66); break; }
    static const Color dot[7] = {nb::CP_GREEN, nb::CP_BLUE, nb::CP_BLUE, nb::CP_YELLOW, nb::CP_GREEN, nb::CP_BLUE, nb::CP_YELLOW};
    nb::coloredDot({r.x + r.width - 14, r.y + r.height - 14}, 7, dot[i], 70 + i);
}
static void nbSpreadMission() {
    nbHeaders();
    // ---- left page: the blueprint
    nb::penText("BLUEPRINT // FLOOR PLAN", 100, nbBase(1), 19, 0.94f, 21, 1);
    nb::rect({98, 108, 500, 436}, 2.0f, 0.88f, 3, 6);
    Rectangle R[7]; nbRooms(R);
    nb::eraserRub({252, 108, 90, 20}, 15);                                                       // a rubbed-out first attempt at the frame
    for (int i = 0; i < 7; ++i) nbRoomBox(i, R[i]);
    nb::doubleArrow({322, 219}, {226, 266}, 1.7f, 0.86f, 80); nb::doubleArrow({374, 219}, {470, 266}, 1.7f, 0.86f, 81);                // hierarchy arrows, parent <-> child
    nb::doubleArrow({196, 357}, {166, 420}, 1.7f, 0.86f, 82); nb::doubleArrow({250, 357}, {280, 420}, 1.7f, 0.86f, 83);
    nb::doubleArrow({446, 357}, {416, 420}, 1.7f, 0.86f, 84); nb::doubleArrow({500, 357}, {530, 420}, 1.7f, 0.86f, 85);
    nb::penText("LEGEND", 112, 142, 14, 0.6f, 90); static const Color dc[3] = {nb::CP_GREEN, nb::CP_BLUE, nb::CP_YELLOW}; const char* dn[3] = {"open", "secure", "restricted"};
    for (int i = 0; i < 3; ++i) { nb::coloredDot({120, 160.0f + i * 22}, 5.5f, dc[i], 91 + i); nb::penText(dn[i], 134, 165.0f + i * 22, 14, 0.62f, 95 + i); }
    nb::line({548, 196}, {548, 140}, 1.5f, 0.8f, 98); nb::arrowHead({548, 138}, 0, -1, 9, 1.5f, 0.8f, 99); nb::penTextC("N", 548, 128, 15, 0.8f, 100);   // north arrow
    nb::penText("GUARD PATROL PREVIEW", 100, nbBase(18), 19, 0.80f, 22, 1);
    nb::penText("[HOVER ROOMS] // PREORDER PATROL PREVIEW", 100, nbBase(19), 15, 0.42f, 23);
    nb::smudge(560, 528, 40, 200, 8, 0.45f, 3); nb::smudge(112, 604, 22, 0, 9, 0.35f, 4);
    // ---- right page: the mission profile
    int earned = curIdx >= 0 ? starsSaved[curIdx] : 0; const float sh[3] = {0.55f, 0.35f, 0.15f};
    for (int j = 0; j < 3; ++j) nb::star(708 + 58.0f * j, 104, 20, j < earned ? 1.0f : sh[j], 110 + j);
    nb::eraserRub({880, 84, 250, 44}, 7);
    int ts = 50; while (ts > 30 && nb::penW(cur.title.c_str(), ts) > 480) --ts;
    nb::penText(cur.title.c_str(), 684, nbBase(4), ts, 0.97f, 31, 3); float tw = nb::penW(cur.title.c_str(), ts);
    nb::underline(684, 684 + tw, nbBase(4) + 9, 1.7f, 0.8f, 32); nb::smudge(684 + tw + 6, nbBase(4) - 14, 46, -6, 7, 0.5f, 5);
    std::string goal = std::string("GOAL: ") + (cur.goal.empty() ? cur.brief : cur.goal); char par[220];
    std::snprintf(par, sizeof par, "Par for this level is %d steps. The alarm trips at %d, and every wrong click adds to it, so think before you click.", L.optimal, L.capacity);
    int gs = 21, bs = 19, gl = 0, pl = 0, ql = 0; int br[40]; SetNoteFont(1);
    for (int tries = 0; tries < 4; ++tries) { gl = nb::wrapLines(goal.c_str(), 496, gs, br, 40); pl = nb::wrapLines(cur.brief.c_str(), 496, bs, br, 40); ql = nb::wrapLines(par, 496, bs, br, 40); if (gl + pl + ql <= 9) break; if (bs > 16) --bs; if (gs > 18) --gs; }
    SetNoteFont(0);
    int k = 6; float y = nb::penPara(goal.c_str(), 684, nbBase(k), 496, gs, nb::PITCH, 0.97f, 33, 1); k += gl; if (gl + pl + ql <= 8) ++k;
    y = nb::penPara(cur.brief.c_str(), 684, nbBase(k), 496, bs, nb::PITCH, 0.86f, 34); k += pl;
    if (gl + pl + ql <= 9) nb::penPara(par, 684, nbBase(k), 496, bs, nb::PITCH, 0.80f, 35); (void)y;
    nb::penText("FIELD NOTES", 684, nbBase(15), 19, 0.94f, 36, 1); nb::underline(684, 684 + nb::penW("FIELD NOTES", 19), nbBase(15) + 7, 1.5f, 0.75f, 37, false);
    for (int n = 0; n < 7; ++n) {                                                                  // seven notes in two columns: 1-4 and 5-7
        float x = n < 4 ? 684.0f : 940.0f, by = nbBase(16 + (n < 4 ? n : n - 4)); nb::penText(NB_NOTE[n], x, by, 16, 0.86f, 120 + n);
        nbNoteR[n] = {x - 5, by - 17, nb::penW(NB_NOTE[n], 16) + 12, 25};
    }
    nbNoteOk = true; nb::smudge(1130, 560, 36, 10, 7, 0.40f, 8);
}
static void nbSpreadMethod() {
    nbHeaders();
    nb::penText("KEY IDEA", 100, nbBase(1), 19, 0.94f, 201, 1);
    std::string tip = cur.tip.empty() ? cur.hint : cur.tip; int br[40]; SetNoteFont(1); int tl = nb::wrapLines(tip.c_str(), 452, 21, br, 40); SetNoteFont(0);
    float top = nbBase(3) - 30, bot = nbBase(3) + (tl - 1) * nb::PITCH + 14; nb::rect({98, top, 500, bot - top}, 2.0f, 0.86f, 202, 6);
    nb::penPara(tip.c_str(), 118, nbBase(3), 452, 21, nb::PITCH, 0.93f, 203, 1);
    nb::penText("SCHEMATIC // BINARY TREE", 100, nbBase(9), 17, 0.60f, 204);
    const Vector2 np[7] = {{348, 360}, {223, 430}, {160, 500}, {285, 500}, {473, 430}, {411, 500}, {536, 500}};      // preorder numbering 1..7
    const int pa[7] = {-1, 0, 1, 1, 0, 4, 4};
    for (int i = 1; i < 7; ++i) { Vector2 a = np[pa[i]], b = np[i]; float dx = b.x - a.x, dy = b.y - a.y, l = std::hypot(dx, dy); dx /= l; dy /= l; nb::line({a.x + dx * 19, a.y + dy * 19}, {b.x - dx * 19, b.y - dy * 19}, 1.7f, 0.85f, 210 + i); }
    for (int i = 0; i < 7; ++i) { nb::circle(np[i], 17, 1.8f, 0.9f, 220 + i); char nbuf[4]; std::snprintf(nbuf, sizeof nbuf, "%d", i + 1); nb::penTextC(nbuf, np[i].x, np[i].y + 7, 19, 0.95f, 230 + i, 1); }
    nb::penTextC("preorder: node, left, right  ->  1 2 3 4 5 6 7", 348, nbBase(19) - 6, 15, 0.5f, 240);
    nb::smudge(530, 540, 40, 190, 8, 0.4f, 12);
    // ---- right page: how to play
    nb::penText(cur.type == "traversal" ? "TRAVERSAL_PROTOCOL // ORDERED_WALK" : "OPERATION_PROTOCOL // BST_AVL_HEAP", 684, nbBase(1), 15, 0.50f, 250);
    nb::penText("How to play", 684, nbBase(3), 44, 0.97f, 251, 3); nb::underline(684, 684 + nb::penW("How to play", 44), nbBase(3) + 9, 1.7f, 0.8f, 252);
    StrArray st = splitSteps(cur.steps); int k = 5;
    for (size_t i = 0; i < st.size() && k < 20; ++i) {
        float by = nbBase(k); nb::circle({704, by - 6}, 11.5f, 1.7f, 0.9f, 260 + (int)i); char nbuf[4]; std::snprintf(nbuf, sizeof nbuf, "%d", (int)i + 1); nb::penTextC(nbuf, 704, by, 17, 0.95f, 270 + (int)i, 1);
        int ln = 0; nb::penPara(st[i].c_str(), 728, by, 458, 19, nb::PITCH, 0.88f, 280 + (int)i * 3, 0, true, &ln); k += ln;
    }
}
static void nbSpreadScore() {
    nbHeaders();
    nb::penText("SCORING // CRITERIA", 100, nbBase(1), 19, 0.94f, 301, 1);
    char b[96]; std::snprintf(b, sizeof b, "%d  (par = %d steps)", L.capacity, L.optimal);
    const char* K[7] = {"ALARM CAPACITY", "3 STARS", "2 STARS", "1 STAR", "WRONG CLICK", "WRONG ROTATION", "HINT  (H)"};
    std::string V[7] = {b, "steps <= par and no penalties", "steps <= 1.25 x par, at most 1 penalty", "level finished", "+1 alarm", "+2 alarm and -50 points", "caps the level at 2 stars"};
    nb::rect({98, nbBase(2) - 6, 500, nb::PITCH * 15.0f}, 2.0f, 0.86f, 302, 6);
    nb::line({256, nbBase(2) - 6}, {256, nbBase(2) - 6 + nb::PITCH * 15.0f}, 1.6f, 0.8f, 303);
    for (int i = 0; i < 7; ++i) {
        float by = nbBase(3 + i * 2); if (i) nb::line({100, by - 24}, {596, by - 24}, 1.4f, 0.7f, 310 + i);
        nb::penText(K[i], 110, by, 16, 0.94f, 320 + i, 1); nb::penPara(V[i].c_str(), 266, by, 322, 17, nb::PITCH, 0.88f, 330 + i);
    }
    nb::penText("PERFORMANCE_METRICS", 684, nbBase(1), 15, 0.50f, 340);
    nb::penText("Scoring", 684, nbBase(3), 44, 0.97f, 341, 3); nb::underline(684, 684 + nb::penW("Scoring", 44), nbBase(3) + 9, 1.7f, 0.8f, 342);
    nb::penPara("SCORE = 1000 - 10 x ALARM - PENALTIES + BONUS", 684, nbBase(5), 480, 21, nb::PITCH, 0.96f, 343, 1);
    const float cx0 = 706, cx1 = 1176, cy1 = 560, cyh = 290;                                       // chart: sketched axes and 22 hatched bars that shrink as the alarm rises
    nb::line({cx0 - 8, cy1}, {cx1 + 6, cy1}, 1.8f, 0.9f, 350); nb::arrowHead({cx1 + 8, cy1}, 1, 0, 9, 1.6f, 0.9f, 351);
    nb::line({cx0 - 8, cy1}, {cx0 - 8, cy1 - cyh - 10}, 1.8f, 0.9f, 352); nb::arrowHead({cx0 - 8, cy1 - cyh - 12}, 0, -1, 9, 1.6f, 0.9f, 353);
    const int NB2 = 22; float bw = (cx1 - cx0) / NB2;
    for (int i = 0; i < NB2; ++i) { float al = (float)i / (NB2 - 1), h = (1.0f - al * 0.85f) * (cyh - 20) * (0.94f + 0.06f * nb::h01(i, 3, 3)); Rectangle r = {cx0 + i * bw + 2, cy1 - h, bw - 4, h};
        nb::rect(r, 1.3f, 0.85f, 360 + i, 2.0f); nb::hatchRect({r.x + 2, r.y + 2, r.width - 4, r.height - 3}, 60, 3.3f - 1.0f * (1.0f - al), 1.0f, 0.42f, 400 + i, nb::GRAPH, 0.85f); }
    nb::penText("ALARM 0", cx0 - 8, cy1 + 24, 15, 0.7f, 380); std::snprintf(b, sizeof b, "ALARM %d", L.capacity); nb::penText(b, cx1 - nb::penW(b, 15), cy1 + 24, 15, 0.7f, 381);
    nb::penText("SCORE", cx0 + 4, cy1 - cyh - 2, 15, 0.7f, 382); nb::penTextC("score falls as the alarm rises", (cx0 + cx1) / 2, 604, 15, 0.45f, 383);
    nb::smudge(1100, 330, 50, 12, 8, 0.4f, 9);
}
static void nbDrawSpread(int sp) { SetNoteFont(0); if (sp == 0) nbSpreadMethod(); else if (sp == 1) nbSpreadMission(); else nbSpreadScore(); }

// ------------------------------------------------------------------ live drawing (every frame)
static void nbPencilTip(Vector2 p) {                                    // a small sketched pencil whose tip is at p: it "writes" the route
    const float dx = 0.55f, dy = -0.835f, nx = 0.835f, ny = 0.55f, hw = 5.0f; Vector2 T = p, C = {p.x + dx * 15, p.y + dy * 15}, E = {p.x + dx * 64, p.y + dy * 64}, F = {p.x + dx * 74, p.y + dy * 74}, M = {p.x + dx * 69, p.y + dy * 69};
    DrawTriangle({T.x + 7, T.y + 9}, {C.x + nx * hw + 7, C.y + ny * hw + 9}, {C.x - nx * hw + 7, C.y - ny * hw + 9}, Color{0, 0, 0, 36});
    DrawTriangle(T, {C.x + nx * hw, C.y + ny * hw}, {C.x - nx * hw, C.y - ny * hw}, Color{226, 188, 128, 255}); DrawTriangle(T, {T.x + dx * 4.5f + nx * 1.7f, T.y + dy * 4.5f + ny * 1.7f}, {T.x + dx * 4.5f - nx * 1.7f, T.y + dy * 4.5f - ny * 1.7f}, nb::GRAPH);
    Vector2 a = {C.x + nx * hw, C.y + ny * hw}, b = {C.x - nx * hw, C.y - ny * hw}, c2 = {E.x - nx * hw, E.y - ny * hw}, d = {E.x + nx * hw, E.y + ny * hw};
    DrawTriangle(a, b, c2, Color{238, 198, 56, 255}); DrawTriangle(a, c2, d, Color{238, 198, 56, 255}); DrawLineEx({C.x + nx * 1.5f, C.y + ny * 1.5f}, {E.x + nx * 1.5f, E.y + ny * 1.5f}, 1.2f, Color{200, 150, 30, 255});
    DrawLineEx({C.x - nx * hw, C.y - ny * hw}, {E.x - nx * hw, E.y - ny * hw}, 1.0f, Color{120, 90, 20, 200}); DrawLineEx({C.x + nx * hw, C.y + ny * hw}, {E.x + nx * hw, E.y + ny * hw}, 1.0f, Color{120, 90, 20, 200});
    DrawLineEx(E, {E.x + dx * 6, E.y + dy * 6}, hw * 2, Color{176, 178, 186, 255}); DrawLineEx({E.x + dx * 6, E.y + dy * 6}, F, hw * 2, Color{214, 124, 124, 255}); (void)M;
}
static void nbRoute(float prog) {                                       // the guard's patrol: six hops drawn one after the other, arrowheads at the ends, step numbers at the rooms
    NbHop h[6]; nbHops(h); Rectangle R[7]; nbRooms(R); Vector2 head = {-1, -1};
    for (int i = 0; i < 6; ++i) {
        float p = nb::cl(prog * 6.0f - i, 0, 1); if (p <= 0) break;
        nb::curve(h[i].a, h[i].c, h[i].b, 2.8f, 0.92f, 300 + i, p); nb::curve({h[i].a.x + 1.5f, h[i].a.y + 1.0f}, {h[i].c.x + 2, h[i].c.y - 1}, {h[i].b.x + 1.0f, h[i].b.y + 1.5f}, 1.4f, 0.5f, 330 + i, p);
        if (p >= 0.999f) nb::arrowHead(h[i].b, h[i].b.x - h[i].c.x, h[i].b.y - h[i].c.y, 12, 2.4f, 0.92f, 340 + i); else head = nbBez(h[i], p);
        if (p >= 0.999f && i == 5) head = {-1, -1};
    }
    for (int r = 0; r < 7; ++r) {                                                                  // step numbers appear on the room corner when the pencil arrives
        int n = NB_PRE[r]; bool on = n == 1 ? prog > 0.0f : nb::cl(prog * 6.0f - (n - 2), 0, 1) >= 0.97f; if (!on) continue;
        Vector2 c = {R[r].x + 2, R[r].y + 2}; DrawCircleV(c, 11, Color{238, 226, 182, 235}); nb::circle(c, 11, 1.6f, 0.92f, 360 + r); char nbuf[4]; std::snprintf(nbuf, sizeof nbuf, "%d", n); nb::penTextC(nbuf, c.x, c.y + 6, 16, 0.97f, 370 + r, 1);
    }
    if (head.x >= 0 && prog < 1.0f) nbPencilTip(head);
}
static void nbHoverRoom(int i) {                                        // pencil goes over the hovered room again and shades it lightly
    Rectangle R[7]; nbRooms(R); nb::rect(R[i], 2.9f, 0.93f, 500 + i, 3);
    nb::hatchRect({R[i].x + 5, R[i].y + 5, R[i].width - 10, R[i].height - 10}, -40, 6.2f, 1.0f, 0.20f, 520 + i, nb::GRAPH, 0.85f);
}
static void nbHiliteNote(int n) {                                       // yellow highlighter over the note + a pencil underline
    Rectangle q = nbNoteR[n]; Color hl = Color{255, 228, 64, 120};
    DrawTriangle({q.x - 3, q.y + 3}, {q.x + q.width + 5, q.y}, {q.x + q.width + 8, q.y + q.height}, hl); DrawTriangle({q.x - 3, q.y + 3}, {q.x + q.width + 8, q.y + q.height}, {q.x - 6, q.y + q.height + 2}, hl);
    DrawRectangleRec({q.x - 4, q.y + 5, q.width + 10, 3}, Color{255, 235, 110, 60}); nb::underline(q.x, q.x + q.width - 6, q.y + q.height - 3, 1.5f, 0.85f, 600 + n, false);
}

// ------------------------------------------------------------------ bottom bar: the "projected" overlay (crisper, less sketchy)
static void nbBarWells() {                                              // recessed paper wells with a faint pencil hatch inside (drawn once into a layer)
    const Rectangle W[3] = {{385, 654, 300, 48}, {705, 654, 190, 48}, {20, 656, 100, 44}};
    for (int i = 0; i < 3; ++i) { Rectangle r = W[i];
        rrect({r.x - 1.5f, r.y - 1.5f, r.width + 3, r.height + 3}, 11, Color{0, 0, 0, 150}); rrect({r.x, r.y + 1.5f, r.width, r.height}, 10, Color{255, 244, 214, 70}); rrect(r, 10, Color{222, 208, 162, 242});
        gradV({r.x + 9, r.y + 1, r.width - 18, 13}, Color{70, 52, 28, 120}, Color{70, 52, 28, 0}, 1); DrawRectangleRec({r.x + 1, r.y + 12, 3, r.height - 24}, Color{70, 52, 28, 40});
        nb::hatchRect({r.x + 5, r.y + 5, r.width - 10, r.height - 10}, -38, 4.6f, 0.95f, 0.17f, 700 + i, nb::GRAPH, 0.95f); nb::hatchRect({r.x + 5, r.y + 5, r.width - 10, r.height - 10}, 28, 9.0f, 0.8f, 0.07f, 710 + i, nb::GRAPH, 0.7f); }
}
static bool nbButton(Rectangle r, const char* label, int size, bool enabled, bool* hotOut) {
    Vector2 m = GetMousePosition(); bool hot = enabled && CheckCollisionPointRec(m, r), down = hot && IsMouseButtonDown(MOUSE_BUTTON_LEFT); if (hotOut && hot) *hotOut = true;
    float o = down ? 1.0f : 0.0f; if (hot) { rrect(r, 10, Color{70, 52, 28, (unsigned char)(down ? 70 : 38)}); rrectLines({r.x, r.y, r.width, r.height}, 10, 1.5f, Color{50, 40, 30, 170}); }
    if (!enabled) rrect(r, 10, Color{40, 34, 24, 120});
    SetNoteFont(1); int w = MeasureText(label, size); Color tc = enabled ? Color{44, 40, 36, 245} : Color{90, 84, 70, 200};
    DrawText(label, (int)(r.x + r.width / 2 - w / 2 + 0.6f), (int)(r.y + r.height / 2 - size * 0.5f + o + 0.5f), size, Fade(tc, 0.5f)); DrawText(label, (int)(r.x + r.width / 2 - w / 2), (int)(r.y + r.height / 2 - size * 0.5f + o), size, tc); SetNoteFont(0);
    if (hot && IsMouseButtonPressed(MOUSE_BUTTON_LEFT) && !gUiConsumed) { gUiConsumed = true; return true; } return false;
}

// ------------------------------------------------------------------ init + per-frame helpers
static void nbInit() {
    if (nbScene == -2) nbScene = GenTexture(WIN_W, WIN_H, nb::scenePx);
    for (int i = 0; i < 3; ++i) if (nbLay[i] == -2) nbLay[i] = MakeLayer();
    if (nbBarLay == -2) nbBarLay = MakeLayer();
}
static void nbEnsure(int sp) {                                          // (re)draw one spread into its layer if it is stale
    if (sp < 0 || sp > 2 || !nbDirty[sp] || nbLay[sp] < 0) return;
    BeginLayer(nbLay[sp]); nbDrawSpread(sp); EndLayer(); nbDirty[sp] = false;
}
static void nbDrawBase() {
    if (nbScene >= 0) { DrawGenTexture(nbScene, 0, 0, WHITE); return; }
    DrawRectangle(0, 0, WIN_W, WIN_H, Color{100, 66, 38, 255}); DrawRectangle(40, 16, 1200, 626, Color{24, 24, 27, 255}); DrawRectangle(58, 30, 578, 598, Color{236, 224, 180, 255}); DrawRectangle(644, 30, 578, 598, Color{236, 224, 180, 255});
    for (int k = 0; k < 20; ++k) { float y = nb::RULE0 + nb::PITCH * k; DrawRectangleRec({62, y, 572, 1.5f}, Color{92, 128, 198, 170}); DrawRectangleRec({648, y, 570, 1.5f}, Color{92, 128, 198, 170}); }
}
static void nbSpreadDraw(int sp, float dx, float alpha) {
    if (nbLay[sp] >= 0) DrawLayer(nbLay[sp], dx, 0, alpha); else if (alpha > 0.5f) nbDrawSpread(sp);
}

static void briefScreen() {
    float dt = gDt; Vector2 m = GetMousePosition(); bool fresh = gT - nbLast > 0.25f; nbLast = gT;
    if (fresh) { nbSlide = 1; nbPrev = -1; nbSlideT = 1; nbBoot = 0; nbExit = -1; nbRouteT = 0; gUiConsumed = true; }       // fresh open (the click that opened us must not press a button)
    if (nbLevelDrawn != curIdx) { nbLevelDrawn = curIdx; for (int i = 0; i < 3; ++i) nbDirty[i] = true; nbRouteT = 0; nbNoteOk = false; }
    nbBoot += dt; if (nbSlideT < 1) nbSlideT = nb::cl(nbSlideT + dt / 0.45f, 0, 1);
    nbInit(); if (nbBarDirty && nbBarLay >= 0) { BeginLayer(nbBarLay); nbBarWells(); EndLayer(); nbBarDirty = false; }
    nbEnsure(nbSlide);                                                                              // the visible spread first (before anything else is drawn)
    if (nbBoot > 0.8f) for (int i = 0; i < 3; ++i) if (nbDirty[i]) { nbEnsure(i); break; }          // the others one per frame while the player reads
    bool exiting = nbExit >= 0; if (exiting) nbExit += dt;
    // ---- entry / exit: zoom + fade
    float ent = nbEase(nbBoot / 0.9f), ex = exiting ? nb::cl(nbExit / 1.0f, 0, 1) : 0.0f;
    float zoom = (1.0f + 0.045f * (1.0f - ent)) * (1.0f + 0.14f * nbEase(ex)), dark = (1.0f - ent) + nbEase(nb::cl((ex - 0.2f) / 0.8f, 0, 1));
    bool live = !exiting && nbBoot > 0.9f;
    // ---- routes, hovers
    if (nbSlide == 1 && nbSlideT >= 1 && nbBoot > 0.9f) nbRouteT += dt; float routeProg = nb::cl((nbRouteT - 0.6f) / 4.8f, 0, 1);
    int hoverRoom = -1, hoverNote = -1; Rectangle R[7]; nbRooms(R);
    if (live && nbSlide == 1 && nbSlideT >= 1) {
        for (int i = 0; i < 7; ++i) if (CheckCollisionPointRec(m, R[i])) hoverRoom = i;
        if (nbNoteOk) for (int n = 0; n < 7; ++n) if (CheckCollisionPointRec(m, nbNoteR[n])) { hoverNote = n; hoverRoom = NB_NOTE_ROOM[n]; }
        if (hoverRoom >= 0 && hoverNote < 0) for (int n = 0; n < 7; ++n) if (NB_NOTE_ROOM[n] == hoverRoom) hoverNote = n;
    }
    // ---- the notebook (everything inside the camera zooms together)
    BeginMode2D(Camera2D{{640, 330}, {640, 330}, 0, zoom});
    nbDrawBase();
    if (nbSlideT < 1 && nbPrev >= 0) { float e = nbEase(nbSlideT); nbSpreadDraw(nbPrev, -nbDir * e * 36, 1 - e); nbSpreadDraw(nbSlide, nbDir * (1 - e) * 36, e); }
    else nbSpreadDraw(nbSlide, 0, 1);
    if (nbSlide == 1 && nbSlideT >= 1) {
        if (hoverRoom >= 0) nbHoverRoom(hoverRoom);
        if (hoverNote >= 0 && nbNoteOk) nbHiliteNote(hoverNote);
        nbRoute(routeProg);
    }
    // ---- pager: three sketched dots (the open spread is shaded) with < and > on either side
    int go = nbSlide; const float py = 616, pcx = 640; bool hot = false;
    for (int i = 0; i < 3; ++i) { float x = pcx + (i - 1) * 34; Rectangle hr = {x - 15, py - 15, 30, 30}; bool ph = live && CheckCollisionPointRec(m, hr);
        nb::circle({x, py}, 7.5f, ph ? 2.1f : 1.6f, ph ? 0.95f : 0.8f, 800 + i);
        if (i == nbSlide) { Vector2 v[14]; nb::discPoly(v, 14, {x, py}, 6.6f); nb::hatchPoly(v, 14, -50, 1.7f, 1.3f, 0.9f, 810 + i, nb::GRAPH, 1.0f, true); }
        if (ph) hot = true; if (ph && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) go = i; }
    for (int s = -1; s <= 1; s += 2) { float x = pcx + s * 86; Rectangle hr = {x - 17, py - 17, 34, 34}; bool ph = live && CheckCollisionPointRec(m, hr); float d = -s * 5.0f;
        float w = ph ? 2.3f : 1.7f, a = ph ? 0.95f : 0.7f; nb::line({x + d, py - 11}, {x - d, py}, w, a, 820 + s); nb::line({x - d, py}, {x + d, py + 11}, w, a, 823 + s);
        if (ph) hot = true; if (ph && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) go = nbSlide + s; }
    if (live) { if (IsKeyPressed(KEY_LEFT)) go = nbSlide - 1; if (IsKeyPressed(KEY_RIGHT)) go = nbSlide + 1; }
    if (go != nbSlide && go >= 0 && go <= 2 && live) { nbPrev = nbSlide; nbDir = go > nbSlide ? 1 : -1; nbSlide = go; nbSlideT = 0; nbEnsure(go); gUiConsumed = true; }
    EndMode2D();
    // ---- bottom bar (not zoomed): a dark translucent strip like something projected onto the desk
    gradV({0, 636, (float)WIN_W, 124}, Color{12, 9, 6, 0}, Color{12, 9, 6, 226}, 4); DrawRectangleRec({0, 642, (float)WIN_W, 1}, Color{255, 238, 200, 46});
    for (int y = 646; y < WIN_H; y += 3) DrawRectangleRec({0, (float)y, (float)WIN_W, 1}, Color{255, 240, 210, 7});
    if (nbBarLay >= 0) DrawLayer(nbBarLay, 0, 0, 1.0f);
    bool startHit = false, skipHit = false, backHit = false;
    if (live) { startHit = nbButton({385, 654, 300, 48}, "START LEVEL  (Enter)", 22, true, &hot); skipHit = nbButton({705, 654, 190, 48}, "SKIP INTRO >>", 22, true, &hot); backHit = nbButton({20, 656, 100, 44}, "< Back", 20, true, &hot); }
    else { nbButton({385, 654, 300, 48}, "START LEVEL  (Enter)", 22, false, 0); nbButton({705, 654, 190, 48}, "SKIP INTRO >>", 22, false, 0); nbButton({20, 656, 100, 44}, "< Back", 20, false, 0); }
    SetNoteFont(1); const char* tip = "Tip: you can reopen this guide during the level with the Guide button."; DrawText(tip, (int)(640 - MeasureText(tip, 15) / 2), 716, 15, Color{240, 226, 190, 120}); SetNoteFont(0);
    SetNoteFont(2); char tel[120]; int enc = 990 + (int)(hash01((int)(gT * 3)) * 9); std::snprintf(tel, sizeof tel, "TELEMETRY_LINK: ACTIVE // ENCRYPTION_STRENGTH: %d.%d%% // NODE_ID: 0x7F4", enc / 10, enc % 10);
    DrawText(tel, WIN_W - 14 - MeasureText(tel, 10), 744, 10, Color{200, 190, 160, 70}); SetNoteFont(0);
    // ---- actions
    if (live) {
        if (startHit || skipHit || IsKeyPressed(KEY_ENTER)) nbExit = 0;
        else if (backHit || IsKeyPressed(KEY_ESCAPE)) goMap();
    }
    (void)hot;
    if (dark > 0.002f) DrawRectangleRec({0, 0, (float)WIN_W, (float)WIN_H}, Color{8, 6, 4, (unsigned char)(255 * nb::cl(dark, 0, 1))});
    if (exiting && nbExit >= 1.0f) { screen = S_LEVEL; nbExit = -1; gArr = 0; }
}
