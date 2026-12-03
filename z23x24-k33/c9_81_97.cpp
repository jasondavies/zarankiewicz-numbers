// Exact column-side completion test for #17 (8^1 9^7 10^16, m=(0,0,2,18,3)) on c_* = c=9 9^6 10^3!
// Input: 23 blocks on 9 points (the 3 eleven-rows and 6 ten-rows of the unique 9-col c* hitting all 3 eleven-rows).
// Proved structure:
//   - Unique block c8 hits all 3 marked 11-rows {r0, r1, r2}.
//   - Remaining 6 nine-columns split as 2 hitting {r0,r1}, 2 hitting {r0,r2}, 2 hitting {r1,r2}.
//   - No outside 11-rows! Outside rows are 12 ten-rows + 2 nine-rows.
//   - Total spare across all 20 non-11-rows <= 2 (where on marked 10-row i: 2*a8 + (1+a9_rem) - 3 = 2*a8 + a9_rem - 2 >= 0;
//     on outside 10-row: 2*a8 + a9_rem - 3 >= 0; on outside 9-row: 2*a8 + a9_rem - 1 >= 0).
#define MARKED_BORDER_LIBRARY
#include "../z16x18-k33/borders.cpp"
#include "exact_col_choose.hpp"
#include <algorithm>
#include <array>
#include <cstdint>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

static bool test_cstar(const Lines& blocks, bool print_sol) {
    constexpr Mask marker = 1u << 23;
    Lines fixed(9, marker), pairs;
    for (int j = 0; j < 23; ++j) {
        if (blocks[j] >= (1u << 9) || std::popcount(blocks[j]) > 5)
            throw std::invalid_argument("invalid block");
        for (Mask m = blocks[j]; m; m &= m - 1)
            fixed[std::countr_zero(m)] |= 1u << j;
    }
    std::vector<int> r11, r10;
    Mask rows11 = 0;
    for (int i = 0; i < 9; ++i) {
        int d = std::popcount(fixed[i]);
        if (d == 11) { r11.push_back(i); rows11 |= 1u << i; }
        else if (d == 10) r10.push_back(i);
        else return false;
        for (int j = 0; j < i; ++j)
            pairs.push_back(fixed[i] & fixed[j] & (marker - 1));
    }
    if (r11.size() != 3) return false;

    // Identify unique c8 hitting all 3 of r11, and the 3 pair-groups g[p] missing r11[p] and hitting the other two!
    int c8 = -1, h3 = 0;
    std::array<std::vector<int>, 3> gp;
    for (int j = 0; j < 23; ++j) {
        Mask m = blocks[j] & rows11;
        int c = std::popcount(m);
        if (c == 3) { c8 = j; ++h3; }
        else if (c == 2) {
            for (int p = 0; p < 3; ++p)
                if (!((m >> r11[p]) & 1u)) { gp[p].push_back(j); break; }
        }
    }
    if (h3 != 1) return false;
    for (int p = 0; p < 3; ++p) if (gp[p].size() < 2) return false;

    // On each marked 10-row i:
    //   If c8 hits i (a8==1): NO other nine-col can hit i (K33 with c8, c*, h_a, h_b!), so a9_rem == 0 and sp = 0!
    //   If c8 misses i (a8==0): a9_rem >= 2, and sp = a9_rem - 2 in [0, 2]!
    //   Wait: check K33 for a8==1 on marked 10-row i! If block j in gp[p] hits i AND c8 hits i,
    //   then {c*, c8, j} all hit {r11[q1], r11[q2], i} => K33! (Automatic from pairs, and we prune immediately!)
    std::array<int, 9> lo{}, hi{};
    Mask c8_on_r10 = blocks[c8] & ~rows11;
    for (int i : r10) {
        if ((blocks[c8] >> i) & 1u) { lo[i] = 0; hi[i] = 0; }
        else { lo[i] = 2; hi[i] = 4; }
    }
    // Filter gp[p]: cannot hit c8_on_r10!
    for (int p = 0; p < 3; ++p) {
        std::vector<int> f;
        for (int j : gp[p]) if (!(blocks[j] & c8_on_r10)) f.push_back(j);
        if (f.size() < 2) return false;
        gp[p] = std::move(f);
    }

    SupportGenerator generator(23, pairs);
    std::array<Lines, 11> available;
    std::array<bool, 11> gen_done{};
    auto get_layer = [&](int d) -> const Lines& {
        if (!gen_done[d]) { available[d] = generator.layer(d, 0); gen_done[d] = true; }
        return available[d];
    };

    std::vector<Mask> p3;
    for (Mask p : pairs) if (std::popcount(p) >= 3) p3.push_back(p);

    Mask c8_mask = 1u << c8;
    auto try_assignment = [&](Mask nines_rem, int spent_sp) -> bool {
        int rem_sp = 2 - spent_sp;
        std::array<int, 23> rem_deg{};
        Mask must_both = 0, must_one = 0;
        for (int j = 0; j < 23; ++j) {
            bool is_c8 = (j == c8);
            bool is_9  = ((nines_rem >> j) & 1u) != 0;
            int cdeg = is_c8 ? 8 : (is_9 ? 9 : 10);
            rem_deg[j] = cdeg - std::popcount(blocks[j]);
            if (rem_deg[j] < 0 || rem_deg[j] > 14) return false;
            if (!is_c8 && !is_9) {
                int h11 = std::popcount(blocks[j] & rows11);
                if (h11 == 3) return false; // k_3 == 0!
                if (h11 == 2) must_both |= 1u << j; // no L>=92 and no 8 9^7 10^2 => must hit BOTH r1, r2!
                else if (h11 == 1) must_one |= 1u << j; // no 9^9 10^1 => must hit >=1 of r1, r2!
            }
        }
        int k2 = std::popcount(must_both);
        if (k2 > 8) return false;
        // Must_both columns must each have rem_deg >= 2 (hit by both r1 and r2!)
        for (Mask m = must_both; m; m &= m - 1) if (rem_deg[std::countr_zero(m)] < 2) return false;
        // Check must_both itself against p3
        for (Mask p : p3) if (std::popcount(must_both & p) > 2) return false;

        // Targeted d=9 generator: starts from must_both, picks (a8, a9) with 2*a8+a9-1 in [0, rem_sp],
        // and fills remaining 9 - k2 - a8 - a9 columns from tens \ must_both (with rem_deg >= 1)!
        std::vector<int> npos, tpos;
        for (int j = 0; j < 23; ++j) {
            if (rem_deg[j] <= 0) continue;
            if (j == c8 || ((must_both >> j) & 1u)) continue;
            if ((nines_rem >> j) & 1u) npos.push_back(j);
            else tpos.push_back(j);
        }
        std::vector<std::pair<Mask, uint8_t>> cand9;
        auto fill_t = [&](auto& self, int idx, int rem, Mask cur, uint8_t sp) -> void {
            if (rem == 0) { cand9.push_back({cur, sp}); return; }
            if ((int)tpos.size() - idx < rem) return;
            Mask nc = cur | (1u << tpos[idx]);
            bool ok = true;
            for (Mask p : p3) if (std::popcount(nc & p) > 2) { ok = false; break; }
            if (ok) self(self, idx + 1, rem - 1, nc, sp);
            self(self, idx + 1, rem, cur, sp);
        };
        // Case a8 == 0: pick a9 in [1 .. 1 + rem_sp] from npos
        auto pick_n = [&](auto& self, int idx, int need_n, Mask cur, int a8) -> void {
            if (need_n == 0) {
                int a9 = std::popcount(cur & nines_rem);
                int sp = 2 * a8 + a9 - 1;
                int rem_t = 9 - k2 - a8 - a9;
                if (rem_t >= 0 && sp >= 0 && sp <= rem_sp)
                    fill_t(fill_t, 0, rem_t, cur, uint8_t(sp));
                return;
            }
            if ((int)npos.size() - idx < need_n) return;
            Mask nc = cur | (1u << npos[idx]);
            bool ok = true;
            for (Mask p : p3) if (std::popcount(nc & p) > 2) { ok = false; break; }
            if (ok) self(self, idx + 1, need_n - 1, nc, a8);
            self(self, idx + 1, need_n, cur, a8);
        };
        for (int a9 = 1; a9 <= 1 + rem_sp; ++a9)
            pick_n(pick_n, 0, a9, must_both, 0);
        // Case a8 == 1 (only if rem_sp >= 1 and rem_deg[c8] > 0):
        if (rem_sp >= 1 && rem_deg[c8] > 0) {
            Mask mc8 = must_both | c8_mask;
            bool ok = true;
            for (Mask p : p3) if (std::popcount(mc8 & p) > 2) { ok = false; break; }
            if (ok) {
                for (int a9 = 0; a9 <= rem_sp - 1; ++a9)
                    pick_n(pick_n, 0, a9, mc8, 1);
            }
        }
        if (cand9.size() < 2) return false;

        // Pick K33-compatible pairs (r1, r2) covering must_one FIRST!
        std::vector<std::tuple<Mask, Mask, int>> r9_pairs;
        for (size_t a = 0; a < cand9.size(); ++a) {
            Mask r1 = cand9[a].first;
            int sp1 = cand9[a].second;
            for (size_t b = a + 1; b < cand9.size(); ++b) {
                int sp12 = sp1 + cand9[b].second;
                if (sp12 > rem_sp) continue;
                Mask r2 = cand9[b].first;
                if (((r1 | r2) & must_one) != must_one) continue;
                // Check rem_deg >= 2 on r1 & r2
                bool ok = true;
                for (Mask m = r1 & r2; m; m &= m - 1)
                    if (rem_deg[std::countr_zero(m)] < 2) { ok = false; break; }
                if (!ok) continue;
                // Check K33 of (r1, r2) with fixed
                Mask r12 = r1 & r2;
                if (std::popcount(r12) >= 3) {
                    for (Mask bf : fixed) if (std::popcount(r12 & bf) >= 3) { ok = false; break; }
                }
                if (ok) r9_pairs.push_back({r1, r2, rem_sp - sp12});
            }
        }
        if (r9_pairs.empty()) return false;

        // Only now generate d=10!
        Lines base10;
        std::vector<uint8_t> base10_sp;
        for (Mask row : get_layer(10)) {
            int a8 = (row & c8_mask) ? 1 : 0;
            int a9 = std::popcount(row & nines_rem);
            int sp = 2 * a8 + a9 - 3;
            if (sp < 0 || sp > rem_sp) continue;
            base10.push_back(row);
            base10_sp.push_back(uint8_t(sp));
        }

        for (auto [r1, r2, left_sp] : r9_pairs) {
            auto rdeg = rem_deg;
            for (Mask m = r1; m; m &= m - 1) --rdeg[std::countr_zero(m)];
            for (Mask m = r2; m; m &= m - 1) --rdeg[std::countr_zero(m)];
            Lines f11 = fixed;
            f11.push_back(r1);
            f11.push_back(r2);
            std::vector<Mask> new_p;
            for (int k = 9; k < 11; ++k)
                for (int j = 0; j < k; ++j) {
                    Mask ab = f11[k] & f11[j];
                    if (std::popcount(ab) >= 3) new_p.push_back(ab);
                }
            Lines fpool;
            std::vector<uint8_t> fsp;
            fpool.reserve(base10.size());
            fsp.reserve(base10.size());
            std::array<int, 23> avail{};
            for (size_t bi = 0; bi < base10.size(); ++bi) {
                if (base10_sp[bi] > left_sp) continue;
                Mask row = base10[bi];
                bool ok = true;
                for (Mask m = row; m; m &= m - 1) if (rdeg[std::countr_zero(m)] <= 0) { ok = false; break; }
                if (!ok) continue;
                for (Mask np : new_p) if (std::popcount(row & np) >= 3) { ok = false; break; }
                if (!ok) continue;
                fpool.push_back(row);
                fsp.push_back(base10_sp[bi]);
                for (Mask m = row; m; m &= m - 1) ++avail[std::countr_zero(m)];
            }
            bool deg_ok = true;
            for (int j = 0; j < 23; ++j) if (avail[j] < rdeg[j]) { deg_ok = false; break; }
            if (!deg_ok) continue;

            ExactColChoose ecc(f11, fpool);
            ecc.set_spares(fsp);
            if (ecc.solve(12, rdeg, left_sp)) {
                if (print_sol) print_completion(ecc.solution);
                return true;
            }
        }
        return false;
    };

    // Enumerate 2 from gp[0], 2 from gp[1], 2 from gp[2] (with no two from the same group sharing a marked 10-row!
    // Wait: two cols in gp[p] ALREADY share {r11[q1], r11[q2]}, so if they share a marked 10-row i, then {c*, j1, j2}
    // share {r11[q1], r11[q2], i} => K33! Already forbidden by blocks[j1] & blocks[j2] <= 2, which means
    // (blocks[j1] & blocks[j2] & ~rows11) == 0!)
    std::array<int, 9> cur{};
    auto add_b = [&](int j, int delta) {
        for (int i : r10) if ((blocks[j] >> i) & 1u) cur[i] += delta;
    };
    auto check_hi = [&]() -> bool {
        int sp = 0;
        for (int i : r10) {
            if (cur[i] > hi[i]) return false;
            if (cur[i] > lo[i]) sp += cur[i] - lo[i];
        }
        return sp <= 2;
    };

    const auto& g0 = gp[0];
    const auto& g1 = gp[1];
    const auto& g2 = gp[2];
    for (size_t a1 = 0; a1 < g0.size(); ++a1) {
        add_b(g0[a1], 1);
        for (size_t a2 = a1 + 1; a2 < g0.size(); ++a2) {
            if ((blocks[g0[a1]] & blocks[g0[a2]]) & ~rows11) continue;
            add_b(g0[a2], 1);
            if (check_hi()) {
                Mask m0 = (1u << g0[a1]) | (1u << g0[a2]);
                for (size_t b1 = 0; b1 < g1.size(); ++b1) {
                    add_b(g1[b1], 1);
                    if (check_hi()) {
                        for (size_t b2 = b1 + 1; b2 < g1.size(); ++b2) {
                            if ((blocks[g1[b1]] & blocks[g1[b2]]) & ~rows11) continue;
                            add_b(g1[b2], 1);
                            if (check_hi()) {
                                // Check if remaining 2 picks from g2 can reach lo[i] (at most +1 per i since disjoint!)
                                bool reach = true;
                                for (int i : r10) if (cur[i] + 1 < lo[i]) { reach = false; break; }
                                if (reach) {
                                    Mask m1 = m0 | (1u << g1[b1]) | (1u << g1[b2]);
                                    for (size_t c1 = 0; c1 < g2.size(); ++c1) {
                                        add_b(g2[c1], 1);
                                        if (check_hi()) {
                                            for (size_t c2 = c1 + 1; c2 < g2.size(); ++c2) {
                                                if ((blocks[g2[c1]] & blocks[g2[c2]]) & ~rows11) continue;
                                                add_b(g2[c2], 1);
                                                bool ok = true; int sp = 0;
                                                for (int i : r10) {
                                                    if (cur[i] < lo[i] || cur[i] > hi[i]) { ok = false; break; }
                                                    sp += cur[i] - lo[i];
                                                }
                                                if (ok && sp <= 2) {
                                                    if (try_assignment(m1 | (1u << g2[c1]) | (1u << g2[c2]), sp))
                                                        return true;
                                                }
                                                add_b(g2[c2], -1);
                                            }
                                        }
                                        add_b(g2[c1], -1);
                                    }
                                }
                            }
                            add_b(g1[b2], -1);
                        }
                    }
                    add_b(g1[b1], -1);
                }
            }
            add_b(g0[a2], -1);
        }
        add_b(g0[a1], -1);
    }
    return false;
}

int main() {
    int seen = 0;
    std::string line;
    while (std::getline(std::cin, line)) {
        std::istringstream input(line);
        Lines blocks;
        for (Mask b; input >> b;) blocks.push_back(b);
        if (blocks.size() != 23) return 2;
        if (test_cstar(blocks, true)) return 0;
        ++seen;
    }
    std::cout << "excluded " << seen << '\n';
}
