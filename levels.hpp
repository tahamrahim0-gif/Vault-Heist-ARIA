// levels.hpp - Vault Heist game rules: level data loading, the 20 campaign levels, alarm/score/stars, undo.
// Uses only vault.hpp (model) and gfx.hpp (drawing). Level files are tiny JSON objects (see levels/GUIDE.md).
#pragma once
#include "gfx.hpp"
#include "aria.hpp"
#include <cstdlib>

// ================================================================== level definitions (loaded from levels/*.json)
struct LevelDef {
    int act = 1, num = 1, seed = 1, n = 9, rounds = 1, k = 0;
    std::string file, title, type, brief, hint, outro, goal, steps, tip;   // goal = one-line mission, steps = "a|b|c" how-to-play list, tip = key idea
    IntArray values;
};
DS_DEFINE_ARRAY(LevelDefArray, LevelDef)
static bool jsonPos(const std::string& s, const char* key, size_t& p) {
    std::string k = std::string("\"") + key + "\""; size_t f = s.find(k);
    if (f == std::string::npos) return false;
    f = s.find(':', f + k.size()); if (f == std::string::npos) return false;
    p = f + 1; while (p < s.size() && (s[p] == ' ' || s[p] == '\n' || s[p] == '\t' || s[p] == '\r')) ++p;
    return p < s.size();
}
static std::string jsonStr(const std::string& s, const char* key, const char* def = "") {
    size_t p; if (!jsonPos(s, key, p) || s[p] != '"') return def;
    std::string o; ++p; while (p < s.size() && s[p] != '"') { if (s[p] == '\\' && p + 1 < s.size()) { ++p; o += (s[p] == 'n') ? '\n' : s[p]; } else o += s[p]; ++p; }
    return o;
}
static int jsonInt(const std::string& s, const char* key, int def) {
    size_t p; if (!jsonPos(s, key, p)) return def;
    size_t e = p; while (e < s.size() && (s[e] == '-' || (s[e] >= '0' && s[e] <= '9'))) ++e;
    long long v; return parseInt(s.substr(p, e - p), v) ? (int)v : def;
}
static IntArray jsonArr(const std::string& s, const char* key) {
    IntArray o; size_t p; if (!jsonPos(s, key, p) || s[p] != '[') return o;
    ++p; while (p < s.size() && s[p] != ']') {
        while (p < s.size() && s[p] != ']' && s[p] != '-' && (s[p] < '0' || s[p] > '9')) ++p;
        size_t e = p; while (e < s.size() && (s[e] == '-' || (s[e] >= '0' && s[e] <= '9'))) ++e;
        long long v; if (e > p && parseInt(s.substr(p, e - p), v)) o.push_back((int)v);
        p = e > p ? e : p + 1;
    }
    return o;
}
static std::string readFileStr(const char* path) {
    std::string r; if (!FileExists(path)) return r;
    char* t = LoadFileText(path); if (t) { r = t; UnloadFileText(t); } return r;
}
LevelDefArray LEVELS;
inline void loadLevels() {                      // levels/index.txt lists one file name per line; adding a level = adding a line + a file
    LEVELS.clear(); std::string idx = readFileStr("levels/index.txt"); size_t pos = 0; std::string t;
    while (nextTok(idx, pos, t)) {
        std::string s = readFileStr((std::string("levels/") + t).c_str()); if (s.empty()) continue;
        LevelDef d; d.file = t; d.act = jsonInt(s, "act", 1); d.num = jsonInt(s, "level", 1); d.seed = jsonInt(s, "seed", 1);
        d.n = jsonInt(s, "n", 9); d.rounds = jsonInt(s, "rounds", 1); d.k = jsonInt(s, "k", 0);
        d.title = jsonStr(s, "title"); d.type = jsonStr(s, "type"); d.brief = jsonStr(s, "brief"); d.hint = jsonStr(s, "hint"); d.outro = jsonStr(s, "outro"); d.goal = jsonStr(s, "goal"); d.steps = jsonStr(s, "steps"); d.tip = jsonStr(s, "tip");
        d.values = jsonArr(s, "values"); LEVELS.push_back(d);
    }
}
static const char* const TRAV_UP[4] = {"PREORDER", "INORDER", "POSTORDER", "LEVEL-ORDER"};                 // traversal names for the HUD / mission center
static const char* const TRAV_NM[4] = {"Preorder", "Inorder", "Postorder", "Level-order"};
static const char* const TRAV_RULE[4] = {"root, left, right", "left, root, right", "left, right, root", "row by row, top down"};
const int LT_TRAV = 1, LT_RECON = 2, LT_HEIGHT = 3, LT_LCA = 4, LT_MIRROR = 5, LT_SEARCH = 6, LT_INSERT = 7, LT_DELETE = 8,
          LT_RANGE = 9, LT_BOSS = 10, LT_BADGES = 11, LT_SINGLE = 12, LT_DOUBLE = 13, LT_PREDICT = 14, LT_KTH = 15,
          LT_HBUILD = 16, LT_HREPAIR = 17, LT_HEXTRACT = 18, LT_HRACE = 19, LT_HFINAL = 20;
inline int typeCode(const std::string& s) {
    const char* N[] = {"", "traversal", "reconstruct", "height", "lca", "mirror", "bst_search", "bst_insert", "bst_delete", "bst_range", "bst_boss",
                       "avl_badges", "avl_single", "avl_double", "avl_predict", "avl_kth", "heap_build", "heap_repair", "heap_extract", "heap_race", "heap_final"};
    for (int i = 1; i <= 20; ++i) if (s == N[i]) return i;
    return 0;
}

// ================================================================== live level state
struct LS {                                       // everything that changes during a level (copied for undo)
    int alarm = 0, capacity = 0, optimal = 0, penalties = 0, penaltyPts = 0, bonus = 0, hints = 0;
    int round = 0, rounds = 1, pos = 0, phase = 0, a = 0, b = 0, sel = -1, target = 0, lo = 0, hi = 0, need = 0, got = 0;
    bool won = false, failed = false;
    float shrinkT = 0;
    IntArray seq, plan, keys;
};
LS L;
LevelDef cur; int curIdx = -1; int curType = 0;
AVLTree T, Hid, D;                                // working tree, hidden/target tree, dry-run tree (planning only)
MaxHeap H;
NodeArray cmap;                              // reconstruct: placed node id -> hidden counterpart
std::string msg; float msgT = 0; Color msgC = C_TXT; bool msgByAria = false;      // msgByAria: ARIA is speaking this message, so the message bar stays quiet
inline void setMsg(const std::string& s, Color c = C_TXT) { msg = s; msgC = c; msgT = 3.5f; msgByAria = aria::onMsg(s, c); }
bool isHeapLevel() { return curType >= LT_HBUILD; }
bool needsAnimWait = false;
float autoT = 0;
int starsSaved[128];

inline void resetTree(AVLTree& t) { t.clear(); t.nextId = 1; t.rotations = 0; t.log.clear(); t.autoBalance = false; }
inline void checkFail() { if (!L.won && L.alarm >= L.capacity) { if (!L.failed) logPush("Alarm full - the guards arrived. Level failed.", 'b'); L.failed = true; } }
inline void stepAlarm(int n = 1) { L.alarm += n; checkFail(); }
inline void penalize(int alarmAdd, int pts, const std::string& why) {
    L.alarm += alarmAdd; L.penalties++; L.penaltyPts += pts; setMsg(why, C_RED);
    logPush("Penalty: " + why + " (+" + std::to_string(alarmAdd) + " alarm" + (pts > 0 ? ", -" + std::to_string(pts) + " pts" : std::string()) + ").", 'b'); checkFail();
}
inline int scoreNow() { int s = 1000 - 10 * L.alarm - L.penaltyPts + L.bonus; return s < 0 ? 0 : s; }
inline void winLevel() { if (!L.won) logPush("Vault cracked! Level complete. Score " + std::to_string(scoreNow()) + ".", 'g'); L.won = true; L.failed = false; }
inline int starsNow() {
    if (L.failed || !L.won) return 0; int s = 1;
    if (L.alarm * 4 <= L.optimal * 5 && L.penalties <= 1) s = 2;
    if (L.alarm <= L.optimal && L.penalties == 0) s = 3;
    if (L.hints > 0 && s > 2) s = 2;
    return s;
}
inline int starsLive() {                          // stars you would earn if you finished right now (shown live in the HUD)
    if (L.failed) return 0; int s = 1;
    if (L.alarm * 4 <= L.optimal * 5 && L.penalties <= 1) s = 2;
    if (L.alarm <= L.optimal && L.penalties == 0) s = 3;
    if (L.hints > 0 && s > 2) s = 2;
    return s;
}
inline void finishSetup() { L.capacity = (3 * L.optimal + 1) / 2 + 2; }

// ---------------- snapshots that keep node ids stable (undo)
static void snapRec(const TreeNode* n, std::string& s) {
    if (!s.empty()) s += ' ';
    if (!n) { s += '#'; return; }
    s += std::to_string(n->id) + ":" + std::to_string(n->value); snapRec(n->left, s); snapRec(n->right, s);
}
static TreeNode* snapLoadRec(const std::string& s, size_t& p, TreeNode* par) {
    std::string t; if (!nextTok(s, p, t) || t == "#") return nullptr;
    size_t c = t.find(':'); AVLNode* n = new AVLNode(std::atoi(t.substr(0, c).c_str()), std::atoi(t.substr(c + 1).c_str()));
    n->parent = par; n->left = snapLoadRec(s, p, n); n->right = snapLoadRec(s, p, n); return n;
}
struct Snap { LS ls; std::string tree, heap; int nextId; IntArray tokv, flags, heights; };
DS_DEFINE_ARRAY(SnapArray, Snap)
SnapArray undoStack;
inline void pushUndo() {
    Snap s; s.ls = L; snapRec(T.root, s.tree); s.nextId = T.nextId; s.heap = H.serialize(); s.tokv = tok; s.flags = nflag; s.heights = shownHeights;
    undoStack.push_back(s); if (undoStack.size() > 200) { SnapArray t; for (size_t i = 100; i < undoStack.size(); ++i) t.push_back(undoStack[i]); undoStack = t; }
}
inline void layoutAll();
static void rebuildCmapRec(TreeNode* t, TreeNode* h) {
    if (!t || !h) return;
    while ((int)cmap.size() <= t->id) cmap.push_back(nullptr);
    cmap[t->id] = h; rebuildCmapRec(t->left, h->left); rebuildCmapRec(t->right, h->right);
}
inline bool undoLast() {
    if (undoStack.empty()) return false;
    Snap s = undoStack.back(); undoStack.pop_back();
    L = s.ls; T.clear(); size_t p = 0; T.root = snapLoadRec(s.tree, p, nullptr); T.nextId = s.nextId; T.recompute();
    H.deserialize(s.heap); tok = s.tokv; nflag = s.flags; shownHeights = s.heights; hSel = hHintA = hHintB = -1;
    anim.clear(); animPlaying = false; hiddenIds.clear(); ghosts.clear(); resetVisualState(); needsAnimWait = false;
    cmap.clear(); if (curType == LT_RECON) rebuildCmapRec(T.root, Hid.root);
    rebuildIndex(T); layoutAll(); PM.snapAll(); HM.snapAll(); AM.snapAll();
    setMsg("Undo", C_DIM); logPush("Undo: last move reverted.", 'i'); return true;
}
inline void layoutAll() {
    if (isHeapLevel()) heapLayout(H); else layoutTree(T.root);
}

// ================================================================== generators
static IntArray distinctVals(int n, Rng& r, int hi = 60) {
    IntArray p; for (int i = 1; i <= hi; ++i) p.push_back(i); shuffleInts(p, r);
    IntArray o; for (int i = 0; i < n; ++i) o.push_back(p[i]); return o;
}
static void app(std::string& s, const std::string& t) { if (!s.empty()) s += ' '; s += t; }
static void genShape(int n, Rng& r, const IntArray& vals, size_t& vi, std::string& s) {
    if (n == 0) { app(s, "#"); return; }
    app(s, std::to_string(vals[vi++])); int l = r.range(0, n - 1);
    genShape(l, r, vals, vi, s); genShape(n - 1 - l, r, vals, vi, s);
}
static std::string randomTreeString(int n, Rng& r) { IntArray v = distinctVals(n, r); size_t vi = 0; std::string s; genShape(n, r, v, vi, s); return s; }
static void buildBSTFromRandom(AVLTree& t, int n, Rng& r) { resetTree(t); IntArray v = distinctVals(n, r, 99); for (int i = 0; i < n; ++i) t.insert(v[i]); t.log.clear(); }
static int depthOf(const TreeNode* n) { int d = 0; for (; n->parent; n = n->parent) ++d; return d; }
static void prepView(bool refit = true) { rebuildIndex(T); layoutTree(T.root); PM.snapAll(); if (refit) fitCamera(); }
static int rotationCase(AVLTree& base, int key, int* pivot = nullptr) {   // which rotation would an auto-AVL insert of `key` cause? (-1 none)
    static AVLTree C; resetTree(C); C.autoBalance = true; C.deserialize(base.serialize()); C.log.clear(); C.insert(key);
    for (size_t i = 0; i < C.log.events.size(); ++i) if (C.log.events[i].type == Ev::ROTATE) { if (pivot) *pivot = C.log.events[i].b; return C.log.events[i].a; }
    return -1;
}

// ================================================================== round / level setup
static std::string objective();
static void startRound();
static void initTokens() { tok.clear(); for (int i = 0; i < (int)H.a.size(); ++i) tok.push_back(i); HM.reset(); AM.reset(); heapLayout(H); HM.snapAll(); AM.snapAll(); fitCamera(); }
static void genHeapArray(IntArray& a, int n, Rng& r, bool asHeap) {
    a = distinctVals(n, r, 90);
    if (asHeap) { MaxHeap t(a); t.log.enabled = false; t.buildMaxHeap(); a = t.a; }
    else { for (int tries = 0; tries < 50; ++tries) { MaxHeap t(a); if (!t.isMaxHeap()) break; shuffleInts(a, r); } }
}
static void loadHeapRound(int round);             // heap repair needs per-round data

static void setupGenerators() {                   // everything that depends on the level type and happens once per level
    Rng rng((unsigned long long)cur.seed);
    resetTree(T); resetTree(Hid); showBF = showSize = showHeight = false;
    int n = cur.n; L.rounds = cur.rounds > 0 ? cur.rounds : 1;
    switch (curType) {
    case LT_TRAV: { L.rounds = 4; T.deserialize(randomTreeString(n, rng)); L.optimal = 4 * n; break; }
    case LT_RECON: { L.rounds = 2; L.optimal = 2 * n; break; }
    case LT_HEIGHT: { T.deserialize(randomTreeString(n, rng)); L.optimal = n + 1; shownHeights.clear(); for (int i = 0; i <= n + 2; ++i) shownHeights.push_back(-1); break; }
    case LT_LCA: {
        L.rounds = 3; T.deserialize(randomTreeString(n, rng)); L.optimal = 6; NodeArray all = T.levelOrder();
        for (int r = 0; r < 3; ++r) { int a, b; do { a = rng.range(0, (int)all.size() - 1); b = rng.range(0, (int)all.size() - 1); } while (a == b || (all[a] == T.root) || (all[b] == T.root));
            L.keys.push_back(all[a]->id); L.keys.push_back(all[b]->id); }
        break; }
    case LT_MIRROR: {
        std::string s = randomTreeString(n, rng); T.deserialize(s); Hid.deserialize(s); Hid.mirror();
        NodeArray all = T.levelOrder(); int c = 0; for (size_t i = 0; i < all.size(); ++i) if (all[i]->left || all[i]->right) ++c; L.optimal = c; break; }
    case LT_SEARCH: case LT_BOSS: {
        if (curType == LT_BOSS) { for (int i = 1; i <= n; ++i) T.insert(i); T.log.clear(); L.rounds = 1; L.keys.push_back(n); L.optimal = n; }
        else {
            L.rounds = 2; buildBSTFromRandom(T, n, rng); NodeArray in = T.inorder(); L.optimal = 0;
            for (int r = 0; r < 2; ++r) { TreeNode* best = in[rng.range(0, (int)in.size() - 1)]; for (int t = 0; t < 6; ++t) { TreeNode* c = in[rng.range(0, (int)in.size() - 1)]; if (depthOf(c) > depthOf(best)) best = c; }
                L.keys.push_back(best->value); L.optimal += depthOf(best) + 1; }
        } break; }
    case LT_INSERT: {
        L.rounds = 3; buildBSTFromRandom(T, n, rng); D.autoBalance = false; resetTree(D); D.deserialize(T.serialize()); L.optimal = 0;
        for (int r = 0; r < 3; ++r) {
            int k; bool dup = (r == 2);
            if (dup) { NodeArray in = D.inorder(); k = in[rng.range(0, (int)in.size() - 1)]->value; } else { do { k = rng.range(1, 99); } while (D.search(k)); }
            D.log.clear(); int steps = 0; TreeNode* c = D.root; while (c) { ++steps; if (k == c->value) break; c = k < c->value ? c->left : c->right; }
            L.optimal += steps + (dup ? 0 : 1); if (!dup) D.insert(k); L.keys.push_back(k);
        } break; }
    case LT_DELETE: { L.rounds = 3; buildBSTFromRandom(T, n < 9 ? 9 : n, rng); L.optimal = 3; break; }
    case LT_RANGE: {
        buildBSTFromRandom(T, n, rng); NodeArray in = T.inorder(); int i = rng.range(2, 4), j = i + rng.range(2, 4); if (j >= (int)in.size()) j = (int)in.size() - 1;
        L.lo = in[i]->value; L.hi = in[j]->value; L.need = 0; for (size_t q = 0; q < in.size(); ++q) if (in[q]->value >= L.lo && in[q]->value <= L.hi) ++L.need;
        T.log.clear(); T.rangeQuery(L.lo, L.hi); L.optimal = (int)T.log.count(Ev::VISIT); T.log.clear(); break; }
    case LT_BADGES: {
        for (int attempt = 0; attempt < 60; ++attempt) {
            resetTree(T); IntArray v = distinctVals(n, rng, 99);
            for (int i = 1; i < n; ++i) for (int j = i; j > 0 && v[j - 1] > v[j] && rng.range(0, 9) > 1; --j) swp(v[j - 1], v[j]);      // mostly sorted -> skew
            for (int i = 0; i < n; ++i) T.insert(v[i]);
            int c = 0; NodeArray all = T.levelOrder(); for (size_t q = 0; q < all.size(); ++q) { int bf = AVLTree::balanceFactor(all[q]); if (bf > 1 || bf < -1) ++c; }
            if (c >= 2 && c <= 6) { L.optimal = c; break; } }
        T.log.clear(); showBF = true; showHeight = true; break; }
    case LT_SINGLE: case LT_DOUBLE: { L.rounds = 4; L.optimal = (curType == LT_SINGLE) ? 4 : 12; showBF = true; showHeight = true; break; }
    case LT_PREDICT: {
        L.rounds = 6; resetTree(D); D.autoBalance = true; IntArray v = distinctVals(8, rng, 99); for (int i = 0; i < 8; ++i) D.insert(v[i]); D.log.clear();
        resetTree(T); T.autoBalance = true; T.deserialize(D.serialize()); T.autoBalance = true;
        int pat[6] = {1, -1, 0, 3, 2, -2};
        for (int r = 0; r < 6; ++r) {
            int chosen = -1, actual = -1;
            for (int t = 0; t < 400; ++t) { int k = rng.range(1, 99); if (D.search(k)) continue; int c = rotationCase(D, k); if (pat[r] == -2 || c == pat[r]) { chosen = k; actual = c; break; } }
            if (chosen < 0) { do { chosen = rng.range(1, 99); } while (D.search(chosen)); actual = rotationCase(D, chosen); }
            L.keys.push_back(chosen); L.keys.push_back(actual); D.log.clear(); D.insert(chosen);
        }
        L.optimal = 6; showBF = true; break; }
    case LT_KTH: {
        L.rounds = 2; resetTree(T); T.autoBalance = true; IntArray v = distinctVals(n, rng, 99); for (int i = 0; i < n; ++i) T.insert(v[i]); T.log.clear(); showSize = true;
        int k1 = cur.k > 0 ? cur.k : 3; int ks[2] = {k1, k1 + 2}; L.optimal = 0;
        for (int r = 0; r < 2; ++r) { int rank = n - ks[r] + 1; L.keys.push_back(rank); int need = rank; TreeNode* c = T.root; int steps = 1;
            while (c) { int l = AVLTree::sz(c->left); if (need == l + 1) break; if (need <= l) c = c->left; else { need -= l + 1; c = c->right; } ++steps; }
            L.optimal += steps + 1; }
        break; }
    case LT_HBUILD: { genHeapArray(H.a, n, rng, false); H.heapSize = n; MaxHeap c(H.a); c.log.enabled = false; c.buildMaxHeap(); L.optimal = (int)c.swaps; break; }
    case LT_HREPAIR: { L.rounds = 3; L.optimal = 0;
        for (int r = 0; r < 3; ++r) { IntArray a; genHeapArray(a, n, rng, true); int mode = r, idx = 0; MaxHeap c(a); c.log.enabled = false; int sw;
            if (mode == 0) { a[0] = 2; idx = 0; } else if (mode == 1) { int mx = 0; for (size_t q = 0; q < a.size(); ++q) if (a[q] > mx) mx = a[q]; a[n - 1] = mx + 5; idx = n - 1; } else { idx = rng.range(1, n / 2 - 1); a[idx] = 1; }
            MaxHeap d(a); d.log.enabled = false; if (mode == 1) d.siftUp(idx); else d.siftDown(idx, n); sw = (int)d.swaps; L.optimal += sw;
            L.keys.push_back(n); for (int q = 0; q < n; ++q) L.keys.push_back(a[q]); }
        break; }
    case LT_HEXTRACT: { L.target = 5; genHeapArray(H.a, n, rng, true); H.heapSize = n; MaxHeap c(H.a); c.log.enabled = false;
        for (int i = 0; i < 5; ++i) c.extractMax(true); L.optimal = (int)c.swaps + 5; break; }
    case LT_HRACE: { genHeapArray(H.a, n, rng, true); H.heapSize = n; MaxHeap c(H.a); c.log.enabled = false; c.heapSort(); L.optimal = (int)c.swaps + n; break; }
    case LT_HFINAL: { genHeapArray(H.a, n, rng, false); H.heapSize = n; MaxHeap c(H.a); c.log.enabled = false; c.heapSort(); L.optimal = (int)c.swaps + n; break; }
    }
    finishSetup();
}

static void loadHeapRound(int round) {
    int n = L.keys[0]; int stride = n + 1; H.a.clear();
    for (int q = 0; q < n; ++q) H.a.push_back(L.keys[round * stride + 1 + q]);
    H.heapSize = n; initTokens(); H.log.clear(); hSel = hHintA = hHintB = -1;
}

// start (or advance to) the current round: builds the visible puzzle state for `L.round`
static void startRound() {
    clearFlags(); inputBuf.clear(); L.pos = 0; L.phase = 0; L.sel = -1; L.a = 0; L.b = 0; needsAnimWait = false; anim.clear(); animPlaying = false;
    hiddenIds.clear(); ghosts.clear(); resetVisualState(); hSel = hHintA = hHintB = -1;
    Rng rr((unsigned long long)(cur.seed * 7919 + L.round * 104729 + 13));
    switch (curType) {
    case LT_TRAV: { NodeArray o = L.round == 0 ? T.preorderIter() : L.round == 1 ? T.inorderIter() : L.round == 2 ? T.postorderIter() : T.levelOrder();
        L.seq.clear(); for (size_t i = 0; i < o.size(); ++i) L.seq.push_back(o[i]->id); prepView();
        logPush(std::string("Event: ") + TRAV_NM[L.round & 3] + " round " + std::to_string(L.round + 1) + "/4 started. Total rooms " + std::to_string((int)L.seq.size()) + ". Input expected.", 'e'); break; }
    case LT_RECON: {
        resetTree(T); resetTree(Hid); cmap.clear(); Hid.deserialize(randomTreeString(cur.n, rr)); L.keys.clear();
        IntArray v = BinaryTree::values(Hid.levelOrder()); shuffleInts(v, rr); for (size_t i = 0; i < v.size(); ++i) L.keys.push_back(v[i]);
        PM.reset(); gMinX = 0; gMaxX = (cur.n - 1) * XSTEP; gMinY = 0; gMaxY = (Hid.height() - 1) * YSTEP; fitCamera(); rebuildIndex(T); break; }
    case LT_HEIGHT: { prepView(); break; }
    case LT_LCA: { int a = L.keys[L.round * 2], b = L.keys[L.round * 2 + 1]; flagOf(a) |= F_TARGET; flagOf(b) |= F_TARGET; prepView(); break; }
    case LT_MIRROR: { L.seq.clear(); NodeArray po = T.postorderIter(); for (size_t i = 0; i < po.size(); ++i) if (po[i]->left || po[i]->right) L.seq.push_back(po[i]->id); prepView(); break; }
    case LT_SEARCH: case LT_BOSS: { L.target = L.keys[L.round]; prepView(); TreeNode* r = T.root; L.a = r->id; flagOf(r->id) |= F_VISIT; stepAlarm(1); break; }
    case LT_INSERT: { L.target = L.keys[L.round]; prepView(); TreeNode* r = T.root; L.a = r->id; flagOf(r->id) |= F_VISIT; stepAlarm(1);
        if (r->value == L.target) { setMsg("Duplicate key: the vault rejects it (no new room).", C_YEL); L.phase = 2; } break; }
    case LT_DELETE: {
        prepView(); NodeArray all = T.levelOrder(); NodeArray cand[3];
        for (size_t i = 0; i < all.size(); ++i) { int c = (all[i]->left ? 1 : 0) + (all[i]->right ? 1 : 0); if (c == 0 && all[i] == T.root) continue; cand[c].push_back(all[i]); }
        int want = L.round; if (cand[want].empty()) { for (int w = 0; w < 3; ++w) if (!cand[w].empty()) { want = w; break; } }
        TreeNode* t = cand[want][rr.range(0, (int)cand[want].size() - 1)]; L.target = t->id; L.a = want; flagOf(t->id) |= F_TARGET; break; }
    case LT_RANGE: { prepView(); break; }
    case LT_BADGES: { prepView(); break; }
    case LT_SINGLE: case LT_DOUBLE: {
        int types[4]; if (curType == LT_SINGLE) { types[0] = LL; types[1] = RR; types[2] = LL; types[3] = RR; } else { types[0] = LR; types[1] = RL; types[2] = LR; types[3] = RL; }
        int want = types[L.round]; L.a = want; bool ok = false;
        for (int attempt = 0; attempt < 300 && !ok; ++attempt) {
            resetTree(D); D.autoBalance = true; IntArray v = distinctVals(rr.range(7, 11), rr, 99); for (size_t i = 0; i < v.size(); ++i) D.insert(v[i]); D.log.clear();
            for (int t = 0; t < 60 && !ok; ++t) { int k = rr.range(1, 99); if (D.search(k)) continue; int piv = 0; int c = rotationCase(D, k, &piv);
                if (c == want) {
                    std::string S = D.serialize(); resetTree(T); T.deserialize(S); T.autoBalance = false; T.log.clear(); T.insert(k); T.log.clear(); rebuildIndex(T);
                    TreeNode* z = nodeById(piv); L.plan.clear();
                    if (!z) continue;
                    if (want == LL) { L.plan.push_back(z->id); L.plan.push_back(0); }
                    else if (want == RR) { L.plan.push_back(z->id); L.plan.push_back(1); }
                    else if (want == LR) { L.plan.push_back(z->left->id); L.plan.push_back(1); L.plan.push_back(z->id); L.plan.push_back(0); }
                    else { L.plan.push_back(z->right->id); L.plan.push_back(0); L.plan.push_back(z->id); L.plan.push_back(1); }
                    flagOf(z->id) |= F_BAD; ok = true; } }
        }
        L.phase = (curType == LT_SINGLE) ? 1 : 0; prepView(); break; }
    case LT_PREDICT: { prepView(); break; }
    case LT_KTH: { prepView(); L.b = L.keys[L.round]; L.a = T.root->id; flagOf(T.root->id) |= F_VISIT; stepAlarm(1); break; }
    case LT_HREPAIR: { loadHeapRound(L.round); break; }
    default: if (isHeapLevel()) { initTokens(); H.log.clear(); } break;
    }
}

static int gStep = 0;                              // which how-to-play step the level panel shows
inline void startLevel(int idx) {
    gStep = 0; gWrongT.clear(); gOrder.clear(); gHintT = 0; curIdx = idx; cur = LEVELS[idx]; curType = typeCode(cur.type); L = LS(); undoStack.clear(); msg.clear(); logLines.clear();
    nflag.clear(); PM.reset(); HM.reset(); AM.reset(); shownHeights.clear(); L.rounds = 1;
    H = MaxHeap(); tok.clear(); autoT = 0; hSel = hHintA = hHintB = -1; inputBuf.clear();
    setupGenerators();
    if (curType == LT_HBUILD || curType == LT_HEXTRACT || curType == LT_HRACE || curType == LT_HFINAL) { H.log.enabled = true; }
    gLevelClock = 0; L.round = 0;
    logPush("Mission started: Act " + std::to_string(cur.act) + ", Level " + std::to_string(cur.num) + " - " + cur.title + ".", 'e');
    startRound();
    if (isHeapLevel() && curType != LT_HREPAIR) { initTokens(); }
    setMsg(cur.brief, C_TXT);
    aria::levelStart(curType, cur.goal, cur.steps, cur.tip);
}

static std::string objective() {
    char b[160];
    switch (curType) {
    case LT_TRAV: { int r = L.round > 3 ? 3 : L.round; std::snprintf(b, sizeof b, "Click the rooms in %s order\n(Round %d/4, %d/%d steps remaining).", TRAV_UP[r], r + 1, (int)L.seq.size() - L.pos, (int)L.seq.size()); break; }
    case LT_RECON: {
        std::string a, c; IntArray pre = BinaryTree::values(Hid.preorder()), in = BinaryTree::values(Hid.inorder()), po = BinaryTree::values(Hid.postorder());
        const IntArray& f = L.round == 0 ? pre : po; for (size_t i = 0; i < f.size(); ++i) a += std::to_string(f[i]) + " "; for (size_t i = 0; i < in.size(); ++i) c += std::to_string(in[i]) + " ";
        return std::string(L.round == 0 ? "Preorder: " : "Postorder: ") + a + "   Inorder: " + c + "  - drag tokens into slots"; }
    case LT_HEIGHT: if (L.phase == 0) std::snprintf(b, sizeof b, "Click a room, type its height (leaf = 1), Enter.  %d/%d", L.pos, cur.n); else std::snprintf(b, sizeof b, "Type the DIAMETER (edges on the longest path), Enter"); break;
    case LT_LCA: if (L.phase == 0) std::snprintf(b, sizeof b, "Click the meeting room (LCA) of the two gold rooms  (%d/3)", L.round + 1); else std::snprintf(b, sizeof b, "Type the path length (edges) between the gold rooms, Enter"); break;
    case LT_MIRROR: std::snprintf(b, sizeof b, "Swap children bottom-up: %d/%d rooms done", L.pos, (int)L.seq.size()); break;
    case LT_SEARCH: case LT_BOSS: std::snprintf(b, sizeof b, "Find key %d: click the left or right door (round %d/%d)", L.target, L.round + 1, L.rounds); break;
    case LT_INSERT: std::snprintf(b, sizeof b, "Stash key %d: walk to the right leaf slot and click it (round %d/3)", L.target, L.round + 1); break;
    case LT_DELETE: std::snprintf(b, sizeof b, "Delete the gold room: which case applies? (round %d/3)", L.round + 1); break;
    case LT_RANGE: std::snprintf(b, sizeof b, "Collect keys in [%d, %d]: %d/%d. Visit only needed rooms", L.lo, L.hi, L.got, L.need); break;
    case LT_BADGES: std::snprintf(b, sizeof b, "Click every room whose balance badge is red (|bf| > 1): %d/%d", L.got, L.optimal); break;
    case LT_SINGLE: case LT_DOUBLE: std::snprintf(b, sizeof b, "Repair the gold-! room: select pivot, then rotate (round %d/4)", L.round + 1); break;
    case LT_PREDICT: std::snprintf(b, sizeof b, "Insert key %d: predict the rotation (round %d/6)", L.keys[L.round * 2], L.round + 1); break;
    case LT_KTH: std::snprintf(b, sizeof b, "Steal the treasure of rank %d (smallest-first) in O(log n); needed in this subtree: %d", L.keys[L.round], L.b); break;
    case LT_HBUILD: std::snprintf(b, sizeof b, "Build a Max Heap: swap a child with its parent (child must be larger, pick the LARGER child)"); break;
    case LT_HREPAIR: std::snprintf(b, sizeof b, "Repair the broken heap with swaps (round %d/3)", L.round + 1); break;
    case LT_HEXTRACT: std::snprintf(b, sizeof b, "Extract the max %d times, repairing the heap each time (%d/%d)", L.target, L.a, L.target); break;
    case LT_HRACE: std::snprintf(b, sizeof b, "Heap Sort before the alarm fills: extract + repair until the heap is empty (size %d)", H.heapSize); break;
    default: std::snprintf(b, sizeof b, "Final vault: Heap Sort the array into ascending order (heap size %d)", H.heapSize); break;
    }
    return b;
}

// ================================================================== player actions
static void nextRoundOrWin() {
    if (curType == LT_TRAV) logPush(std::string("Traversal: ") + TRAV_NM[L.round & 3] + " round " + std::to_string(L.round + 1) + "/4 complete. Score " + std::to_string(scoreNow()) + ", penalties " + std::to_string(L.penalties) + ".", 'g');
    else if (L.rounds > 1) logPush("Round " + std::to_string(L.round + 1) + "/" + std::to_string(L.rounds) + " complete. Score " + std::to_string(scoreNow()) + ".", 'g');
    ++L.round; if (L.round >= L.rounds) { winLevel(); return; }
    startRound();
}
static void afterTreeOp() { rebuildIndex(T); layoutTree(T.root); }

static bool isChildOf(TreeNode* c, TreeNode* p) { return p && (p->left == c || p->right == c); }
static void searchClick(TreeNode* n) {
    TreeNode* c = nodeById(L.a); if (!c || n == c) return;
    int want = L.target < c->value ? 0 : 1; TreeNode* exp = want == 0 ? c->left : c->right;
    if (n == exp) { pushUndo(); flagOf(c->id) &= ~F_VISIT; flagOf(c->id) |= F_VISITED; L.a = n->id; flagOf(n->id) |= F_VISIT; stepAlarm(1);
        if (n->value == L.target) { if (curType == LT_BOSS) { winLevel(); } else nextRoundOrWin(); } }
    else if (isChildOf(n, c)) penalize(1, 0, "Wrong door: the key says go the other way");
    else penalize(1, 0, "Rooms are entered through the doors of the room you are in");
}

static void insertGhostClick(int side) {            // side 0 = left slot, 1 = right slot of current room
    TreeNode* c = nodeById(L.a); if (!c || L.phase != 0) return;
    int want = L.target < c->value ? 0 : 1;
    if (side != want) { penalize(1, 0, "Wrong slot: compare the key with this room first"); return; }
    pushUndo(); T.log.clear(); T.insert(L.target); startAnim(T.log); afterTreeOp(); stepAlarm(1); L.phase = 1; needsAnimWait = true;
}

static void applyRotation(TreeNode* n, bool left) {
    T.log.clear(); T.rotateAt(n, left); startAnim(T.log); afterTreeOp();
}

static bool heapSwapTok(int i, int j) { int t = tok[i]; tok[i] = tok[j]; tok[j] = t; return true; }
static void applyHeapLog() {
    for (size_t i = 0; i < H.log.events.size(); ++i) if (H.log.events[i].type == Ev::HEAP_SWAP) heapSwapTok(H.log.events[i].a, H.log.events[i].b);
    startAnim(H.log, true);
}
static void heapWinCheck() {
    if (L.won) return;
    bool sorted = true; for (size_t i = 0; i + 1 < H.a.size(); ++i) if (H.a[i] > H.a[i + 1]) sorted = false;
    switch (curType) {
    case LT_HBUILD: if (H.isMaxHeap()) winLevel(); break;
    case LT_HREPAIR: if (H.isMaxHeap()) nextRoundOrWin(); break;
    case LT_HEXTRACT: if (L.a >= L.target && H.isMaxHeap()) winLevel(); break;
    default: if (H.heapSize == 0 && sorted) winLevel(); break;
    }
}
static void heapTrySwap(int i, int j) {
    int p = i < j ? i : j, c = i < j ? j : i;
    if (c >= H.heapSize || (c - 1) / 2 != p || c == 0) { penalize(1, 0, "Only a parent and its child (inside the active heap) can swap"); return; }
    if (H.a[c] <= H.a[p]) { penalize(1, 0, "Invalid swap: the child is not larger than its parent"); return; }
    int s = (c % 2 == 1) ? c + 1 : c - 1;
    if (s < H.heapSize && s > 0 && H.a[s] > H.a[c]) { penalize(1, 0, "Invalid swap: swap with the LARGER child"); return; }
    pushUndo(); H.log.clear(); H.swapAt(p, c); applyHeapLog(); stepAlarm(1); hHintA = hHintB = -1;
}
static void heapClick(int idx) {
    if (idx < 0 || L.won || L.failed) return;
    if (hSel < 0) { hSel = idx; return; }
    if (hSel == idx) { hSel = -1; return; }
    int a = hSel; hSel = -1; heapTrySwap(a, idx);
}
static void heapExtract() {
    if (H.heapSize <= 0 || L.won || L.failed) return;
    if (!H.isMaxHeap()) { penalize(1, 0, "Repair the heap before extracting again"); return; }
    if (curType == LT_HREPAIR || curType == LT_HBUILD) { penalize(1, 0, "Extraction is not needed in this level"); return; }
    if (curType == LT_HEXTRACT && L.a >= L.target) return;
    pushUndo(); H.log.clear(); H.extractMax(false); applyHeapLog(); stepAlarm(1); ++L.a; hHintA = hHintB = -1;
}
static void heapHint() {                            // highlight the next correct action; costs a star cap
    int bi = -1; for (int i = H.heapSize - 1; i >= 1; --i) if (H.a[(i - 1) / 2] < H.a[i]) { bi = i; break; }
    L.hints++;
    if (bi < 0) { setMsg("The active heap is valid: press Extract Max", C_GOLD); hHintA = hHintB = -1; return; }
    int p = (bi - 1) / 2, c = bi; int s = (c % 2 == 1) ? c + 1 : c - 1; if (s < H.heapSize && s > 0 && H.a[s] > H.a[c]) c = s;
    // the largest violating index may be the smaller child: pick the larger child of p
    int l = 2 * p + 1, r = 2 * p + 2; c = l; if (r < H.heapSize && H.a[r] > H.a[l]) c = r;
    hHintA = p; hHintB = c; setMsg("Hint: swap the highlighted parent with its larger child", C_GOLD);
}

static void levelNodeClick(TreeNode* n) {
    if (L.won || L.failed || !n) return;
    switch (curType) {
    case LT_TRAV: {
        if (n->id == L.seq[L.pos]) { pushUndo(); flagOf(n->id) |= F_DONE; stepAlarm(1); ++L.pos; if (L.pos >= (int)L.seq.size()) nextRoundOrWin(); }
        else { penalize(1, 0, "Not the next room on the guard's patrol"); wrongOf(n->id) = WRONG_DUR; } break; }
    case LT_HEIGHT: if (L.phase == 0) { if (L.sel >= 0) flagOf(L.sel) &= ~F_SEL; if (!(flagOf(n->id) & F_DONE)) { L.sel = n->id; flagOf(n->id) |= F_SEL; inputBuf.clear(); } } break;
    case LT_LCA: if (L.phase == 0) {
        int a = L.keys[L.round * 2], b = L.keys[L.round * 2 + 1]; TreeNode* l = T.lca(nodeById(a), nodeById(b));
        if (n == l) { pushUndo(); flagOf(n->id) |= F_DONE; stepAlarm(1); L.phase = 1; inputBuf.clear();
            for (TreeNode* q = nodeById(a); q && q != l; q = q->parent) flagOf(q->id) |= F_RESULT; for (TreeNode* q = nodeById(b); q && q != l; q = q->parent) flagOf(q->id) |= F_RESULT; }
        else penalize(1, 0, "That is not the lowest common ancestor"); } break;
    case LT_MIRROR: {
        if (!n->left && !n->right) { penalize(1, 0, "A leaf has no children to swap"); break; }
        if (flagOf(n->id) & F_DONE) break;
        bool ready = true; NodeArray st; st.push_back(n);
        while (!st.empty()) { TreeNode* q = st.back(); st.pop_back(); if (q != n && (q->left || q->right) && !(flagOf(q->id) & F_DONE)) ready = false; if (q->left) st.push_back(q->left); if (q->right) st.push_back(q->right); }
        if (!ready) { penalize(1, 0, "Swap the lower rooms first (bottom-up)"); break; }
        pushUndo(); swp(n->left, n->right); flagOf(n->id) |= F_DONE; stepAlarm(1); ++L.pos; afterTreeOp();
        if (L.pos >= (int)L.seq.size() && BinaryTree::isSameTree(T.root, Hid.root)) winLevel(); break; }
    case LT_SEARCH: case LT_BOSS: searchClick(n); break;
    case LT_INSERT: if (L.phase == 0) {
        TreeNode* c = nodeById(L.a); if (!c || n == c) break; int want = L.target < c->value ? 0 : 1; TreeNode* exp = want == 0 ? c->left : c->right;
        if (n == exp) { pushUndo(); flagOf(c->id) &= ~F_VISIT; flagOf(c->id) |= F_VISITED; L.a = n->id; flagOf(n->id) |= F_VISIT; stepAlarm(1);
            if (n->value == L.target) { setMsg("Duplicate key: the vault rejects it (no new room).", C_YEL); T.log.clear(); T.insert(L.target); startAnim(T.log); L.phase = 1; needsAnimWait = true; } }
        else penalize(1, 0, "Follow the comparison: wrong door"); } break;
    case LT_RANGE: {
        int f = flagOf(n->id); if (f & F_VISITED) break;
        if (f & F_SKIP) { penalize(1, 0, "That subtree cannot contain keys in range (pruned)"); break; }
        if (n != T.root && !(flagOf(n->parent->id) & F_VISITED)) { penalize(1, 0, "Enter rooms through their parent first"); break; }
        pushUndo(); flagOf(n->id) |= F_VISITED; stepAlarm(1);
        if (n->value >= L.lo && n->value <= L.hi) { flagOf(n->id) |= F_RESULT; ++L.got; }
        if (n->value <= L.lo) flagSubtree(n->left, F_SKIP);
        if (n->value >= L.hi) flagSubtree(n->right, F_SKIP);
        if (L.got >= L.need) { int sk = 0; NodeArray all = T.levelOrder(); for (size_t i = 0; i < all.size(); ++i) if (flagOf(all[i]->id) & F_SKIP) ++sk; L.bonus = 10 * sk; winLevel(); }
        break; }
    case LT_BADGES: {
        int bf = AVLTree::balanceFactor(n); if (flagOf(n->id) & F_DONE) break;
        if (bf > 1 || bf < -1) { pushUndo(); flagOf(n->id) |= F_DONE; ++L.got; stepAlarm(1); if (L.got >= L.optimal) winLevel(); }
        else penalize(1, 0, "That room is balanced (green or yellow badge)"); break; }
    case LT_SINGLE: case LT_DOUBLE: if (L.sel >= 0) flagOf(L.sel) &= ~F_SEL; L.sel = n->id; flagOf(n->id) |= F_SEL; break;
    case LT_KTH: {
        TreeNode* c = nodeById(L.a); if (!c) break; int l = AVLTree::sz(c->left), need = L.b;
        if (need == l + 1) { if (n == c) { pushUndo(); stepAlarm(1); flagOf(c->id) |= F_RESULT; nextRoundOrWin(); } else penalize(1, 0, "This room already holds the rank: click it to steal"); break; }
        TreeNode* exp = need <= l ? c->left : c->right; int nn = need <= l ? need : need - l - 1;
        if (n == exp) { pushUndo(); flagOf(c->id) &= ~F_VISIT; flagOf(c->id) |= F_VISITED; L.a = n->id; L.b = nn; flagOf(n->id) |= F_VISIT; stepAlarm(1); }
        else penalize(1, 0, "Use the subtree sizes to choose the door"); break; }
    default: break;
    }
}

// ---------------- the operation panel buttons that belong to levels (called from main each frame)
static void rotateButton(bool left) {
    if (L.won || L.failed) return; TreeNode* n = nodeById(L.sel);
    if (!n) { setMsg("Select the pivot room first", C_YEL); return; }
    if (L.phase == 0) { penalize(1, 0, "Identify the imbalance case first (LL / RR / LR / RL)"); return; }
    if ((int)L.plan.size() < 2) return;
    int id = L.plan[0], dir = L.plan[1]; bool wantLeft = dir == 1;
    if (n->id == id && wantLeft == left) {
        pushUndo(); applyRotation(n, left); stepAlarm(1); L.plan.reverse(); L.plan.pop_back(); L.plan.pop_back(); L.plan.reverse();
        flagOf(n->id) &= ~F_BAD; L.sel = -1; clearFlags();
        if (L.plan.empty()) { if (T.isBalanced()) { setMsg("Balanced! The vault is stable again.", C_GREEN); L.phase = 3; needsAnimWait = true; } }
    } else penalize(2, 50, "Wrong pivot or rotation: -50 points");
}
static void identifyCase(int c) {
    if (L.phase != 0 || L.won || L.failed) return;
    if (c == L.a) { pushUndo(); stepAlarm(1); L.phase = 1; setMsg("Correct case. Now perform the two rotations.", C_GREEN); } else penalize(1, 0, "Wrong case: look at the heavy side of the heavy child");
}
static void predictPick(int c) {                    // -1 none, 0..3 = LL RR LR RL
    if (L.won || L.failed || L.phase != 0) return;
    int expected = L.keys[L.round * 2 + 1]; int key = L.keys[L.round * 2];
    pushUndo(); if (c == expected) { stepAlarm(1); setMsg("Prediction correct!", C_GREEN); } else penalize(1, 0, "Wrong prediction - watch what actually happens");
    T.log.clear(); T.insert(key); startAnim(T.log); afterTreeOp(); L.phase = 1; needsAnimWait = true;
}
static void deleteCasePick(int c) {                 // 0 leaf, 1 one child, 2 two children
    if (L.won || L.failed || L.phase != 0) return;
    if (c == L.a) { pushUndo(); stepAlarm(1); TreeNode* t = nodeById(L.target); int key = t->value; T.log.clear(); T.erase(key); startAnim(T.log); afterTreeOp(); L.phase = 1; needsAnimWait = true; setMsg("Correct case!", C_GREEN); }
    else penalize(1, 0, "Wrong case: count the children of the gold room");
}
static void mirrorAuto() { if (curType == LT_MIRROR && !L.won) { L.hints++; autoT = 0.5f; L.a = 1; setMsg("Auto mode: the vault mirrors itself (hint used)", C_GOLD); } }
static void levelHint() {
    if (L.won || L.failed) return;
    logPush("Hint requested - stars are capped at 2.", 'e'); gHintT = 4.0f;
    if (isHeapLevel()) { heapHint(); return; }
    L.hints++; std::string h = cur.hint; int n = ++aria::hintN;
    if (aria::assist) {                          // Assist: each press goes deeper. 1st = the level hint, 2nd = the key idea, then the how-to steps one by one (starting at the current phase)
        int ns = aria::barCount(cur.steps);
        if (n == 2 && !cur.tip.empty()) h = "Key idea: " + cur.tip;
        else if (n >= 3 && ns > 0) { int k = (n - 3 + (L.phase < ns ? L.phase : ns - 1)) % ns; h = "Step " + std::to_string(k + 1) + " of " + std::to_string(ns) + ": " + aria::barPart(cur.steps, k); }
    }
    setMsg("Hint: " + h, C_GOLD);
}

// typed answers (Act 1.3 heights/diameter, Act 1.4 path length); shared by the keyboard handler and the self-test bot
static void submitAnswer(int v) {
    if (L.won || L.failed) return;
    if (curType == LT_HEIGHT && L.phase == 0 && L.sel >= 0) {
        TreeNode* n = nodeById(L.sel);
        if (n && v == BinaryTree::heightOf(n)) { pushUndo(); shownHeights[n->id] = v; flagOf(n->id) &= ~F_SEL; flagOf(n->id) |= F_DONE; L.sel = -1; ++L.pos; stepAlarm(1); inputBuf.clear(); if (L.pos >= cur.n) { L.phase = 1; setMsg("All heights known. Now the diameter.", C_GREEN); } }
        else { penalize(1, 0, "Wrong height (a leaf has height 1)"); inputBuf.clear(); }
    } else if (curType == LT_HEIGHT && L.phase == 1) {
        if (v == T.diameter()) { stepAlarm(1); winLevel(); } else { penalize(1, 0, "Wrong diameter (count edges)"); inputBuf.clear(); }
    } else if (curType == LT_LCA && L.phase == 1) {
        TreeNode* a = nodeById(L.keys[L.round * 2]); TreeNode* b = nodeById(L.keys[L.round * 2 + 1]); TreeNode* l = T.lca(a, b);
        int len = depthOf(a) + depthOf(b) - 2 * depthOf(l);
        if (v == len) { pushUndo(); stepAlarm(1); nextRoundOrWin(); } else { penalize(1, 0, "Wrong path length (count edges)"); inputBuf.clear(); }
    }
}

// ================================================================== per-frame level update
static void levelUpdate(float dt) {
    if (msgT > 0) msgT -= dt;
    if (L.won || L.failed) return;
    if (needsAnimWait && !animBusy()) {            // an operation animation finished: move on
        needsAnimWait = false;
        if (curType == LT_INSERT || curType == LT_DELETE || curType == LT_PREDICT || curType == LT_SINGLE || curType == LT_DOUBLE) {
            if (curType == LT_SINGLE || curType == LT_DOUBLE) { if (L.phase == 3) nextRoundOrWin(); } else nextRoundOrWin();
        }
    }
    if (curType == LT_BOSS) { L.shrinkT += dt; if (L.shrinkT > 2.4f && L.capacity > L.optimal + 2) { L.capacity--; L.shrinkT = 0; checkFail(); } }
    if (curType == LT_HEIGHT || curType == LT_LCA) {
        pollTyping();
        if (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_KP_ENTER)) { int v; if (inputValue(v)) submitAnswer(v); }
    }
    if (curType == LT_MIRROR && L.a == 1) {          // auto mode
        autoT -= dt;
        if (autoT <= 0) { autoT = 0.45f; int found = -1; for (size_t i = 0; i < L.seq.size(); ++i) if (!(flagOf(L.seq[i]) & F_DONE)) { found = L.seq[i]; break; }
            if (found >= 0) { TreeNode* n = nodeById(found); if (n) { swp(n->left, n->right); flagOf(n->id) |= F_DONE; ++L.pos; stepAlarm(1); afterTreeOp(); } }
            if (found < 0 || L.pos >= (int)L.seq.size()) { L.a = 0; if (BinaryTree::isSameTree(T.root, Hid.root)) winLevel(); } }
    }
    if (isHeapLevel()) heapWinCheck();
}
