// Exact column-side completion test for #17 (8^1 9^7 10^16, m=(0,0,2,18,3)) on c=10 8 9^7 10^2.
// Input: 23 blocks on 10 points (1 nine-row, 7 ten-rows, 2 eleven-rows of a marked 10-column).
// Proved structure:
//   - All three 11-rows have (a8=1, a9=5, a10=5): c8 hits both marked 11-rows {r11a, r11b}.
//   - The 7 nine-columns split as: 3 hitting both {r11a, r11b}, 2 hitting only r11a, 2 hitting only r11b.
//   - The single outside 11-row hits c8, all 2 of onlyA, all 2 of onlyB, and exactly 1 of both (c*).
//   - Total spare across all 20 non-11-rows <= 2 (sp10 = 2*a8+a9-3, sp9 = 2*a8+a9-1).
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

static bool test_897102(const Lines& blocks, bool print_sol) {
    constexpr Mask marker = 1u << 23;
    Lines fixed(10, marker), pairs;
    for (int j = 0; j < 23; ++j) {
        if (blocks[j] >= (1u << 10) || std::popcount(blocks[j]) > 5)
            throw std::invalid_argument("invalid block");
        for (Mask m = blocks[j]; m; m &= m - 1)
            fixed[std::countr_zero(m)] |= 1u << j;
    }
    int r9 = -1, r11a = -1, r11b = -1;
    std::vector<int> non11;
    std::array<int, 10> deg{};
    for (int i = 0; i < 10; ++i) {
        deg[i] = std::popcount(fixed[i]);
        if (deg[i] == 9) { r9 = i; non11.push_back(i); }
        else if (deg[i] == 10) non11.push_back(i);
        else if (deg[i] == 11) { if (r11a < 0) r11a = i; else r11b = i; }
        else return false;
        for (int j = 0; j < i; ++j)
            pairs.push_back(fixed[i] & fixed[j] & (marker - 1));
    }
    if (r9 < 0 || r11b < 0 || non11.size() != 8) return false;

    std::vector<int> both_all, onlyA, onlyB;
    for (int j = 0; j < 23; ++j) {
        bool ha = (blocks[j] >> r11a) & 1u;
        bool hb = (blocks[j] >> r11b) & 1u;
        if (ha && hb) both_all.push_back(j);
        else if (ha) onlyA.push_back(j);
        else if (hb) onlyB.push_back(j);
    }
    if (both_all.size() < 4 || onlyA.size() < 2 || onlyB.size() < 2) return false;

    SupportGenerator generator(23, pairs);
    std::array<Lines, 12> available;
    std::array<bool, 12> gen_done{};
    auto get_layer = [&](int d) -> const Lines& {
        if (!gen_done[d]) { available[d] = generator.layer(d, 0); gen_done[d] = true; }
        return available[d];
    };

    auto try_assignment = [&](int c8, Mask both3, Mask only4, int spent_sp) -> bool {
        int rem_sp = 2 - spent_sp;
        Mask c8_mask = 1u << c8;
        Mask nines = both3 | only4;
        std::array<int, 23> rem_deg{};
        for (int j = 0; j < 23; ++j) {
            int cdeg = (j == c8) ? 8 : (((nines >> j) & 1u) ? 9 : 10);
            rem_deg[j] = cdeg - std::popcount(blocks[j]);
            if (rem_deg[j] < 0 || rem_deg[j] > 13) return false;
        }
        // Fix the single outside 11-row FIRST!
        // Must hit c8, ALL 4 of only4, and EXACTLY 1 of both3!
        Mask must_r11 = c8_mask | only4;
        Lines cand11;
        for (Mask row : get_layer(11)) {
            if ((row & must_r11) != must_r11) continue;
            if (std::popcount(row & both3) != 1) continue;
            bool ok = true;
            for (Mask m = row; m; m &= m - 1) if (rem_deg[std::countr_zero(m)] <= 0) { ok = false; break; }
            if (ok) cand11.push_back(row);
        }
        if (cand11.empty()) return false;

        Lines base_pool;
        std::vector<uint8_t> base_sp;
        int n9_ok = 0;
        for (Mask row : get_layer(9)) {
            int a8 = (row & c8_mask) ? 1 : 0;
            int a9 = std::popcount(row & nines);
            int sp = 2 * a8 + a9 - 1;
            if (sp < 0 || sp > rem_sp) continue;
            base_pool.push_back(row);
            base_sp.push_back(uint8_t(sp));
            ++n9_ok;
        }
        if (n9_ok == 0) return false;
        for (Mask row : get_layer(10)) {
            int a8 = (row & c8_mask) ? 1 : 0;
            int a9 = std::popcount(row & nines);
            int sp = 2 * a8 + a9 - 3;
            if (sp < 0 || sp > rem_sp) continue;
            base_pool.push_back(row);
            base_sp.push_back(uint8_t(sp));
        }

        for (Mask r11c : cand11) {
            auto rdeg = rem_deg;
            for (Mask m = r11c; m; m &= m - 1) --rdeg[std::countr_zero(m)];
            std::vector<Mask> new_p;
            for (Mask bf : fixed) {
                Mask ab = r11c & bf;
                if (std::popcount(ab) >= 3) new_p.push_back(ab);
            }
            Lines fpool;
            std::vector<uint8_t> fsp;
            fpool.reserve(base_pool.size());
            fsp.reserve(base_pool.size());
            std::array<int, 23> avail{};
            for (size_t bi = 0; bi < base_pool.size(); ++bi) {
                Mask row = base_pool[bi];
                bool ok = true;
                for (Mask m = row; m; m &= m - 1) if (rdeg[std::countr_zero(m)] <= 0) { ok = false; break; }
                if (!ok) continue;
                for (Mask np : new_p) if (std::popcount(row & np) >= 3) { ok = false; break; }
                if (!ok) continue;
                fpool.push_back(row);
                fsp.push_back(base_sp[bi]);
                for (Mask m = row; m; m &= m - 1) ++avail[std::countr_zero(m)];
            }
            bool deg_ok = true;
            for (int j = 0; j < 23; ++j) if (avail[j] < rdeg[j]) { deg_ok = false; break; }
            if (!deg_ok) continue;

            Lines f11 = fixed;
            f11.push_back(r11c);
            ExactColChoose ecc(f11, fpool);
            ecc.set_spares(fsp);
            if (ecc.solve(12, rdeg, rem_sp)) {
                if (print_sol) print_completion(ecc.solution);
                return true;
            }
        }
        return false;
    };

    for (size_t ic8 = 0; ic8 < both_all.size(); ++ic8) {
        int c8 = both_all[ic8];
        std::array<int, 10> min_b{};
        int forced_sp = 0;
        for (int i : non11) {
            int a8 = (blocks[c8] >> i) & 1u;
            int base = (i == r9) ? 1 : 3;
            int need = base - 2 * a8;
            if (need < 0) { forced_sp += -need; min_b[i] = 0; }
            else min_b[i] = need;
        }
        if (forced_sp > 2) continue;
        int left_sp = 2 - forced_sp;

        // Remaining blocks in both_all (excluding c8) are pairwise disjoint on non11 (already share r11a, r11b)!
        std::vector<int> gb;
        for (size_t k = 0; k < both_all.size(); ++k) if (k != ic8) gb.push_back(both_all[k]);

        std::array<int, 10> cur{};
        auto add_b = [&](int j, int d) { for (int i : non11) if ((blocks[j] >> i) & 1u) cur[i] += d; };
        auto ok_sp = [&]() -> bool {
            int sp = 0;
            for (int i : non11) if (cur[i] > min_b[i]) sp += cur[i] - min_b[i];
            return sp <= left_sp;
        };

        for (size_t a1 = 0; a1 < gb.size(); ++a1) {
            add_b(gb[a1], 1);
            if (ok_sp()) for (size_t a2 = a1 + 1; a2 < gb.size(); ++a2) {
                add_b(gb[a2], 1);
                if (ok_sp()) for (size_t a3 = a2 + 1; a3 < gb.size(); ++a3) {
                    add_b(gb[a3], 1);
                    if (ok_sp()) {
                        Mask both3 = (1u << gb[a1]) | (1u << gb[a2]) | (1u << gb[a3]);
                        for (size_t b1 = 0; b1 < onlyA.size(); ++b1) {
                            add_b(onlyA[b1], 1);
                            if (ok_sp()) for (size_t b2 = b1 + 1; b2 < onlyA.size(); ++b2) {
                                add_b(onlyA[b2], 1);
                                if (ok_sp()) {
                                    // Can 2 picks from onlyB reach min_b[i]?
                                    bool reach = true;
                                    for (int i : non11) if (cur[i] + 2 < min_b[i]) { reach = false; break; }
                                    if (reach) {
                                        Mask mA = (1u << onlyA[b1]) | (1u << onlyA[b2]);
                                        for (size_t c1 = 0; c1 < onlyB.size(); ++c1) {
                                            add_b(onlyB[c1], 1);
                                            if (ok_sp()) for (size_t c2 = c1 + 1; c2 < onlyB.size(); ++c2) {
                                                add_b(onlyB[c2], 1);
                                                bool ok = true; int sp = 0;
                                                for (int i : non11) {
                                                    if (cur[i] < min_b[i]) { ok = false; break; }
                                                    sp += cur[i] - min_b[i];
                                                }
                                                if (ok && sp <= left_sp) {
                                                    Mask only4 = mA | (1u << onlyB[c1]) | (1u << onlyB[c2]);
                                                    if (try_assignment(c8, both3, only4, forced_sp + sp)) return true;
                                                }
                                                add_b(onlyB[c2], -1);
                                            }
                                            add_b(onlyB[c1], -1);
                                        }
                                    }
                                }
                                add_b(onlyA[b2], -1);
                            }
                            add_b(onlyA[b1], -1);
                        }
                    }
                    add_b(gb[a3], -1);
                }
                add_b(gb[a2], -1);
            }
            add_b(gb[a1], -1);
        }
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
        if (test_897102(blocks, true)) return 0;
        ++seen;
    }
    std::cout << "excluded " << seen << '\n';
}
