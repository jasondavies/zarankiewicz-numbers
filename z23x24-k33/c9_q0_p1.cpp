// Exact column-side completion test for P1 (8^0 9^10 10^13 11^1, Delta=7) at weight 231, peak 27.
// Input: 23 blocks on 9 points (the 9 rows of a marked 9-column of type 9^6 10^3, load 84).
// Proved structure:
//   - Exactly four 11-rows, all 9^7 10^4 (a9=7, a11=0, sc=26); unique 4x10 submatrix on the 10 nine-cols.
//   - On the 3 marked 11-rows, EXACTLY ONE block (twin9) hits all 3, and twin9 MUST be a nine-column.
//   - Among the other 8 remaining nine-columns, 7 hit 2 of the three 11-rows (pair counts {3,2,2})
//     and 1 hits 1 of the three 11-rows (the row opposite the 3-pair).
//   - Unique 11-column c11 misses all 3 marked 11-rows; every <=9-row hits c11.
//   - Every non-11-row hits <= 4 nine-columns total; spare deficit across all 19 non-11-rows is <= 3.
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

static bool test_p1(const Lines& blocks, int target, bool print_sol) {
    constexpr Mask marker = 1u << 23;
    Lines fixed(9, marker), pairs;
    for (int j = 0; j < 23; ++j) {
        if (blocks[j] >= (1u << 9) || std::popcount(blocks[j]) > 5)
            throw std::invalid_argument("invalid block");
        for (Mask m = blocks[j]; m; m &= m - 1)
            fixed[std::countr_zero(m)] |= 1u << j;
    }
    int mass = 0;
    std::array<int, 9> degree{};
    std::vector<int> r11;
    Mask rows11 = 0;
    for (int i = 0; i < 9; ++i) {
        degree[i] = std::popcount(fixed[i]);
        if (degree[i] == 11) { r11.push_back(i); rows11 |= 1u << i; }
        else if (degree[i] != 10) return false;
        mass += degree[i];
        for (int j = 0; j < i; ++j)
            pairs.push_back(fixed[i] & fixed[j] & (marker - 1));
    }
    if (r11.size() != 3) return false;

    // Step 1: Identify unique twin9 hitting all 3 marked 11-rows, plus weight-2, weight-1, weight-0 blocks on rows11!
    int twin9 = -1, h3 = 0;
    std::array<std::vector<int>, 3> by_pair; // by_pair[p] = blocks missing r11[p] and hitting the other two
    std::array<std::vector<int>, 3> by_single; // by_single[p] = blocks hitting ONLY r11[p]
    std::vector<int> c11_cands; // blocks missing ALL 3 of r11
    for (int j = 0; j < 23; ++j) {
        Mask m = blocks[j] & rows11;
        int c = std::popcount(m);
        if (c == 3) { twin9 = j; ++h3; }
        else if (c == 2) {
            for (int p = 0; p < 3; ++p)
                if (!((m >> r11[p]) & 1u)) { by_pair[p].push_back(j); break; }
        } else if (c == 1) {
            for (int p = 0; p < 3; ++p)
                if ((m >> r11[p]) & 1u) { by_single[p].push_back(j); break; }
        } else {
            c11_cands.push_back(j);
        }
    }
    if (h3 != 1 || c11_cands.empty()) return false;
    // Check if at least one orientation p in {0,1,2} has |by_pair[p]|>=3, other two >=2, and |by_single[p]|>=1!
    std::vector<int> valid_ori;
    for (int p = 0; p < 3; ++p) {
        int q1 = (p + 1) % 3, q2 = (p + 2) % 3;
        if ((int)by_pair[p].size() >= 3 && (int)by_pair[q1].size() >= 2 &&
            (int)by_pair[q2].size() >= 2 && (int)by_single[p].size() >= 1)
            valid_ori.push_back(p);
    }
    if (valid_ori.empty()) return false;

    SupportGenerator generator(23, pairs);
    std::array<Lines, 12> available;
    std::array<bool, 12> gen_done{};
    auto get_layer = [&](int d) -> const Lines& {
        if (!gen_done[d]) { available[d] = generator.layer(d, 0); gen_done[d] = true; }
        return available[d];
    };
    std::vector<Mask> p3;
    for (Mask p : pairs) if (std::popcount(p) >= 3) p3.push_back(p);

    // Targeted d=8 generator: must hit c11, a9 <= rem_spare - 2 (0 or 1)!
    auto gen_d8_targeted = [&](Mask c11_mask, Mask nines_rem, int rem_spare, Lines& out) {
        if (rem_spare < 2) return;
        Mask tens = ((1u << 23) - 1) & ~(c11_mask | nines_rem);
        std::vector<int> tpos, npos;
        for (int j = 0; j < 23; ++j) {
            if ((tens >> j) & 1u) tpos.push_back(j);
            else if ((nines_rem >> j) & 1u) npos.push_back(j);
        }
        auto rec = [&](auto& self, int idx, int rem, Mask cur) -> void {
            for (Mask p : p3) if (std::popcount(cur & p) > 2) return;
            if (rem == 0) { out.push_back(cur); return; }
            if ((int)tpos.size() - idx < rem) return;
            self(self, idx + 1, rem - 1, cur | (1u << tpos[idx]));
            self(self, idx + 1, rem, cur);
        };
        rec(rec, 0, 7, c11_mask);
        if (rem_spare >= 3) {
            for (int nj : npos) rec(rec, 0, 6, c11_mask | (1u << nj));
        }
    };

    auto try_assignment = [&](Mask c11_mask, Mask nines_rem, Mask g0_mask, int spent_spare) -> bool {
        int rem_spare = 3 - spent_spare;
        Mask twin_bit = 1u << twin9;
        // Exact required 7 nine-cols on r_4: must hit ALL of (nines_rem & ~twin_bit & ~g0_mask) [5 cols]
        // and EXACTLY 2 of the 3 cols in g0_mask!
        Mask must_r4 = nines_rem & ~twin_bit & ~g0_mask;
        // First check basic rem_deg feasibility BEFORE generating layers!
        std::array<int, 23> rem_deg{};
        for (int j = 0; j < 23; ++j) {
            int cdeg = ((c11_mask >> j) & 1u) ? 11 : (((nines_rem >> j) & 1u) ? 9 : 10);
            rem_deg[j] = cdeg - std::popcount(blocks[j]);
            if (rem_deg[j] < 0 || rem_deg[j] > 14) return false;
        }
        // Generate d=11 FIRST! Find ALL valid 4th 11-rows r_4!
        Lines cand_r4;
        for (Mask row : get_layer(11)) {
            if (row & (c11_mask | twin_bit)) continue;
            if ((row & must_r4) != must_r4) continue;
            if (std::popcount(row & g0_mask) != 2) continue;
            bool ok_d = true;
            for (Mask m = row; m; m &= m - 1)
                if (rem_deg[std::countr_zero(m)] <= 0) { ok_d = false; break; }
            if (ok_d) cand_r4.push_back(row);
        }
        if (cand_r4.empty()) return false;

        // Collect all valid outside d=10, 9, 8 rows with exact spare costs!
        Lines base_pool;
        std::vector<uint8_t> base_sp;
        int n9_ok = 0;
        for (Mask row : get_layer(9)) {
            if (!(row & c11_mask)) continue;
            int a9 = std::popcount(row & nines_rem);
            if (a9 > 4) continue;
            int ell = a9 - 1;
            if (ell < 0 || ell > rem_spare) continue;
            base_pool.push_back(row);
            base_sp.push_back(uint8_t(ell));
            ++n9_ok;
        }
        if (n9_ok == 0) return false; // Both P1 profiles have >= 1 nine-row!
        for (Mask row : get_layer(10)) {
            int a9 = std::popcount(row & nines_rem);
            if (a9 > 4) continue;
            int a11 = (row & c11_mask) ? 1 : 0;
            int ell = a9 - 3 - a11;
            if (ell < 0 || ell > rem_spare) continue;
            base_pool.push_back(row);
            base_sp.push_back(uint8_t(ell));
        }
        {
            size_t before = base_pool.size();
            gen_d8_targeted(c11_mask, nines_rem, rem_spare, base_pool);
            for (size_t i = before; i < base_pool.size(); ++i) {
                int a9 = std::popcount(base_pool[i] & nines_rem);
                base_sp.push_back(uint8_t(a9 + 2)); // d=8 spends 2 + a9 spare units!
            }
        }

        // Fix each valid r_4 FIRST -> filters base_pool against all 9 pairs (r_4 & fixed[i])!
        for (Mask r4 : cand_r4) {
            auto rdeg = rem_deg;
            for (Mask m = r4; m; m &= m - 1) --rdeg[std::countr_zero(m)];
            std::vector<Mask> r4_pairs;
            for (Mask b : fixed) {
                Mask ab = r4 & b;
                if (std::popcount(ab) >= 3) r4_pairs.push_back(ab);
            }
            Lines fpool;
            std::vector<uint8_t> fsp;
            fpool.reserve(base_pool.size());
            fsp.reserve(base_pool.size());
            std::array<int, 23> avail_hits{};
            for (size_t bi = 0; bi < base_pool.size(); ++bi) {
                Mask row = base_pool[bi];
                bool ok = true;
                for (Mask m = row; m; m &= m - 1)
                    if (rdeg[std::countr_zero(m)] <= 0) { ok = false; break; }
                if (!ok) continue;
                if (std::popcount(row & r4) >= 3) {
                    for (Mask rp : r4_pairs)
                        if (std::popcount(row & rp) >= 3) { ok = false; break; }
                }
                if (!ok) continue;
                fpool.push_back(row);
                fsp.push_back(base_sp[bi]);
                for (Mask m = row; m; m &= m - 1) ++avail_hits[std::countr_zero(m)];
            }
            bool deg_ok = true;
            for (int j = 0; j < 23; ++j) if (avail_hits[j] < rdeg[j]) { deg_ok = false; break; }
            if (!deg_ok) continue;

            Lines fixed10 = fixed;
            fixed10.push_back(r4);
            ExactColChoose ecc(fixed10, fpool);
            ecc.set_spares(fsp);
            if (ecc.solve(13, rdeg, rem_spare)) {
                if (print_sol) print_completion(ecc.solution);
                return true;
            }
        }
        return false;
    };

    // For each candidate c11, compute the allowed [lo, hi] for the 8 remaining nine-cols (excluding twin9!)
    // on each of the 6 marked 10-rows!
    std::vector<int> r10;
    for (int i = 0; i < 9; ++i) if (degree[i] == 10) r10.push_back(i);

    for (int c11 : c11_cands) {
        Mask c11_mask = 1u << c11;
        // On each marked 10-row i:
        //   a9_rem = 2 + a11 + ell_i, with a9_rem <= 3 (so if a11==1, a9_rem == 3 & ell_i == 0;
        //                                              if a11==0, a9_rem in {2, 3} & ell_i = a9_rem - 2)
        // Subtract twin9's hit on row i to get need8_lo[i], need8_hi[i]!
        std::array<int, 9> lo8{}, hi8{};
        bool ok_c11 = true;
        for (int i : r10) {
            int hit_c11 = (blocks[c11] >> i) & 1u;
            int hit_twin = (blocks[twin9] >> i) & 1u;
            if (hit_c11) {
                lo8[i] = 3 - hit_twin;
                hi8[i] = 3 - hit_twin;
            } else {
                lo8[i] = 2 - hit_twin;
                hi8[i] = 3 - hit_twin;
            }
            if (lo8[i] < 0) { ok_c11 = false; break; }
        }
        if (!ok_c11) continue;

        // Enumerate choices of 8 nine-cols matching one of valid_ori:
        //   3 from by_pair[p], 2 from by_pair[q1], 2 from by_pair[q2], 1 from by_single[p]!
        // Total choices per orientation is tiny: C(|bp[p]|,3)*C(|bp[q1]|,2)*C(|bp[q2]|,2)*|bs[p]|,
        // and we prune IMMEDIATELY on hi8[i] and sum of spare > 3!
        for (int p : valid_ori) {
            int q1 = (p + 1) % 3, q2 = (p + 2) % 3;
            const auto& g0 = by_pair[p];   // pick 3
            const auto& g1 = by_pair[q1];  // pick 2
            const auto& g2 = by_pair[q2];  // pick 2
            const auto& g3 = by_single[p]; // pick 1
            // Quick upper bound check on total availability on each 10-row
            std::array<int, 9> cur{};
            auto check_hi = [&]() -> bool {
                int sp = 0;
                for (int i : r10) {
                    if (cur[i] > hi8[i]) return false;
                    if (cur[i] > lo8[i]) sp += cur[i] - lo8[i];
                }
                return sp <= 3;
            };
            auto add_b = [&](int j, int delta) {
                for (int i : r10) if ((blocks[j] >> i) & 1u) cur[i] += delta;
            };
            // Recursive 4-group pick (groups of sizes 3, 2, 2, 1):
            for (size_t a = 0; a < g0.size(); ++a) {
                add_b(g0[a], 1);
                if (!check_hi()) { add_b(g0[a], -1); continue; }
                for (size_t b = a + 1; b < g0.size(); ++b) {
                    add_b(g0[b], 1);
                    if (!check_hi()) { add_b(g0[b], -1); continue; }
                    for (size_t c = b + 1; c < g0.size(); ++c) {
                        add_b(g0[c], 1);
                        if (!check_hi()) { add_b(g0[c], -1); continue; }
                        Mask g0_mask = (1u << g0[a]) | (1u << g0[b]) | (1u << g0[c]);
                        Mask m0 = (1u << twin9) | g0_mask;
                        for (size_t d1 = 0; d1 < g1.size(); ++d1) {
                            add_b(g1[d1], 1);
                            if (!check_hi()) { add_b(g1[d1], -1); continue; }
                            for (size_t d2 = d1 + 1; d2 < g1.size(); ++d2) {
                                add_b(g1[d2], 1);
                                if (!check_hi()) { add_b(g1[d2], -1); continue; }
                                Mask m1 = m0 | (1u << g1[d1]) | (1u << g1[d2]);
                                for (size_t e1 = 0; e1 < g2.size(); ++e1) {
                                    add_b(g2[e1], 1);
                                    if (!check_hi()) { add_b(g2[e1], -1); continue; }
                                    for (size_t e2 = e1 + 1; e2 < g2.size(); ++e2) {
                                        add_b(g2[e2], 1);
                                        if (!check_hi()) { add_b(g2[e2], -1); continue; }
                                        // Now check if remaining 1 pick from g3 can satisfy all lo8[i]!
                                        bool can_reach = true;
                                        for (int i : r10) if (cur[i] + 1 < lo8[i]) { can_reach = false; break; }
                                        if (can_reach) {
                                            Mask m2 = m1 | (1u << g2[e1]) | (1u << g2[e2]);
                                            for (int f : g3) {
                                                add_b(f, 1);
                                                bool ok = true;
                                                int sp = 0;
                                                for (int i : r10) {
                                                    if (cur[i] < lo8[i] || cur[i] > hi8[i]) { ok = false; break; }
                                                    sp += cur[i] - lo8[i];
                                                }
                                                if (ok && sp <= 3) {
                                                    if (try_assignment(c11_mask, m2 | (1u << f), g0_mask, sp)) return true;
                                                }
                                                add_b(f, -1);
                                            }
                                        }
                                        add_b(g2[e2], -1);
                                    }
                                    add_b(g2[e1], -1);
                                }
                                add_b(g1[d2], -1);
                            }
                            add_b(g1[d1], -1);
                        }
                        add_b(g0[c], -1);
                    }
                    add_b(g0[b], -1);
                }
                add_b(g0[a], -1);
            }
        }
    }
    return false;
}

int main(int argc, char** argv) {
    int target = (argc >= 2) ? std::stoi(argv[1]) : 231;
    int seen = 0;
    std::string line;
    while (std::getline(std::cin, line)) {
        std::istringstream input(line);
        Lines blocks;
        for (Mask b; input >> b;) blocks.push_back(b);
        if (blocks.size() != 23) return 2;
        if (test_p1(blocks, target, true)) return 0;
        ++seen;
    }
    std::cout << "excluded " << seen << '\n';
}
