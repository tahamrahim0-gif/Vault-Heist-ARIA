// tests.cpp - unit tests for the model layer (spec 9.1). No GUI. No STL containers/algorithms.
// Build: g++ -std=c++17 -O1 tests.cpp -o tests && ./tests
#include "vault.hpp"
#include <cstdio>
using namespace vh;

static int passed = 0, failed = 0;
#define CHECK(c, name) do { if (c) { ++passed; } else { ++failed; std::printf("  FAIL: %s  (line %d)\n", name, __LINE__); } } while (0)
static void section(const char* s) { std::printf("[%s]\n", s); }

static bool sameInts(const IntArray& a, const IntArray& b) { return a == b; }
static bool isSorted(const IntArray& v) { for (size_t i = 0; i + 1 < v.size(); ++i) if (v[i] > v[i + 1]) return false; return true; }
static IntArray randomPerm(int n, Rng& r) { IntArray v; for (int i = 1; i <= n; ++i) v.push_back(i); shuffleInts(v, r); return v; }
static IntArray ids(const NodeArray& v) { IntArray o; for (size_t i = 0; i < v.size(); ++i) o.push_back(v[i]->id); return o; }

static void buildBin(BinaryTree& t, const char* ser) { t.deserialize(ser); }

static void testTraversals() {
    section("Traversals");
    BinaryTree e;
    CHECK(e.preorder().empty() && e.inorderIter().empty() && e.levelOrder().empty(), "empty tree");
    BinaryTree one; one.deserialize("5 # #");
    CHECK(one.preorder().size() == 1 && one.height() == 1 && one.diameter() == 0, "single node");
    BinaryTree sk; sk.deserialize("1 # 2 # 3 # 4 # #");                 // right skewed
    CHECK(sameInts(BinaryTree::values(sk.inorder()), IntArray{1, 2, 3, 4}), "skewed inorder");
    CHECK(sk.height() == 4, "skewed height");
    BinaryTree f; f.deserialize("4 2 1 # # 3 # # 6 5 # # 7 # #");       // full tree
    CHECK(sameInts(BinaryTree::values(f.preorder()), IntArray{4, 2, 1, 3, 6, 5, 7}), "full preorder");
    CHECK(sameInts(BinaryTree::values(f.inorder()), IntArray{1, 2, 3, 4, 5, 6, 7}), "full inorder");
    CHECK(sameInts(BinaryTree::values(f.postorder()), IntArray{1, 3, 2, 5, 7, 6, 4}), "full postorder");
    CHECK(sameInts(BinaryTree::values(f.levelOrder()), IntArray{4, 2, 6, 1, 3, 5, 7}), "full level order");
    CHECK(ids(f.preorder()) == ids(f.preorderIter()), "pre recursive==iterative");
    CHECK(ids(f.inorder()) == ids(f.inorderIter()), "in recursive==iterative");
    CHECK(ids(f.postorder()) == ids(f.postorderIter()), "post recursive==iterative");
    Rng r(7); bool ok = true;
    for (int k = 0; k < 50; ++k) {
        BST b; IntArray p = randomPerm(r.range(1, 40), r);
        for (size_t i = 0; i < p.size(); ++i) b.insert(p[i]);
        if (!(ids(b.preorder()) == ids(b.preorderIter()) && ids(b.inorder()) == ids(b.inorderIter()) &&
              ids(b.postorder()) == ids(b.postorderIter()))) ok = false;
    }
    CHECK(ok, "random trees recursive==iterative");
}

static void testStructure() {
    section("Height / diameter / LCA / path / mirror");
    BinaryTree t; t.deserialize("1 2 4 # # 5 # # 3 # #");
    CHECK(t.height() == 3, "height nodes");
    CHECK(t.diameter() == 3, "diameter edges");
    TreeNode* n4 = t.root->left->left; TreeNode* n5 = t.root->left->right; TreeNode* n3 = t.root->right;
    CHECK(t.lca(n4, n5) == t.root->left, "lca siblings");
    CHECK(t.lca(n4, n3) == t.root, "lca across root");
    CHECK(t.lca(t.root->left, n4) == t.root->left, "lca ancestor");
    NodeArray p = t.pathTo(n5);
    CHECK(p.size() == 3 && p[0] == t.root && p[2] == n5, "pathTo");
    BinaryTree m; m.deserialize(t.serialize());
    CHECK(BinaryTree::isSameTree(t.root, m.root), "isSameTree");
    m.mirror();
    CHECK(BinaryTree::isMirror(t.root, m.root), "mirror is mirror");
    CHECK(!BinaryTree::isSameTree(t.root, m.root), "mirror differs");
    m.mirror();
    CHECK(BinaryTree::isSameTree(t.root, m.root), "double mirror");
    BinaryTree s; s.deserialize("1 2 3 # # # 2 # 3 # #");
    CHECK(s.isSymmetric(), "symmetric");
    CHECK(!t.isSymmetric(), "not symmetric");
}

static void testReconstruction() {
    section("Reconstruction + save/load");
    Rng r(11); bool ok = true, ok2 = true, ok3 = true;
    for (int k = 0; k < 100; ++k) {
        BST b; IntArray p = randomPerm(r.range(1, 30), r);
        for (size_t i = 0; i < p.size(); ++i) b.insert(p[i]);
        IntArray pre = BinaryTree::values(b.preorder()), in = BinaryTree::values(b.inorder()), post = BinaryTree::values(b.postorder());
        BinaryTree a, c;
        if (!a.buildPreIn(pre, in) || !BinaryTree::isSameTree(a.root, b.root)) ok = false;
        if (!c.buildPostIn(post, in) || !BinaryTree::isSameTree(c.root, b.root)) ok2 = false;
        BinaryTree d;
        if (!d.deserialize(b.serialize()) || !BinaryTree::isSameTree(d.root, b.root)) ok3 = false;
    }
    CHECK(ok, "pre+in round trip");
    CHECK(ok2, "post+in round trip");
    CHECK(ok3, "serialize round trip");
    BinaryTree bad;
    CHECK(!bad.buildPreIn(IntArray{1, 2}, IntArray{3, 4}), "inconsistent input rejected");
    CHECK(!bad.deserialize("1 2 #"), "truncated serialization rejected");
    CHECK(!bad.deserialize("1 # # 9"), "trailing token rejected");
    CHECK(!bad.deserialize("x # #"), "non-number rejected");
    CHECK(bad.root == nullptr, "failed load leaves empty tree");
}

static void testBSTDelete() {
    section("BST delete");
    BST t; int ks[] = {50, 30, 70, 20, 40, 60, 80, 35, 45};
    for (int i = 0; i < 9; ++i) t.insert(ks[i]);
    CHECK(Validator::tree(t, true, false).empty(), "valid after inserts");
    CHECK(t.erase(20), "delete leaf");
    CHECK(Validator::tree(t, true, false).empty() && !t.search(20), "leaf removed");
    CHECK(t.erase(30) && Validator::tree(t, true, false).empty(), "delete two children");
    BST l; l.insert(5); l.insert(3); l.insert(2);                       // 3 has one left child
    CHECK(l.erase(3) && l.root->left->value == 2 && Validator::tree(l, true, false).empty(), "one left child");
    BST rr; rr.insert(5); rr.insert(8); rr.insert(9);
    CHECK(rr.erase(8) && rr.root->right->value == 9 && Validator::tree(rr, true, false).empty(), "one right child");
    CHECK(t.erase(50) && Validator::tree(t, true, false).empty(), "root deletion");
    CHECK(!t.erase(999), "delete missing key");
    BST one; one.insert(1); CHECK(one.erase(1) && one.root == nullptr, "delete only node");
    t.log.clear(); BST u; u.insert(10); u.insert(5); u.insert(15); u.insert(12);
    u.log.clear(); u.erase(10);
    CHECK(u.log.count(Ev::SWAP_VALUE) == 1 && u.log.count(Ev::HIGHLIGHT_SUBTREE) >= 1, "two-child emits SWAP_VALUE + highlight");
    BST w; w.insert(2); w.insert(1); w.log.clear(); w.erase(1);
    CHECK(w.log.count(Ev::UNLINK) == 1, "leaf emits UNLINK");
}

static void testBSTQueries() {
    section("BST queries + duplicates");
    BST t; int ks[] = {50, 30, 70, 20, 40, 60, 80};
    for (int i = 0; i < 7; ++i) t.insert(ks[i]);
    CHECK(!t.insert(40), "duplicate rejected");
    CHECK(t.log.count(Ev::COMPARE) > 0, "compare events emitted");
    CHECK(BST::findMin(t.root)->value == 20 && BST::findMax(t.root)->value == 80, "min/max");
    CHECK(t.successor(40)->value == 50 && t.successor(80) == nullptr, "successor");
    CHECK(t.predecessor(50)->value == 40 && t.predecessor(20) == nullptr, "predecessor");
    CHECK(t.successor(45)->value == 50 && t.predecessor(45)->value == 40, "successor/predecessor of absent key");
    NodeArray rg = t.rangeQuery(35, 65);
    CHECK(sameInts(BST::values(rg), IntArray{40, 50, 60}), "range query");
    CHECK(t.kthSmallest(1)->value == 20 && t.kthSmallest(7)->value == 80 && t.kthSmallest(8) == nullptr, "kthSmallest");
    CHECK(t.lcaBST(20, 40)->value == 30 && t.lcaBST(20, 80)->value == 50, "lcaBST");
    t.log.clear(); t.rangeQuery(65, 100);
    CHECK(t.log.count(Ev::HIGHLIGHT_SUBTREE) >= 1, "range emits skipped highlight");
    BST chain; for (int i = 1; i <= 10; ++i) chain.insert(i);
    CHECK(chain.height() == 10, "sorted inserts make chain of height n");
}

static void testAVLRotations() {
    section("AVL rotations");
    { AVLTree t; t.insert(30); t.insert(20); t.insert(10);
      CHECK(t.root->value == 20 && t.rotations == 1 && t.log.count(Ev::ROTATE) == 1 && t.log.events[t.log.events.size() - 1].type != Ev::DONE, "LL"); }
    { AVLTree t; t.insert(10); t.insert(20); t.insert(30); CHECK(t.root->value == 20 && t.rotations == 1, "RR"); }
    { AVLTree t; t.insert(30); t.insert(10); t.insert(20);
      CHECK(t.root->value == 20 && t.rotations == 2, "LR (double)");
      bool found = false; for (size_t i = 0; i < t.log.events.size(); ++i) if (t.log.events[i].type == Ev::ROTATE && t.log.events[i].a == LR) found = true;
      CHECK(found, "LR event type"); }
    { AVLTree t; t.insert(10); t.insert(30); t.insert(20);
      CHECK(t.root->value == 20 && t.rotations == 2, "RL (double)");
      bool found = false; for (size_t i = 0; i < t.log.events.size(); ++i) if (t.log.events[i].type == Ev::ROTATE && t.log.events[i].a == RL) found = true;
      CHECK(found, "RL event type"); }
    // deletion where the heavy child has balance factor 0 -> single rotation
    { AVLTree t; int ks[] = {50, 30, 70, 20, 40, 60, 10, 25, 35, 45};   // after deleting 60 right side shrinks
      for (int i = 0; i < 10; ++i) t.insert(ks[i]);
      t.erase(60); t.erase(70);
      CHECK(Validator::tree(t, true, true).empty(), "valid after deletes (heavy child BF 0 case)"); }
    { AVLTree t; for (int i = 1; i <= 1023; ++i) t.insert(i);
      CHECK(t.height() == 10 && Validator::tree(t, true, true).empty(), "1023 sorted inserts stay perfectly balanced"); }
    { AVLTree t; for (int i = 1; i <= 10000; ++i) t.insert(i);
      CHECK(t.height() <= 15 && t.isBalanced(), "10000 sorted inserts stay logarithmic"); }
    { AVLTree t; t.autoBalance = false; t.insert(1); t.insert(2); t.insert(3);
      CHECK(!t.isBalanced() && t.log.count(Ev::BALANCE_ALERT) >= 1, "manual mode emits BALANCE_ALERT");
      CHECK(t.rotateAt(t.root, true) && t.isBalanced() && Validator::tree(t, true, true).empty(), "manual rotateAt repairs");
      CHECK(!t.rotateAt(t.root->left, true), "invalid manual rotation rejected"); }
    { AVLTree t; t.insert(30); t.insert(20); t.insert(10);
      AVLTree u; u.deserialize(t.serialize());
      CHECK(Validator::tree(u, true, true).empty(), "heights/sizes recomputed on load"); }
}

static void testAVLRandom() {
    section("AVL random insert/delete + order statistics");
    Rng r(2024); bool valid = true, kthOk = true, rankOk = true;
    AVLTree t; IntArray ref;                                           // ref kept sorted manually
    for (int step = 0; step < 3000; ++step) {
        int k = r.range(1, 600);
        int pos = 0; while ((size_t)pos < ref.size() && ref[pos] < k) ++pos;
        bool present = (size_t)pos < ref.size() && ref[pos] == k;
        if (r.range(0, 2) < 2) {
            bool ins = t.insert(k);
            if (ins == present) valid = false;
            if (!present) { ref.push_back(0); for (int j = (int)ref.size() - 1; j > pos; --j) ref[j] = ref[j - 1]; ref[pos] = k; }
        } else {
            bool er = t.erase(k);
            if (er != present) valid = false;
            if (present) { for (size_t j = pos; j + 1 < ref.size(); ++j) ref[j] = ref[j + 1]; ref.pop_back(); }
        }
        if (step % 50 == 0 || step > 2990) {
            if (!Validator::tree(t, true, true).empty()) valid = false;
            for (size_t i = 0; i < ref.size(); ++i) {
                TreeNode* n = t.kth((int)i + 1);
                if (!n || n->value != ref[i]) kthOk = false;
            }
            if (t.kth(0) != nullptr || t.kth((int)ref.size() + 1) != nullptr) kthOk = false;
            for (int q = 0; q <= 601; q += 37) {
                int cnt = 0; for (size_t i = 0; i < ref.size(); ++i) if (ref[i] <= q) ++cnt;
                if (t.rank(q) != cnt) rankOk = false;
            }
        }
    }
    CHECK(valid, "validator passes + insert/erase results agree with reference");
    CHECK(kthOk, "kth agrees with sorted array");
    CHECK(rankOk, "rank agrees with sorted array");
    int c = 0; for (size_t i = 0; i < ref.size(); ++i) if (ref[i] >= 100 && ref[i] <= 300) ++c;
    CHECK(t.countInRange(100, 300) == c, "countInRange");
}

static void testHeap() {
    section("Max heap / extract / heap sort");
    Rng r(99);
    { MaxHeap h; h.buildMaxHeap(IntArray()); CHECK(h.isMaxHeap() && h.heapSize == 0, "build empty"); }
    { MaxHeap h; h.buildMaxHeap(IntArray{7}); CHECK(h.isMaxHeap() && h.a[0] == 7, "build single"); }
    { MaxHeap h; h.buildMaxHeap(IntArray{4, 4, 4, 4, 4}); CHECK(h.isMaxHeap(), "build duplicates"); }
    { MaxHeap h; h.buildMaxHeap(IntArray{9, 8, 7, 6, 5, 4}); CHECK(h.isMaxHeap() && h.swaps == 0, "already heap needs no swaps"); }
    { MaxHeap h; h.buildMaxHeap(IntArray{1, 2, 3, 4, 5, 6, 7}); CHECK(h.isMaxHeap() && h.a[0] == 7, "reverse sorted"); }
    bool ok = true;
    for (int k = 0; k < 100; ++k) {
        IntArray v; int n = r.range(0, 60); for (int i = 0; i < n; ++i) v.push_back(r.range(-50, 50));
        MaxHeap h; h.buildMaxHeap(v);
        if (!h.isMaxHeap() || !Validator::heap(h).empty()) ok = false;
    }
    CHECK(ok, "random build is a heap");
    { MaxHeap h; ok = true; for (int i = 0; i < 100; ++i) { h.insert(r.range(-20, 20)); if (!h.isMaxHeap()) ok = false; } CHECK(ok, "insert keeps heap"); }
    { IntArray v; for (int i = 0; i < 80; ++i) v.push_back(r.range(-30, 30));
      MaxHeap h; h.buildMaxHeap(v); ok = true; int prev = 1000000;
      while (h.heapSize > 0) {
          int mx = h.extractMax();
          if (mx > prev) ok = false; prev = mx;
          if (!h.isMaxHeap()) ok = false;
          if (!Validator::heap(h).empty()) ok = false;
      }
      CHECK(ok, "extractMax returns descending maxima and keeps heap");
      CHECK(isSorted(h.a), "after all extractions array is ascending"); }
    { MaxHeap h; CHECK(h.extractMax() == -1, "extract on empty is safe"); }
    { MaxHeap h; h.buildMaxHeap(IntArray{3, 1, 2}); h.extractMax(false);
      CHECK(h.heapSize == 2 && h.log.count(Ev::MARK_SORTED) == 1 && h.log.count(Ev::HEAP_SIZE_CHANGE) == 1, "extract events"); }
    { MaxHeap h; h.buildMaxHeap(IntArray{5, 9, 1, 7}); h.extractMax(false); h.a[0] = 0;
      CHECK(!h.isMaxHeap() && !Validator::heap(h).empty(), "validator detects broken heap"); }
    // heap sort vs reference (insertion sort written here)
    struct Case { const char* name; IntArray v; };
    IntArray asc, desc, dup, neg, rnd;
    for (int i = 0; i < 50; ++i) { asc.push_back(i); desc.push_back(50 - i); dup.push_back(i % 3); neg.push_back(r.range(-100, -1)); rnd.push_back(r.range(-1000, 1000)); }
    IntArray sets[7] = {IntArray(), IntArray{42}, asc, desc, dup, neg, rnd};
    const char* nm[7] = {"empty", "singleton", "sorted", "reverse", "duplicates", "negative", "random"};
    for (int i = 0; i < 7; ++i) {
        IntArray ref = sets[i];
        for (size_t a = 1; a < ref.size(); ++a) { int x = ref[a]; size_t b = a; while (b > 0 && ref[b - 1] > x) { ref[b] = ref[b - 1]; --b; } ref[b] = x; }
        IntArray got = sets[i]; MaxHeap::heapSort(got);
        CHECK(got == ref, nm[i]);
    }
    { MaxHeap h(IntArray{5, 2, 8, 1}); h.heapSort();
      CHECK(h.log.count(Ev::HEAP_SORT_COMPLETE) == 1 && h.log.count(Ev::HEAP_BUILD) == 1 && h.log.count(Ev::HEAPIFY_START) == h.log.count(Ev::HEAPIFY_DONE), "heap sort event structure"); }
    { MaxHeap h(IntArray{5, 2, 8, 1, 6}); h.buildMaxHeap(); h.extractMax();
      MaxHeap g; CHECK(g.deserialize(h.serialize()) && g.a == h.a && g.heapSize == h.heapSize, "heap save/load");
      CHECK(!g.deserialize("3 5 1 2 3") && !g.deserialize("3 3 1 2") && !g.deserialize("2 2 1 2 3"), "bad heap file rejected"); }
}

static void testEventsAndUndo() {
    section("Events / undo data");
    MaxHeap h(IntArray{1, 5, 3, 9, 2}); h.buildMaxHeap();
    IntArray after = h.a;
    EventArray rev = h.log.reversed();
    CHECK(rev.size() == h.log.events.size(), "reversed log same size");
    // undo HEAP_SWAPs by applying inverse in reverse order
    IntArray arr = after;
    for (size_t i = 0; i < rev.size(); ++i) if (rev[i].type == Ev::HEAP_SWAP) swp(arr[rev[i].a], arr[rev[i].b]);
    CHECK(arr == IntArray({1, 5, 3, 9, 2}), "inverse HEAP_SWAP events restore original array");
    SnapshotStack ss; ss.push("a"); ss.push("b"); std::string o;
    CHECK(ss.pop(o) && o == "b" && ss.pop(o) && o == "a" && !ss.pop(o), "snapshot stack");
    BST t; t.log.enabled = false; t.insert(1); t.insert(2);
    CHECK(t.log.events.empty(), "logging can be disabled for benchmarks");
}

static void testValidator() {
    section("Validator catches corruption");
    AVLTree t; for (int i = 1; i <= 7; ++i) t.insert(i);
    CHECK(Validator::tree(t, true, true).empty(), "healthy tree");
    t.root->value = 1;                                                  // break ordering
    CHECK(!Validator::tree(t, true, false).empty(), "ordering violation found");
    t.root->value = 4;
    AVLTree::A(t.root)->height = 99;
    CHECK(!Validator::tree(t, true, true).empty(), "bad stored height found");
    AVLTree::A(t.root)->height = AVLTree::h(t.root->left) > AVLTree::h(t.root->right) ? AVLTree::h(t.root->left) + 1 : AVLTree::h(t.root->right) + 1;
    t.root->left->parent = nullptr;
    CHECK(!Validator::tree(t, true, true).empty(), "bad parent pointer found");
    t.root->left->parent = t.root;
    TreeNode* saved = t.root->right->right;
    t.root->right->right = t.root->right->left;                          // shared node
    CHECK(!Validator::tree(t, true, true).empty(), "shared node found");
    t.root->right->right = saved;
    AVLTree u; u.autoBalance = false; u.insert(1); u.insert(2); u.insert(3);
    CHECK(!Validator::tree(u, true, true).empty(), "balance violation found");
}

int main() {
    testTraversals(); testStructure(); testReconstruction(); testBSTDelete(); testBSTQueries();
    testAVLRotations(); testAVLRandom(); testHeap(); testEventsAndUndo(); testValidator();
    std::printf("\nRESULT: %d passed, %d failed\n", passed, failed);
    return failed ? 1 : 0;
}
