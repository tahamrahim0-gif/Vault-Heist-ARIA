// bench.cpp - Section 10 benchmarks. Model only: no GUI, event recording switched off (log.enabled = false).
// Build: g++ -std=c++17 -O2 bench.cpp -o bench      Run: ./bench > bench_results.txt
#include "vault.hpp"
#include <chrono>
#include <cstdio>
using namespace vh;

static double nowMs() { return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now().time_since_epoch()).count(); }

static IntArray randomPerm(int n, unsigned seed) { IntArray v; for (int i = 1; i <= n; ++i) v.push_back(i); Rng r(seed); shuffleInts(v, r); return v; }
static IntArray sortedKeys(int n) { IntArray v; for (int i = 1; i <= n; ++i) v.push_back(i); return v; }
static IntArray reverseKeys(int n) { IntArray v; for (int i = n; i >= 1; --i) v.push_back(i); return v; }
static IntArray dupKeys(int n, unsigned seed) { IntArray v; Rng r(seed); for (int i = 0; i < n; ++i) v.push_back(r.range(1, 10)); return v; }
static IntArray makeInput(int kind, int n) { return kind == 0 ? randomPerm(n, 7) : kind == 1 ? sortedKeys(n) : kind == 2 ? reverseKeys(n) : dupKeys(n, 7); }
static const char* kindName(int k) { return k == 0 ? "random" : k == 1 ? "sorted" : k == 2 ? "reverse-sorted" : "duplicate-heavy"; }

// ---- other sorting algorithms from the course (own code) for the comparison table
struct SortStat { long cmp = 0, swaps = 0; };
static void insertionSort(IntArray& a, SortStat& s) {
    for (size_t i = 1; i < a.size(); ++i) { int k = a[i]; long j = (long)i - 1;
        while (j >= 0) { ++s.cmp; if (a[j] <= k) break; a[j + 1] = a[j]; ++s.swaps; --j; } a[j + 1] = k; }
}
static void mergeRec(IntArray& a, IntArray& tmp, int l, int r, SortStat& s) {
    if (r - l < 1) return; int m = (l + r) / 2; mergeRec(a, tmp, l, m, s); mergeRec(a, tmp, m + 1, r, s);
    int i = l, j = m + 1, k = l;
    while (i <= m && j <= r) { ++s.cmp; if (a[i] <= a[j]) tmp[k++] = a[i++]; else tmp[k++] = a[j++]; ++s.swaps; }
    while (i <= m) { tmp[k++] = a[i++]; ++s.swaps; } while (j <= r) { tmp[k++] = a[j++]; ++s.swaps; }
    for (k = l; k <= r; ++k) a[k] = tmp[k];
}
static void mergeSort(IntArray& a, SortStat& s) { IntArray tmp(a.size(), 0); mergeRec(a, tmp, 0, (int)a.size() - 1, s); }
static void quickRec(IntArray& a, int l, int r, SortStat& s) {            // iterative on the larger half -> no deep recursion
    while (l < r) { int p = a[(l + r) / 2], i = l, j = r;
        while (i <= j) { while (++s.cmp, a[i] < p) ++i; while (++s.cmp, a[j] > p) --j; if (i <= j) { swp(a[i], a[j]); ++s.swaps; ++i; --j; } }
        if (j - l < r - i) { quickRec(a, l, j, s); l = i; } else { quickRec(a, i, r, s); r = j; } }
}
static void quickSort(IntArray& a, SortStat& s) { quickRec(a, 0, (int)a.size() - 1, s); }
static bool isSorted(const IntArray& a) { for (size_t i = 1; i < a.size(); ++i) if (a[i - 1] > a[i]) return false; return true; }

int main() {
    const int NS[3] = {100, 1000, 10000};
    std::printf("=== 1. Height comparison (final height, nodes counted) ===\n%-8s %-16s %8s %8s\n", "n", "input", "BST", "AVL");
    for (int ni = 0; ni < 3; ++ni) for (int kind = 0; kind < 3; ++kind) {
        int n = NS[ni]; IntArray in = makeInput(kind, n); if (kind == 2) continue;
        BST b; b.log.enabled = false; AVLTree a; a.log.enabled = false;
        for (size_t i = 0; i < in.size(); ++i) { b.insert(in[i]); a.insert(in[i]); }
        std::printf("%-8d %-16s %8d %8d\n", n, kindName(kind), b.height(), a.height());
    }

    std::printf("\n=== 2. Search cost (10,000 random searches, same keys) ===\n%-8s %-16s %-6s %12s %12s\n", "n", "input", "tree", "avg cmp", "time ms");
    for (int ni = 0; ni < 3; ++ni) for (int kind = 0; kind < 2; ++kind) {
        int n = NS[ni]; IntArray in = makeInput(kind, n);
        if (kind == 1 && n > 1000) continue;                          // sorted BST at n=10,000 is a 10,000-deep chain: skipped to keep runtime sane
        BST b; b.log.enabled = false; AVLTree a; a.log.enabled = false;
        for (size_t i = 0; i < in.size(); ++i) { b.insert(in[i]); a.insert(in[i]); }
        for (int t = 0; t < 2; ++t) {
            BST& tr = t == 0 ? (BST&)b : (BST&)a; tr.compares = 0; Rng r(99); double t0 = nowMs();
            for (int q = 0; q < 10000; ++q) tr.search(r.range(1, n));
            std::printf("%-8d %-16s %-6s %12.2f %12.3f\n", n, kindName(kind), t == 0 ? "BST" : "AVL", tr.compares / 10000.0, nowMs() - t0);
        }
    }

    std::printf("\n=== 3. AVL rotation count (insert then delete all) ===\n%-8s %-10s %14s %14s %14s\n", "n", "input", "rot/insert", "rot/delete", "max rot/delete");
    for (int ni = 0; ni < 3; ++ni) for (int kind = 0; kind < 2; ++kind) {
        int n = NS[ni]; IntArray in = makeInput(kind, n); AVLTree a; a.log.enabled = false;
        for (size_t i = 0; i < in.size(); ++i) a.insert(in[i]);
        long ins = a.rotations, maxDel = 0, delTotal = 0; IntArray order = randomPerm(n, 5);
        for (size_t i = 0; i < order.size(); ++i) { long before = a.rotations; a.erase(order[i]); long d = a.rotations - before; delTotal += d; if (d > maxDel) maxDel = d; }
        std::printf("%-8d %-10s %14.3f %14.3f %14ld\n", n, kind == 0 ? "random" : "sorted", (double)ins / n, (double)delTotal / n, maxDel);
    }

    std::printf("\n=== 4. Order statistics: 1,000 kth queries, AVL kth() vs BST inorder scan ===\n%-8s %14s %14s\n", "n", "AVL ms", "BST ms");
    for (int ni = 0; ni < 2; ++ni) {
        int n = NS[ni]; IntArray in = randomPerm(n, 3); BST b; b.log.enabled = false; AVLTree a; a.log.enabled = false;
        for (size_t i = 0; i < in.size(); ++i) { b.insert(in[i]); a.insert(in[i]); }
        Rng r(4); double t0 = nowMs(); long sink = 0; for (int q = 0; q < 1000; ++q) sink += a.kth(r.range(1, n))->value; double ta = nowMs() - t0;
        Rng r2(4); t0 = nowMs(); for (int q = 0; q < 1000; ++q) sink += b.kthSmallest(r2.range(1, n))->value; double tb = nowMs() - t0;
        std::printf("%-8d %14.3f %14.3f%s\n", n, ta, tb, sink == 0 ? " (!)" : "");
    }

    std::printf("\n=== 5. Heap construction (bottom-up) ===\n%-8s %-16s %10s %12s %12s %10s\n", "n", "input", "swaps", "comparisons", "swaps/n", "time ms");
    for (int ni = 0; ni < 3; ++ni) for (int kind = 0; kind < 3; ++kind) {
        int n = NS[ni]; IntArray in = makeInput(kind, n); MaxHeap h; h.log.enabled = false; double t0 = nowMs(); h.buildMaxHeap(in);
        std::printf("%-8d %-16s %10ld %12ld %12.3f %10.3f%s\n", n, kindName(kind), h.swaps, h.comparisons, (double)h.swaps / n, nowMs() - t0, h.isMaxHeap() ? "" : "  NOT A HEAP");
    }

    std::printf("\n=== 6. Heap Sort (n log n) ===\n%-8s %-16s %12s %12s %12s %10s\n", "n", "input", "comparisons", "swaps", "cmp/(n lg n)", "time ms");
    for (int ni = 0; ni < 3; ++ni) for (int kind = 0; kind < 4; ++kind) {
        int n = NS[ni]; IntArray in = makeInput(kind, n); MaxHeap h(in); h.log.enabled = false; double t0 = nowMs(); h.heapSort(); double ms = nowMs() - t0;
        double lg = 0; for (int x = n; x > 1; x >>= 1) lg += 1;
        std::printf("%-8d %-16s %12ld %12ld %12.3f %10.3f%s\n", n, kindName(kind), h.comparisons, h.swaps, h.comparisons / (n * lg), ms, isSorted(h.a) ? "" : "  NOT SORTED");
    }

    std::printf("\n=== 7. Sorting comparison (n = 10,000, random input; aux = extra memory) ===\n%-14s %10s %12s %12s %-14s\n", "algorithm", "time ms", "comparisons", "swaps/moves", "aux space");
    {
        IntArray base = randomPerm(10000, 11); SortStat s; IntArray v; double t0;
        v = base; s = SortStat(); t0 = nowMs(); insertionSort(v, s); std::printf("%-14s %10.3f %12ld %12ld %-14s%s\n", "insertion", nowMs() - t0, s.cmp, s.swaps, "O(1)", isSorted(v) ? "" : " BAD");
        v = base; s = SortStat(); t0 = nowMs(); mergeSort(v, s);     std::printf("%-14s %10.3f %12ld %12ld %-14s%s\n", "merge", nowMs() - t0, s.cmp, s.swaps, "O(n)", isSorted(v) ? "" : " BAD");
        v = base; s = SortStat(); t0 = nowMs(); quickSort(v, s);     std::printf("%-14s %10.3f %12ld %12ld %-14s%s\n", "quick", nowMs() - t0, s.cmp, s.swaps, "O(log n) stack", isSorted(v) ? "" : " BAD");
        MaxHeap h(base); h.log.enabled = false; t0 = nowMs(); h.heapSort(); std::printf("%-14s %10.3f %12ld %12ld %-14s%s\n", "heap", nowMs() - t0, h.comparisons, h.swaps, "O(1)", isSorted(h.a) ? "" : " BAD");
    }
    return 0;
}
