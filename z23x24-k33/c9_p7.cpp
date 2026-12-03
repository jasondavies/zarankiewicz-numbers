// Exact column-side completion test for P7 (8^1 9^9 10^12 11^2, Delta=3) at weight 231, peak 27.
// Input: 23 blocks on 9 points (the 9 rows of a marked 9-column of type 9^7 10 11, load 84).
// Proved structure (only surviving row profile m=(0,0,3,17,2,1), ZERO spare deficit!):
//   - 1x d=12: (a8=1, a9=8, a11=0)  [on the mark!]
//   - 2x d=11: (a11=0, 2*a8+a9=7)   [1 on the mark, 1 outside!]
//   - 17x d=10: (2*a8+a9-a11=3)     [7 on the mark, 10 outside!]
//   - 3x d=9:  (a8=0, a9=2, a11=2)  [all 3 outside!]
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

static bool test_p7(const Lines& blocks, int target, bool print_sol) {
    constexpr Mask marker = 1u << 23;
    Lines fixed(9, marker), pairs;
    for (int j = 0; j < 23; ++j) {
        if (blocks[j] >= (1u << 9) || std::popcount(blocks[j]) > 5)
            throw std::invalid_argument("invalid block");
        for (Mask m = blocks[j]; m; m &= m - 1)
            fixed[std::countr_zero(m)] |= 1u << j;
    }
    int mass = 0, r12 = -1, r11 = -1;
    std::array<int, 9> degree{};
    for (int i = 0; i < 9; ++i) {
        degree[i] = std::popcount(fixed[i]);
        if (degree[i] == 12) r12 = i;
        else if (degree[i] == 11) r11 = i;
        else if (degree[i] != 10) return false;
        mass += degree[i];
        for (int j = 0; j < i; ++j)
            pairs.push_back(fixed[i] & fixed[j] & (marker - 1));
    }
    if (r12 < 0 || r11 < 0) return false;
    Mask hi_rows = (1u << r12) | (1u << r11);

    std::vector<int> e8_cands, c11_cands;
    for (int j = 0; j < 23; ++j) {
        if ((blocks[j] >> r12) & 1u) e8_cands.push_back(j);
        if ((blocks[j] & hi_rows) == 0) c11_cands.push_back(j);
    }
    if (e8_cands.empty() || c11_cands.size() < 2) return false;

    SupportGenerator generator(23, pairs);
    std::array<Lines, 12> available;
    std::array<bool, 12> gen_done{};
    auto get_layer = [&](int d) -> const Lines& {
        if (!gen_done[d]) { available[d] = generator.layer(d, 0); gen_done[d] = true; }
        return available[d];
    };

    auto try_assignment = [&](Mask e8_mask, Mask c11_mask, Mask nines_rem) -> bool {
        std::array<int, 23> rem_deg{};
        for (int j = 0; j < 23; ++j) {
            int cdeg = ((e8_mask >> j) & 1u) ? 8 : (((c11_mask >> j) & 1u) ? 11 : (((nines_rem >> j) & 1u) ? 9 : 10));
            rem_deg[j] = cdeg - std::popcount(blocks[j]);
            if (rem_deg[j] < 0 || rem_deg[j] > 14) return false;
        }
        // Fix the single outside 11-row FIRST!
        Lines cand11;
        for (Mask row : get_layer(11)) {
            if (row & c11_mask) continue;
            int a8 = (row & e8_mask) ? 1 : 0;
            int a9 = std::popcount(row & nines_rem);
            if (2 * a8 + a9 != 7) continue;
            bool ok = true;
            for (Mask m = row; m; m &= m - 1) if (rem_deg[std::countr_zero(m)] <= 0) { ok = false; break; }
            if (ok) cand11.push_back(row);
        }
        if (cand11.empty()) return false;

        Lines base_pool;
        int n9_ok = 0;
        for (Mask row : get_layer(9)) {
            if (row & e8_mask) continue;
            if ((row & c11_mask) != c11_mask) continue;
            if (std::popcount(row & nines_rem) != 2) continue;
            base_pool.push_back(row);
            ++n9_ok;
        }
        if (n9_ok < 3) return false;
        for (Mask row : get_layer(10)) {
            int a8 = (row & e8_mask) ? 1 : 0;
            int a9 = std::popcount(row & nines_rem);
            int a11 = std::popcount(row & c11_mask);
            if (2 * a8 + a9 - a11 != 3) continue;
            base_pool.push_back(row);
        }

        for (Mask r11_out : cand11) {
            auto rdeg = rem_deg;
            for (Mask m = r11_out; m; m &= m - 1) --rdeg[std::countr_zero(m)];
            std::vector<Mask> new_pairs;
            for (Mask b : fixed) {
                Mask ab = r11_out & b;
                if (std::popcount(ab) >= 3) new_pairs.push_back(ab);
            }
            Lines fpool;
            fpool.reserve(base_pool.size());
            std::array<int, 23> avail_hits{};
            for (Mask row : base_pool) {
                bool ok = true;
                for (Mask m = row; m; m &= m - 1) if (rdeg[std::countr_zero(m)] <= 0) { ok = false; break; }
                if (!ok) continue;
                for (Mask np : new_pairs) if (std::popcount(row & np) >= 3) { ok = false; break; }
                if (!ok) continue;
                fpool.push_back(row);
                for (Mask m = row; m; m &= m - 1) ++avail_hits[std::countr_zero(m)];
            }
            bool deg_ok = true;
            for (int j = 0; j < 23; ++j) if (avail_hits[j] < rdeg[j]) { deg_ok = false; break; }
            if (!deg_ok) continue;

            Lines f10 = fixed;
            f10.push_back(r11_out);
            ExactColChoose ecc(f10, fpool);
            if (ecc.solve(13, rdeg)) {
                if (print_sol) print_completion(ecc.solution);
                return true;
            }
        }
        return false;
    };

    for (int e8 : e8_cands) {
        Mask e8_mask = 1u << e8;
        for (size_t ia = 0; ia < c11_cands.size(); ++ia) {
            for (size_t ib = ia + 1; ib < c11_cands.size(); ++ib) {
                Mask c11_mask = (1u << c11_cands[ia]) | (1u << c11_cands[ib]);
                // Exact required # of remaining 9-columns (8 total!) on each of the 9 marked rows:
                std::array<int, 9> req{};
                bool ok = true;
                int tot_req = 0;
                Mask zero_rows = 0;
                for (int i = 0; i < 9; ++i) {
                    int a8 = (blocks[e8] >> i) & 1u;
                    int a11 = ((blocks[c11_cands[ia]] >> i) & 1u) + ((blocks[c11_cands[ib]] >> i) & 1u);
                    if (i == r12) req[i] = 7;
                    else if (i == r11) req[i] = 6 - 2 * a8;
                    else req[i] = 2 + a11 - 2 * a8;
                    if (req[i] < 0 || req[i] > 8) { ok = false; break; }
                    tot_req += req[i];
                    if (req[i] == 0) zero_rows |= 1u << i;
                }
                if (!ok) continue;

                // Split remaining 20 blocks into hit_r12 (must pick 7!) and miss_r12 (must pick 1!)
                Mask used = e8_mask | c11_mask;
                std::vector<int> cands;
                std::vector<Mask> cblks;
                std::vector<int> cwts;
                for (int j = 0; j < 23; ++j) {
                    if ((used >> j) & 1u) continue;
                    if (blocks[j] & zero_rows) continue;
                    cands.push_back(j);
                    cblks.push_back(blocks[j]);
                    cwts.push_back(std::popcount(blocks[j]));
                }
                int M = int(cands.size());
                if (M < 8) continue;
                std::vector<std::array<int, 9>> suf(M + 1);
                suf[M].fill(0);
                for (int idx = M - 1; idx >= 0; --idx) {
                    suf[idx] = suf[idx + 1];
                    for (Mask m = cblks[idx]; m; m &= m - 1) suf[idx][std::countr_zero(m)]++;
                }
                bool init_ok = true;
                for (int i = 0; i < 9; ++i) if (suf[0][i] < req[i]) { init_ok = false; break; }
                if (!init_ok) continue;

                std::array<int, 9> cur{};
                bool found = false;
                auto dfs = [&](auto& self, int idx, int rem, int rem_w, Mask chosen) -> void {
                    if (found) return;
                    if (rem == 0) {
                        if (rem_w == 0 && try_assignment(e8_mask, c11_mask, chosen)) found = true;
                        return;
                    }
                    if (M - idx < rem || rem_w < 0 || rem_w > 5 * rem) return;
                    for (int i = 0; i < 9; ++i) {
                        int need = req[i] - cur[i];
                        if (need > rem || need > suf[idx][i]) return;
                    }
                    Mask b = cblks[idx];
                    bool can_pick = (cwts[idx] <= rem_w);
                    if (can_pick) {
                        for (Mask m = b; m; m &= m - 1) {
                            int i = std::countr_zero(m);
                            if (cur[i] + 1 > req[i]) { can_pick = false; break; }
                        }
                    }
                    if (can_pick) {
                        for (Mask m = b; m; m &= m - 1) cur[std::countr_zero(m)]++;
                        self(self, idx + 1, rem - 1, rem_w - cwts[idx], chosen | (1u << cands[idx]));
                        for (Mask m = b; m; m &= m - 1) cur[std::countr_zero(m)]--;
                        if (found) return;
                    }
                    self(self, idx + 1, rem, rem_w, chosen);
                };
                dfs(dfs, 0, 8, tot_req, 0u);
                if (found) return true;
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
        if (test_p7(blocks, target, true)) return 0;
        ++seen;
    }
    std::cout << "excluded " << seen << '\n';
}
