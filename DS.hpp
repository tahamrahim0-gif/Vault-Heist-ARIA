// DS.hpp - all data-structure concepts of Vault Heist in ONE header.
// Each concept is marked 'DATA STRUCTURE CONCEPT n: ...' where it BEGINS and
// '===== END OF CONCEPT n' where it ENDS.  No GUI code, no std::vector, no <algorithm>.
// Only <string> and <initializer_list> are included.
#pragma once
#include <string>
#include <initializer_list>

namespace vh {

// ==========================================================================
// DATA STRUCTURE CONCEPT 1: Helper functions (swap / min / max)
// Support code used by every structure below. Replaces <algorithm>.
// ==========================================================================
// swap two variables of ANY type (a macro, so no template is needed)
#define swp(a, b) do { auto swp_tmp_ = (a); (a) = (b); (b) = swp_tmp_; } while (0)
inline int maxi(int a, int b) { return a > b ? a : b; }
inline int mini(int a, int b) { return a < b ? a : b; }
inline float minf(float a, float b) { return a < b ? a : b; }
inline float maxf(float a, float b) { return a > b ? a : b; }

// ===== END OF CONCEPT 1: Helper functions (swap / min / max) ===============


// ==========================================================================
// DATA STRUCTURE CONCEPT 2: Dynamic Array (IntArray, StrArray, SizeArray, ... made by DS_DEFINE_ARRAY)
// Resizable array (no templates): new[] block, capacity doubles when full (amortised O(1) push_back). Used as list, stack and queue storage.
// ==========================================================================
// No templates are used. DS_DEFINE_ARRAY(Name, Type) is a plain preprocessor macro that
// writes an ordinary (non-template) dynamic-array class called Name that stores Type values.
#define DS_DEFINE_ARRAY(Name, Type)                                                              \
class Name {                                                                                     \
    typedef Type E_;                           /* so that 'const E_&' also works for pointer types */ \
    E_* d_ = nullptr;                                                                          \
    size_t n_ = 0, cap_ = 0;                                                                     \
    void grow(size_t nc) {                                                                       \
        E_* nd = new E_[nc];                                                                 \
        for (size_t i = 0; i < n_; ++i) nd[i] = d_[i];                                           \
        delete[] d_;                                                                             \
        d_ = nd; cap_ = nc;                                                                      \
    }                                                                                            \
public:                                                                                          \
    Name() {}                                                                                    \
    Name(size_t cnt, const E_& v) { for (size_t i = 0; i < cnt; ++i) push_back(v); }           \
    Name(std::initializer_list<E_> il) { for (const E_* p = il.begin(); p != il.end(); ++p) push_back(*p); } \
    Name(const Name& o) { for (size_t i = 0; i < o.n_; ++i) push_back(o.d_[i]); }                \
    Name(Name&& o) noexcept : d_(o.d_), n_(o.n_), cap_(o.cap_) { o.d_ = nullptr; o.n_ = o.cap_ = 0; } \
    Name& operator=(const Name& o) {                                                             \
        if (this != &o) { n_ = 0; for (size_t i = 0; i < o.n_; ++i) push_back(o.d_[i]); }        \
        return *this;                                                                            \
    }                                                                                            \
    Name& operator=(Name&& o) noexcept {                                                         \
        if (this != &o) { delete[] d_; d_ = o.d_; n_ = o.n_; cap_ = o.cap_; o.d_ = nullptr; o.n_ = o.cap_ = 0; } \
        return *this;                                                                            \
    }                                                                                            \
    ~Name() { delete[] d_; }                                                                     \
    void push_back(const E_& v) {                                                              \
        E_ tmp = v;                              /* safe even if v lives inside this array */  \
        if (n_ == cap_) grow(cap_ ? cap_ * 2 : 4);                                               \
        d_[n_++] = tmp;                                                                          \
    }                                                                                            \
    void pop_back() { if (n_) --n_; }                                                            \
    E_& back() { return d_[n_ - 1]; }                                                          \
    const E_& back() const { return d_[n_ - 1]; }                                              \
    E_& operator[](size_t i) { return d_[i]; }                                                 \
    const E_& operator[](size_t i) const { return d_[i]; }                                     \
    size_t size() const { return n_; }                                                           \
    bool empty() const { return n_ == 0; }                                                       \
    void clear() { n_ = 0; }                                                                     \
    E_* begin() { return d_; }                                                                 \
    E_* end() { return d_ + n_; }                                                              \
    const E_* begin() const { return d_; }                                                     \
    const E_* end() const { return d_ + n_; }                                                  \
    void reverse() { for (size_t i = 0, j = n_; i + 1 < j; ++i, --j) swp(d_[i], d_[j - 1]); }    \
};

// element-wise == and != (only for element types that have ==)
#define DS_DEFINE_ARRAY_EQ(Name)                                                                 \
inline bool operator==(const Name& a, const Name& b) {                                           \
    if (a.size() != b.size()) return false;                                                      \
    for (size_t i = 0; i < a.size(); ++i) if (!(a[i] == b[i])) return false;                     \
    return true;                                                                                 \
}                                                                                                \
inline bool operator!=(const Name& a, const Name& b) { return !(a == b); }

DS_DEFINE_ARRAY(IntArray, int)              // array of int
DS_DEFINE_ARRAY_EQ(IntArray)
DS_DEFINE_ARRAY(StrArray, std::string)      // array of strings
DS_DEFINE_ARRAY(SizeArray, size_t)          // array of size_t

// ===== END OF CONCEPT 2: Dynamic Array (IntArray, StrArray, SizeArray, ... made by DS_DEFINE_ARRAY) =======================


// ==========================================================================
// DATA STRUCTURE CONCEPT 3: Tokenizer (string -> tokens)
// Support code for save/load of trees and heaps. Replaces istringstream.
// ==========================================================================
inline bool nextTok(const std::string& s, size_t& pos, std::string& t) {
    while (pos < s.size() && (s[pos] == ' ' || s[pos] == '\t' || s[pos] == '\n' || s[pos] == '\r')) ++pos;
    if (pos >= s.size()) return false;
    size_t st = pos;
    while (pos < s.size() && !(s[pos] == ' ' || s[pos] == '\t' || s[pos] == '\n' || s[pos] == '\r')) ++pos;
    t = s.substr(st, pos - st);
    return true;
}
inline bool parseInt(const std::string& t, long long& out) {
    size_t i = 0; bool neg = false;
    if (i < t.size() && (t[i] == '-' || t[i] == '+')) { neg = (t[i] == '-'); ++i; }
    if (i >= t.size()) return false;
    long long v = 0;
    for (; i < t.size(); ++i) {
        if (t[i] < '0' || t[i] > '9') return false;
        v = v * 10 + (t[i] - '0');
        if (v > 4000000000LL) return false;      // overflow guard
    }
    out = neg ? -v : v;
    return true;
}
// ===== END OF CONCEPT 3: Tokenizer (string -> tokens) ======================


// ==========================================================================
// DATA STRUCTURE CONCEPT 4: Event Log (record of every operation)
// Sequential list of Event records; the GUI replays it and undoes it backwards.
// ==========================================================================
// Event types are plain ints. `Ev::VISIT` etc. are constants inside a namespace (no enum).
namespace Ev {
const int VISIT = 0, COMPARE = 1, INSERT = 2, UNLINK = 3, SWAP_VALUE = 4, ROTATE = 5,
          UPDATE_HEIGHT = 6, UPDATE_SIZE = 7, BALANCE_ALERT = 8, HIGHLIGHT_SUBTREE = 9,
          HEAP_BUILD = 10, HEAP_SWAP = 11, HEAPIFY_START = 12, HEAPIFY_DONE = 13,
          EXTRACT_MAX = 14, MARK_SORTED = 15, HEAP_SIZE_CHANGE = 16,
          HEAP_SORT_COMPLETE = 17, DONE = 18;
}
// rotation kinds
const int LL = 0, RR = 1, LR = 2, RL = 3;
// highlight kinds
const int H_VISITED = 0, H_SKIPPED = 1, H_RESULT = 2;

// Payload (a,b,c,d) per event. Enough data is stored to undo each event:
//  VISIT a=node | COMPARE a=node b=key c=-1/0/1 | INSERT a=node b=parent c=side(0 L,1 R,-1 root)
//  UNLINK a=node b=parent c=side | SWAP_VALUE a,b=nodes c,d=old values | ROTATE a=Rot b=pivot node
//  UPDATE_HEIGHT / UPDATE_SIZE a=node b=old c=new | BALANCE_ALERT a=node b=balance factor
//  HIGHLIGHT_SUBTREE a=node b=Hl | HEAP_BUILD a=size | HEAP_SWAP a=i b=j c=old a[i] d=old a[j]
//  HEAPIFY_START a=index b=heapSize | HEAPIFY_DONE a=final index b=heapSize
//  EXTRACT_MAX a=value b=rootIndex c=heapSize | MARK_SORTED a=index b=value
//  HEAP_SIZE_CHANGE a=old b=new | HEAP_SORT_COMPLETE a=n | DONE a=event count
struct Event { int type, a, b, c, d; };

DS_DEFINE_ARRAY(EventArray, Event)       // array of Event records

struct EventLog {
    EventArray events;
    bool enabled = true;                       // benchmarks switch this off (spec section 10)
    void add(int t, int a = 0, int b = 0, int c = 0, int d = 0) {
        if (enabled) { Event e; e.type = t; e.a = a; e.b = b; e.c = c; e.d = d; events.push_back(e); }
    }
    void clear() { events.clear(); }
    size_t count(int t) const { size_t n = 0; for (size_t i = 0; i < events.size(); ++i) if (events[i].type == t) ++n; return n; }
    EventArray reversed() const {
        EventArray r;
        for (size_t i = events.size(); i > 0; --i) r.push_back(events[i - 1]);
        return r;
    }
    static const char* name(int t) {
        static const char* N[] = {"VISIT","COMPARE","INSERT","UNLINK","SWAP_VALUE","ROTATE","UPDATE_HEIGHT",
            "UPDATE_SIZE","BALANCE_ALERT","HIGHLIGHT_SUBTREE","HEAP_BUILD","HEAP_SWAP","HEAPIFY_START",
            "HEAPIFY_DONE","EXTRACT_MAX","MARK_SORTED","HEAP_SIZE_CHANGE","HEAP_SORT_COMPLETE","DONE"};
        return (t >= 0 && t <= 18) ? N[t] : "UNKNOWN";
    }
    static std::string describe(const Event& e) {
        return std::string(name(e.type)) + "(" + std::to_string(e.a) + "," + std::to_string(e.b) + "," +
               std::to_string(e.c) + "," + std::to_string(e.d) + ")";
    }
};
// ===== END OF CONCEPT 4: Event Log (record of every operation) =============


// ==========================================================================
// DATA STRUCTURE CONCEPT 5: Tree Nodes (TreeNode, AVLNode)
// Linked node: value + left/right/parent pointers. AVLNode adds height and size.
// ==========================================================================
struct TreeNode {
    int id, value;
    TreeNode *left = nullptr, *right = nullptr, *parent = nullptr;
    TreeNode(int i, int v) : id(i), value(v) {}
    virtual ~TreeNode() = default;
};
typedef TreeNode BSTNode;                      // spec 5.1: BSTNode = TreeNode (key stored in `value`)
struct AVLNode : TreeNode {                    // height: leaf = 1, null = 0. size: leaf = 1
    int height = 1, size = 1;
    AVLNode(int i, int v) : TreeNode(i, v) {}
};
DS_DEFINE_ARRAY(NodeArray, TreeNode*)    // array of node pointers (used as list / stack / queue)

// ===== END OF CONCEPT 5: Tree Nodes (TreeNode, AVLNode) ====================


// ==========================================================================
// DATA STRUCTURE CONCEPT 6: Binary Tree
// Pointer-based tree: traversals (recursive + iterative with STACK, level-order with QUEUE), height, diameter, LCA, mirror, rebuild from traversals, serialize.
// ==========================================================================
// Height counts NODES (leaf = 1, empty = 0). Diameter counts EDGES.
class BinaryTree {
public:
    TreeNode* root = nullptr;
    EventLog log;
    int nextId = 1;
    long compares = 0;                          // key comparisons made by insert/search (benchmarks)

    BinaryTree() = default;
    BinaryTree(const BinaryTree&) = delete;
    BinaryTree& operator=(const BinaryTree&) = delete;
    virtual ~BinaryTree() { clear(); }

    void clear() {                              // iterative, safe for 10,000-node chains
        NodeArray st;
        if (root) st.push_back(root);
        while (!st.empty()) {
            TreeNode* n = st.back(); st.pop_back();
            if (n->left) st.push_back(n->left);
            if (n->right) st.push_back(n->right);
            delete n;
        }
        root = nullptr;
    }
    virtual TreeNode* makeNode(int v) { return new TreeNode(nextId++, v); }
    virtual void recompute() {}                 // AVLTree recomputes height/size after load/build

    // ---- traversals: recursive and iterative versions
    NodeArray preorder() const { NodeArray o; pre_(root, o); return o; }
    NodeArray inorder() const { NodeArray o; in_(root, o); return o; }
    NodeArray postorder() const { NodeArray o; post_(root, o); return o; }
    NodeArray preorderIter() const {
        NodeArray o, st;
        if (root) st.push_back(root);
        while (!st.empty()) {
            TreeNode* n = st.back(); st.pop_back(); o.push_back(n);
            if (n->right) st.push_back(n->right);
            if (n->left) st.push_back(n->left);
        }
        return o;
    }
    NodeArray inorderIter() const {
        NodeArray o, st; TreeNode* c = root;
        while (c || !st.empty()) {
            while (c) { st.push_back(c); c = c->left; }
            c = st.back(); st.pop_back(); o.push_back(c); c = c->right;
        }
        return o;
    }
    NodeArray postorderIter() const {
        NodeArray o, st; TreeNode *c = root, *last = nullptr;
        while (c || !st.empty()) {
            if (c) { st.push_back(c); c = c->left; }
            else {
                TreeNode* t = st.back();
                if (t->right && last != t->right) c = t->right;
                else { o.push_back(t); last = t; st.pop_back(); }
            }
        }
        return o;
    }
    NodeArray levelOrder() const {
        NodeArray q;
        if (root) q.push_back(root);
        for (size_t i = 0; i < q.size(); ++i) {
            if (q[i]->left) q.push_back(q[i]->left);
            if (q[i]->right) q.push_back(q[i]->right);
        }
        return q;
    }
    static IntArray values(const NodeArray& v) {
        IntArray o; for (size_t i = 0; i < v.size(); ++i) o.push_back(v[i]->value); return o;
    }

    // ---- structure queries
    static int heightOf(const TreeNode* n) { return n ? 1 + maxi(heightOf(n->left), heightOf(n->right)) : 0; }
    int height() const { return heightOf(root); }
    int diameter() const { int best = 0; dia_(root, best); return best; }
    static TreeNode* lca(TreeNode* n, TreeNode* a, TreeNode* b) {
        if (!n || n == a || n == b) return n;
        TreeNode* l = lca(n->left, a, b); TreeNode* r = lca(n->right, a, b);
        return (l && r) ? n : (l ? l : r);
    }
    TreeNode* lca(TreeNode* a, TreeNode* b) const { return lca(root, a, b); }
    NodeArray pathTo(TreeNode* x) const {          // root-to-node path (uses parent pointers)
        NodeArray p;
        for (TreeNode* c = x; c; c = c->parent) p.push_back(c);
        p.reverse();
        return p;
    }
    void mirror() { mir_(root); }
    static bool isSameTree(const TreeNode* a, const TreeNode* b) {
        if (!a || !b) return a == b;
        return a->value == b->value && isSameTree(a->left, b->left) && isSameTree(a->right, b->right);
    }
    static bool isMirror(const TreeNode* a, const TreeNode* b) {
        if (!a || !b) return a == b;
        return a->value == b->value && isMirror(a->left, b->right) && isMirror(a->right, b->left);
    }
    bool isSymmetric() const { return !root || isMirror(root->left, root->right); }

    // ---- reconstruction (values must be distinct). Lookup is a linear scan: O(n^2), no map needed.
    bool buildPreIn(const IntArray& pre, const IntArray& in) {
        clear();
        if (pre.size() != in.size()) return false;
        size_t p = 0; bool ok = true;
        root = bpi(pre, in, p, 0, (int)in.size() - 1, ok, nullptr);
        if (!ok || p != pre.size()) { clear(); return false; }
        recompute(); return true;
    }
    bool buildPostIn(const IntArray& post, const IntArray& in) {
        clear();
        if (post.size() != in.size()) return false;
        int p = (int)post.size() - 1; bool ok = true;
        root = bpo(post, in, p, 0, (int)in.size() - 1, ok, nullptr);
        if (!ok || p != -1) { clear(); return false; }
        recompute(); return true;
    }

    // ---- save / load: preorder with '#' null markers, e.g. "50 30 # # 70 60 # # #"
    std::string serialize() const { std::string s; ser_(root, s); return s; }
    bool deserialize(const std::string& s) {
        clear();
        size_t pos = 0; bool ok = true;
        root = des_(s, pos, nullptr, ok);
        std::string extra;
        if (ok && nextTok(s, pos, extra)) ok = false;
        if (!ok) { clear(); return false; }
        recompute(); return true;                // AVL height & size are recomputed, never stored
    }

protected:
    static void pre_(TreeNode* n, NodeArray& o) { if (!n) return; o.push_back(n); pre_(n->left, o); pre_(n->right, o); }
    static void in_(TreeNode* n, NodeArray& o) { if (!n) return; in_(n->left, o); o.push_back(n); in_(n->right, o); }
    static void post_(TreeNode* n, NodeArray& o) { if (!n) return; post_(n->left, o); post_(n->right, o); o.push_back(n); }
    static int dia_(const TreeNode* n, int& best) {
        if (!n) return 0;
        int l = dia_(n->left, best), r = dia_(n->right, best);
        best = maxi(best, l + r);
        return 1 + maxi(l, r);
    }
    static void mir_(TreeNode* n) { if (!n) return; swp(n->left, n->right); mir_(n->left); mir_(n->right); }
    static int indexOf(const IntArray& in, int v, int l, int r) {
        for (int i = l; i <= r; ++i) if (in[i] == v) return i;
        return -1;
    }
    TreeNode* bpi(const IntArray& pre, const IntArray& in, size_t& p, int l, int r, bool& ok, TreeNode* par) {
        if (l > r) return nullptr;
        if (p >= pre.size()) { ok = false; return nullptr; }
        int v = pre[p++], m = indexOf(in, v, l, r);
        if (m < 0) { ok = false; return nullptr; }
        TreeNode* n = makeNode(v); n->parent = par;
        n->left = bpi(pre, in, p, l, m - 1, ok, n);
        n->right = bpi(pre, in, p, m + 1, r, ok, n);
        return n;
    }
    TreeNode* bpo(const IntArray& post, const IntArray& in, int& p, int l, int r, bool& ok, TreeNode* par) {
        if (l > r) return nullptr;
        if (p < 0) { ok = false; return nullptr; }
        int v = post[p--], m = indexOf(in, v, l, r);
        if (m < 0) { ok = false; return nullptr; }
        TreeNode* n = makeNode(v); n->parent = par;
        n->right = bpo(post, in, p, m + 1, r, ok, n);   // postorder is left,right,root -> read right first
        n->left = bpo(post, in, p, l, m - 1, ok, n);
        return n;
    }
    static void ser_(const TreeNode* n, std::string& s) {
        if (!s.empty()) s += ' ';
        if (!n) { s += '#'; return; }
        s += std::to_string(n->value); ser_(n->left, s); ser_(n->right, s);
    }
    TreeNode* des_(const std::string& s, size_t& pos, TreeNode* par, bool& ok) {
        std::string t;
        if (!ok || !nextTok(s, pos, t)) { ok = false; return nullptr; }
        if (t == "#") return nullptr;
        long long v = 0;
        if (!parseInt(t, v)) { ok = false; return nullptr; }
        TreeNode* n = makeNode((int)v); n->parent = par;
        n->left = des_(s, pos, n, ok);
        n->right = des_(s, pos, n, ok);
        return n;
    }
};
// ===== END OF CONCEPT 6: Binary Tree =======================================


// ==========================================================================
// DATA STRUCTURE CONCEPT 7: Binary Search Tree (BST)
// Ordered tree: insert, delete (3 cases), search, min/max, successor/predecessor, range query, k-th smallest.
// ==========================================================================
class BST : public BinaryTree {
public:
    // insert: rejects duplicates (returns false, emits COMPARE with result 0)
    bool insert(int k) {
        bool ok = false;
        root = ins(root, k, nullptr, ok);
        root->parent = nullptr;
        return ok;
    }
    bool erase(int k) {                         // three delete cases; returns false if key missing
        bool found = false;
        root = del(root, k, found);
        if (root) root->parent = nullptr;
        return found;
    }
    TreeNode* search(int k) {
        TreeNode* n = root;
        while (n) {
            log.add(Ev::VISIT, n->id);
            int r = k < n->value ? -1 : (k > n->value ? 1 : 0);
            log.add(Ev::COMPARE, n->id, k, r); ++compares;
            if (r == 0) return n;
            n = r < 0 ? n->left : n->right;
        }
        return nullptr;
    }
    static TreeNode* findMin(TreeNode* n) { while (n && n->left) n = n->left; return n; }
    static TreeNode* findMax(TreeNode* n) { while (n && n->right) n = n->right; return n; }
    TreeNode* successor(int k) const {          // top-down: smallest key > k
        TreeNode *n = root, *s = nullptr;
        while (n) { if (k < n->value) { s = n; n = n->left; } else n = n->right; }
        return s;
    }
    TreeNode* predecessor(int k) const {        // top-down: largest key < k
        TreeNode *n = root, *s = nullptr;
        while (n) { if (k > n->value) { s = n; n = n->right; } else n = n->left; }
        return s;
    }
    NodeArray rangeQuery(int lo, int hi) {   // inorder with pruning
        NodeArray out; rq(root, lo, hi, out); return out;
    }
    TreeNode* kthSmallest(int k) const {        // plain BST version: inorder counter, O(n)
        NodeArray st; TreeNode* c = root; int cnt = 0;
        while (c || !st.empty()) {
            while (c) { st.push_back(c); c = c->left; }
            c = st.back(); st.pop_back();
            if (++cnt == k) return c;
            c = c->right;
        }
        return nullptr;
    }
    TreeNode* lcaBST(int a, int b) const {
        TreeNode* n = root;
        while (n) {
            if (a < n->value && b < n->value) n = n->left;
            else if (a > n->value && b > n->value) n = n->right;
            else return n;
        }
        return nullptr;
    }

protected:
    virtual TreeNode* fix(TreeNode* n) { return n; }     // AVLTree overrides: update + rebalance
    TreeNode* ins(TreeNode* n, int k, TreeNode* par, bool& ok) {
        if (!n) {
            TreeNode* m = makeNode(k); m->parent = par;
            log.add(Ev::INSERT, m->id, par ? par->id : 0, par ? (k < par->value ? 0 : 1) : -1);
            ok = true; return m;
        }
        log.add(Ev::VISIT, n->id); ++compares;
        if (k < n->value) {
            log.add(Ev::COMPARE, n->id, k, -1);
            n->left = ins(n->left, k, n, ok); n->left->parent = n;
        } else if (k > n->value) {
            log.add(Ev::COMPARE, n->id, k, 1);
            n->right = ins(n->right, k, n, ok); n->right->parent = n;
        } else { log.add(Ev::COMPARE, n->id, k, 0); return n; }   // duplicate
        return fix(n);
    }
    TreeNode* del(TreeNode* n, int k, bool& found) {
        if (!n) return nullptr;
        log.add(Ev::VISIT, n->id);
        if (k < n->value) { n->left = del(n->left, k, found); if (n->left) n->left->parent = n; }
        else if (k > n->value) { n->right = del(n->right, k, found); if (n->right) n->right->parent = n; }
        else {
            found = true;
            if (!n->left || !n->right) {                         // case 1 (leaf) and case 2 (one child)
                TreeNode* c = n->left ? n->left : n->right;
                log.add(Ev::UNLINK, n->id, n->parent ? n->parent->id : 0,
                        n->parent ? (n->parent->left == n ? 0 : 1) : -1);
                if (c) c->parent = n->parent;
                delete n;
                return c;
            }
            TreeNode* s = findMin(n->right);                     // case 3: inorder successor
            log.add(Ev::HIGHLIGHT_SUBTREE, s->id, H_RESULT);
            log.add(Ev::SWAP_VALUE, n->id, s->id, n->value, s->value);
            n->value = s->value;
            n->right = del(n->right, s->value, found);
            if (n->right) n->right->parent = n;
        }
        return fix(n);
    }
    void rq(TreeNode* n, int lo, int hi, NodeArray& o) {
        if (!n) return;
        log.add(Ev::VISIT, n->id);
        if (n->value > lo) rq(n->left, lo, hi, o);
        else if (n->left) log.add(Ev::HIGHLIGHT_SUBTREE, n->left->id, H_SKIPPED);
        if (n->value >= lo && n->value <= hi) { o.push_back(n); log.add(Ev::HIGHLIGHT_SUBTREE, n->id, H_RESULT); }
        if (n->value < hi) rq(n->right, lo, hi, o);
        else if (n->right) log.add(Ev::HIGHLIGHT_SUBTREE, n->right->id, H_SKIPPED);
    }
};
// ===== END OF CONCEPT 7: Binary Search Tree (BST) ==========================


// ==========================================================================
// DATA STRUCTURE CONCEPT 8: AVL Tree (self-balancing BST)
// BST + height/size per node, LL/RR/LR/RL rotations, rank / k-th in O(log n).
// ==========================================================================
class AVLTree : public BST {
public:
    bool autoBalance = true;                    // false = the player repairs the tree by hand
    long rotations = 0;                         // primitive rotations performed (benchmarks)

    TreeNode* makeNode(int v) override { return new AVLNode(nextId++, v); }
    static AVLNode* A(TreeNode* n) { return static_cast<AVLNode*>(n); }
    static int h(const TreeNode* n) { return n ? static_cast<const AVLNode*>(n)->height : 0; }
    static int sz(const TreeNode* n) { return n ? static_cast<const AVLNode*>(n)->size : 0; }
    static int balanceFactor(const TreeNode* n) { return n ? h(n->left) - h(n->right) : 0; }

    void update(TreeNode* n) {
        AVLNode* a = A(n);
        int nh = 1 + maxi(h(n->left), h(n->right)), ns = 1 + sz(n->left) + sz(n->right);
        if (nh != a->height) { log.add(Ev::UPDATE_HEIGHT, n->id, a->height, nh); a->height = nh; }
        if (ns != a->size) { log.add(Ev::UPDATE_SIZE, n->id, a->size, ns); a->size = ns; }
    }
    TreeNode* rotateRight(TreeNode* y) {        // primitive: y->left becomes the new subtree root
        TreeNode* x = y->left;
        y->left = x->right; if (x->right) x->right->parent = y;
        x->right = y; x->parent = y->parent; y->parent = x;
        update(y); update(x); ++rotations; return x;
    }
    TreeNode* rotateLeft(TreeNode* x) {
        TreeNode* y = x->right;
        x->right = y->left; if (y->left) y->left->parent = x;
        y->left = x; y->parent = x->parent; x->parent = y;
        update(x); update(y); ++rotations; return y;
    }
    TreeNode* rebalance(TreeNode* n) {          // chooses LL, RR, LR or RL (BF 0 on heavy child -> single)
        int bf = balanceFactor(n);
        if (bf > 1) {
            if (balanceFactor(n->left) >= 0) { log.add(Ev::ROTATE, LL, n->id); return rotateRight(n); }
            log.add(Ev::ROTATE, LR, n->id);
            n->left = rotateLeft(n->left); n->left->parent = n;
            return rotateRight(n);
        }
        if (bf < -1) {
            if (balanceFactor(n->right) <= 0) { log.add(Ev::ROTATE, RR, n->id); return rotateLeft(n); }
            log.add(Ev::ROTATE, RL, n->id);
            n->right = rotateRight(n->right); n->right->parent = n;
            return rotateLeft(n);
        }
        return n;
    }
    // Manual rotation for the player / sandbox: rotate the subtree rooted at n.
    bool rotateAt(TreeNode* n, bool left) {
        if (!n || (left ? !n->right : !n->left)) return false;
        TreeNode* p = n->parent;
        log.add(Ev::ROTATE, left ? RR : LL, n->id);
        TreeNode* r = left ? rotateLeft(n) : rotateRight(n);
        r->parent = p;
        if (!p) root = r; else if (p->left == n) p->left = r; else p->right = r;
        for (TreeNode* q = p; q; q = q->parent) update(q);
        return true;
    }
    TreeNode* kth(int k) const {                // k-th smallest using subtree sizes, O(log n)
        TreeNode* n = root;
        while (n) {
            int l = sz(n->left);
            if (k == l + 1) return n;
            if (k <= l) n = n->left; else { k -= l + 1; n = n->right; }
        }
        return nullptr;
    }
    int rank(int key) const {                   // number of keys <= key
        int r = 0; const TreeNode* n = root;
        while (n) { if (key < n->value) n = n->left; else { r += sz(n->left) + 1; n = n->right; } }
        return r;
    }
    int countInRange(int lo, int hi) const { return rank(hi) - rank(lo - 1); }
    bool isBalanced() const { return balCheck(root); }
    void recompute() override {
        bool e = log.enabled; log.enabled = false; rec(root); log.enabled = e;
    }

protected:
    TreeNode* fix(TreeNode* n) override {
        update(n);
        if (!autoBalance) { int bf = balanceFactor(n); if (bf > 1 || bf < -1) log.add(Ev::BALANCE_ALERT, n->id, bf); return n; }
        return rebalance(n);
    }
    void rec(TreeNode* n) { if (!n) return; rec(n->left); rec(n->right); update(n); }
    static bool balCheck(const TreeNode* n) {
        if (!n) return true;
        int b = balanceFactor(n);
        return b >= -1 && b <= 1 && balCheck(n->left) && balCheck(n->right);
    }
};
// ===== END OF CONCEPT 8: AVL Tree (self-balancing BST) =====================


// ==========================================================================
// DATA STRUCTURE CONCEPT 9: Max Heap + Heap Sort
// Array-based complete binary tree: parent=(i-1)/2, children 2i+1 and 2i+2; siftUp, siftDown, build, extractMax, heap sort.
// ==========================================================================
// Zero-based array: parent = (i-1)/2, left = 2i+1, right = 2i+2.
// Active heap = a[0..heapSize-1]; sorted region = a[heapSize..end] (ascending).
class MaxHeap {
public:
    IntArray a;
    int heapSize = 0;
    EventLog log;
    long comparisons = 0, swaps = 0;

    MaxHeap() = default;
    explicit MaxHeap(const IntArray& v) : a(v), heapSize((int)v.size()) {}
    static int parent(int i) { return (i - 1) / 2; }
    static int leftOf(int i) { return 2 * i + 1; }
    static int rightOf(int i) { return 2 * i + 2; }

    void swapAt(int i, int j) {
        if (i == j) return;
        log.add(Ev::HEAP_SWAP, i, j, a[i], a[j]);
        swp(a[i], a[j]); ++swaps;
    }
    void siftDown(int i, int n) {               // also called heapify(i)
        log.add(Ev::HEAPIFY_START, i, n);
        for (;;) {
            int l = leftOf(i), r = rightOf(i), m = i;
            if (l < n) { ++comparisons; if (a[l] > a[m]) m = l; }
            if (r < n) { ++comparisons; if (a[r] > a[m]) m = r; }
            if (m == i) break;
            swapAt(i, m); i = m;
        }
        log.add(Ev::HEAPIFY_DONE, i, n);
    }
    void heapify(int i) { siftDown(i, heapSize); }
    void siftUp(int i) {
        while (i > 0) {
            int p = parent(i); ++comparisons;
            if (a[i] <= a[p]) break;
            swapAt(i, p); i = p;
        }
    }
    void buildMaxHeap() {                       // bottom-up construction, O(n)
        log.add(Ev::HEAP_BUILD, heapSize);
        for (int i = heapSize / 2 - 1; i >= 0; --i) siftDown(i, heapSize);
    }
    void buildMaxHeap(const IntArray& A) { a = A; heapSize = (int)A.size(); buildMaxHeap(); }
    bool insert(int v) {                        // only while no sorted region exists
        if (heapSize != (int)a.size()) return false;
        a.push_back(v);
        log.add(Ev::HEAP_SIZE_CHANGE, heapSize, heapSize + 1);
        ++heapSize; siftUp(heapSize - 1); return true;
    }
    // Removes and returns the maximum. restore=false leaves the heap broken for the player to repair.
    // Returns -1 on an empty heap (no exceptions used).
    int extractMax(bool restore = true) {
        if (heapSize <= 0) return -1;
        int mx = a[0], old = heapSize;
        log.add(Ev::EXTRACT_MAX, mx, 0, old);
        swapAt(0, old - 1);
        --heapSize;
        log.add(Ev::HEAP_SIZE_CHANGE, old, heapSize);
        log.add(Ev::MARK_SORTED, heapSize, mx);
        if (restore && heapSize > 1) siftDown(0, heapSize);
        return mx;
    }
    void heapSort() {                           // ascending result in a[]
        buildMaxHeap();
        while (heapSize > 0) extractMax();
        log.add(Ev::HEAP_SORT_COMPLETE, (int)a.size());
    }
    static void heapSort(IntArray& A) { MaxHeap h(A); h.log.enabled = false; h.heapSort(); A = h.a; }
    bool isMaxHeap() const {
        for (int i = 1; i < heapSize; ++i) if (a[parent(i)] < a[i]) return false;
        return true;
    }
    // save/load: "<size> <active> v0 v1 ..."
    std::string serialize() const {
        std::string s = std::to_string(a.size()) + " " + std::to_string(heapSize);
        for (size_t i = 0; i < a.size(); ++i) s += " " + std::to_string(a[i]);
        return s;
    }
    bool deserialize(const std::string& s) {
        size_t pos = 0; std::string t; long long n, act;
        if (!nextTok(s, pos, t) || !parseInt(t, n)) return false;
        if (!nextTok(s, pos, t) || !parseInt(t, act)) return false;
        if (n < 0 || act < 0 || act > n) return false;
        IntArray v;
        for (long long i = 0; i < n; ++i) {
            long long x;
            if (!nextTok(s, pos, t) || !parseInt(t, x)) return false;
            v.push_back((int)x);
        }
        if (nextTok(s, pos, t)) return false;
        a = v; heapSize = (int)act; return true;
    }
};
// ===== END OF CONCEPT 9: Max Heap + Heap Sort ==============================


// ==========================================================================
// DATA STRUCTURE CONCEPT 10: Stack (SnapshotStack, LIFO)
// Push a saved state before each action, pop to undo.
// ==========================================================================
struct SnapshotStack {
    StrArray s;
    void push(const std::string& x) { s.push_back(x); }
    bool pop(std::string& out) { if (s.empty()) return false; out = s.back(); s.pop_back(); return true; }
};
// ===== END OF CONCEPT 10: Stack (SnapshotStack, LIFO) =======================

}  // namespace vh
