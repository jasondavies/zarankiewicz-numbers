// Fast Branch 2b solver on the unique 9-row S (marks 9^9 and Surv1a/Surv1b of 8 9^8 on 22 blocks).
// Uses lazy bit-sliced compatibility rows (at_least_6 + at_least_3), 1-hop Tomita MCS recoloring,
// and exact row-score cap forcing inside search_10s.
#define MARKED_BORDER_LIBRARY
#include "../z16x18-k33/borders.cpp"
#include <algorithm>
#include <array>
#include <cstdint>
#include <iostream>
#include <sstream>
#include <vector>

inline void build_compat_row_sh5(
    uint64_t* __restrict__ row_i, int V, int W, int i, Mask a,
    const Lines& base_fixed,
    const std::array<std::vector<uint64_t>, 22>& row_hits)
{
    int arows[22], na = 0;
    for (Mask s = a; s; s &= s - 1) arows[na++] = std::countr_zero(s);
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
        uint64_t b0 = 0, b1 = 0, b2 = 0, b3 = 0;
        for (int t = 0; t < na; ++t) {
            uint64_t x = rh[arows[t]][w];
            uint64_t c0 = b0 & x; b0 ^= x;
            uint64_t c1 = b1 & c0; b1 ^= c0;
            uint64_t c2 = b2 & c1; b2 ^= c1;
            b3 |= c2;
        }
        uint64_t bad = b3 | (b2 & b1); // sum >= 6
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
            } else {
                uint64_t g0 = 0, g1 = 0, ge3 = 0;
                for (int t = 0; t < m; ++t) {
                    uint64_t x = rh[rs[t]][w];
                    uint64_t c0 = g0 & x; g0 ^= x;
                    uint64_t c1 = g1 & c0; g1 ^= c0;
                    ge3 |= c1 | (g1 & g0);
                }
                bad |= ge3;
            }
        }
        row_i[w] = ~bad;
    }
    if (V & 63) row_i[W - 1] &= (1ULL << (V & 63)) - 1;
    row_i[i >> 6] &= ~(1ULL << (i & 63));
}

struct Branch2BFast {
    static constexpr int outside = 22;
    static constexpr Mask marker = 1u << outside;

    const Lines& base_fixed;
    const Lines& L10;
    int V, W;
    mutable std::vector<std::vector<uint64_t>> adj;
    std::array<std::vector<uint64_t>, outside> row_hits;
    std::array<int, outside> base_deg{}, base_score{};
    int total_delta = 0, mark_def = 0;

    int U = 0, Vrow = 0, T_need = 0, M_need = 0, N9_need = 0, k_need = 0;
    std::array<int, outside> deg{}, score{};
    Lines chosen10;

    Branch2BFast(const Lines& base, const Lines& tens,
                 const std::array<int, outside>& bdeg,
                 const std::array<int, outside>& bscore)
        : base_fixed(base), L10(tens), V(int(tens.size())), W((V + 63) / 64),
          adj(V), base_deg(bdeg), base_score(bscore) {
        for (int r = 0; r < outside; ++r) row_hits[r].assign(W, 0ULL);
        for (int i = 0; i < V; ++i)
            for (Mask m = L10[i]; m; m &= m - 1)
                row_hits[std::countr_zero(m)][i >> 6] |= 1ULL << (i & 63);
    }

    const uint64_t* get_row(int i) const {
        if (adj[i].empty()) {
            adj[i].resize(W);
            build_compat_row_sh5(adj[i].data(), V, W, i, L10[i], base_fixed, row_hits);
        }
        return adj[i].data();
    }

    bool check_exact_fill_dfs(Lines& fixed, const Lines& pool9, const Lines& pool8,
                              std::array<int, outside>& rem_deg, int rem9, int rem8) const {
        int rem_all = rem9 + rem8;
        if (rem_all == 0) {
            for (int r = 0; r < outside; ++r) if (rem_deg[r] != 0) return false;
            return true;
        }
        Mask allow = 0, must = 0;
        for (int r = 0; r < outside; ++r) {
            if (rem_deg[r] < 0 || rem_deg[r] > rem_all) return false;
            if (rem_deg[r] > 0) allow |= 1u << r;
            if (rem_deg[r] == rem_all) must |= 1u << r;
        }
        int deg_pick = (rem9 > 0) ? 9 : 8;
        if (std::popcount(must) > deg_pick || std::popcount(allow) < deg_pick) return false;

        const Lines& src = (rem9 > 0) ? pool9 : pool8;
        Lines filt;
        filt.reserve(src.size());
        for (Mask m : src) if (!(m & ~allow) && (m & must) == must) filt.push_back(m);
        int need_same = (rem9 > 0) ? rem9 : rem8;
        if ((int)filt.size() < need_same) return false;

        if (rem9 > 0) {
            for (int r = 0; r < outside; ++r) {
                if (rem_deg[r] <= rem8) continue;
                int hits = 0;
                for (Mask m : filt) hits += (m >> r) & 1u;
                if (hits + rem8 < rem_deg[r]) return false;
            }
        } else {
            for (int r = 0; r < outside; ++r) {
                if (rem_deg[r] == 0) continue;
                int hits = 0;
                for (Mask m : filt) hits += (m >> r) & 1u;
                if (hits < rem_deg[r]) return false;
            }
        }

        Lines next9, next8;
        for (size_t i = 0; i + need_same <= filt.size(); ++i) {
            Mask a = filt[i];
            Mask hits[64]; int nh = 0;
            for (Mask b : fixed) { Mask ab = a & b; if (std::popcount(ab) >= 3) hits[nh++] = ab; }
            auto compat = [&](Mask p) {
                int sh = std::popcount(a & p);
                if (sh > 5) return false;
                if (sh >= 3) {
                    for (int h = 0; h < nh; ++h)
                        if (std::popcount(hits[h] & p) >= 3) return false;
                }
                return true;
            };
            if (rem9 > 0) {
                next9.clear();
                for (size_t j = i + 1; j < filt.size(); ++j)
                    if (compat(filt[j])) next9.push_back(filt[j]);
                if ((int)next9.size() < rem9 - 1) continue;
                next8.clear();
                if (rem8 > 0) {
                    for (Mask p : pool8) if (compat(p)) next8.push_back(p);
                    if ((int)next8.size() < rem8) continue;
                }
                for (Mask s = a; s; s &= s - 1) --rem_deg[std::countr_zero(s)];
                fixed.push_back(a);
                bool ok = check_exact_fill_dfs(fixed, next9, next8, rem_deg, rem9 - 1, rem8);
                fixed.pop_back();
                for (Mask s = a; s; s &= s - 1) ++rem_deg[std::countr_zero(s)];
                if (ok) return true;
            } else {
                next8.clear();
                for (size_t j = i + 1; j < filt.size(); ++j)
                    if (compat(filt[j])) next8.push_back(filt[j]);
                if ((int)next8.size() < rem8 - 1) continue;
                for (Mask s = a; s; s &= s - 1) --rem_deg[std::countr_zero(s)];
                fixed.push_back(a);
                bool ok = check_exact_fill_dfs(fixed, pool9, next8, rem_deg, 0, rem8 - 1);
                fixed.pop_back();
                for (Mask s = a; s; s &= s - 1) ++rem_deg[std::countr_zero(s)];
                if (ok) return true;
            }
        }
        return false;
    }

    bool verify_non10_completion() const {
        std::array<int, outside> rem_deg{};
        Mask allow = 0, must = 0;
        int sum_rem = 0;
        for (int r = 0; r < outside; ++r) {
            int target_d = (r == U || r == Vrow) ? 11 : 10;
            rem_deg[r] = target_d - deg[r];
            if (rem_deg[r] < 0 || rem_deg[r] > M_need) return false;
            sum_rem += rem_deg[r];
            if (rem_deg[r] > 0) allow |= 1u << r;
            if (rem_deg[r] == M_need) must |= 1u << r;
        }
        if (sum_rem != 9 * N9_need + 8 * k_need) return false;
        int used_def = mark_def;
        for (int r = 0; r < outside; ++r) {
            int max_s = score[r] + 2 * rem_deg[r] - std::max(0, rem_deg[r] - N9_need);
            int min_s = score[r] + 2 * rem_deg[r] - std::min(k_need, rem_deg[r]);
            if (min_s > 27) return false;
            if (max_s < 27) used_def += 27 - max_s;
        }
        if (used_def > total_delta) return false;

        Lines fixed = base_fixed;
        fixed.insert(fixed.end(), chosen10.begin(), chosen10.end());
        Lines pairs;
        for (size_t b = 0; b < fixed.size(); ++b)
            for (size_t a = 0; a < b; ++a)
                pairs.push_back((fixed[a] & fixed[b]) & (marker - 1));
        SupportGenerator gen(outside, pairs);
        auto make_layer = [&](int d) {
            Lines L;
            if (std::popcount(allow) >= d) gen.visit(allow, 0u, d, 0u, L);
            std::erase_if(L, [&](Mask m) {
                if ((m & must) != must) return true;
                for (Mask c : fixed) if (std::popcount(m & c) > 5) return true;
                return false;
            });
            return L;
        };
        Lines pool9 = (N9_need > 0) ? make_layer(9) : Lines{};
        if ((int)pool9.size() < N9_need) return false;
        Lines pool8 = (k_need > 0) ? make_layer(8) : Lines{};
        if ((int)pool8.size() < k_need) return false;
        return check_exact_fill_dfs(fixed, pool9, pool8, rem_deg, N9_need, k_need);
    }

    bool search_10s(std::vector<uint64_t> avail, int rem_T) {
        if (rem_T == 0) return verify_non10_completion();
        int used_def = mark_def;
        std::array<int, outside> row_def{};
        for (int r = 0; r < outside; ++r) {
            if (r == U || r == Vrow) {
                int max_s = score[r] + 2 * (11 - deg[r]) - std::max(0, 11 - deg[r] - N9_need);
                int d = std::max(0, 27 - max_s);
                row_def[r] = d; used_def += d;
                continue;
            }
            if (deg[r] > 10 || deg[r] + rem_T + M_need < 10) return false;
            int min_s = score[r] + 2 * (10 - deg[r]) - std::min(k_need, 10 - deg[r]);
            if (min_s > 27) return false;
            // Max possible score of row r with <= rem_T tens, <= N9_need nines, <= k_need eights, total 10 - deg[r]:
            int rem_d = 10 - deg[r];
            int t_hi = std::min(rem_T, rem_d);
            int n_hi = std::min(N9_need, rem_d - t_hi);
            int e_hi = rem_d - t_hi - n_hi;
            int max_s = score[r] + 3 * t_hi + 2 * n_hi + e_hi;
            int d = std::max(0, 27 - max_s);
            row_def[r] = d; used_def += d;
            if (deg[r] == 10 || score[r] + 3 + 2 * (9 - deg[r]) - std::min(k_need, 9 - deg[r]) > 27) {
                for (int w = 0; w < W; ++w) avail[w] &= ~row_hits[r][w];
            }
        }
        if (used_def > total_delta) return false;

        // MUST check on ten-rows: if missing one ten-column pushes row r's deficit above total_delta!
        for (int r = 0; r < outside; ++r) {
            if (r == U || r == Vrow) continue;
            int rem_d = 10 - deg[r];
            if (rem_d == 0) continue;
            int t_hi2 = std::min(rem_T - 1, rem_d);
            int n_hi2 = std::min(N9_need, rem_d - t_hi2);
            int e_hi2 = rem_d - t_hi2 - n_hi2;
            int max_s2 = score[r] + 3 * t_hi2 + 2 * n_hi2 + e_hi2;
            int d2 = std::max(0, 27 - max_s2);
            if (used_def - row_def[r] + d2 > total_delta) {
                for (int w = 0; w < W; ++w) avail[w] &= row_hits[r][w];
            }
        }

        std::vector<int> active_w;
        active_w.reserve(W);
        int cnt = 0;
        for (int w = 0; w < W; ++w) if (avail[w]) { active_w.push_back(w); cnt += std::popcount(avail[w]); }
        if (cnt < rem_T) return false;

        // 1-hop Tomita MCS recoloring (target_c = rem_T - 1)
        const int target_c = rem_T - 1;
        std::vector<uint64_t> uncolored = avail;
        std::vector<std::vector<uint64_t>> cset;
        cset.reserve(target_c + 2);
        std::vector<uint64_t> cand(W, 0ULL);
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
            for (int wi = start_idx; wi < nact; ++wi) { int w = active_w[wi]; cand[w] = uncolored[w]; }
            int ai = start_idx;
            while (ai < nact) {
                int w = active_w[ai];
                if (!cand[w]) { ++ai; continue; }
                int bit = std::countr_zero(cand[w]);
                int v = (w << 6) + bit;
                uint64_t bm = 1ULL << bit;
                uncolored[w] &= ~bm; cand[w] &= ~bm;
                cur_c[w] |= bm;
                const uint64_t* rv = get_row(v);
                for (int wi = ai; wi < nact; ++wi) { int ww = active_w[wi]; cand[ww] &= ~rv[ww]; }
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
        for (int idx = int(branch_verts.size()) - 1; idx >= 0; --idx) {
            int v = branch_verts[idx];
            avail[v >> 6] &= ~(1ULL << (v & 63));
            Mask mv = L10[v];
            if (rem_T == 1) {
                for (Mask s = mv; s; s &= s - 1) { int r = std::countr_zero(s); ++deg[r]; score[r] += 3; }
                chosen10.push_back(mv);
                bool ok = verify_non10_completion();
                chosen10.pop_back();
                for (Mask s = mv; s; s &= s - 1) { int r = std::countr_zero(s); --deg[r]; score[r] -= 3; }
                if (ok) return true;
                continue;
            }
            const uint64_t* rv = get_row(v);
            int ncnt = 0;
            for (int w : active_w) { uint64_t nw = avail[w] & rv[w]; next[w] = nw; ncnt += std::popcount(nw); }
            if (ncnt < rem_T - 1) continue;
            if (!chosen10.empty()) {
                Mask chits[16]; int nch = 0;
                for (Mask prev : chosen10) {
                    Mask ab = mv & prev;
                    if (std::popcount(ab) >= 3) chits[nch++] = ab;
                }
                if (nch > 0) {
                    for (int w : active_w) {
                        uint64_t bits = next[w];
                        while (bits) {
                            int bit = std::countr_zero(bits); bits &= bits - 1;
                            Mask p = L10[(w << 6) + bit];
                            if (std::popcount(mv & p) >= 3) {
                                for (int h = 0; h < nch; ++h)
                                    if (std::popcount(chits[h] & p) >= 3) { next[w] &= ~(1ULL << bit); break; }
                            }
                        }
                    }
                }
            }
            for (Mask s = mv; s; s &= s - 1) { int r = std::countr_zero(s); ++deg[r]; score[r] += 3; }
            chosen10.push_back(mv);
            bool ok = search_10s(std::move(next), rem_T - 1);
            chosen10.pop_back();
            for (Mask s = mv; s; s &= s - 1) { int r = std::countr_zero(s); --deg[r]; score[r] -= 3; }
            if (ok) return true;
            next.assign(W, 0ULL);
        }
        return false;
    }

    bool solve_for_q(int q, int t_S, int short_on_mark, const Lines& blocks) {
        int M = t_S - q;
        if (M < 7) return false;
        T_need = 15 + q - t_S;
        k_need = q - short_on_mark;
        N9_need = M - k_need;
        M_need = M;
        total_delta = 9 - 2 * q;
        if (V < T_need) return false;

        std::vector<uint64_t> all(W, ~0ULL);
        if (V & 63) all[W - 1] = (1ULL << (V & 63)) - 1;

        for (int u = 0; u < outside; ++u) {
            int bu = base_deg[u];
            if (bu > 5 || 11 - bu > M) continue;
            for (int v = u + 1; v < outside; ++v) {
                int bv = base_deg[v];
                if (bv > 5 || 11 - bv > M) continue;
                int w = std::popcount(blocks[u] & blocks[v]);
                if (bu + bv - w < 16 - M) continue;
                U = u; Vrow = v;
                deg = base_deg; score = base_score;
                chosen10.clear();
                std::vector<uint64_t> av = all;
                for (int wi = 0; wi < W; ++wi) av[wi] &= ~(row_hits[u][wi] | row_hits[v][wi]);
                if (search_10s(std::move(av), T_need)) return true;
            }
        }
        return false;
    }
};

void test_mark_general(const Lines& blocks) {
    constexpr int outside = 22;
    constexpr Mask marker = 1u << outside;
    Lines fixed(9, marker), pairs;
    std::array<int, outside> bdeg{}, bscore{};
    for (int r = 0; r < outside; ++r) {
        bdeg[r] = std::popcount(blocks[r]);
        for (int j = 0; j < 9; ++j) if ((blocks[r] >> j) & 1u) fixed[j] |= 1u << r;
    }
    int mass = 0, t_S = 0, short_on_mark = 0;
    std::array<int, 9> cdeg{};
    for (int j = 0; j < 9; ++j) {
        int c = std::popcount(fixed[j]);
        if (c < 8 || c > 10) return;
        cdeg[j] = c; mass += c;
        if (c == 10) ++t_S;
        if (c == 8) ++short_on_mark;
        for (int i = 0; i < j; ++i) {
            Mask common = (fixed[i] & fixed[j]) & (marker - 1);
            if (std::popcount(common) > 5) return;
            for (int k = 0; k < i; ++k)
                if (std::popcount(common & fixed[k]) >= 3) throw std::invalid_argument("invalid mark");
            pairs.push_back(common);
        }
    }
    for (int r = 0; r < outside; ++r) {
        int s = 0;
        for (Mask b = blocks[r]; b; b &= b - 1) s += cdeg[std::countr_zero(b)] - 7;
        bscore[r] = s;
    }
    SupportGenerator gen(outside, pairs);
    auto L10 = gen.layer(10, 0u);
    std::erase_if(L10, [&](Mask m) {
        for (Mask c : fixed) if (std::popcount(m & c) > 5) return true;
        return false;
    });
    if (L10.size() < 6) return;

    Branch2BFast solver(fixed, L10, bdeg, bscore);
    solver.mark_def = 27 - (mass - 63);
    for (int q = short_on_mark; q <= 2; ++q) {
        if (t_S - q < 7) continue;
        if (solver.solve_for_q(q, t_S, short_on_mark, blocks)) {
            std::cout << "completion q=" << q;
            for (auto b : blocks) std::cout << ' ' << b;
            std::cout << '\n';
        }
    }
}

void test_mark_surv1b(const Lines& blocks) {
    constexpr int outside = 22;
    constexpr Mask marker = 1u << outside;
    int U_idx = -1, V_idx = -1;
    for (int r = 0; r < outside; ++r) {
        if (std::popcount(blocks[r]) == 5) {
            if (U_idx != -1) return;
            U_idx = r;
        }
    }
    if (U_idx < 0) return;
    Mask comp = 511u ^ blocks[U_idx];
    for (int r = 0; r < outside; ++r) {
        if (blocks[r] == comp) { V_idx = r; break; }
    }
    if (V_idx < 0) return;

    Lines fixed(9, marker), pairs;
    std::array<int, outside> bdeg{}, bscore{};
    for (int r = 0; r < outside; ++r) {
        bdeg[r] = std::popcount(blocks[r]);
        for (int j = 0; j < 9; ++j) if ((blocks[r] >> j) & 1u) fixed[j] |= 1u << r;
    }
    int mass = 0, t_S = 0;
    std::array<int, 9> cdeg{};
    for (int j = 0; j < 9; ++j) {
        int c = std::popcount(fixed[j]);
        if (c < 9 || c > 10) return;
        cdeg[j] = c; mass += c;
        if (c == 10) ++t_S;
        for (int i = 0; i < j; ++i) {
            Mask common = (fixed[i] & fixed[j]) & (marker - 1);
            if (std::popcount(common) > 5) return;
            for (int k = 0; k < i; ++k)
                if (std::popcount(common & fixed[k]) >= 3) throw std::invalid_argument("invalid mark");
            pairs.push_back(common);
        }
    }
    if (t_S != 8) return;
    for (int r = 0; r < outside; ++r) {
        int s = 0;
        for (Mask b = blocks[r]; b; b &= b - 1) s += cdeg[std::countr_zero(b)] - 7;
        bscore[r] = s;
    }
    SupportGenerator gen(outside, pairs);
    Mask allowed_rows = ((1u << outside) - 1u) ^ (1u << U_idx) ^ (1u << V_idx);
    Lines L10;
    gen.visit(allowed_rows, 0u, 10, 0u, L10);
    std::erase_if(L10, [&](Mask m) {
        for (Mask c : fixed) if (std::popcount(m & c) > 5) return true;
        return false;
    });
    if (L10.size() < 7) return;

    Branch2BFast solver(fixed, L10, bdeg, bscore);
    solver.mark_def = 27 - (mass - 63);
    solver.U = U_idx; solver.Vrow = V_idx;
    solver.T_need = 7; solver.M_need = 8; solver.N9_need = 8; solver.k_need = 0;
    solver.total_delta = 9;
    solver.deg = bdeg; solver.score = bscore;
    solver.chosen10.clear();
    std::vector<uint64_t> all(solver.W, ~0ULL);
    if (solver.V & 63) all[solver.W - 1] = (1ULL << (solver.V & 63)) - 1;
    if (solver.search_10s(std::move(all), 7)) {
        std::cout << "completion q=0";
        for (auto b : blocks) std::cout << ' ' << b;
        std::cout << '\n';
    }
}

int main(int argc, char** argv) {
    bool surv1b_mode = (argc >= 2 && std::string(argv[1]) == "--surv1b");
    size_t tested = 0;
    std::string line;
    while (std::getline(std::cin, line)) {
        std::istringstream in(line);
        Lines blocks;
        for (Mask b; in >> b;) blocks.push_back(b);
        if (blocks.size() != 22) return 2;
        if (surv1b_mode) test_mark_surv1b(blocks);
        else test_mark_general(blocks);
        ++tested;
    }
    std::cout << "tested " << tested << '\n';
}
