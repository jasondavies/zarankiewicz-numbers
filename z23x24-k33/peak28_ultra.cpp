// Ultra-fast two-stage score-capacity Tomita clique solver for peak-row parents at weight 231.
// Stage 1: Tomita-colored dfs_heavy on ONLY heavy columns (deg >= 10), with bitset per-row
// score-capacity filtering, squared-excess budget, and row_waste pruning. Never touches layer(9)!
// Stage 2: ONLY when a valid heavy subset achieving gain == excess is reached, lazily fetch
// layer(9) once, filter by remaining cap[r] >= 2 and placed heavy columns, and finish 9-columns.
#define MARKED_BORDER_LIBRARY
#include "../z16x18-k33/borders.cpp"
#include <algorithm>
#include <array>
#include <utility>

inline int balanced_sq(int sum, int count) {
    if (sum <= 0 || count <= 0) return 0;
    int q = sum / count, r = sum % count;
    return count * q * q + r * (2 * q + 1);
}

struct UltraSolver {
    static constexpr int width = 24, height = 23, outside = 22;
    static constexpr Mask marker = 1u << outside;

    int V, W;
    const Lines& base_fixed;
    const Lines& heavy;
    std::vector<int> weights;   // actual degree (>= 10)
    std::vector<int> gains;     // degree - 9 (>= 1)
    mutable std::vector<std::vector<uint64_t>> rows;
    std::array<std::vector<uint64_t>, outside> row_hits;
    std::array<int, 24> deg_end{};
    int max_deg = 0;

    int peak_budget, k_short, sevens, row_deficit, outside_def_cap;
    std::array<int, outside> cap, deg;

    // Lazy layer(9) provider
    std::function<const Lines&()> get_nines_fn;
    Lines fixed_scratch; // base_fixed + placed heavy

    UltraSolver(const Lines& base, const Lines& hvy,
                const std::array<int, outside>& init_cap,
                const std::array<int, outside>& init_deg,
                int pb, int ks, int sev, int rdef, int odef_cap,
                std::function<const Lines&()> nines_cb)
        : V(int(hvy.size())), W((V + 63) / 64), base_fixed(base), heavy(hvy),
          weights(V), gains(V), rows(V), peak_budget(pb), k_short(ks), sevens(sev),
          row_deficit(rdef), outside_def_cap(odef_cap), cap(init_cap), deg(init_deg),
          get_nines_fn(std::move(nines_cb)) {
        for (int r = 0; r < outside; ++r) row_hits[r].assign(W, 0ULL);
        for (int i = 0; i < V; ++i) {
            int d = std::popcount(hvy[i]);
            weights[i] = d;
            gains[i] = d - 9;
            if (d > max_deg) max_deg = d;
            for (Mask m = hvy[i]; m; m &= m - 1) {
                int r = std::countr_zero(m);
                row_hits[r][i >> 6] |= 1ULL << (i & 63);
            }
        }
        for (int d = 0; d < 24; ++d) {
            int end = 0;
            while (end < V && weights[end] >= d) ++end;
            deg_end[d] = end;
        }
    }

    const uint64_t* get_row(int i) const {
        if (rows[i].empty()) {
            rows[i].assign(W, 0ULL);
            uint64_t* row_i = rows[i].data();
            Mask a = heavy[i];
            Mask hits[64];
            int nh = 0;
            for (Mask b : base_fixed) {
                Mask ab = a & b;
                if (std::popcount(ab) >= 3) hits[nh++] = ab;
            }
            for (int j = 0; j < V; ++j) {
                if (j == i) continue;
                Mask p = heavy[j];
                int sh = std::popcount(a & p);
                if (row_deficit >= 0 && sh > 6) continue;
                bool ok = true;
                if (sh > 2 && nh > 0) {
                    for (int k = 0; k < nh; ++k)
                        if (std::popcount(hits[k] & p) > 2) { ok = false; break; }
                }
                if (ok) row_i[j >> 6] |= 1ULL << (j & 63);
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
                Mask p = heavy[u];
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

    inline void mask_out_row_above(std::vector<uint64_t>& next, int r, int max_allowed_d) const {
        int cut_d = max_allowed_d + 1;
        if (cut_d > max_deg) return;
        int end = (cut_d <= 0) ? V : deg_end[cut_d];
        if (end <= 0) return;
        int full_w = end >> 6;
        for (int w = 0; w < full_w; ++w) next[w] &= ~row_hits[r][w];
        if (end & 63) {
            uint64_t part = (1ULL << (end & 63)) - 1;
            next[full_w] &= ~(row_hits[r][full_w] & part);
        }
    }

    inline int nine_waste(int c, int rem) const {
        int base = std::max(0, c - 2 * rem - k_short);
        if (k_short == 0 && (c & 1)) base = std::max(base, 1);
        return base;
    }

    bool choose_nines_dfs(Lines& cur_fixed, const Lines& pool, int rem, int unused_full) {
        if (rem == 0) return true;
        if ((int)pool.size() < rem) return false;
        Mask allow = 0, must = 0;
        int inevitable = 0, fdef = 0;
        for (int r = 0; r < outside; ++r) {
            if (cap[r] >= 2) allow |= 1u << r;
            inevitable += nine_waste(cap[r], rem);
            if (row_deficit >= 0) {
                int u = std::min(k_short, cap[r]);
                int v = std::min(rem, (cap[r] - u) / 2);
                int md = deg[r] + u + v + sevens;
                if (md < 7) return false;
                if (md < 9) fdef += 9 - md;
            }
        }
        if (inevitable > unused_full || (row_deficit >= 0 && fdef > outside_def_cap) || std::popcount(allow) < 9)
            return false;
        for (int r = 0; r < outside; ++r) {
            int w_cur = nine_waste(cap[r], rem);
            int others = inevitable - w_cur;
            if (others + nine_waste(cap[r], rem - 1) > unused_full) must |= 1u << r;
            if ((allow >> r) & 1u) {
                if (others + nine_waste(cap[r] - 2, rem - 1) > unused_full) allow &= ~(1u << r);
            }
        }
        if ((must & ~allow) || std::popcount(must) > 9) return false;

        Lines filtered;
        filtered.reserve(pool.size());
        for (Mask m : pool)
            if (!(m & ~allow) && (m & must) == must) filtered.push_back(m);
        if ((int)filtered.size() < rem) return false;
        if (rem == 1) {
            // Check final row deficit for any single candidate
            if (row_deficit < 0) return true;
            for (Mask a : filtered) {
                int fdef_end = 0;
                bool ok = true;
                for (int r = 0; r < outside; ++r) {
                    int hit = (a >> r) & 1u;
                    int nc = cap[r] - 2 * hit;
                    int nd = deg[r] + hit;
                    int md = nd + std::min(k_short, nc) + sevens;
                    if (md < 7) { ok = false; break; }
                    if (md < 9) fdef_end += 9 - md;
                }
                if (ok && fdef_end <= outside_def_cap) return true;
            }
            return false;
        }
        if (rem >= 3 && (int)filtered.size() <= 4096) {
            Lines dummy = cur_fixed;
            DynamicCliqueSolver dcs(dummy, filtered, 0);
            if (!dcs.solve_choose(dummy, rem, 9 * rem, 9)) return false;
        }
        Lines next;
        next.reserve(filtered.size());
        for (size_t i = 0; i + rem <= filtered.size(); ++i) {
            Mask a = filtered[i];
            Mask permitted = 0;
            for (int r = 0; r < outside; ++r)
                if (cap[r] - 2 * int((a >> r) & 1u) >= 2) permitted |= 1u << r;
            Mask hits[64];
            int nh = 0;
            for (Mask b : cur_fixed) {
                Mask ab = a & b;
                if (std::popcount(ab) >= 3) hits[nh++] = ab;
            }
            next.clear();
            for (size_t j = i + 1; j < filtered.size(); ++j) {
                Mask p = filtered[j];
                if (p & ~permitted) continue;
                int sh = std::popcount(a & p);
                if (row_deficit >= 0 && sh > 6) continue;
                bool ok = true;
                if (sh > 2) {
                    for (int h = 0; h < nh; ++h)
                        if (std::popcount(hits[h] & p) > 2) { ok = false; break; }
                }
                if (ok) next.push_back(p);
            }
            if ((int)next.size() < rem - 1) continue;
            for (Mask s = a; s; s &= s - 1) { int r = std::countr_zero(s); cap[r] -= 2; ++deg[r]; }
            cur_fixed.push_back(a);
            bool found = choose_nines_dfs(cur_fixed, next, rem - 1, unused_full);
            cur_fixed.pop_back();
            for (Mask s = a; s; s &= s - 1) { int r = std::countr_zero(s); cap[r] += 2; --deg[r]; }
            if (found) return true;
        }
        return false;
    }

    bool finish_nines(const Lines& added, int n_nines, int sq_used) {
        int unused_full = peak_budget - sq_used;
        if (unused_full < 0) return false;
        if (n_nines == 0) {
            // Check exact final waste & row deficit
            int inev = 0, fdef = 0;
            for (int r = 0; r < outside; ++r) {
                inev += nine_waste(cap[r], 0);
                if (row_deficit >= 0) {
                    int md = deg[r] + std::min(k_short, cap[r]) + sevens;
                    if (md < 7) return false;
                    if (md < 9) fdef += 9 - md;
                }
            }
            return inev <= unused_full && (row_deficit < 0 || fdef <= outside_def_cap);
        }
        // Quick waste/deficit check BEFORE touching layer(9)!
        Mask allow = 0, must = 0;
        int inev = 0, fdef = 0;
        for (int r = 0; r < outside; ++r) {
            if (cap[r] >= 2) allow |= 1u << r;
            inev += nine_waste(cap[r], n_nines);
            if (row_deficit >= 0) {
                int u = std::min(k_short, cap[r]);
                int v = std::min(n_nines, (cap[r] - u) / 2);
                int md = deg[r] + u + v + sevens;
                if (md < 7) return false;
                if (md < 9) fdef += 9 - md;
            }
        }
        if (inev > unused_full || (row_deficit >= 0 && fdef > outside_def_cap) || std::popcount(allow) < 9)
            return false;
        for (int r = 0; r < outside; ++r) {
            int w_cur = nine_waste(cap[r], n_nines);
            int others = inev - w_cur;
            if (others + nine_waste(cap[r], n_nines - 1) > unused_full) must |= 1u << r;
            if ((allow >> r) & 1u) {
                if (others + nine_waste(cap[r] - 2, n_nines - 1) > unused_full) allow &= ~(1u << r);
            }
        }
        if ((must & ~allow) || std::popcount(must) > 9) return false;

        const Lines& L9 = get_nines_fn();
        fixed_scratch = base_fixed;
        fixed_scratch.insert(fixed_scratch.end(), added.begin(), added.end());
        size_t base_n = base_fixed.size();
        std::vector<Mask> heavy_pairs;
        for (size_t b = base_n; b < fixed_scratch.size(); ++b) {
            for (size_t a = 0; a < b; ++a) {
                Mask both = fixed_scratch[a] & fixed_scratch[b];
                if (std::popcount(both) >= 3) heavy_pairs.push_back(both);
            }
        }
        Lines pool9;
        for (Mask m : L9) {
            if ((m & ~allow) || (m & must) != must) continue;
            bool ok = true;
            if (row_deficit >= 0) {
                for (size_t b = base_n; b < fixed_scratch.size(); ++b)
                    if (std::popcount(m & fixed_scratch[b]) > 6) { ok = false; break; }
                if (!ok) continue;
            }
            for (Mask hp : heavy_pairs)
                if (std::popcount(m & hp) > 2) { ok = false; break; }
            if (ok) pool9.push_back(m);
        }
        if ((int)pool9.size() < n_nines) return false;
        return choose_nines_dfs(fixed_scratch, pool9, n_nines, unused_full);
    }

    bool root_color_failed = false;

    bool solve(int slots, int excess, int pb, int ks) {
        peak_budget = pb;
        k_short = ks;
        root_color_failed = false;
        Lines added;
        added.reserve(slots);
        if (excess == 0) return finish_nines(added, slots, 0);
        if (V == 0) { root_color_failed = true; return false; }
        std::vector<uint64_t> cand(W, ~0ULL);
        if (V & 63) cand[W - 1] = (1ULL << (V & 63)) - 1;
        for (int r = 0; r < outside; ++r) mask_out_row_above(cand, r, cap[r] + 7);
        return dfs_heavy(cand, added, slots, excess, 0, true);
    }

    // Choose a subset of <= `rem_slots` heavy columns with total gain EXACTLY `rem_ex`!
    bool dfs_heavy(std::vector<uint64_t> cand, Lines& added, int rem_slots, int rem_ex, int sq_used, bool is_root = false) {
        if (rem_ex == 0) return finish_nines(added, rem_slots, sq_used);
        if (rem_slots == 0 || rem_ex < 0) return false;
        int min_rem_sq = balanced_sq(rem_ex, rem_slots);
        if (sq_used + min_rem_sq > peak_budget) return false;

        int unused_max = peak_budget - (sq_used + min_rem_sq);
        int rem_max_score = 2 * rem_slots + rem_ex;
        int inevitable = 0, fdef = 0;
        for (int r = 0; r < outside; ++r) {
            int w = cap[r] - rem_max_score - k_short;
            if (w > 0) inevitable += w;
            if (row_deficit >= 0) {
                int u = std::min(k_short, cap[r]);
                int v = std::min(rem_slots, (cap[r] - u) / 2);
                int md = deg[r] + u + v + sevens;
                if (md < 7) return false;
                if (md < 9) fdef += 9 - md;
            }
        }
        if (inevitable > unused_max || (row_deficit >= 0 && fdef > outside_def_cap)) return false;

        // Bound max single column gain e <= rem_ex by sq_used + e^2 + balanced_sq(rem_ex - e, rem_slots - 1) <= peak_budget
        int max_e = std::min(max_deg - 9, rem_ex);
        while (max_e >= 1) {
            if (sq_used + max_e * max_e + balanced_sq(rem_ex - max_e, rem_slots - 1) <= peak_budget) break;
            --max_e;
        }
        if (max_e < 1) return false;
        if (9 + max_e < max_deg) {
            int cut = deg_end[9 + max_e + 1];
            int full_w = cut >> 6;
            for (int w = 0; w < full_w; ++w) cand[w] = 0ULL;
            if (cut & 63) cand[full_w] &= ~((1ULL << (cut & 63)) - 1);
        }

        std::vector<int> active_w;
        active_w.reserve(W);
        int cand_cnt = 0;
        for (int w = 0; w < W; ++w) {
            if (cand[w]) { active_w.push_back(w); cand_cnt += std::popcount(cand[w]); }
        }
        if (cand_cnt == 0) return false;

        // Upper bound from top rem_slots gains
        int upper = 0, seen = 0;
        for (int w : active_w) {
            uint64_t bits = cand[w];
            while (bits && seen < rem_slots) {
                int bit = std::countr_zero(bits);
                bits &= bits - 1;
                upper += gains[(w << 6) + bit];
                ++seen;
            }
            if (seen == rem_slots) break;
        }
        if (upper < rem_ex) return false;

        // Tomita greedy coloring on ALL active heavy candidates!
        std::vector<uint64_t> uncolored = cand;
        std::vector<int> color_verts, color_off, color_w;
        color_verts.reserve(cand_cnt);
        color_off.reserve(cand_cnt + 1);
        color_w.reserve(cand_cnt);
        color_off.push_back(0);

        int start_idx = 0;
        std::vector<uint64_t> avail(W, 0ULL);
        while (start_idx < int(active_w.size())) {
            int first = -1;
            while (start_idx < int(active_w.size())) {
                int w = active_w[start_idx];
                if (uncolored[w]) { first = (w << 6) + std::countr_zero(uncolored[w]); break; }
                ++start_idx;
            }
            if (first < 0) break;
            color_w.push_back(gains[first]);
            for (int wi = start_idx; wi < int(active_w.size()); ++wi) {
                int w = active_w[wi]; avail[w] = uncolored[w];
            }
            int ai = start_idx;
            while (ai < int(active_w.size())) {
                int w = active_w[ai];
                if (!avail[w]) { ++ai; continue; }
                int v = (w << 6) + std::countr_zero(avail[w]);
                uint64_t bit = 1ULL << (v & 63);
                uncolored[w] &= ~bit;
                avail[w] &= ~bit;
                const uint64_t* row_v = get_row(v);
                for (int wi = ai; wi < int(active_w.size()); ++wi) {
                    int ww = active_w[wi]; avail[ww] &= ~row_v[ww];
                }
                color_verts.push_back(v);
            }
            color_off.push_back(int(color_verts.size()));
        }

        const int ncolors = int(color_w.size());
        int top_gain = 0;
        for (int c = 0; c < std::min(ncolors, rem_slots); ++c) top_gain += color_w[c];
        if (top_gain < rem_ex) {
            if (is_root && 9 + max_e >= max_deg) root_color_failed = true;
            return false;
        }

        std::vector<int> pref(ncolors + 1, 0);
        for (int j = 0; j < ncolors; ++j) pref[j + 1] = pref[j] + color_w[ncolors - 1 - j];

        std::vector<int> order, bound_after;
        order.reserve(cand_cnt); bound_after.reserve(cand_cnt);
        for (int j = 0; j < ncolors; ++j) {
            int c = ncolors - 1 - j;
            int top_s = pref[j] - pref[std::max(0, j - rem_slots)];
            int top_sm1 = pref[j] - pref[std::max(0, j - (rem_slots - 1))];
            for (int p = color_off[c + 1] - 1; p >= color_off[c]; --p) {
                int v = color_verts[p];
                order.push_back(v);
                bound_after.push_back(std::max(top_s, top_sm1 + gains[v]));
            }
        }

        std::vector<uint64_t> next(W, 0ULL);
        for (int k = int(order.size()) - 1; k >= 0; --k) {
            if (bound_after[k] < rem_ex) break;
            int v = order[k];
            cand[v >> 6] &= ~(1ULL << (v & 63));
            int g = gains[v];
            if (g > rem_ex) continue;
            int coeff = weights[v] - 7;
            Mask a = heavy[v];
            if (g == rem_ex) {
                // Reached exact heavy gain!
                for (Mask s = a; s; s &= s - 1) { int r = std::countr_zero(s); cap[r] -= coeff; ++deg[r]; }
                added.push_back(a);
                bool found = finish_nines(added, rem_slots - 1, sq_used + g * g);
                added.pop_back();
                for (Mask s = a; s; s &= s - 1) { int r = std::countr_zero(s); cap[r] += coeff; --deg[r]; }
                if (found) return true;
                continue;
            }
            if (rem_slots == 1) continue;
            const uint64_t* row_v = get_row(v);
            int next_cnt = 0;
            for (int w : active_w) {
                uint64_t nw = cand[w] & row_v[w];
                next[w] = nw;
                next_cnt += std::popcount(nw);
            }
            if (next_cnt == 0) continue;

            for (Mask s = a; s; s &= s - 1) {
                int r = std::countr_zero(s);
                cap[r] -= coeff;
                ++deg[r];
                mask_out_row_above(next, r, cap[r] + 7);
            }
            filter_added(next, active_w, a, added);
            added.push_back(a);
            bool found = dfs_heavy(std::move(next), added, rem_slots - 1, rem_ex - g, sq_used + g * g);
            added.pop_back();
            for (Mask s = a; s; s &= s - 1) { int r = std::countr_zero(s); cap[r] += coeff; --deg[r]; }
            if (found) return true;
            next.assign(W, 0ULL);
        }
        return false;
    }
};

void search_mark(const Lines& blocks, int points, int target, int min_short, int max_short,
                 int row_deficit, int sevens, int max_col_deg, bool use_high_caps) {
    constexpr int width = 24, height = 23, outside = 22;
    constexpr Mask marker = 1u << outside;
    Lines fixed(points, marker), pairs;
    std::array<int, outside> block_size{}, deg{};
    for (int r = 0; r < outside; ++r) {
        if (blocks[r] >= (1u << points)) throw std::invalid_argument("block outside mark");
        block_size[r] = std::popcount(blocks[r]);
        deg[r] = block_size[r];
        for (int j = 0; j < points; ++j)
            if ((blocks[r] >> j) & 1u) fixed[j] |= 1u << r;
    }
    int mass = 0, squares = 0, short_on_mark = 0, high_on_mark = 0, high_excess = 0, pos_on_mark = 0;
    std::array<int, 24> col_deg{};
    for (int j = 0; j < points; ++j) {
        int c = std::popcount(fixed[j]);
        if (c < 8 || c > max_col_deg) return;
        col_deg[j] = c;
        mass += c;
        squares += (c - 9) * (c - 9);
        if (c == 8) ++short_on_mark;
        else { ++high_on_mark; high_excess += c - 9; if (c >= 10) ++pos_on_mark; }
        for (int i = 0; i < j; ++i) {
            Mask common = fixed[i] & fixed[j];
            for (int k = 0; k < i; ++k)
                if (std::popcount(common & fixed[k]) >= 3) throw std::invalid_argument("invalid mark");
            pairs.push_back(common & (marker - 1));
        }
    }
    if (short_on_mark > max_short) return;
    if (use_high_caps) {
        if (high_on_mark == 9 && high_excess > 10) return;
        if (high_on_mark == 10 && high_excess > 8) return;
        if (high_on_mark == 11 && (high_excess > 5 || pos_on_mark > 5)) return;
        if (high_on_mark == 12 && high_excess > 2) return;
        if (high_on_mark >= 13 && high_excess > 0) return;
    }
    int peak = mass - 7 * points;
    if (use_high_caps && peak != 28) return;

    std::array<int, outside> cap{};
    for (int r = 0; r < outside; ++r) {
        int s0 = 0;
        for (Mask b = blocks[r]; b; b &= b - 1) s0 += col_deg[std::countr_zero(b)] - 7;
        cap[r] = peak - s0;
        if (cap[r] < 0) return;
    }

    int missing_total = width - points;
    auto demand = [&](Mask rows) {
        int res = 0;
        for (; rows; rows &= rows - 1) res += 9 - block_size[std::countr_zero(rows)];
        return res;
    };
    std::vector<std::pair<Mask, int>> required;
    if (row_deficit >= 0) {
        for (Mask pair : pairs) {
            int minimum = demand(pair) - row_deficit - 2 * (missing_total - 1);
            if (std::popcount(pair) > 5 || minimum > 2) return;
            if (minimum > 0) required.emplace_back(pair, minimum);
        }
    }

    int gap = target - 7 * sevens - mass - 9 * (width - points - sevens);
    int max_missing_short = max_short - short_on_mark;
    int score_const = 2 * target + 9 * (target - 9 * width) + squares + 4 * sevens;
    int outside_def_cap = (row_deficit >= 0) ? (row_deficit - std::max(0, 9 - points - sevens)) : 999;

    bool any_k = false;
    int max_needed_d = 9;
    for (int k = std::max(0, min_short - short_on_mark); k <= max_missing_short; ++k) {
        int slots = width - points - sevens - k, excess = gap + k;
        if (slots <= 0 || excess < 0) continue;
        int pb = height * peak - (score_const + k);
        if (balanced_sq(excess, slots) > pb) continue;
        any_k = true;
        int dtop = std::min(max_col_deg, 9 + excess);
        while (dtop > 9) {
            int e = dtop - 9;
            if (e * e + balanced_sq(excess - e, slots - 1) <= pb) break;
            --dtop;
        }
        if (dtop > max_needed_d) max_needed_d = dtop;
    }
    if (!any_k) return;

    SupportGenerator generator(outside, pairs);
    auto layer_for = [&](int degree) {
        auto layer = generator.layer(degree, 0u);
        Mask allowed_rows = 0;
        for (int r = 0; r < outside; ++r) if (cap[r] >= degree - 7) allowed_rows |= 1u << r;
        std::erase_if(layer, [&](Mask cand) {
            if (cand & ~allowed_rows) return true;
            if (row_deficit < 0) return false;
            for (auto [rows, minimum] : required)
                if (std::popcount(rows & cand) < minimum) return true;
            for (Mask col : fixed) {
                Mask rows = col & cand;
                int shared = std::popcount(rows);
                if (shared > 6 || demand(rows) - shared > 2 * (missing_total - 1) + row_deficit)
                    return true;
            }
            return false;
        });
        return layer;
    };

    Lines heavy, nines_cache;
    bool have_nines = false;
    for (int d = max_needed_d; d > 9; --d) {
        auto L = layer_for(d);
        heavy.insert(heavy.end(), L.begin(), L.end());
    }
    auto get_nines = [&]() -> const Lines& {
        if (!have_nines) { nines_cache = layer_for(9); have_nines = true; }
        return nines_cache;
    };

    UltraSolver solver(fixed, heavy, cap, deg, 0, 0, sevens, row_deficit, outside_def_cap, get_nines);
    for (int k = std::max(0, min_short - short_on_mark); k <= max_missing_short; ++k) {
        int slots = width - points - sevens - k, excess = gap + k;
        if (slots <= 0 || excess < 0) continue;
        int pb = height * peak - (score_const + k);
        if (balanced_sq(excess, slots) > pb) continue;
        if (solver.solve(slots, excess, pb, k)) {
            std::cout << "parent " << k + short_on_mark;
            for (auto b : blocks) std::cout << ' ' << b;
            std::cout << '\n';
        } else if (solver.root_color_failed) {
            break;
        }
    }
}

int main(int argc, char** argv) {
    if (argc != 9) return 2;
    int d = std::stoi(argv[1]), target = std::stoi(argv[2]);
    int lo = std::stoi(argv[3]), hi = std::stoi(argv[4]);
    int rdef = std::stoi(argv[5]), sevens = std::stoi(argv[6]);
    int max_c = std::stoi(argv[7]), hc = std::stoi(argv[8]);
    size_t tested = 0;
    std::string line;
    while (std::getline(std::cin, line)) {
        std::istringstream in(line);
        Lines blocks;
        for (Mask b; in >> b;) blocks.push_back(b);
        if (blocks.size() != 22) return 2;
        search_mark(blocks, d, target, lo, hi, rdef, sevens, max_c, hc != 0);
        ++tested;
    }
    std::cout << "tested " << tested << '\n';
}
