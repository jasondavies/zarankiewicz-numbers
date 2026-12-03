// Reconstruct all missing lines from either side of a marked line.
#include <algorithm>
#include <array>
#include <bit>
#include <cstdint>
#include <functional>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

using Mask = unsigned;
using Lines = std::vector<Mask>;

// Generate every d-subset of {0..n-1} avoiding every triple contained in a pair of fixed lines.
struct SupportGenerator {
    static constexpr int max_n = 24;
    std::array<std::array<Mask, max_n>, max_n> forbidden{};
    const int n;
    const Mask all_bits;

    SupportGenerator(int n, const Lines& pairs) : n(n), all_bits((1u << n) - 1) {
        for (Mask both : pairs) {
            if (std::popcount(both) < 3) continue;
            for (Mask s = both; s; s &= s - 1) {
                int h = std::countr_zero(s);
                for (Mask t = s & (s - 1); t; t &= t - 1) {
                    int i = std::countr_zero(t);
                    forbidden[i][h] |= t & (t - 1);
                }
            }
        }
    }

    void visit(Mask pool, Mask chosen, int left, Mask marker, Lines& out) const {
        if (!left) {
            out.push_back(chosen | marker);
            return;
        }
        while (std::popcount(pool) >= left) {
            Mask bit = pool & -pool;
            pool ^= bit;
            int i = std::countr_zero(bit);
            Mask next = pool;
            for (Mask s = chosen; s; s &= s - 1)
                next &= ~forbidden[i][std::countr_zero(s)];
            visit(next, chosen | bit, left - 1, marker, out);
        }
    }

    Lines layer(int d, Mask marker) const {
        Lines out;
        if (d >= 0 && d <= n) visit(all_bits, 0u, d, marker, out);
        return out;
    }
};

void print_completion(const Lines& fixed) {
    std::cout << "completion";
    for (Mask line : fixed) std::cout << ' ' << line;
    std::cout << '\n';
}

inline void filter_pool(const Lines& fixed, Mask a, const Lines& pool, size_t start, Lines& next) {
    Mask hits[64];
    int nh = 0;
    for (Mask b : fixed) {
        Mask ab = a & b;
        if (std::popcount(ab) >= 3) hits[nh++] = ab;
    }
    next.clear();
    if (nh == 0) {
        next.insert(next.end(), pool.begin() + start, pool.end());
        return;
    }
    for (size_t j = start; j < pool.size(); ++j) {
        Mask p = pool[j];
        if (std::popcount(a & p) <= 2) {
            next.push_back(p);
            continue;
        }
        bool ok = true;
        for (int k = 0; k < nh; ++k) {
            if (std::popcount(hits[k] & p) > 2) { ok = false; break; }
        }
        if (ok) next.push_back(p);
    }
}

// Dynamic-width bitset + Tomita sequential-coloring solver for can_gain and choose.
// Precomputes pairwise compatibility against base_fixed once and uses independent-set
// coloring bounds in descending weight order to prune subtrees.
struct DynamicCliqueSolver {
    static constexpr int MAX_V = 65536;
    int V, W;
    const Lines& base_fixed;
    const Lines& lines;
    std::vector<int> weights;
    mutable std::vector<std::vector<uint64_t>> rows;

    DynamicCliqueSolver(const Lines& base, const Lines& pool, int baseline)
        : V(int(pool.size())), W((V + 63) / 64), base_fixed(base), lines(pool), weights(V), rows(V) {
        for (int i = 0; i < V; ++i) weights[i] = std::popcount(pool[i]) - baseline;
    }

    const uint64_t* get_row(int i) const {
        if (rows[i].empty()) {
            rows[i].assign(W, 0ULL);
            uint64_t* row_i = rows[i].data();
            Mask a = lines[i];
            Mask hits[64];
            int nh = 0;
            for (Mask b : base_fixed) {
                Mask ab = a & b;
                if (std::popcount(ab) >= 3) hits[nh++] = ab;
            }
            if (nh == 0) {
                for (int w = 0; w < W; ++w) row_i[w] = ~0ULL;
                if (V & 63) row_i[W - 1] = (1ULL << (V & 63)) - 1;
                row_i[i >> 6] &= ~(1ULL << (i & 63));
            } else {
                for (int j = 0; j < V; ++j) {
                    if (j == i) continue;
                    Mask p = lines[j];
                    bool ok = true;
                    if (std::popcount(a & p) > 2) {
                        for (int k = 0; k < nh; ++k) {
                            if (std::popcount(hits[k] & p) > 2) { ok = false; break; }
                        }
                    }
                    if (ok) row_i[j >> 6] |= 1ULL << (j & 63);
                }
            }
        }
        return rows[i].data();
    }

    inline void filter_added(std::vector<uint64_t>& next, const std::vector<int>& active_w,
                             Mask a, const Lines& added) const {
        if (added.empty()) return;
        Mask ahits[64];
        int nah = 0;
        for (Mask b : added) {
            Mask ab = a & b;
            if (std::popcount(ab) >= 3) ahits[nah++] = ab;
        }
        if (nah == 0) return;
        for (int w : active_w) {
            uint64_t bits = next[w];
            while (bits) {
                int bit = std::countr_zero(bits);
                bits &= bits - 1;
                int u = (w << 6) + bit;
                Mask p = lines[u];
                if (std::popcount(a & p) > 2) {
                    for (int h = 0; h < nah; ++h) {
                        if (std::popcount(ahits[h] & p) > 2) {
                            next[w] &= ~(1ULL << bit);
                            break;
                        }
                    }
                }
            }
        }
    }

    bool solve_gain(int slots, int gap) const {
        if (gap <= 0) return true;
        if (slots <= 0 || V == 0) return false;
        std::vector<uint64_t> cand(W, ~0ULL);
        if (V & 63) cand[W - 1] = (1ULL << (V & 63)) - 1;
        Lines added;
        added.reserve(slots);
        return dfs_gain(cand, added, slots, gap);
    }

    bool solve_choose(Lines& fixed_out, int left, int target, int floor) const {
        if (left == 0) return target == 0;
        if (V < left) return false;
        std::vector<uint64_t> cand(W, ~0ULL);
        if (V & 63) cand[W - 1] = (1ULL << (V & 63)) - 1;
        Lines added;
        added.reserve(left);
        if (dfs_choose(cand, added, left, target, floor)) {
            fixed_out.insert(fixed_out.end(), added.begin(), added.end());
            return true;
        }
        return false;
    }

    bool dfs_gain(std::vector<uint64_t> cand, Lines& added, int slots, int gap) const {
        if (gap <= 0) return true;
        if (slots <= 0) return false;

        std::vector<int> active_w;
        active_w.reserve(W);
        int cand_cnt = 0;
        for (int w = 0; w < W; ++w) {
            if (cand[w]) {
                active_w.push_back(w);
                cand_cnt += std::popcount(cand[w]);
            }
        }
        if (cand_cnt == 0) return false;

        const int thresh = (gap - 1) / slots;
        const int heavy_end = int(std::lower_bound(weights.begin(), weights.end(), thresh, std::greater<int>()) - weights.begin());
        if (heavy_end == 0) return false;
        const int hw = (heavy_end + 63) >> 6;
        const uint64_t last_hmask = (heavy_end & 63) ? ((1ULL << (heavy_end & 63)) - 1) : ~0ULL;

        std::vector<uint64_t> uncolored(hw, 0ULL);
        std::vector<int> h_active_w;
        h_active_w.reserve(hw);
        int h_cnt = 0;
        for (int w : active_w) {
            if (w >= hw) break;
            uint64_t bits = (w == hw - 1) ? (cand[w] & last_hmask) : cand[w];
            if (bits) {
                uncolored[w] = bits;
                h_active_w.push_back(w);
                h_cnt += std::popcount(bits);
            }
        }
        if (h_cnt == 0) return false;

        std::vector<int> color_verts, color_off, color_ex;
        color_verts.reserve(h_cnt);
        color_off.reserve(h_cnt + 1);
        color_ex.reserve(h_cnt);
        color_off.push_back(0);

        int start_idx = 0;
        std::vector<uint64_t> avail(hw, 0ULL);
        while (start_idx < int(h_active_w.size())) {
            int first = -1;
            while (start_idx < int(h_active_w.size())) {
                int w = h_active_w[start_idx];
                if (uncolored[w]) {
                    first = (w << 6) + std::countr_zero(uncolored[w]);
                    break;
                }
                ++start_idx;
            }
            if (first < 0) break;
            color_ex.push_back(weights[first] - thresh);

            for (int wi = start_idx; wi < int(h_active_w.size()); ++wi) {
                int w = h_active_w[wi];
                avail[w] = uncolored[w];
            }
            int ai = start_idx;
            while (ai < int(h_active_w.size())) {
                int w = h_active_w[ai];
                if (!avail[w]) { ++ai; continue; }
                int v = (w << 6) + std::countr_zero(avail[w]);
                uint64_t bit = 1ULL << (v & 63);
                uncolored[w] &= ~bit;
                avail[w] &= ~bit;
                const uint64_t* row_v = get_row(v);
                for (int wi = ai; wi < int(h_active_w.size()); ++wi) {
                    int ww = h_active_w[wi];
                    avail[ww] &= ~row_v[ww];
                }
                color_verts.push_back(v);
            }
            color_off.push_back(int(color_verts.size()));
        }

        const int ncolors = int(color_ex.size());
        const int need_ex = gap - slots * thresh;
        int top_ex = 0;
        for (int c = 0; c < std::min(ncolors, slots); ++c) top_ex += color_ex[c];
        if (top_ex < need_ex) return false;

        // Order colors in non-decreasing excess order (reverse of greedy order)
        // and vertices within each color in non-decreasing weight order so backward
        // branching tries highest-weight vertices first and prunes light prefixes.
        std::vector<int> pref(ncolors + 1, 0);
        for (int j = 0; j < ncolors; ++j) pref[j + 1] = pref[j] + color_ex[ncolors - 1 - j];

        std::vector<int> order, bound_after;
        order.reserve(h_cnt);
        bound_after.reserve(h_cnt);
        for (int j = 0; j < ncolors; ++j) {
            int c = ncolors - 1 - j;
            int top_s = pref[j] - pref[std::max(0, j - slots)];
            int top_sm1 = pref[j] - pref[std::max(0, j - (slots - 1))];
            for (int p = color_off[c + 1] - 1; p >= color_off[c]; --p) {
                int v = color_verts[p];
                order.push_back(v);
                bound_after.push_back(std::max(top_s, top_sm1 + (weights[v] - thresh)));
            }
        }

        std::vector<uint64_t> next(W, 0ULL);
        for (int k = int(order.size()) - 1; k >= 0; --k) {
            if (bound_after[k] < need_ex) break;
            int v = order[k];
            cand[v >> 6] &= ~(1ULL << (v & 63));
            int gv = weights[v];
            if (gv >= gap) return true;
            if (slots == 1) continue;

            const uint64_t* row_v = get_row(v);
            bool any = false;
            for (int w : active_w) {
                uint64_t nw = cand[w] & row_v[w];
                next[w] = nw;
                if (nw) any = true;
            }
            if (!any) continue;

            Mask a = lines[v];
            filter_added(next, active_w, a, added);
            added.push_back(a);
            bool ok = dfs_gain(next, added, slots - 1, gap - gv);
            added.pop_back();
            if (ok) return true;
        }
        return false;
    }

    bool dfs_choose(std::vector<uint64_t> cand, Lines& added, int left, int target, int floor) const {
        if (left == 0) return target == 0;
        int max_d = target - (left - 1) * floor;
        if (max_d < floor) return false;

        // Zero out prefix of vertices with weights[v] > max_d (weights[] is non-increasing).
        for (int v = 0; v < V && weights[v] > max_d; ++v)
            cand[v >> 6] &= ~(1ULL << (v & 63));

        std::vector<int> active_w;
        active_w.reserve(W);
        int cand_cnt = 0;
        for (int w = 0; w < W; ++w) {
            if (cand[w]) {
                active_w.push_back(w);
                cand_cnt += std::popcount(cand[w]);
            }
        }
        if (cand_cnt < left) return false;

        const int thresh = (target - 1) / left;
        const bool all_colored = (thresh < floor);
        const int heavy_end = all_colored
            ? V
            : int(std::lower_bound(weights.begin(), weights.end(), thresh, std::greater<int>()) - weights.begin());
        if (heavy_end == 0) return false;
        const int hw = (heavy_end + 63) >> 6;
        const uint64_t last_hmask = (heavy_end & 63) ? ((1ULL << (heavy_end & 63)) - 1) : ~0ULL;

        std::vector<uint64_t> uncolored(hw, 0ULL);
        std::vector<int> h_active_w;
        h_active_w.reserve(hw);
        int h_cnt = 0;
        for (int w : active_w) {
            if (w >= hw) break;
            uint64_t bits = (w == hw - 1) ? (cand[w] & last_hmask) : cand[w];
            if (bits) {
                uncolored[w] = bits;
                h_active_w.push_back(w);
                h_cnt += std::popcount(bits);
            }
        }
        if (h_cnt == 0) return false;

        std::vector<int> color_verts, color_off, color_ex;
        color_verts.reserve(h_cnt);
        color_off.reserve(h_cnt + 1);
        color_ex.reserve(h_cnt);
        color_off.push_back(0);

        int start_idx = 0;
        std::vector<uint64_t> avail(hw, 0ULL);
        while (start_idx < int(h_active_w.size())) {
            int first = -1;
            while (start_idx < int(h_active_w.size())) {
                int w = h_active_w[start_idx];
                if (uncolored[w]) {
                    first = (w << 6) + std::countr_zero(uncolored[w]);
                    break;
                }
                ++start_idx;
            }
            if (first < 0) break;
            color_ex.push_back(weights[first] - thresh);

            for (int wi = start_idx; wi < int(h_active_w.size()); ++wi) {
                int w = h_active_w[wi];
                avail[w] = uncolored[w];
            }
            int ai = start_idx;
            while (ai < int(h_active_w.size())) {
                int w = h_active_w[ai];
                if (!avail[w]) { ++ai; continue; }
                int v = (w << 6) + std::countr_zero(avail[w]);
                uint64_t bit = 1ULL << (v & 63);
                uncolored[w] &= ~bit;
                avail[w] &= ~bit;
                const uint64_t* row_v = get_row(v);
                for (int wi = ai; wi < int(h_active_w.size()); ++wi) {
                    int ww = h_active_w[wi];
                    avail[ww] &= ~row_v[ww];
                }
                color_verts.push_back(v);
            }
            color_off.push_back(int(color_verts.size()));
        }

        const int ncolors = int(color_ex.size());
        if (all_colored && ncolors < left) return false;
        const int need_ex = target - left * thresh;
        int top_ex = 0;
        for (int c = 0; c < std::min(ncolors, left); ++c) top_ex += color_ex[c];
        if (top_ex < need_ex) return false;

        std::vector<int> pref(ncolors + 1, 0);
        for (int j = 0; j < ncolors; ++j) pref[j + 1] = pref[j] + color_ex[ncolors - 1 - j];

        std::vector<int> order, col_count, bound_after;
        order.reserve(h_cnt);
        col_count.reserve(h_cnt);
        bound_after.reserve(h_cnt);
        for (int j = 0; j < ncolors; ++j) {
            int c = ncolors - 1 - j;
            int top_l = pref[j] - pref[std::max(0, j - left)];
            int top_lm1 = pref[j] - pref[std::max(0, j - (left - 1))];
            for (int p = color_off[c + 1] - 1; p >= color_off[c]; --p) {
                int v = color_verts[p];
                order.push_back(v);
                col_count.push_back(j + 1);
                int b = top_lm1 + (weights[v] - thresh);
                if (!all_colored || j >= left) {
                    if (top_l > b) b = top_l;
                }
                bound_after.push_back(b);
            }
        }

        std::vector<uint64_t> next(W, 0ULL);
        for (int k = int(order.size()) - 1; k >= 0; --k) {
            if ((all_colored && col_count[k] < left) || bound_after[k] < need_ex) break;
            int v = order[k];
            cand[v >> 6] &= ~(1ULL << (v & 63));
            int dv = weights[v];
            if (left == 1) {
                if (dv == target) {
                    added.push_back(lines[v]);
                    return true;
                }
                continue;
            }
            const uint64_t* row_v = get_row(v);
            int next_cnt = 0;
            for (int w : active_w) {
                uint64_t nw = cand[w] & row_v[w];
                next[w] = nw;
                next_cnt += std::popcount(nw);
            }
            if (next_cnt < left - 1) continue;

            Mask a = lines[v];
            filter_added(next, active_w, a, added);
            added.push_back(a);
            if (dfs_choose(next, added, left - 1, target - dv, floor)) return true;
            added.pop_back();
        }
        return false;
    }
};

// The pool is sorted in descending weight. Its members already satisfy every
// triple test against two fixed lines, including lines fixed in recursion.
bool choose(Lines& fixed, const Lines& pool, int left, int target, int floor, bool enumerate = false) {
    if (left == 0) return target == 0;
    if (!enumerate && left >= 2 && !pool.empty() && int(pool.size()) <= DynamicCliqueSolver::MAX_V) {
        DynamicCliqueSolver solver(fixed, pool, 0);
        return solver.solve_choose(fixed, left, target, floor);
    }
    Lines next;
    next.reserve(pool.size());
    for (size_t i = 0; i+left <= pool.size(); ++i) {
        Mask a = pool[i];
        int d = std::popcount(a);
        if (d > target-(left-1)*floor) continue;
        int upper = d;
        for (int k = 1; k < left; ++k) upper += std::popcount(pool[i+k]);
        if (upper < target) break;
        if (left == 1) {
            fixed.push_back(a);
            if (!enumerate) return true; // The previous two tests give d == target.
            print_completion(fixed);
            fixed.pop_back();
            continue;
        }
        filter_pool(fixed, a, pool, i + 1, next);
        if (int(next.size()) < left-1) continue;
        fixed.push_back(a);
        if (choose(fixed, next, left-1, target-d, floor, enumerate)) return true;
        fixed.pop_back();
    }
    return false;
}

// Necessary test on the total excess above a weight threshold. Cheap rows
// cannot help achieve this excess and never enter this part of the search.
bool can_gain(Lines& fixed, const Lines& pool, int slots, int gap, int baseline) {
    if (gap <= 0) return true;
    if (!slots || pool.empty()) return false;
    if (int(pool.size()) <= DynamicCliqueSolver::MAX_V) {
        DynamicCliqueSolver solver(fixed, pool, baseline);
        return solver.solve_gain(slots, gap);
    }
    Lines next;
    next.reserve(pool.size());
    for (size_t i = 0; i < pool.size(); ++i) {
        int upper=0;
        for (size_t j=i; j<pool.size() && j<i+slots; ++j)
            upper += std::popcount(pool[j])-baseline;
        if (upper<gap) break;
        Mask a=pool[i];
        int gain=std::popcount(a)-baseline;
        if (gain>=gap) return true;
        filter_pool(fixed, a, pool, i + 1, next);
        fixed.push_back(a);
        bool ok=can_gain(fixed,next,slots-1,gap-gain,baseline);
        fixed.pop_back();
        if (ok) return true;
    }
    return false;
}
#ifndef MARKED_BORDER_LIBRARY
int main(int argc, char** argv) {
    if (argc != 8 && argc != 9) return 2;
    const bool gain_pruning = argc == 9;
    const bool enumerate = argc == 9 && std::string(argv[8]) == "--enumerate";
    if (gain_pruning && !enumerate && std::string(argv[8]) != "--gain") return 2;
    const std::string side = argv[1];
    const bool outside = side == "outside";
    const bool either = side == "either";
    if (!outside && !either && side != "inside") return 2;
    const int points = std::stoi(argv[2]), n = std::stoi(argv[3]), extra = std::stoi(argv[4]);
    const int low = std::stoi(argv[5]), high = std::stoi(argv[6]), weight = std::stoi(argv[7]);
    if (points < 1 || points > 18 || n < 1 || n + int(either) > SupportGenerator::max_n || extra < 1 ||
        low < int(outside) || high > n+int(outside || either) || high < low) return 2;
    const Mask marker = 1u << n;

    std::string line;
    size_t cases = 0;
    while (std::getline(std::cin, line)) {
        std::istringstream input(line);
        Lines fixed(points, outside ? 0u : marker), blocks;
        for (Mask b; input >> b;) blocks.push_back(b);
        if (int(blocks.size()) != n) throw std::logic_error("wrong projection length");
        for (int i = 0; i < n; ++i) {
            if (blocks[i] >= (1u << points)) throw std::logic_error("wrong mask width");
            for (int j = 0; j < points; ++j)
                fixed[j] |= ((blocks[i] >> j) & 1u) << i;
        }
        Lines pairs;
        int target = weight;
        for (int i = 0; i < points; ++i) {
            target -= std::popcount(fixed[i]);
            for (int j = 0; j < i; ++j) {
                Mask both = fixed[i] & fixed[j];
                for (int k = 0; k < j; ++k)
                    if (std::popcount(both & fixed[k]) > 2)
                        throw std::logic_error("invalid projection");
                pairs.push_back(either ? both : both & (marker-1));
            }
        }
        ++cases;
        // In either mode the marked position is an ordinary support bit.
        // Two fixed lines already meeting there still forbid a third line
        // from covering three positions of their intersection.
        SupportGenerator gen(n + int(either), pairs);
        int peak = std::min(high, target-(extra-1)*low);
        Lines pool;
        for (; peak >= low && extra*peak >= target; --peak) {
            pool = gen.layer(peak - int(outside), outside ? marker : 0u);
            if (!pool.empty()) break;
        }
        if (pool.empty()) continue;
        int heavy = target-extra*(peak-1);
        if (heavy > 0) {
            auto test = fixed;
            if (!choose(test, pool, heavy, heavy*peak, peak)) continue;
        }
        bool feasible=true;
        for (int d = peak-1; d >= std::max(low,target-(extra-1)*peak); --d) {
            if (gain_pruning && d>=7 && target-extra*d >= 3 && !can_gain(fixed,pool,extra,target-extra*d,d)) {
                feasible=false;
                break;
            }
            auto more = gen.layer(d - int(outside), outside ? marker : 0u);
            pool.insert(pool.end(), more.begin(), more.end());
        }
        if (feasible && choose(fixed, pool, extra, target, low, enumerate)) {
            print_completion(fixed);
            return 0;
        }
    }
    std::cout << (enumerate ? "enumerated " : "excluded ") << cases << '\n';
}
#endif
