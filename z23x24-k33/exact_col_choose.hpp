// Exact-column-degree MRV + K33-free outside-row solver for column-side deficit locators.
// Given `fixed` (P marked rows on 23 cols + marker bit 23), `pool` (valid outside rows on 23 cols),
// `need` (exact number of outside rows to select), and `rem_deg[0..22]` (EXACT remaining degree of
// every column j in 0..22 on the `need` outside rows), decides whether `need` K33-compatible rows
// exist in `pool` achieving `rem_deg[0..22]` exactly.
// 100% SOUND: every valid full 23x24 completion MUST match `rem_deg[0..22]` exactly!
#pragma once
#include <algorithm>
#include <array>
#include <cstdint>
#include <vector>

struct ExactColChoose {
    using Mask = uint32_t;
    using Lines = std::vector<Mask>;
    static constexpr int COLS = 23;

    const Lines& pool;
    const Lines& base_fixed;
    int V;
    std::vector<Mask> base_pairs; // pairs of base_fixed with >=3 shared cols

    // Precomputed pairwise conflict: for any two rows a, b in pool,
    // they conflict if |a & b| > 6 (optional, skipped for 100% generality) or
    // if |a & b & base_fixed[k]| >= 3 for some k!
    // Even simpler & faster: store per-row adjacency bitset (lazy or small) + track added rows!
    int W;
    mutable std::vector<std::vector<uint64_t>> compat;
    std::array<std::vector<uint64_t>, COLS> col_hits;
    std::vector<uint8_t> row_sp;
    std::array<std::vector<uint64_t>, 4> sp_allow; // sp_allow[s] = candidates with row_sp <= s (for s=0..3)
    bool use_sp = false;
    bool found = false;
    Lines solution;

    ExactColChoose(const Lines& bf, const Lines& pl)
        : pool(pl), base_fixed(bf), V(int(pl.size())), W((V + 63) / 64), compat(V) {
        for (size_t i = 0; i < bf.size(); ++i)
            for (size_t j = i + 1; j < bf.size(); ++j) {
                Mask ab = (bf[i] & bf[j]) & ((1u << COLS) - 1);
                if (std::popcount(ab) >= 3) base_pairs.push_back(ab);
            }
        for (int c = 0; c < COLS; ++c) col_hits[c].assign(W, 0ULL);
        for (int i = 0; i < V; ++i)
            for (Mask m = pl[i]; m; m &= m - 1)
                col_hits[std::countr_zero(m)][i >> 6] |= 1ULL << (i & 63);
    }

    void set_spares(const std::vector<uint8_t>& sp) {
        row_sp = sp;
        use_sp = true;
        for (int s = 0; s < 4; ++s) sp_allow[s].assign(W, 0ULL);
        for (int i = 0; i < V; ++i) {
            int k = row_sp[i];
            for (int s = k; s < 4; ++s) sp_allow[s][i >> 6] |= 1ULL << (i & 63);
        }
    }

    const uint64_t* get_compat(int i) const {
        if (compat[i].empty()) {
            compat[i].assign(W, 0ULL);
            uint64_t* row_i = compat[i].data();
            Mask a = pool[i];
            Mask hits[64]; int nh = 0;
            for (Mask b : base_fixed) {
                Mask ab = a & b;
                if (std::popcount(ab) >= 3) hits[nh++] = ab;
            }
            for (int j = 0; j < V; ++j) {
                if (j == i) continue;
                Mask p = pool[j];
                bool ok = true;
                if (nh > 0 && std::popcount(a & p) >= 3) {
                    for (int k = 0; k < nh; ++k)
                        if (std::popcount(hits[k] & p) >= 3) { ok = false; break; }
                }
                if (ok) row_i[j >> 6] |= 1ULL << (j & 63);
            }
        }
        return compat[i].data();
    }

    inline void filter_triples(std::vector<uint64_t>& cand, Mask a, const Lines& added) const {
        if (added.empty()) return;
        Mask ahits[32]; int nah = 0;
        for (Mask b : added) {
            Mask ab = a & b;
            if (std::popcount(ab) >= 3) ahits[nah++] = ab;
        }
        if (nah == 0) return;
        for (int w = 0; w < W; ++w) {
            uint64_t bits = cand[w];
            while (bits) {
                int bit = std::countr_zero(bits); bits &= bits - 1;
                Mask p = pool[(w << 6) + bit];
                if (std::popcount(a & p) >= 3) {
                    for (int h = 0; h < nah; ++h)
                        if (std::popcount(ahits[h] & p) >= 3) { cand[w] &= ~(1ULL << bit); break; }
                }
            }
        }
    }

    bool dfs(std::vector<uint64_t> cand, Lines& added, int need, std::array<int, COLS> rem, int rem_sp) {
        if (need == 0) {
            for (int c = 0; c < COLS; ++c) if (rem[c] != 0) return false;
            solution = base_fixed;
            solution.insert(solution.end(), added.begin(), added.end());
            found = true;
            return true;
        }
        if (use_sp && rem_sp < 4) {
            for (int w = 0; w < W; ++w) cand[w] &= sp_allow[rem_sp][w];
        }
        // Fixpoint propagation:
        //  1. If rem[c] == 0: forbid all candidates hitting c
        //  2. If rem[c] == need: forbid all candidates missing c
        //  3. Count avail[c]; if avail[c] < rem[c] -> fail!
        //  4. If avail[c] == rem[c] > 0: pick first candidate hitting c immediately (forced)!
        while (true) {
            bool changed = false;
            int best_c = -1, best_slack = 1e9, best_avail = 1e9;
            int tot_cand = 0;
            for (int w = 0; w < W; ++w) tot_cand += std::popcount(cand[w]);
            if (tot_cand < need) return false;

            for (int c = 0; c < COLS; ++c) {
                if (rem[c] < 0 || rem[c] > need) return false;
                if (rem[c] == 0) {
                    for (int w = 0; w < W; ++w) {
                        uint64_t nw = cand[w] & ~col_hits[c][w];
                        if (nw != cand[w]) { cand[w] = nw; changed = true; }
                    }
                    continue;
                }
                if (rem[c] == need) {
                    for (int w = 0; w < W; ++w) {
                        uint64_t nw = cand[w] & col_hits[c][w];
                        if (nw != cand[w]) { cand[w] = nw; changed = true; }
                    }
                }
                int av = 0;
                for (int w = 0; w < W; ++w) av += std::popcount(cand[w] & col_hits[c][w]);
                if (av < rem[c]) return false;
                int slack = av - rem[c];
                if (slack < best_slack || (slack == best_slack && av < best_avail)) {
                    best_slack = slack; best_avail = av; best_c = c;
                }
            }
            if (changed) continue;
            if (best_c < 0) return false;

            // Collect candidates hitting best_c
            std::vector<int> hits;
            hits.reserve(best_avail);
            for (int w = 0; w < W; ++w) {
                uint64_t b = cand[w] & col_hits[best_c][w];
                while (b) {
                    int bit = std::countr_zero(b); b &= b - 1;
                    hits.push_back((w << 6) + bit);
                }
            }
            // Branch on choosing which row from `hits` is the earliest included row hitting best_c!
            // Since we MUST choose rem[best_c] rows from `hits`, the first chosen one MUST lie in
            // hits[0 .. best_avail - rem[best_c]]! (And when best_slack == 0, there is ONLY 1 choice: hits[0]!)
            int limit = best_avail - rem[best_c];
            for (int k = 0; k <= limit; ++k) {
                int v = hits[k];
                // Exclude v from cand for all subsequent branches (symmetry breaking!)
                cand[v >> 6] &= ~(1ULL << (v & 63));
                int nsp = use_sp ? (rem_sp - row_sp[v]) : rem_sp;
                if (nsp < 0) continue;
                Mask a = pool[v];
                // Check rem[c] >= 1 for all c in a
                bool ok = true;
                for (Mask m = a; m; m &= m - 1) {
                    if (rem[std::countr_zero(m)] <= 0) { ok = false; break; }
                }
                if (!ok) continue;
                std::vector<uint64_t> next(W);
                const uint64_t* rv = get_compat(v);
                for (int w = 0; w < W; ++w) next[w] = cand[w] & rv[w];
                filter_triples(next, a, added);
                auto nrem = rem;
                for (Mask m = a; m; m &= m - 1) --nrem[std::countr_zero(m)];
                added.push_back(a);
                if (dfs(std::move(next), added, need - 1, nrem, nsp)) return true;
                added.pop_back();
            }
            return false;
        }
    }

    bool solve(int need, const std::array<int, COLS>& rem_deg, int max_sp = 99) {
        if (V < need) return false;
        for (int c = 0; c < COLS; ++c) if (rem_deg[c] < 0 || rem_deg[c] > need) return false;
        std::vector<uint64_t> cand(W, ~0ULL);
        if (V & 63) cand[W - 1] = (1ULL << (V & 63)) - 1;
        Lines added; added.reserve(need);
        return dfs(std::move(cand), added, need, rem_deg, max_sp);
    }
};
