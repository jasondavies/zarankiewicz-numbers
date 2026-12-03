// Exact column-side completion test for P2 (8^0 9^11 10^11 11^2, Delta=5) at weight 231, peak 27.
// Covers ALL 5 surviving row profiles of P2:
//   Mode A  (pts=9,  c=9):  m=(0,0,4,14,5,0), max_spare=0, min_d=9, max_d=11, allow a11<=1 on 11-rows, need_hi=5
//   Mode B  (pts=9,  c=9):  m=(0,1,1,17,4,0), max_spare=0, min_d=8, max_d=11, a11==0 on 11-rows, need_hi=4
//   Mode B2 (pts=9,  c=9):  m=(0,0,3,16,4,0) with one (0,8,3,0), max_spare=1, min_d=9, max_d=11, a11==0 on 11-rows, need_hi=4
//   Mode C  (pts=9,  c=9):  m=(0,0,3,17,2,1) or (0,1,1,18,2,1), max_spare=2, min_d=8, max_d=12, a11==0 on 11&12-rows, need_hi=3
//   Mode D  (pts=10, c=10): m=(0,0,3,16,4,0), max_spare=1, min_d=9, max_d=11, a11==0 on 11-rows, need_hi=4
// Universal equation at q=0: a9 - a11 = 3*(d - 9) + ell_r.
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

struct P2Spec {
    int pts;          // 9 (marked 9-col) or 10 (marked 10-col)
    int n9_rem;       // 10 if pts==9, 11 if pts==10
    int max_spare;    // 0, 1, or 2
    int min_d;        // 8 or 9
    int max_d;        // 11 or 12
    int total_11;     // 5, 4, or 2
    int total_12;     // 0 or 1
    bool allow_a11_on_11; // true only in Mode A
    int target;       // 231
};

inline int base_diff_p2(int d) {
    if (d == 12) return 10; // sc <= 26
    if (d == 11) return 7;  // sc <= 26
    if (d == 10) return 3;  // sc <= 27
    if (d == 9)  return 0;  // sc <= 27
    return -2;              // d == 8, sc <= 26
}

static bool test_p2(const Lines& blocks, const P2Spec& spec, bool print_sol) {
    constexpr Mask marker = 1u << 23;
    int P = spec.pts;
    int need_outside = 23 - P;
    Lines fixed(P, marker), pairs;
    for (int j = 0; j < 23; ++j) {
        if (blocks[j] >= (1u << P) || std::popcount(blocks[j]) > 5)
            throw std::invalid_argument("invalid block");
        for (Mask m = blocks[j]; m; m &= m - 1)
            fixed[std::countr_zero(m)] |= 1u << j;
    }
    int mass = 0, m11_on = 0, m12_on = 0;
    std::array<int, 10> degree{};
    Mask rows9 = 0, rows11 = 0, rows12 = 0;
    for (int i = 0; i < P; ++i) {
        degree[i] = std::popcount(fixed[i]);
        if (degree[i] < spec.min_d || degree[i] > spec.max_d) return false;
        if (degree[i] == 9) rows9 |= 1u << i;
        else if (degree[i] == 11) { rows11 |= 1u << i; ++m11_on; }
        else if (degree[i] == 12) { rows12 |= 1u << i; ++m12_on; }
        mass += degree[i];
        for (int j = 0; j < i; ++j)
            pairs.push_back(fixed[i] & fixed[j] & (marker - 1));
    }
    int need_out_11 = spec.total_11 - m11_on;
    int need_out_12 = spec.total_12 - m12_on;
    if (need_out_11 < 0 || need_out_12 < 0) return false;

    // Candidate 11-columns: MUST HIT all marked 9-rows (since every 9-row in P2 has a11==2!)
    // and MUST MISS all marked 12-rows (and all marked 11-rows if !allow_a11_on_11)!
    std::vector<int> c11_cands;
    for (int j = 0; j < 23; ++j) {
        if ((blocks[j] & rows9) != rows9) continue;
        if (blocks[j] & rows12) continue;
        if (!spec.allow_a11_on_11 && (blocks[j] & rows11)) continue;
        c11_cands.push_back(j);
    }
    if (c11_cands.size() < 2) return false;

    SupportGenerator generator(23, pairs);
    std::array<Lines, 13> available;
    std::array<bool, 13> gen_done{};
    auto get_layer = [&](int d) -> const Lines& {
        if (!gen_done[d]) { available[d] = generator.layer(d, 0); gen_done[d] = true; }
        return available[d];
    };
    std::vector<Mask> p3;
    for (Mask p : pairs) if (std::popcount(p) >= 3) p3.push_back(p);

    // Targeted d=8 generator: must hit BOTH 11-cols, a9 <= rem_spare - 1 (0 or 1)!
    // Wait: in Mode B, max_spare==0 and 8-row has a9==0, a11==2 (spends 0 spare above base_diff(8)=-2).
    // In Mode C, max_spare<=2; an 8-row spends 1 spare of Delta=5 (above the 3 spent by 12+11+11),
    // wait: base_diff(8)=-2 already accounted for 1 unit! If Mode C has an 8-row, spare left for others is <= 1!
    // To be 100% sound in Mode C, allow a9 <= rem_spare on d=8 (a11==2, so a9 - 2 = -2 + sp => a9 = sp!).
    auto gen_d8_targeted = [&](Mask c11_mask, Mask nines_rem, int rem_spare, Lines& out) {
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
        rec(rec, 0, 6, c11_mask);
        if (rem_spare >= 1) {
            for (int nj : npos) rec(rec, 0, 5, c11_mask | (1u << nj));
        }
    };

    auto try_assignment = [&](Mask c11_mask, Mask nines_rem, int spent_spare) -> bool {
        int rem_spare = spec.max_spare - spent_spare;
        std::array<int, 23> rem_deg{};
        for (int j = 0; j < 23; ++j) {
            int cdeg = ((c11_mask >> j) & 1u) ? 11 : (((nines_rem >> j) & 1u) ? 9 : 10);
            rem_deg[j] = cdeg - std::popcount(blocks[j]);
            if (rem_deg[j] < 0 || rem_deg[j] > need_outside) return false;
        }
        // Collect outside 11-rows (and 12-row if any) FIRST!
        std::vector<std::pair<Mask, uint8_t>> cand11, cand12;
        if (need_out_11 > 0) {
            for (Mask row : get_layer(11)) {
                int a11 = std::popcount(row & c11_mask);
                if (!spec.allow_a11_on_11 && a11 > 0) continue;
                if (a11 > 1) continue;
                int a9 = std::popcount(row & nines_rem);
                int sp = (a9 - a11) - 7;
                if (sp < 0 || sp > rem_spare) continue;
                bool ok = true;
                for (Mask m = row; m; m &= m - 1) if (rem_deg[std::countr_zero(m)] <= 0) { ok = false; break; }
                if (ok) cand11.push_back({row, uint8_t(sp)});
            }
            if ((int)cand11.size() < need_out_11) return false;
        }
        if (need_out_12 > 0) {
            for (Mask row : get_layer(12)) {
                if (row & c11_mask) continue;
                int a9 = std::popcount(row & nines_rem);
                int sp = a9 - 10;
                if (sp < 0 || sp > rem_spare) continue;
                bool ok = true;
                for (Mask m = row; m; m &= m - 1) if (rem_deg[std::countr_zero(m)] <= 0) { ok = false; break; }
                if (ok) cand12.push_back({row, uint8_t(sp)});
            }
            if ((int)cand12.size() < need_out_12) return false;
        }
        // Build all K33-compatible tuples of (need_out_12 twelves + need_out_11 elevens) FIRST, tracking spare!
        std::vector<std::pair<Lines, int>> hi_tuples;
        Lines cur_hi;
        auto pick_11 = [&](auto& self, int start, int rem, int cur_sp, std::array<int, 23> rdeg) -> void {
            if (rem == 0) { hi_tuples.push_back({cur_hi, cur_sp}); return; }
            for (int idx = start; idx + rem <= (int)cand11.size(); ++idx) {
                Mask row = cand11[idx].first;
                int nsp = cur_sp + cand11[idx].second;
                if (nsp > rem_spare) continue;
                bool ok = true;
                for (Mask m = row; m; m &= m - 1) if (rdeg[std::countr_zero(m)] <= 0) { ok = false; break; }
                if (!ok) continue;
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
                self(self, idx + 1, rem - 1, nsp, nrdeg);
                cur_hi.pop_back();
            }
        };
        if (need_out_12 == 0) {
            pick_11(pick_11, 0, need_out_11, 0, rem_deg);
        } else {
            for (auto [r12, sp12] : cand12) {
                auto nrdeg = rem_deg;
                for (Mask m = r12; m; m &= m - 1) --nrdeg[std::countr_zero(m)];
                cur_hi.push_back(r12);
                pick_11(pick_11, 0, need_out_11, sp12, nrdeg);
                cur_hi.pop_back();
            }
        }
        if (hi_tuples.empty()) return false;

        // Only now generate d=10, d=9, d=8, recording exact spare cost per row!
        Lines base_pool;
        std::vector<uint8_t> base_sp;
        int n9_ok = 0;
        for (Mask row : get_layer(9)) {
            int a11 = std::popcount(row & c11_mask);
            if (a11 < 1) continue;
            int a9 = std::popcount(row & nines_rem);
            int sp = a9 - a11;
            if (sp < 0 || sp > rem_spare) continue;
            base_pool.push_back(row);
            base_sp.push_back(uint8_t(sp));
            ++n9_ok;
        }
        int min_out_9 = (spec.min_d == 8) ? 1 : (spec.total_11 == 5 ? 4 : 3);
        int m9_on = std::popcount(rows9);
        if (n9_ok < min_out_9 - m9_on) return false;
        for (Mask row : get_layer(10)) {
            int a11 = std::popcount(row & c11_mask);
            int a9 = std::popcount(row & nines_rem);
            int sp = (a9 - a11) - 3;
            if (sp < 0 || sp > rem_spare) continue;
            base_pool.push_back(row);
            base_sp.push_back(uint8_t(sp));
        }
        if (spec.min_d == 8) {
            size_t before = base_pool.size();
            gen_d8_targeted(c11_mask, nines_rem, rem_spare, base_pool);
            for (size_t i = before; i < base_pool.size(); ++i) {
                int a9 = std::popcount(base_pool[i] & nines_rem);
                base_sp.push_back(uint8_t(a9));
            }
        }

        int need_rest = need_outside - need_out_11 - need_out_12;
        for (const auto& [hi, hi_sp] : hi_tuples) {
            int left_sp = rem_spare - hi_sp;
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
            std::vector<uint8_t> fsp;
            fpool.reserve(base_pool.size());
            fsp.reserve(base_pool.size());
            std::array<int, 23> avail_hits{};
            for (size_t bi = 0; bi < base_pool.size(); ++bi) {
                if (base_sp[bi] > left_sp) continue;
                Mask row = base_pool[bi];
                bool ok = true;
                for (Mask m = row; m; m &= m - 1) if (rdeg[std::countr_zero(m)] <= 0) { ok = false; break; }
                if (!ok) continue;
                for (Mask np : new_pairs) if (std::popcount(row & np) >= 3) { ok = false; break; }
                if (!ok) continue;
                fpool.push_back(row);
                fsp.push_back(base_sp[bi]);
                for (Mask m = row; m; m &= m - 1) ++avail_hits[std::countr_zero(m)];
            }
            bool deg_ok = true;
            for (int j = 0; j < 23; ++j) if (avail_hits[j] < rdeg[j]) { deg_ok = false; break; }
            if (!deg_ok) continue;

            ExactColChoose ecc(f_all, fpool);
            if (left_sp < 4) ecc.set_spares(fsp);
            if (ecc.solve(need_rest, rdeg, left_sp)) {
                if (print_sol) print_completion(ecc.solution);
                return true;
            }
        }
        return false;
    };

    int mark_is_9 = (P == 9) ? 1 : 0;
    for (size_t ia = 0; ia < c11_cands.size(); ++ia) {
        for (size_t ib = ia + 1; ib < c11_cands.size(); ++ib) {
            int ca = c11_cands[ia], cb = c11_cands[ib];
            // In Mode A, on marked 11-rows a11 <= 1!
            if (spec.allow_a11_on_11 && ((blocks[ca] & blocks[cb]) & rows11)) continue;
            Mask c11_mask = (1u << ca) | (1u << cb);

            std::array<int, 10> min_b{};
            bool ok_c = true;
            for (int i = 0; i < P; ++i) {
                int a11 = ((blocks[ca] >> i) & 1u) + ((blocks[cb] >> i) & 1u);
                int need = base_diff_p2(degree[i]) + a11 - mark_is_9;
                if (need < 0 || need > spec.n9_rem) { ok_c = false; break; }
                min_b[i] = need;
            }
            if (!ok_c) continue;

            // Single merged DFS over the 21 remaining blocks, tracking remaining spare budget `rem_sp` directly!
            int min_tot = 0;
            for (int i = 0; i < P; ++i) min_tot += min_b[i];
            std::vector<int> cands;
            std::vector<Mask> cblks;
            std::vector<int> cwts;
            for (int j = 0; j < 23; ++j) {
                if ((c11_mask >> j) & 1u) continue;
                // If max_spare == 0 and block hits a min_b==0 row, skip immediately
                bool bad = false;
                if (spec.max_spare == 0) {
                    for (int i = 0; i < P; ++i)
                        if (min_b[i] == 0 && ((blocks[j] >> i) & 1u)) { bad = true; break; }
                }
                if (bad) continue;
                cands.push_back(j);
                cblks.push_back(blocks[j]);
                cwts.push_back(std::popcount(blocks[j]));
            }
            int M = int(cands.size());
            if (M < spec.n9_rem) continue;
            std::vector<std::array<int, 10>> suf(M + 1);
            suf[M].fill(0);
            for (int idx = M - 1; idx >= 0; --idx) {
                suf[idx] = suf[idx + 1];
                for (Mask m = cblks[idx]; m; m &= m - 1) suf[idx][std::countr_zero(m)]++;
            }
            bool init_ok = true;
            for (int i = 0; i < P; ++i) if (suf[0][i] < min_b[i]) { init_ok = false; break; }
            if (!init_ok) continue;

            std::array<int, 10> cur{};
            bool found = false;
            auto dfs = [&](auto& self, int idx, int rem, int rem_sp, int cur_w, Mask chosen) -> void {
                if (found) return;
                if (rem == 0) {
                    for (int i = 0; i < P; ++i) if (cur[i] < min_b[i]) return;
                    if (try_assignment(c11_mask, chosen, spec.max_spare - rem_sp)) found = true;
                    return;
                }
                if (M - idx < rem) return;
                if (cur_w + 5 * rem < min_tot) return;
                for (int i = 0; i < P; ++i) {
                    int need = min_b[i] - cur[i];
                    if (need > rem || need > suf[idx][i]) return;
                }
                Mask b = cblks[idx];
                int sp_cost = 0;
                for (Mask m = b; m; m &= m - 1) {
                    int i = std::countr_zero(m);
                    if (cur[i] >= min_b[i]) ++sp_cost;
                }
                if (sp_cost <= rem_sp) {
                    for (Mask m = b; m; m &= m - 1) cur[std::countr_zero(m)]++;
                    self(self, idx + 1, rem - 1, rem_sp - sp_cost, cur_w + cwts[idx], chosen | (1u << cands[idx]));
                    for (Mask m = b; m; m &= m - 1) cur[std::countr_zero(m)]--;
                    if (found) return;
                }
                self(self, idx + 1, rem, rem_sp, cur_w, chosen);
            };
            dfs(dfs, 0, spec.n9_rem, spec.max_spare, 0, 0u);
            if (found) return true;
        }
    }
    return false;
}

int main(int argc, char** argv) {
    if (argc != 2 && argc != 3) return 2;
    std::string mode = argv[1];
    int target = (argc == 3) ? std::stoi(argv[2]) : 231;
    P2Spec spec{};
    if (mode == "A")       spec = {9,  10, 0, 9, 11, 5, 0, false, target};
    else if (mode == "B")  spec = {9,  10, 0, 8, 11, 4, 0, false, target};
    else if (mode == "B2") spec = {9,  10, 1, 9, 11, 4, 0, false, target};
    else if (mode == "C")  spec = {9,  10, 2, 8, 12, 2, 1, false, target};
    else if (mode == "D")  spec = {10, 11, 1, 9, 11, 4, 0, false, target};
    else return 2;

    int seen = 0;
    std::string line;
    while (std::getline(std::cin, line)) {
        std::istringstream input(line);
        Lines blocks;
        for (Mask b; input >> b;) blocks.push_back(b);
        if (blocks.size() != 23) return 2;
        if (test_p2(blocks, spec, true)) return 0;
        ++seen;
    }
    std::cout << "excluded " << seen << '\n';
}
