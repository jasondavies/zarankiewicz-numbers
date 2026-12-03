// Peak 27 MCS4 solver (upgrade of peak27_mcs3):
// 1. SupportGenerator::visit(allowed_rows, ...) skips forbidden rows directly during generation.
// 2. When min_super > 0, generate super layers (d >= 11) FIRST and apply O(22) post-super
//    row-level filtering BEFORE generating layer(10) — returning early if < min_super survive!
// 3. Exact unit_waste_rd (incl. k_short == 0 parity/gap checks) + MUST/FORBID row forcing in dfs_unit!
#define MARKED_BORDER_LIBRARY
#include "../z16x18-k33/borders.cpp"
#include <algorithm>
#include <array>
#include <cstdint>
#include <utility>

inline int balanced_sq(int sum, int count) {
    if (sum <= 0 || count <= 0) return 0;
    int q = sum / count, r = sum % count;
    return count * q * q + r * (2 * q + 1);
}

inline int nine_waste_static(int c, int d, int rem, int k_short, int max_row_deg) {
    int room = max_row_deg - d;
    if (room <= 0) return c;
    int vmax = std::min(rem, room);
    int umax = std::min(k_short, room - vmax);
    int max_spend = 2 * vmax + umax;
    int base = std::max(0, c - max_spend);
    if (k_short == 0 && (c & 1)) base = std::max(base, 1);
    return base;
}

inline int unit_waste_static(int c, int d, int rem_ex, int rem_nines, int k_short, int max_row_deg) {
    int room = max_row_deg - d;
    if (room <= 0) return c;
    int t_max = std::min(rem_ex, room);
    int n_max = std::min(rem_nines, room - t_max);
    int e_max = std::min(k_short, room - t_max - n_max);
    int max_spend = 3 * t_max + 2 * n_max + e_max;
    int w = std::max(0, c - max_spend);
    if (k_short == 0) {
        if (c == 1) w = std::max(w, 1);
        else if (rem_ex == 0 && (c & 1)) w = std::max(w, 1);
        else if (rem_nines == 0) {
            int ms = 3 * std::min({rem_ex, room, c / 3});
            w = std::max(w, c - ms);
        }
    }
    return w;
}


// Exact bit-sliced compatibility helpers (64 vertices per uint64_t word, auto-vectorized with -march=native).
inline void build_compat_row_bitsliced(
    uint64_t* __restrict__ row_i, int V, int W, int i, Mask a,
    const Lines& base_fixed,
    const std::array<std::vector<uint64_t>, 22>& row_hits,
    bool check_sh7)
{
    int arows[22], na = 0;
    if (check_sh7) {
        for (Mask s = a; s; s &= s - 1) arows[na++] = std::countr_zero(s);
    }
    int hrows[64][22], hlen[64], nh = 0;
    for (Mask b : base_fixed) {
        Mask ab = a & b;
        int m = std::popcount(ab);
        if (m >= 3) {
            int t = 0;
            for (Mask s = ab; s; s &= s - 1) hrows[nh][t++] = std::countr_zero(s);
            hlen[nh++] = m;
        }
    }
    const uint64_t* rh[22];
    for (int r = 0; r < 22; ++r) rh[r] = row_hits[r].data();

    for (int w = 0; w < W; ++w) {
        uint64_t bad = 0;
        if (check_sh7) {
            uint64_t b0 = 0, b1 = 0, b2 = 0, b3 = 0;
            for (int t = 0; t < na; ++t) {
                uint64_t x = rh[arows[t]][w];
                uint64_t c0 = b0 & x; b0 ^= x;
                uint64_t c1 = b1 & c0; b1 ^= c0;
                uint64_t c2 = b2 & c1; b2 ^= c1;
                b3 |= c2;
            }
            bad = b3 | (b2 & b1 & b0);
        }
        for (int k = 0; k < nh; ++k) {
            int m = hlen[k];
            const int* rs = hrows[k];
            if (m == 3) {
                bad |= rh[rs[0]][w] & rh[rs[1]][w] & rh[rs[2]][w];
            } else if (m == 4) {
                uint64_t x0 = rh[rs[0]][w], x1 = rh[rs[1]][w], x2 = rh[rs[2]][w], x3 = rh[rs[3]][w];
                bad |= ((x0 & x1) & (x2 | x3)) | ((x2 & x3) & (x0 | x1));
            } else if (m == 5) {
                uint64_t x0 = rh[rs[0]][w], x1 = rh[rs[1]][w], x2 = rh[rs[2]][w], x3 = rh[rs[3]][w], x4 = rh[rs[4]][w];
                uint64_t x01 = x0 ^ x1, s1 = x01 ^ x2, c1 = (x0 & x1) | (x2 & x01);
                bad |= (c1 & (s1 | x3 | x4)) | (s1 & x3 & x4);
            } else if (m == 6) {
                uint64_t x0 = rh[rs[0]][w], x1 = rh[rs[1]][w], x2 = rh[rs[2]][w];
                uint64_t x3 = rh[rs[3]][w], x4 = rh[rs[4]][w], x5 = rh[rs[5]][w];
                uint64_t x01 = x0 ^ x1, s1 = x01 ^ x2, c1 = (x0 & x1) | (x2 & x01);
                uint64_t x34 = x3 ^ x4, s2 = x34 ^ x5, c2 = (x3 & x4) | (x5 & x34);
                bad |= (c1 & c2) | ((c1 | c2) & (s1 | s2));
            } else {
                uint64_t b0 = 0, b1 = 0, ge3 = 0;
                for (int t = 0; t < m; ++t) {
                    uint64_t x = rh[rs[t]][w];
                    uint64_t c0 = b0 & x; b0 ^= x;
                    uint64_t c1 = b1 & c0; b1 ^= c0;
                    ge3 |= c1 | (b1 & b0);
                }
                bad |= ge3;
            }
        }
        row_i[w] = ~bad;
    }
    if (V & 63) row_i[W - 1] &= (1ULL << (V & 63)) - 1;
    row_i[i >> 6] &= ~(1ULL << (i & 63));
}

inline void filter_added_bitsliced(
    std::vector<uint64_t>& next, const std::vector<int>& active_w,
    Mask a, const Lines& added,
    const std::array<std::vector<uint64_t>, 22>& row_hits)
{
    if (added.empty()) return;
    int hrows[64][22], hlen[64], nah = 0;
    for (Mask b : added) {
        Mask ab = a & b;
        int m = std::popcount(ab);
        if (m >= 3) {
            int t = 0;
            for (Mask s = ab; s; s &= s - 1) hrows[nah][t++] = std::countr_zero(s);
            hlen[nah++] = m;
        }
    }
    if (nah == 0) return;
    const uint64_t* rh[22];
    for (int r = 0; r < 22; ++r) rh[r] = row_hits[r].data();
    for (int w : active_w) {
        uint64_t bad = 0;
        for (int k = 0; k < nah; ++k) {
            int m = hlen[k];
            const int* rs = hrows[k];
            if (m == 3) {
                bad |= rh[rs[0]][w] & rh[rs[1]][w] & rh[rs[2]][w];
            } else if (m == 4) {
                uint64_t x0 = rh[rs[0]][w], x1 = rh[rs[1]][w], x2 = rh[rs[2]][w], x3 = rh[rs[3]][w];
                bad |= ((x0 & x1) & (x2 | x3)) | ((x2 & x3) & (x0 | x1));
            } else if (m == 5) {
                uint64_t x0 = rh[rs[0]][w], x1 = rh[rs[1]][w], x2 = rh[rs[2]][w], x3 = rh[rs[3]][w], x4 = rh[rs[4]][w];
                uint64_t x01 = x0 ^ x1, s1 = x01 ^ x2, c1 = (x0 & x1) | (x2 & x01);
                bad |= (c1 & (s1 | x3 | x4)) | (s1 & x3 & x4);
            } else if (m == 6) {
                uint64_t x0 = rh[rs[0]][w], x1 = rh[rs[1]][w], x2 = rh[rs[2]][w];
                uint64_t x3 = rh[rs[3]][w], x4 = rh[rs[4]][w], x5 = rh[rs[5]][w];
                uint64_t x01 = x0 ^ x1, s1 = x01 ^ x2, c1 = (x0 & x1) | (x2 & x01);
                uint64_t x34 = x3 ^ x4, s2 = x34 ^ x5, c2 = (x3 & x4) | (x5 & x34);
                bad |= (c1 & c2) | ((c1 | c2) & (s1 | s2));
            } else {
                uint64_t b0 = 0, b1 = 0, ge3 = 0;
                for (int t = 0; t < m; ++t) {
                    uint64_t x = rh[rs[t]][w];
                    uint64_t c0 = b0 & x; b0 ^= x;
                    uint64_t c1 = b1 & c0; b1 ^= c0;
                    ge3 |= c1 | (b1 & b0);
                }
                bad |= ge3;
            }
        }
        next[w] &= ~bad;
    }
}

struct Peak27MCS4 {
    static constexpr int width = 24, height = 23, outside = 22;
    static constexpr Mask marker = 1u << outside;

    int V, W, n_super;
    const Lines& base_fixed;
    const Lines& heavy;
    std::vector<int> weights, gains;
    mutable std::vector<std::vector<uint64_t>> rows;
    std::array<std::vector<uint64_t>, outside> row_hits;
    std::array<int, 24> deg_end{};
    int max_deg = 0;

    int peak_budget, mark_def, k_short, row_deficit, outside_def_cap, max_row_deg;
    std::array<int, outside> cap, deg;
    std::function<const Lines&()> get_nines_fn;
    Lines fixed_scratch;
    bool root_color_failed = false;

    Peak27MCS4(const Lines& base, const Lines& hvy,
               const std::array<int, outside>& init_cap,
               const std::array<int, outside>& init_deg,
               int mdef, int rdef, int odef_cap, int max_rdeg,
               std::function<const Lines&()> nines_cb)
        : V(int(hvy.size())), W((V + 63) / 64), n_super(0), base_fixed(base), heavy(hvy),
          weights(V), gains(V), rows(V), mark_def(mdef), row_deficit(rdef),
          outside_def_cap(odef_cap), max_row_deg(max_rdeg), cap(init_cap), deg(init_deg),
          get_nines_fn(std::move(nines_cb)) {
        for (int r = 0; r < outside; ++r) row_hits[r].assign(W, 0ULL);
        for (int i = 0; i < V; ++i) {
            int d = std::popcount(hvy[i]);
            weights[i] = d; gains[i] = d - 9;
            if (d >= 11) ++n_super;
            if (d > max_deg) max_deg = d;
            for (Mask m = hvy[i]; m; m &= m - 1)
                row_hits[std::countr_zero(m)][i >> 6] |= 1ULL << (i & 63);
        }
        for (int d = 0; d < 24; ++d) {
            int end = 0;
            while (end < V && weights[end] >= d) ++end;
            deg_end[d] = end;
        }
    }

    const uint64_t* get_row(int i) const {
        if (rows[i].empty()) {
            rows[i].resize(W);
            build_compat_row_bitsliced(rows[i].data(), V, W, i, heavy[i], base_fixed, row_hits, row_deficit >= 0);
        }
        return rows[i].data();
    }

    inline void filter_added_heavy(std::vector<uint64_t>& next, const std::vector<int>& active_w,
                                   Mask a, const Lines& added) const {
        filter_added_bitsliced(next, active_w, a, added, row_hits);
    }

    inline void mask_out_row_above(std::vector<uint64_t>& next, int r, int max_allowed_d) const {
        int cut_d = max_allowed_d + 1;
        if (cut_d > max_deg) return;
        int end = (cut_d <= 0) ? V : deg_end[cut_d];
        if (end <= 0) return;
        int full_w = end >> 6;
        for (int w = 0; w < full_w; ++w) next[w] &= ~row_hits[r][w];
        if (end & 63) next[full_w] &= ~(row_hits[r][full_w] & ((1ULL << (end & 63)) - 1));
    }

    inline void mask_out_row_all(std::vector<uint64_t>& next, int r) const {
        for (int w = 0; w < W; ++w) next[w] &= ~row_hits[r][w];
    }

    inline void clear_below(std::vector<uint64_t>& bits, int count) const {
        int full_w = count >> 6;
        for (int w = 0; w < full_w; ++w) bits[w] = 0ULL;
        if (count & 63) bits[full_w] &= ~((1ULL << (count & 63)) - 1);
    }

    inline int nine_waste_rd(int c, int d, int rem) const {
        return nine_waste_static(c, d, rem, k_short, max_row_deg);
    }

    inline int unit_waste_rd(int c, int d, int rem_ex, int rem_nines) const {
        return unit_waste_static(c, d, rem_ex, rem_nines, k_short, max_row_deg);
    }

    struct NineMCS {
        static constexpr int outside = 22;
        Peak27MCS4& parent;
        const Lines& pool;
        int V, W;
        mutable std::vector<std::vector<uint64_t>> adj;
        std::array<std::vector<uint64_t>, outside> rhits;
        const Lines& base_fixed;

        NineMCS(Peak27MCS4& p, const Lines& pl, const Lines& bf)
            : parent(p), pool(pl), V(int(pl.size())), W((V + 63) / 64), adj(V), base_fixed(bf) {
            for (int r = 0; r < outside; ++r) rhits[r].assign(W, 0ULL);
            for (int i = 0; i < V; ++i)
                for (Mask m = pl[i]; m; m &= m - 1)
                    rhits[std::countr_zero(m)][i >> 6] |= 1ULL << (i & 63);
        }

        const uint64_t* get_row(int i) const {
            if (adj[i].empty()) {
                adj[i].resize(W);
                build_compat_row_bitsliced(adj[i].data(), V, W, i, pool[i], base_fixed, rhits, parent.row_deficit >= 0);
            }
            return adj[i].data();
        }

        bool dfs(std::vector<uint64_t> cand, Lines& added9, int rem, int unused_out) {
            if (rem == 0) return true;
            auto& cap = parent.cap;
            auto& deg = parent.deg;
            int inevitable = 0, fdef = 0;
            Mask allow = 0, must = 0;
            for (int r = 0; r < outside; ++r) {
                int room = parent.max_row_deg - deg[r];
                if (room < 0) return false;
                if (cap[r] >= 2 && room >= 1) allow |= 1u << r;
                inevitable += parent.nine_waste_rd(cap[r], deg[r], rem);
                if (parent.row_deficit >= 0) {
                    int u = std::min({parent.k_short, cap[r], room});
                    int v = std::min({rem, (cap[r] - u) / 2, room - u});
                    int md = deg[r] + u + v;
                    if (md < 7) return false;
                    if (md < 9) fdef += 9 - md;
                }
            }
            if (inevitable > unused_out || (parent.row_deficit >= 0 && fdef > parent.outside_def_cap) || std::popcount(allow) < 9)
                return false;
            for (int r = 0; r < outside; ++r) {
                int w_cur = parent.nine_waste_rd(cap[r], deg[r], rem);
                int others = inevitable - w_cur;
                if (others + parent.nine_waste_rd(cap[r], deg[r], rem - 1) > unused_out) must |= 1u << r;
                if ((allow >> r) & 1u)
                    if (others + parent.nine_waste_rd(cap[r] - 2, deg[r] + 1, rem - 1) > unused_out) allow &= ~(1u << r);
            }
            if ((must & ~allow) || std::popcount(must) > 9) return false;
            for (int r = 0; r < outside; ++r) {
                if (!((allow >> r) & 1u)) {
                    for (int w = 0; w < W; ++w) cand[w] &= ~rhits[r][w];
                } else if ((must >> r) & 1u) {
                    for (int w = 0; w < W; ++w) cand[w] &= rhits[r][w];
                }
            }
            std::vector<int> active_w;
            active_w.reserve(W);
            int cand_cnt = 0;
            for (int w = 0; w < W; ++w) if (cand[w]) { active_w.push_back(w); cand_cnt += std::popcount(cand[w]); }
            if (cand_cnt < rem) return false;
            int tot_rcap = 0;
            for (int r = 0; r < outside; ++r)
                tot_rcap += std::min({rem, cap[r] / 2, parent.max_row_deg - deg[r]});
            if (tot_rcap < 9 * rem) return false;

            if (rem == 1) {
                if (parent.row_deficit < 0) return true;
                for (int w : active_w) {
                    uint64_t bits = cand[w];
                    while (bits) {
                        int bit = std::countr_zero(bits); bits &= bits - 1;
                        Mask a = pool[(w << 6) + bit];
                        int fdef_end = 0; bool ok = true;
                        for (int r = 0; r < outside; ++r) {
                            int hit = (a >> r) & 1u;
                            int nc = cap[r] - 2 * hit, nd = deg[r] + hit;
                            if (nd > parent.max_row_deg) { ok = false; break; }
                            int md = nd + std::min({parent.k_short, nc, parent.max_row_deg - nd});
                            if (md < 7) { ok = false; break; }
                            if (md < 9) fdef_end += 9 - md;
                        }
                        if (ok && fdef_end <= parent.outside_def_cap) return true;
                    }
                }
                return false;
            }

            const int target_c = rem - 1;
            std::vector<uint64_t> uncolored = cand;
            std::vector<std::vector<uint64_t>> cset;
            cset.reserve(target_c + 4);
            std::vector<uint64_t> avail(W, 0ULL);
            int start_idx = 0, nact = int(active_w.size());
            for (int c = 0; c < target_c; ++c) {
                int first = -1;
                while (start_idx < nact) {
                    int w = active_w[start_idx];
                    if (uncolored[w]) { first = (w << 6) + std::countr_zero(uncolored[w]); break; }
                    ++start_idx;
                }
                if (first < 0) return false;
                cset.emplace_back(W, 0ULL);
                auto& cur_c = cset.back();
                for (int wi = start_idx; wi < nact; ++wi) { int w = active_w[wi]; avail[w] = uncolored[w]; }
                int ai = start_idx;
                while (ai < nact) {
                    int w = active_w[ai];
                    if (!avail[w]) { ++ai; continue; }
                    int bit = std::countr_zero(avail[w]);
                    int v = (w << 6) + bit;
                    uint64_t bm = 1ULL << bit;
                    uncolored[w] &= ~bm; avail[w] &= ~bm;
                    cur_c[w] |= bm;
                    const uint64_t* rv = get_row(v);
                    for (int wi = ai; wi < nact; ++wi) { int ww = active_w[wi]; avail[ww] &= ~rv[ww]; }
                }
            }
            std::vector<int> branch_verts;
            for (int wi = start_idx; wi < nact; ++wi) {
                int w = active_w[wi];
                uint64_t bits = uncolored[w];
                while (bits) {
                    int bit = std::countr_zero(bits); bits &= bits - 1;
                    int v = (w << 6) + bit;
                    const uint64_t* rv = get_row(v);
                    bool recolored = false;
                    for (int c1 = 0; c1 < target_c && !recolored; ++c1) {
                        int nb_cnt = 0, u = -1;
                        for (int ww : active_w) {
                            uint64_t hit = cset[c1][ww] & rv[ww];
                            if (hit) {
                                nb_cnt += std::popcount(hit);
                                if (nb_cnt > 1) break;
                                u = (ww << 6) + std::countr_zero(hit);
                            }
                        }
                        if (nb_cnt == 0) {
                            cset[c1][w] |= 1ULL << bit;
                            recolored = true;
                        } else if (nb_cnt == 1) {
                            const uint64_t* ru = get_row(u);
                            for (int c2 = 0; c2 < target_c; ++c2) {
                                if (c2 == c1) continue;
                                bool conflict = false;
                                for (int ww : active_w) {
                                    if (cset[c2][ww] & ru[ww]) { conflict = true; break; }
                                }
                                if (!conflict) {
                                    cset[c1][u >> 6] &= ~(1ULL << (u & 63));
                                    cset[c2][u >> 6] |= 1ULL << (u & 63);
                                    cset[c1][w] |= 1ULL << bit;
                                    recolored = true;
                                    break;
                                }
                            }
                        }
                    }
                    if (!recolored) branch_verts.push_back(v);
                }
            }
            if (branch_verts.empty()) return false;

            std::vector<uint64_t> next(W, 0ULL);
            for (int k = int(branch_verts.size()) - 1; k >= 0; --k) {
                int v = branch_verts[k];
                cand[v >> 6] &= ~(1ULL << (v & 63));
                Mask a = pool[v];
                const uint64_t* rv = get_row(v);
                int next_cnt = 0;
                for (int w : active_w) { uint64_t nw = cand[w] & rv[w]; next[w] = nw; next_cnt += std::popcount(nw); }
                if (next_cnt < rem - 1) continue;
                if (!added9.empty()) {
                    Mask ahits[64]; int nah = 0;
                    for (Mask b : added9) { Mask ab = a & b; if (std::popcount(ab) >= 3) ahits[nah++] = ab; }
                    if (nah > 0) {
                        for (int w : active_w) {
                            uint64_t bits = next[w];
                            while (bits) {
                                int bit = std::countr_zero(bits); bits &= bits - 1;
                                Mask p = pool[(w << 6) + bit];
                                if (std::popcount(a & p) > 2) {
                                    for (int h = 0; h < nah; ++h)
                                        if (std::popcount(ahits[h] & p) > 2) { next[w] &= ~(1ULL << bit); break; }
                                }
                            }
                        }
                    }
                }
                for (Mask s = a; s; s &= s - 1) { int r = std::countr_zero(s); cap[r] -= 2; ++deg[r]; }
                added9.push_back(a);
                bool found = dfs(std::move(next), added9, rem - 1, unused_out);
                added9.pop_back();
                for (Mask s = a; s; s &= s - 1) { int r = std::countr_zero(s); cap[r] += 2; --deg[r]; }
                if (found) return true;
                next.assign(W, 0ULL);
            }
            return false;
        }
    };

    bool finish_nines(const Lines& added, int n_nines, int sq_used) {
        int unused_out = peak_budget - sq_used - mark_def;
        if (unused_out < 0) return false;
        if (n_nines == 0) {
            int inev = 0, fdef = 0;
            for (int r = 0; r < outside; ++r) {
                if (deg[r] > max_row_deg) return false;
                inev += nine_waste_rd(cap[r], deg[r], 0);
                if (row_deficit >= 0) {
                    int md = deg[r] + std::min({k_short, cap[r], max_row_deg - deg[r]});
                    if (md < 7) return false;
                    if (md < 9) fdef += 9 - md;
                }
            }
            return inev <= unused_out && (row_deficit < 0 || fdef <= outside_def_cap);
        }
        Mask allow = 0, must = 0;
        int inev = 0, fdef = 0;
        for (int r = 0; r < outside; ++r) {
            int room = max_row_deg - deg[r];
            if (room < 0) return false;
            if (cap[r] >= 2 && room >= 1) allow |= 1u << r;
            inev += nine_waste_rd(cap[r], deg[r], n_nines);
            if (row_deficit >= 0) {
                int u = std::min({k_short, cap[r], room});
                int v = std::min({n_nines, (cap[r] - u) / 2, room - u});
                int md = deg[r] + u + v;
                if (md < 7) return false;
                if (md < 9) fdef += 9 - md;
            }
        }
        if (inev > unused_out || (row_deficit >= 0 && fdef > outside_def_cap) || std::popcount(allow) < 9)
            return false;
        for (int r = 0; r < outside; ++r) {
            int w_cur = nine_waste_rd(cap[r], deg[r], n_nines);
            int others = inev - w_cur;
            if (others + nine_waste_rd(cap[r], deg[r], n_nines - 1) > unused_out) must |= 1u << r;
            if ((allow >> r) & 1u)
                if (others + nine_waste_rd(cap[r] - 2, deg[r] + 1, n_nines - 1) > unused_out) allow &= ~(1u << r);
        }
        if ((must & ~allow) || std::popcount(must) > 9) return false;

        const Lines& L9 = get_nines_fn();
        fixed_scratch = base_fixed;
        fixed_scratch.insert(fixed_scratch.end(), added.begin(), added.end());
        size_t base_n = base_fixed.size();
        std::vector<Mask> heavy_pairs;
        for (size_t b = base_n; b < fixed_scratch.size(); ++b)
            for (size_t a = 0; a < b; ++a) {
                Mask both = fixed_scratch[a] & fixed_scratch[b];
                if (std::popcount(both) >= 3) heavy_pairs.push_back(both);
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
        NineMCS nmcs(*this, pool9, fixed_scratch);
        std::vector<uint64_t> cand(nmcs.W, ~0ULL);
        if (nmcs.V & 63) cand[nmcs.W - 1] = (1ULL << (nmcs.V & 63)) - 1;
        Lines added9; added9.reserve(n_nines);
        return nmcs.dfs(std::move(cand), added9, n_nines, unused_out);
    }

    // Fast unweighted MCS recoloring on degree-10 candidates only!
    bool dfs_unit(std::vector<uint64_t> cand, Lines& added, int rem_slots, int rem_ex, int sq_used, bool is_root) {
        if (rem_ex == 0) return finish_nines(added, rem_slots, sq_used);
        if (rem_slots < rem_ex) return false;
        int unused_out = peak_budget - (sq_used + rem_ex) - mark_def;
        if (unused_out < 0) return false;
        int rem_nines = rem_slots - rem_ex;
        int inevitable = 0, fdef = 0;
        std::array<int, outside> w_cur{}, md_cur{};
        Mask allow10 = 0, must10 = 0;
        for (int r = 0; r < outside; ++r) {
            int room = max_row_deg - deg[r];
            if (room < 0) return false;
            if (cap[r] >= 3 && room >= 1) allow10 |= 1u << r;
            w_cur[r] = unit_waste_rd(cap[r], deg[r], rem_ex, rem_nines);
            inevitable += w_cur[r];
            if (row_deficit >= 0) {
                int u = std::min({k_short, cap[r], room});
                int v = std::min({rem_slots, (cap[r] - u) / 2, room - u});
                int md = deg[r] + u + v;
                if (md < 7) return false;
                md_cur[r] = md;
                if (md < 9) fdef += 9 - md;
                if (row_deficit == 0) {
                    int need10 = 9 - deg[r] - rem_nines - k_short;
                    if (need10 > rem_ex || need10 > cap[r] / 3 || need10 > room) return false;
                    if (need10 == rem_ex) must10 |= 1u << r;
                }
            }
        }
        if (inevitable > unused_out || (row_deficit >= 0 && fdef > outside_def_cap)) return false;

        // Sound MUST / FORBID forcing on rows for remaining ten-columns!
        for (int r = 0; r < outside; ++r) {
            int others = inevitable - w_cur[r];
            if (others + unit_waste_rd(cap[r], deg[r], rem_ex - 1, rem_nines) > unused_out)
                must10 |= 1u << r;
            if ((allow10 >> r) & 1u) {
                if (others + unit_waste_rd(cap[r] - 3, deg[r] + 1, rem_ex - 1, rem_nines) > unused_out) {
                    allow10 &= ~(1u << r);
                } else if (row_deficit >= 0) {
                    int c2 = cap[r] - 3, d2 = deg[r] + 1, room2 = max_row_deg - d2;
                    int u2 = std::min({k_short, c2, room2});
                    int v2 = std::min({rem_slots - 1, (c2 - u2) / 2, room2 - u2});
                    int md2 = d2 + u2 + v2;
                    int fdef2 = fdef - std::max(0, 9 - md_cur[r]) + std::max(0, 9 - md2);
                    if (md2 < 7 || fdef2 > outside_def_cap) allow10 &= ~(1u << r);
                }
            }
        }
        if ((must10 & ~allow10) || std::popcount(must10) > 10 || std::popcount(allow10) < 10) return false;
        for (int r = 0; r < outside; ++r) {
            if (!((allow10 >> r) & 1u)) {
                mask_out_row_all(cand, r);
            } else if ((must10 >> r) & 1u) {
                for (int wi = 0; wi < W; ++wi) cand[wi] &= row_hits[r][wi];
            }
        }

        std::vector<int> active_w;
        active_w.reserve(W);
        int cand_cnt = 0;
        for (int w = 0; w < W; ++w) if (cand[w]) { active_w.push_back(w); cand_cnt += std::popcount(cand[w]); }
        if (cand_cnt < rem_ex) return false;

        int tot_row_cap = 0;
        for (int r = 0; r < outside; ++r)
            if ((allow10 >> r) & 1u)
                tot_row_cap += std::min({rem_ex, cap[r] / 3, max_row_deg - deg[r]});
        if (tot_row_cap < 10 * rem_ex) return false;

        const int target_c = rem_ex - 1;
        std::vector<uint64_t> uncolored = cand;
        std::vector<std::vector<uint64_t>> cset;
        cset.reserve(target_c + 4);
        std::vector<uint64_t> avail(W, 0ULL);
        int start_idx = 0;
        int nact = int(active_w.size());
        for (int c = 0; c < target_c; ++c) {
            int first = -1;
            while (start_idx < nact) {
                int w = active_w[start_idx];
                if (uncolored[w]) { first = (w << 6) + std::countr_zero(uncolored[w]); break; }
                ++start_idx;
            }
            if (first < 0) {
                if (is_root && 10 >= max_deg) root_color_failed = true;
                return false;
            }
            cset.emplace_back(W, 0ULL);
            auto& cur_c = cset.back();
            for (int wi = start_idx; wi < nact; ++wi) { int w = active_w[wi]; avail[w] = uncolored[w]; }
            int ai = start_idx;
            while (ai < nact) {
                int w = active_w[ai];
                if (!avail[w]) { ++ai; continue; }
                int bit = std::countr_zero(avail[w]);
                int v = (w << 6) + bit;
                uint64_t bm = 1ULL << bit;
                uncolored[w] &= ~bm; avail[w] &= ~bm;
                cur_c[w] |= bm;
                const uint64_t* rv = get_row(v);
                for (int wi = ai; wi < nact; ++wi) { int ww = active_w[wi]; avail[ww] &= ~rv[ww]; }
            }
        }
        std::vector<int> branch_verts;
        for (int wi = start_idx; wi < nact; ++wi) {
            int w = active_w[wi];
            uint64_t bits = uncolored[w];
            while (bits) {
                int bit = std::countr_zero(bits); bits &= bits - 1;
                int v = (w << 6) + bit;
                const uint64_t* rv = get_row(v);
                bool recolored = false;
                for (int c1 = 0; c1 < target_c && !recolored; ++c1) {
                    int nb_cnt = 0, u = -1;
                    for (int ww : active_w) {
                        uint64_t hit = cset[c1][ww] & rv[ww];
                        if (hit) {
                            nb_cnt += std::popcount(hit);
                            if (nb_cnt > 1) break;
                            u = (ww << 6) + std::countr_zero(hit);
                        }
                    }
                    if (nb_cnt == 0) {
                        cset[c1][w] |= 1ULL << bit;
                        recolored = true;
                    } else if (nb_cnt == 1) {
                        const uint64_t* ru = get_row(u);
                        for (int c2 = 0; c2 < target_c; ++c2) {
                            if (c2 == c1) continue;
                            bool conflict = false;
                            for (int ww : active_w) {
                                if (cset[c2][ww] & ru[ww]) { conflict = true; break; }
                            }
                            if (!conflict) {
                                cset[c1][u >> 6] &= ~(1ULL << (u & 63));
                                cset[c2][u >> 6] |= 1ULL << (u & 63);
                                cset[c1][w] |= 1ULL << bit;
                                recolored = true;
                                break;
                            }
                        }
                    }
                }
                if (!recolored) branch_verts.push_back(v);
            }
        }
        if (branch_verts.empty()) {
            if (is_root && 10 >= max_deg) root_color_failed = true;
            return false;
        }
        std::vector<uint64_t> next(W, 0ULL);
        for (int k = int(branch_verts.size()) - 1; k >= 0; --k) {
            int v = branch_verts[k];
            cand[v >> 6] &= ~(1ULL << (v & 63));
            Mask a = heavy[v];
            if (rem_ex == 1) {
                for (Mask s = a; s; s &= s - 1) { int r = std::countr_zero(s); cap[r] -= 3; ++deg[r]; }
                added.push_back(a);
                bool found = finish_nines(added, rem_slots - 1, sq_used + 1);
                added.pop_back();
                for (Mask s = a; s; s &= s - 1) { int r = std::countr_zero(s); cap[r] += 3; --deg[r]; }
                if (found) return true;
                continue;
            }
            const uint64_t* rv = get_row(v);
            int next_cnt = 0;
            for (int w : active_w) { uint64_t nw = cand[w] & rv[w]; next[w] = nw; next_cnt += std::popcount(nw); }
            if (next_cnt < rem_ex - 1) continue;
            for (Mask s = a; s; s &= s - 1) {
                int r = std::countr_zero(s);
                cap[r] -= 3; ++deg[r];
                if (deg[r] >= max_row_deg) mask_out_row_all(next, r);
                else mask_out_row_above(next, r, cap[r] + 7);
            }
            filter_added_heavy(next, active_w, a, added);
            added.push_back(a);
            bool found = dfs_unit(std::move(next), added, rem_slots - 1, rem_ex - 1, sq_used + 1, false);
            added.pop_back();
            for (Mask s = a; s; s &= s - 1) { int r = std::countr_zero(s); cap[r] += 3; --deg[r]; }
            if (found) return true;
            next.assign(W, 0ULL);
        }
        return false;
    }

    bool dfs_super(std::vector<uint64_t> cand, Lines& added, int rem_slots, int rem_ex, int sq_used,
                   int min_super_left, bool is_root) {
        if (rem_ex == 0) return (min_super_left == 0) && finish_nines(added, rem_slots, sq_used);
        if (rem_slots == 0 || rem_ex < 0) return false;
        int min_rem_sq = balanced_sq(rem_ex, rem_slots);
        int unused_out = peak_budget - (sq_used + min_rem_sq) - mark_def;
        if (unused_out < 0) return false;

        int max_e = std::min(max_deg - 9, rem_ex);
        while (max_e >= 1) {
            if (sq_used + max_e * max_e + balanced_sq(rem_ex - max_e, rem_slots - 1) <= peak_budget - mark_def) break;
            --max_e;
        }
        if (max_e < 1) return false;
        if (9 + max_e < max_deg) clear_below(cand, deg_end[9 + max_e + 1]);

        if (max_e == 1) {
            if (min_super_left > 0) return false;
            return dfs_unit(std::move(cand), added, rem_slots, rem_ex, sq_used, is_root);
        }

        int fdef = 0, inevitable = 0;
        for (int r = 0; r < outside; ++r) {
            int room = max_row_deg - deg[r];
            if (room < 0) return false;
            if (room == 0) mask_out_row_all(cand, r);
            int hi_cnt = std::min(rem_slots, room);
            int lo_cnt = std::min(k_short, room - hi_cnt);
            int max_spend = 2 * hi_cnt + std::min(rem_ex, max_e * hi_cnt) + lo_cnt;
            int w = std::max(0, cap[r] - max_spend);
            if (k_short == 0 && cap[r] == 1) w = std::max(w, 1);
            inevitable += w;
            if (row_deficit >= 0) {
                int u = std::min({k_short, cap[r], room});
                int v = std::min({rem_slots, (cap[r] - u) / 2, room - u});
                int md = deg[r] + u + v;
                if (md < 7) return false;
                if (md < 9) fdef += 9 - md;
            }
        }
        if (inevitable > unused_out || (row_deficit >= 0 && fdef > outside_def_cap)) return false;

        std::vector<int> super_verts;
        int super_w = (n_super + 63) >> 6;
        for (int w = 0; w < super_w; ++w) {
            uint64_t bits = cand[w];
            if (w == super_w - 1 && (n_super & 63)) bits &= (1ULL << (n_super & 63)) - 1;
            while (bits) {
                int bit = std::countr_zero(bits); bits &= bits - 1;
                super_verts.push_back((w << 6) + bit);
            }
        }
        if (int(super_verts.size()) < min_super_left) return false;

        if (!super_verts.empty()) {
            std::vector<int> active_w;
            for (int w = 0; w < W; ++w) if (cand[w]) active_w.push_back(w);
            std::vector<uint64_t> next(W, 0ULL);
            for (int v : super_verts) {
                cand[v >> 6] &= ~(1ULL << (v & 63));
                int g = gains[v];
                if (g > rem_ex) continue;
                int nsq = sq_used + g * g;
                if (nsq + balanced_sq(rem_ex - g, rem_slots - 1) > peak_budget - mark_def) continue;
                int coeff = weights[v] - 7;
                Mask a = heavy[v];
                if (g == rem_ex) {
                    if (min_super_left <= 1) {
                        for (Mask s = a; s; s &= s - 1) { int r = std::countr_zero(s); cap[r] -= coeff; ++deg[r]; }
                        added.push_back(a);
                        bool found = finish_nines(added, rem_slots - 1, nsq);
                        added.pop_back();
                        for (Mask s = a; s; s &= s - 1) { int r = std::countr_zero(s); cap[r] += coeff; --deg[r]; }
                        if (found) return true;
                    }
                    continue;
                }
                if (rem_slots == 1) continue;
                const uint64_t* rv = get_row(v);
                int next_cnt = 0;
                for (int w : active_w) { uint64_t nw = cand[w] & rv[w]; next[w] = nw; next_cnt += std::popcount(nw); }
                if (next_cnt == 0) continue;
                for (Mask s = a; s; s &= s - 1) {
                    int r = std::countr_zero(s);
                    cap[r] -= coeff; ++deg[r];
                    if (deg[r] >= max_row_deg) mask_out_row_all(next, r);
                    else mask_out_row_above(next, r, cap[r] + 7);
                }
                filter_added_heavy(next, active_w, a, added);
                added.push_back(a);
                bool found = dfs_super(std::move(next), added, rem_slots - 1, rem_ex - g, nsq,
                                       std::max(0, min_super_left - 1), false);
                added.pop_back();
                for (Mask s = a; s; s &= s - 1) { int r = std::countr_zero(s); cap[r] += coeff; --deg[r]; }
                if (found) return true;
                next.assign(W, 0ULL);
            }
        }

        if (min_super_left == 0) {
            clear_below(cand, n_super);
            return dfs_unit(std::move(cand), added, rem_slots, rem_ex, sq_used, false);
        }
        return false;
    }

    bool solve(int slots, int excess, int pb, int ks, int min_super) {
        peak_budget = pb; k_short = ks; root_color_failed = false;
        Lines added; added.reserve(slots);
        if (excess == 0) return (min_super == 0) && finish_nines(added, slots, 0);
        if (V == 0) { root_color_failed = true; return false; }
        std::vector<uint64_t> cand(W, ~0ULL);
        if (V & 63) cand[W - 1] = (1ULL << (V & 63)) - 1;
        for (int r = 0; r < outside; ++r) {
            if (deg[r] >= max_row_deg) mask_out_row_all(cand, r);
            else mask_out_row_above(cand, r, cap[r] + 7);
        }
        return dfs_super(std::move(cand), added, slots, excess, 0, min_super, true);
    }
};

void search_p27(const Lines& blocks, int points, int target, int peak, int min_short, int max_short,
                int row_deficit, int max_col_deg, int max_missing_col_deg, int max_row_deg,
                bool use_high_caps, int min_super) {
    constexpr int width = 24, height = 23, outside = 22;
    constexpr Mask marker = 1u << outside;
    Lines fixed(points, marker), pairs;
    std::array<int, outside> block_size{}, deg{};
    for (int r = 0; r < outside; ++r) {
        block_size[r] = std::popcount(blocks[r]); deg[r] = block_size[r];
        if (deg[r] > max_row_deg) return;
        for (int j = 0; j < points; ++j) if ((blocks[r] >> j) & 1u) fixed[j] |= 1u << r;
    }
    int mass = 0, squares = 0, short_on_mark = 0, high_on_mark = 0, high_excess = 0, pos_on_mark = 0;
    std::array<int, 24> col_deg{};
    for (int j = 0; j < points; ++j) {
        int c = std::popcount(fixed[j]);
        if (c < 8 || c > max_col_deg) return;
        col_deg[j] = c; mass += c; squares += (c - 9) * (c - 9);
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
    int mark_score = mass - 7 * points;
    if (mark_score > peak) return;
    int mark_def = peak - mark_score;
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
    int gap = target - mass - 9 * (width - points);
    int max_missing_short = max_short - short_on_mark;
    int score_const = 2 * target + 9 * (target - 9 * width) + squares;
    int outside_def_cap = (row_deficit >= 0) ? (row_deficit - std::max(0, 9 - points)) : 999;

    struct KCase { int k, slots, excess, pb; };
    std::vector<KCase> kcases;
    int max_needed_d = 9;
    for (int k = std::max(0, min_short - short_on_mark); k <= max_missing_short; ++k) {
        int slots = width - points - k, excess = gap + k;
        if (slots <= 0 || excess < 0) continue;
        int pb = height * peak - (score_const + k);
        if (balanced_sq(excess, slots) > pb - mark_def) continue;
        int dtop = std::min(max_missing_col_deg, 9 + excess);
        while (dtop > 9) {
            int e = dtop - 9;
            if (e * e + balanced_sq(excess - e, slots - 1) <= pb - mark_def) break;
            --dtop;
        }
        if (min_super > 0 && dtop < 11) continue;
        kcases.push_back({k, slots, excess, pb});
        if (dtop > max_needed_d) max_needed_d = dtop;
    }
    if (kcases.empty()) return;

    SupportGenerator generator(outside, pairs);
    auto layer_for = [&](int degree) {
        Mask allowed_rows = 0;
        for (int r = 0; r < outside; ++r)
            if (cap[r] >= degree - 7 && deg[r] < max_row_deg) allowed_rows |= 1u << r;
        Lines layer;
        if (std::popcount(allowed_rows) < degree) return layer;
        generator.visit(allowed_rows, 0u, degree, 0u, layer);
        if (row_deficit >= 0) {
            std::erase_if(layer, [&](Mask cand) {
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
        }
        return layer;
    };

    // O(22) post-super row check for a single super column `a` of degree d_a >= 11:
    auto super_feasible_for = [&](Mask a, int d_a, const KCase& kc) -> bool {
        int g = d_a - 9, coeff = d_a - 7;
        if (g > kc.excess) return false;
        int rem_slots = kc.slots - 1, rem_ex = kc.excess - g;
        int sq_used = g * g;
        int unused_out = kc.pb - (sq_used + balanced_sq(rem_ex, rem_slots)) - mark_def;
        if (unused_out < 0) return false;
        if (rem_ex == 0) {
            if (min_super > 1) return false;
            int inev = 0, fdef = 0;
            for (int r = 0; r < outside; ++r) {
                int hit = (a >> r) & 1u;
                int c2 = cap[r] - coeff * hit, d2 = deg[r] + hit;
                if (c2 < 0 || d2 > max_row_deg) return false;
                inev += nine_waste_static(c2, d2, rem_slots, kc.k, max_row_deg);
                if (row_deficit >= 0) {
                    int room = max_row_deg - d2;
                    int u = std::min({kc.k, c2, room});
                    int v = std::min({rem_slots, (c2 - u) / 2, room - u});
                    int md = d2 + u + v;
                    if (md < 7) return false;
                    if (md < 9) fdef += 9 - md;
                }
            }
            return inev <= unused_out && (row_deficit < 0 || fdef <= outside_def_cap);
        }
        if (rem_slots <= 0) return false;
        int max_e2 = std::min(max_missing_col_deg - 9, rem_ex);
        while (max_e2 >= 1) {
            if (sq_used + max_e2 * max_e2 + balanced_sq(rem_ex - max_e2, rem_slots - 1) <= kc.pb - mark_def) break;
            --max_e2;
        }
        if (max_e2 < 1) return false;
        if (min_super > 1 && max_e2 < 2) return false;
        if (max_e2 == 1 && rem_slots < rem_ex) return false;
        int inev = 0, fdef = 0, tot_rcap10 = 0;
        int rem_nines = rem_slots - rem_ex;
        for (int r = 0; r < outside; ++r) {
            int hit = (a >> r) & 1u;
            int c2 = cap[r] - coeff * hit, d2 = deg[r] + hit, room = max_row_deg - d2;
            if (c2 < 0 || room < 0) return false;
            if (max_e2 == 1) {
                inev += unit_waste_static(c2, d2, rem_ex, rem_nines, kc.k, max_row_deg);
                tot_rcap10 += std::min({rem_ex, c2 / 3, room});
            } else {
                int hi_cnt = std::min(rem_slots, room);
                int lo_cnt = std::min(kc.k, room - hi_cnt);
                int max_spend = 2 * hi_cnt + std::min(rem_ex, max_e2 * hi_cnt) + lo_cnt;
                int w = std::max(0, c2 - max_spend);
                if (kc.k == 0 && c2 == 1) w = std::max(w, 1);
                inev += w;
            }
            if (row_deficit >= 0) {
                int u = std::min({kc.k, c2, room});
                int v = std::min({rem_slots, (c2 - u) / 2, room - u});
                int md = d2 + u + v;
                if (md < 7) return false;
                if (md < 9) fdef += 9 - md;
            }
        }
        if (inev > unused_out || (row_deficit >= 0 && fdef > outside_def_cap)) return false;
        if (max_e2 == 1 && tot_rcap10 < 10 * rem_ex) return false;
        return true;
    };

    Lines heavy, nines_cache;
    bool have_nines = false;
    for (int d = max_needed_d; d >= 11; --d) {
        auto L = layer_for(d);
        if (min_super > 0) {
            for (Mask a : L) {
                bool ok = false;
                for (const auto& kc : kcases)
                    if (super_feasible_for(a, d, kc)) { ok = true; break; }
                if (ok) heavy.push_back(a);
            }
        } else {
            heavy.insert(heavy.end(), L.begin(), L.end());
        }
    }
    if (min_super > 0 && int(heavy.size()) < min_super) return;

    if (max_needed_d >= 10) {
        auto L10 = layer_for(10);
        heavy.insert(heavy.end(), L10.begin(), L10.end());
    }

    auto get_nines = [&]() -> const Lines& {
        if (!have_nines) { nines_cache = layer_for(9); have_nines = true; }
        return nines_cache;
    };

    Peak27MCS4 solver(fixed, heavy, cap, deg, mark_def, row_deficit, outside_def_cap, max_row_deg, get_nines);
    for (const auto& kc : kcases) {
        if (solver.solve(kc.slots, kc.excess, kc.pb, kc.k, min_super)) {
            std::cout << "parent " << kc.k + short_on_mark;
            for (auto b : blocks) std::cout << ' ' << b;
            std::cout << '\n';
        } else if (solver.root_color_failed && min_super == 0) {
            break;
        }
    }
}

int main(int argc, char** argv) {
    // Args: d target peak min_short max_short row_deficit max_col_deg max_missing_col_deg max_row_deg use_high_caps [min_super]
    if (argc != 11 && argc != 12) return 2;
    int d = std::stoi(argv[1]), target = std::stoi(argv[2]), peak = std::stoi(argv[3]);
    int lo = std::stoi(argv[4]), hi = std::stoi(argv[5]);
    int rdef = std::stoi(argv[6]), max_c = std::stoi(argv[7]), max_mc = std::stoi(argv[8]);
    int max_rd = std::stoi(argv[9]), hc = std::stoi(argv[10]);
    int min_sup = (argc == 12) ? std::stoi(argv[11]) : 0;
    size_t tested = 0;
    std::string line;
    while (std::getline(std::cin, line)) {
        std::istringstream in(line);
        Lines blocks;
        for (Mask b; in >> b;) blocks.push_back(b);
        if (blocks.size() != 22) return 2;
        search_p27(blocks, d, target, peak, lo, hi, rdef, max_c, max_mc, max_rd, hc != 0, min_sup);
        ++tested;
    }
    std::cout << "tested " << tested << '\n';
}
