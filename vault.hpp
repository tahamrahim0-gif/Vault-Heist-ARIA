// vault.hpp - Vault Heist model layer (no GUI code).
// The data structures now live in DS.hpp; this file keeps the random-number helper and the Validator.
#pragma once
#include <string>
#include "DS.hpp"

namespace vh {

// ---------------------------------------------------------------- seeded random numbers (own LCG)
struct Rng {
    unsigned long long s;
    explicit Rng(unsigned long long seed = 1) : s(seed * 6364136223846793005ULL + 1442695040888963407ULL) { next(); }
    unsigned int next() { s = s * 6364136223846793005ULL + 1442695040888963407ULL; return (unsigned int)(s >> 33); }
    int range(int lo, int hi) { return lo + (int)(next() % (unsigned)(hi - lo + 1)); }   // inclusive
};
inline void shuffleInts(IntArray& v, Rng& r) {
    for (size_t i = v.size(); i > 1; --i) { size_t j = r.next() % i; swp(v[i - 1], v[j]); }
}

// ---------------------------------------------------------------- Validator (spec 5.6)
struct Validator {
    // Returns a list of problems (empty = valid).
    static StrArray tree(const BinaryTree& t, bool bst, bool avl) {
        StrArray err;
        NodeArray st;
        SizeArray addr;                        // node addresses, sorted by our own heap sort
        if (t.root) st.push_back(t.root);
        while (!st.empty()) {                    // no cycles / no shared nodes
            TreeNode* n = st.back(); st.pop_back();
            addr.push_back(reinterpret_cast<size_t>(n));
            if (addr.size() > 5000000) { err.push_back("cycle detected"); return err; }
            if (n->left) st.push_back(n->left);
            if (n->right) st.push_back(n->right);
        }
        sortSizes(addr);
        for (size_t i = 0; i + 1 < addr.size(); ++i)
            if (addr[i] == addr[i + 1]) { err.push_back("shared node (node count != traversal count)"); return err; }
        if (t.root && t.root->parent) err.push_back("root has a parent");
        check(t.root, nullptr, false, 0, false, 0, bst, avl, err);
        return err;
    }
    static StrArray heap(const MaxHeap& h) {
        StrArray err;
        if (h.heapSize < 0 || h.heapSize > (int)h.a.size()) { err.push_back("bad active heap size"); return err; }
        for (int i = 1; i < h.heapSize; ++i)
            if (h.a[MaxHeap::parent(i)] < h.a[i]) err.push_back("heap property violated at index " + std::to_string(i));
        for (int i = h.heapSize; i + 1 < (int)h.a.size(); ++i)
            if (h.a[i] > h.a[i + 1]) err.push_back("sorted region not ascending at index " + std::to_string(i));
        if (h.heapSize > 0 && h.heapSize < (int)h.a.size() && h.a[0] > h.a[h.heapSize])
            err.push_back("active maximum exceeds sorted region");
        return err;
    }
private:
    // our own in-place heap sort for size_t arrays (replaces std::sort)
    static void sinkS(SizeArray& v, size_t i, size_t n) {
        for (;;) {
            size_t l = 2 * i + 1, r = 2 * i + 2, m = i;
            if (l < n && v[l] > v[m]) m = l;
            if (r < n && v[r] > v[m]) m = r;
            if (m == i) break;
            swp(v[i], v[m]); i = m;
        }
    }
    static void sortSizes(SizeArray& v) {
        size_t n = v.size();
        for (size_t i = n / 2; i > 0; --i) sinkS(v, i - 1, n);
        for (size_t e = n; e > 1; --e) { swp(v[0], v[e - 1]); sinkS(v, 0, e - 1); }
    }
    struct R { int h, s; };
    static R check(TreeNode* n, TreeNode* par, bool hasLo, int lo, bool hasHi, int hi, bool bst, bool avl,
                   StrArray& err) {
        if (!n) return {0, 0};
        std::string k = std::to_string(n->value);
        if (n->parent != par) err.push_back("bad parent pointer at " + k);
        if (bst && ((hasLo && n->value <= lo) || (hasHi && n->value >= hi))) err.push_back("BST order violated at " + k);
        R l = check(n->left, n, hasLo, lo, true, n->value, bst, avl, err);
        R r = check(n->right, n, true, n->value, hasHi, hi, bst, avl, err);
        R me{1 + maxi(l.h, r.h), 1 + l.s + r.s};
        if (avl) {
            AVLNode* a = dynamic_cast<AVLNode*>(n);
            if (!a) err.push_back("not an AVLNode at " + k);
            else {
                if (a->height != me.h) err.push_back("stored height wrong at " + k);
                if (a->size != me.s) err.push_back("stored size wrong at " + k);
            }
            if (l.h - r.h > 1 || r.h - l.h > 1) err.push_back("|balance factor| > 1 at " + k);
        }
        return me;
    }
};

}  // namespace vh
