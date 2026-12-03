// Exact column-side completion test for c_max=10 profiles at weight 231, peak 27:
//   Mode 1  (q=2, n9=5, 8^2 9^5 10^17): m=(0,0,2,18,3), exact 2a+b = 3(d-9)+(d!=10) on EVERY row!
//   Mode 2b (q=1, n9=7, 8^1 9^7 10^16): m=(0,1,0,19,3), all 11-rows have a=1, b=5; 1 spare deficit unit anywhere!
//   Mode 2c (q=1, n9=7, 8^1 9^7 10^16): m=(0,0,2,18,3), all 11-rows have a=1, b=5; up to 2 spare deficit units anywhere!
// Input: 23 blocks on 10 points (the 10 rows of a marked 10-column).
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

struct ModeSpec {
    int q;              // 2 or 1
    int n9;             // 5 or 7
    int max_spare;      // 0 for Mode 1; 1 for Mode 2b; 2 for Mode 2c
    int min_row_d;      // 9 for Mode 1 & 2c; 8 for Mode 2b
    bool fix_11_exact;  // false for Mode 1 (2a+b=7 allows (2,3) and (1,5)); true for Mode 2 (a=1, b=5!)
    int target;         // 231
};

// Base (minimum) value of 2*a + b for a row of degree d in our audited modes:
//   d=11: 2a+b >= 7 (score <= 26, since d=11@27 excluded)
//   d=10: 2a+b >= 3 (score <= 27)
//   d=9 : 2a+b >= 1 (score <= 26, since d=9 9^9 excluded)
//   d=8 : 2a+b >= 0 (score <= 24)
// And spare deficit spent by row of degree d is: (2a + b) - base_val(d) >= 0!
// Total spare across ALL 23 rows <= max_spare!
// Verify:
//   Mode 1  (Delta=5, m=(0,0,2,18,3)): 3*1 (11-rows) + 2*1 (9-rows) = 5 => max_spare = 0!
//   Mode 2b (Delta=7, m=(0,1,0,19,3)): 3*1 (11-rows) + 1*3 (8-row)  = 6 => max_spare = 1!
//   Mode 2c (Delta=7, m=(0,0,2,18,3)): 3*1 (11-rows) + 2*1 (9-rows) = 5 => max_spare = 2!
inline int base_2ab(int d) {
    if (d == 11) return 7;
    if (d == 10) return 3;
    if (d == 9) return 1;
    return 0; // d == 8
}

static bool test_mark(const Lines& blocks, const ModeSpec& spec, bool print_sol) {
    constexpr Mask marker = 1u << 23;
    Lines fixed(10, marker), pairs;
    for (int j = 0; j < 23; ++j) {
        if (blocks[j] >= (1u << 10) || std::popcount(blocks[j]) > 5)
            throw std::invalid_argument("invalid block");
        for (Mask m = blocks[j]; m; m &= m - 1)
            fixed[std::countr_zero(m)] |= 1u << j;
    }
    int mass = 0;
    std::array<int, 10> degree{};
    Mask rows11 = 0, rows9 = 0, rows10 = 0;
    for (int i = 0; i < 10; ++i) {
        degree[i] = std::popcount(fixed[i]);
        if (degree[i] < spec.min_row_d || degree[i] > 11) return false;
        if (degree[i] == 11) rows11 |= 1u << i;
        else if (degree[i] == 9) rows9 |= 1u << i;
        else if (degree[i] == 10) rows10 |= 1u << i;
        mass += degree[i];
        for (int j = 0; j < i; ++j)
            pairs.push_back(fixed[i] & fixed[j] & (marker - 1));
    }

    // Enumerate valid eights masks (size q):
    std::vector<Mask> eight_masks;
    if (spec.q == 1) {
        for (int a = 0; a < 23; ++a) {
            // In Mode 2b/2c: EVERY 11-row has a=1, b=5 (proved by universal audit!)
            if (spec.fix_11_exact && ((blocks[a] & rows11) != rows11)) continue;
            // On a 9-row, a=1 spends at least 2a - 1 = 1 spare unit (if b=0), ok when max_spare>=1
            eight_masks.push_back(1u << a);
        }
    } else if (spec.q == 2) {
        // In Mode 1 (max_spare == 0):
        //   - On any 9-row, 2a+b = 1 => a MUST be 0!
        //   - On any 10-row, 2a+b = 3 => a <= 1!
        //   - On any 11-row, 2a+b = 7 and b <= n9 = 5 => a >= 1!
        std::vector<int> cands;
        for (int j = 0; j < 23; ++j) {
            if (blocks[j] & rows9) continue;
            cands.push_back(j);
        }
        for (size_t ia = 0; ia < cands.size(); ++ia)
            for (size_t ib = ia + 1; ib < cands.size(); ++ib) {
                int a = cands[ia], b = cands[ib];
                if ((blocks[a] & blocks[b]) & rows10) continue; // a<=1 on 10-rows
                if (((blocks[a] | blocks[b]) & rows11) != rows11) continue; // a>=1 on 11-rows
                eight_masks.push_back((1u << a) | (1u << b));
            }
    }
    if (eight_masks.empty()) return false;

    SupportGenerator generator(23, pairs);
    std::array<Lines, 12> available;
    std::array<bool, 12> gen_done{};
    auto get_layer = [&](int d) -> const Lines& {
        if (!gen_done[d]) { available[d] = generator.layer(d, 0); gen_done[d] = true; }
        return available[d];
    };
    int marked_11 = std::popcount(rows11);
    int need_out_11 = 3 - marked_11;

    // Targeted d=8 generator for Mode 2b: only 8-rows with a8==0 and a9<=rem_spare (0 or 1)!
    auto gen_d8_targeted = [&](Mask eights, Mask nines, int rem_spare, Lines& out) {
        Mask tens = ((1u << 23) - 1) & ~(eights | nines);
        std::vector<int> tpos, npos;
        for (int j = 0; j < 23; ++j) {
            if ((tens >> j) & 1u) tpos.push_back(j);
            else if ((nines >> j) & 1u) npos.push_back(j);
        }
        std::vector<Mask> p3;
        for (Mask p : pairs) if (std::popcount(p) >= 3) p3.push_back(p);
        auto check_add = [&](Mask m) {
            for (Mask p : p3) if (std::popcount(m & p) > 2) return;
            out.push_back(m);
        };
        auto rec = [&](auto& self, int idx, int rem, Mask cur) -> void {
            if (rem == 0) { check_add(cur); return; }
            if ((int)tpos.size() - idx < rem) return;
            // Prune partial K33 against p3
            for (Mask p : p3) if (std::popcount(cur & p) > 2) return;
            self(self, idx + 1, rem - 1, cur | (1u << tpos[idx]));
            self(self, idx + 1, rem, cur);
        };
        rec(rec, 0, 8, 0u);
        if (rem_spare >= 1) {
            for (int nj : npos) rec(rec, 0, 7, 1u << nj);
        }
    };

    auto try_assignment = [&](Mask eights, Mask nines, int spent_spare) -> bool {
        int rem_spare = spec.max_spare - spent_spare;
        // Exact remaining degree for EVERY column j in 0..22 BEFORE generating layers!
        std::array<int, 23> rem_deg{};
        for (int j = 0; j < 23; ++j) {
            int cdeg = ((eights >> j) & 1u) ? 8 : (((nines >> j) & 1u) ? 9 : 10);
            rem_deg[j] = cdeg - std::popcount(blocks[j]);
            if (rem_deg[j] < 0 || rem_deg[j] > 13) return false;
        }
        // Generate d=11 FIRST! Collect valid outside 11-rows fitting rem_deg!
        Lines cand11;
        for (Mask row : get_layer(11)) {
            int a = std::popcount(row & eights);
            int b = std::popcount(row & nines);
            if (spec.fix_11_exact) {
                if (a != 1 || b != 5) continue;
            } else {
                int sp = 2 * a + b - 7;
                if (sp < 0 || sp > rem_spare) continue;
            }
            bool ok = true;
            for (Mask m = row; m; m &= m - 1) if (rem_deg[std::countr_zero(m)] <= 0) { ok = false; break; }
            if (ok) cand11.push_back(row);
        }
        if ((int)cand11.size() < need_out_11) return false;

        // Enumerate all mutually K33-compatible tuples of `need_out_11` outside 11-rows FIRST!
        std::vector<Lines> hi_tuples;
        Lines cur_hi;
        auto pick_hi = [&](auto& self, int start, int rem, std::array<int, 23> rdeg) -> void {
            if (rem == 0) { hi_tuples.push_back(cur_hi); return; }
            for (int idx = start; idx + rem <= (int)cand11.size(); ++idx) {
                Mask row = cand11[idx];
                bool ok = true;
                for (Mask m = row; m; m &= m - 1) if (rdeg[std::countr_zero(m)] <= 0) { ok = false; break; }
                if (!ok) continue;
                // Check K33 with fixed + cur_hi
                for (size_t a = 0; a < cur_hi.size() && ok; ++a) {
                    Mask ra = row & cur_hi[a];
                    if (std::popcount(ra) >= 3) {
                        for (Mask b : fixed) if (std::popcount(ra & b) >= 3) { ok = false; break; }
                        for (size_t c = 0; c < a && ok; ++c)
                            if (std::popcount(ra & cur_hi[c]) >= 3) { ok = false; break; }
                    }
                }
                if (!ok) continue;
                auto nrdeg = rdeg;
                for (Mask m = row; m; m &= m - 1) --nrdeg[std::countr_zero(m)];
                cur_hi.push_back(row);
                self(self, idx + 1, rem - 1, nrdeg);
                cur_hi.pop_back();
            }
        };
        pick_hi(pick_hi, 0, need_out_11, rem_deg);
        if (hi_tuples.empty()) return false;

        // Only now generate d=10 and d=9/8!
        Lines base_pool;
        for (Mask row : get_layer(10)) {
            int a = std::popcount(row & eights);
            int b = std::popcount(row & nines);
            int sp = 2 * a + b - 3;
            if (sp < 0 || sp > rem_spare) continue;
            base_pool.push_back(row);
        }
        if (spec.min_row_d == 9) {
            for (Mask row : get_layer(9)) {
                int a = std::popcount(row & eights);
                int b = std::popcount(row & nines);
                int sp = 2 * a + b - 1;
                if (sp < 0 || sp > rem_spare) continue;
                base_pool.push_back(row);
            }
        } else if (spec.min_row_d == 8) {
            gen_d8_targeted(eights, nines, rem_spare, base_pool);
        }

        for (const Lines& hi : hi_tuples) {
            auto rdeg = rem_deg;
            for (Mask h : hi) for (Mask m = h; m; m &= m - 1) --rdeg[std::countr_zero(m)];
            Lines f_all = fixed;
            f_all.insert(f_all.end(), hi.begin(), hi.end());
            std::vector<Mask> new_pairs;
            for (size_t a = fixed.size(); a < f_all.size(); ++a)
                for (size_t b = 0; b < a; ++b) {
                    Mask ab = f_all[a] & f_all[b];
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

            ExactColChoose ecc(f_all, fpool);
            if (ecc.solve(13 - need_out_11, rdeg)) {
                if (print_sol) print_completion(ecc.solution);
                return true;
            }
        }
        return false;
    };

    for (Mask eights : eight_masks) {
        std::array<int, 10> min_b{};
        int forced_spare = 0;
        bool ok_e = true;
        for (int i = 0; i < 10; ++i) {
            int a = std::popcount(fixed[i] & eights);
            if (spec.fix_11_exact && degree[i] == 11) {
                if (a != 1) { ok_e = false; break; }
                min_b[i] = 5;
            } else {
                int need = base_2ab(degree[i]) - 2 * a;
                if (need < 0) {
                    forced_spare += -need; // e.g., d=9 with a=1 gives 2a=2 > 1 => forced spare 1, min_b=0
                    min_b[i] = 0;
                } else {
                    min_b[i] = need;
                }
                if (min_b[i] > spec.n9) { ok_e = false; break; }
            }
        }
        if (!ok_e || forced_spare > spec.max_spare) continue;
        int left_spare = spec.max_spare - forced_spare;

        // Single merged DFS over the remaining blocks, tracking remaining spare budget directly!
        int min_tot = 0;
        for (int i = 0; i < 10; ++i) min_tot += min_b[i];
        std::vector<int> cands;
        std::vector<Mask> cblks;
        std::vector<int> cwts;
        for (int j = 0; j < 23; ++j) {
            if ((eights >> j) & 1u) continue;
            if (left_spare == 0) {
                bool bad = false;
                for (int i = 0; i < 10; ++i)
                    if (min_b[i] == 0 && ((blocks[j] >> i) & 1u)) { bad = true; break; }
                if (bad) continue;
            }
            cands.push_back(j);
            cblks.push_back(blocks[j]);
            cwts.push_back(std::popcount(blocks[j]));
        }
        int M = int(cands.size());
        if (M < spec.n9) continue;
        std::vector<std::array<int, 10>> suf(M + 1);
        suf[M].fill(0);
        for (int idx = M - 1; idx >= 0; --idx) {
            suf[idx] = suf[idx + 1];
            for (Mask m = cblks[idx]; m; m &= m - 1) suf[idx][std::countr_zero(m)]++;
        }
        bool init_ok = true;
        for (int i = 0; i < 10; ++i) if (suf[0][i] < min_b[i]) { init_ok = false; break; }
        if (!init_ok) continue;

        std::array<int, 10> cur{};
        bool found = false;
        auto dfs = [&](auto& self, int idx, int rem, int rem_sp, int cur_w, Mask chosen) -> void {
            if (found) return;
            if (rem == 0) {
                for (int i = 0; i < 10; ++i) if (cur[i] < min_b[i]) return;
                if (try_assignment(eights, chosen, spec.max_spare - rem_sp)) found = true;
                return;
            }
            if (M - idx < rem) return;
            if (cur_w + 5 * rem < min_tot) return;
            for (int i = 0; i < 10; ++i) {
                int need = min_b[i] - cur[i];
                if (need > rem || need > suf[idx][i]) return;
            }
            Mask b = cblks[idx];
            int sp_cost = 0;
            for (Mask m = b; m; m &= m - 1) {
                int i = std::countr_zero(m);
                if (cur[i] >= min_b[i]) {
                    if (spec.fix_11_exact && degree[i] == 11) { sp_cost = 999; break; }
                    ++sp_cost;
                }
            }
            if (sp_cost <= rem_sp) {
                for (Mask m = b; m; m &= m - 1) cur[std::countr_zero(m)]++;
                self(self, idx + 1, rem - 1, rem_sp - sp_cost, cur_w + cwts[idx], chosen | (1u << cands[idx]));
                for (Mask m = b; m; m &= m - 1) cur[std::countr_zero(m)]--;
                if (found) return;
            }
            self(self, idx + 1, rem, rem_sp, cur_w, chosen);
        };
        dfs(dfs, 0, spec.n9, left_spare, 0, 0u);
        if (found) return true;
    }
    return false;
}

int main(int argc, char** argv) {
    if (argc != 2 && argc != 3) return 2;
    std::string mode = argv[1];
    int target = (argc == 3) ? std::stoi(argv[2]) : 231;
    ModeSpec spec{};
    if (mode == "1")       spec = {2, 5, 0, 9, false, target};
    else if (mode == "2b") spec = {1, 7, 1, 8, true,  target};
    else if (mode == "2c") spec = {1, 7, 2, 9, true,  target};
    else return 2;

    int seen = 0;
    std::string line;
    while (std::getline(std::cin, line)) {
        std::istringstream input(line);
        Lines blocks;
        for (Mask b; input >> b;) blocks.push_back(b);
        if (blocks.size() != 23) return 2;
        if (test_mark(blocks, spec, true)) return 0;
        ++seen;
    }
    std::cout << "excluded " << seen << '\n';
}
