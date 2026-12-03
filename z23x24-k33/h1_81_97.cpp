// Ultra-fast exact row-side completion test for #17 (8^1 9^7 10^16, m=(0,0,2,18,3)) at weight 231, peak 27,
// under proved exclusions: no c=10 9^9 10^1, no c=10 8 9^7 10^2, no c=9 9^6 10^3.
// Key optimization: fixes (r1, r2) BEFORE gen9, pre-forces must_both_9 (i2, i3, and all 10-rows with 2*a8+b5==1),
// checks K33 on must_both_9 against all 11 marked columns immediately, and tracks spare budget left_sp <= 2 inside gen9!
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

static bool test_h1(const Lines& blocks, bool print_sol) {
    constexpr Mask marker = 1u << 22;
    Lines fixed(11, marker), pairs;
    std::array<Mask, 11> col_rows{};
    for (int j = 0; j < 22; ++j) {
        if (blocks[j] >= (1u << 11) || std::popcount(blocks[j]) > 6)
            throw std::invalid_argument("invalid block");
        for (Mask m = blocks[j]; m; m &= m - 1) {
            int i = std::countr_zero(m);
            fixed[i] |= 1u << j;
            col_rows[i] |= 1u << j;
        }
    }
    int c8 = -1;
    Mask nines5_mask = 0, tens5_mask = 0;
    for (int i = 0; i < 11; ++i) {
        int ld = std::popcount(col_rows[i]);
        if (ld == 7) c8 = i;
        else if (ld == 8) nines5_mask |= 1u << i;
        else if (ld == 9) tens5_mask |= 1u << i;
        else return false;
        for (int j = 0; j < i; ++j) {
            Mask p = col_rows[i] & col_rows[j];
            if (std::popcount(p) >= 3) pairs.push_back(p);
        }
    }
    if (c8 < 0 || std::popcount(nines5_mask) != 5 || std::popcount(tens5_mask) != 5) return false;

    std::vector<int> h_c8;
    for (int r = 0; r < 22; ++r)
        if ((blocks[r] >> c8) & 1u) h_c8.push_back(r);
    if (h_c8.size() != 7) return false;

    struct H23 { int i2, i3, cstar; Mask k2_tens; };
    std::vector<H23> h23_list;
    for (size_t a = 0; a < h_c8.size(); ++a) {
        int i2 = h_c8[a];
        Mask n2 = blocks[i2] & nines5_mask;
        if (std::popcount(n2) != 3) continue;
        for (size_t b = a + 1; b < h_c8.size(); ++b) {
            int i3 = h_c8[b];
            Mask n3 = blocks[i3] & nines5_mask;
            if (std::popcount(n3) != 3) continue;
            Mask cs = n2 & n3;
            if (std::popcount(cs) == 1 && (n2 | n3) == nines5_mask) {
                if (tens5_mask & blocks[i2] & blocks[i3]) continue;
                h23_list.push_back({i2, i3, std::countr_zero(cs), tens5_mask & (blocks[i2] | blocks[i3])});
            }
        }
    }
    if (h23_list.empty()) return false;

    std::array<int, 22> r_a8{}, r_b5{}, r_wt{}, r_val{};
    for (int r = 0; r < 22; ++r) {
        r_a8[r] = (blocks[r] >> c8) & 1u;
        r_b5[r] = std::popcount(blocks[r] & nines5_mask);
        r_wt[r] = std::popcount(blocks[r]);
        r_val[r] = 2 * r_a8[r] + r_b5[r];
    }

    Lines all_pairs;
    for (int i = 0; i < 11; ++i)
        for (int j = 0; j < i; ++j)
            all_pairs.push_back(col_rows[i] & col_rows[j]);
    SupportGenerator generator(22, all_pairs);
    Lines layer10;
    bool gen10 = false;
    auto get_layer10 = [&]() -> const Lines& {
        if (!gen10) { layer10 = generator.layer(10, 0); gen10 = true; }
        return layer10;
    };

    for (const auto& h : h23_list) {
        int i2 = h.i2, i3 = h.i3, cstar = h.cstar;
        Mask k2_tens = h.k2_tens;
        Mask h23_mask = (1u << i2) | (1u << i3);

        std::vector<int> forced9, cand9_rows;
        int base_forced_sp = 0;
        bool pre_ok = true;
        for (int r = 0; r < 22; ++r) {
            if (r == i2 || r == i3) continue;
            if (r_val[r] == 0) forced9.push_back(r);
            if (r_val[r] > 3) {
                if (r_val[r] - 3 > 2) { pre_ok = false; break; }
                base_forced_sp += (r_val[r] - 3);
            }
            if ((blocks[r] & k2_tens) == k2_tens && (r_a8[r] + r_b5[r]) <= 3 && r_val[r] <= 3)
                cand9_rows.push_back(r);
        }
        if (!pre_ok || forced9.size() > 2 || base_forced_sp > 2 || cand9_rows.size() < 2) continue;

        for (size_t ra = 0; ra < cand9_rows.size(); ++ra) {
            int r1 = cand9_rows[ra];
            for (size_t rb = ra + 1; rb < cand9_rows.size(); ++rb) {
                int r2 = cand9_rows[rb];
                if (((blocks[r1] | blocks[r2]) & tens5_mask) != tens5_mask) continue;
                if (!(((blocks[r1] | blocks[r2]) >> cstar) & 1u)) continue;
                int s12 = r_a8[r1] + r_b5[r1] + r_a8[r2] + r_b5[r2];
                if (s12 > 3) continue;
                bool fok = true;
                for (int fr : forced9) if (fr != r1 && fr != r2) { fok = false; break; }
                if (!fok) continue;

                // Classify every row r != i2, i3 into must_both_9, must_one_9, or extra (costs +1 spare)!
                Mask must_both = h23_mask;
                Mask must_one = 0;
                int fsp = 0;
                for (int r = 0; r < 22; ++r) {
                    if (r == i2 || r == i3) continue;
                    int base = (r == r1 || r == r2) ? 1 : 3;
                    int need = base - r_val[r];
                    if (need == 2) must_both |= 1u << r;
                    else if (need == 1) must_one |= 1u << r;
                    else if (need < 0) fsp += -need;
                }
                if (fsp > 2) continue;
                int left_sp = 2 - fsp;
                int mb_cnt = std::popcount(must_both);
                if (mb_cnt > 9) continue;

                // INSTANT K33 KILL: {n5, n6, fixed[c]} share must_both & col_rows[c] -> MUST be <= 2 for EVERY col c!
                bool mb_ok = true;
                for (int c = 0; c < 11; ++c) {
                    if (std::popcount(must_both & col_rows[c]) >= 3) { mb_ok = false; break; }
                }
                if (!mb_ok) continue;

                // Check pairs against must_both, and build forbidden / rem_p2 / rem_p3!
                Mask forbidden = must_both;
                std::vector<Mask> rem_p2, rem_p3;
                for (Mask p : pairs) {
                    int c = std::popcount(p & must_both);
                    if (c >= 3) { mb_ok = false; break; }
                    if (c == 2) forbidden |= (p & ~must_both);
                    else if (c == 1) {
                        Mask rest = p & ~must_both;
                        if (std::popcount(rest) >= 2) rem_p2.push_back(rest);
                    } else {
                        rem_p3.push_back(p);
                    }
                }
                if (!mb_ok) continue;

                // Any row in must_one that is ALREADY forbidden cannot be hit by n5 or n6 -> instant kill!
                if (must_one & forbidden) continue;

                // If s12 == 3, NEITHER r1 nor r2 can be hit by n5 or n6 (would make s12 >= 4)!
                if (s12 == 3) forbidden |= (1u << r1) | (1u << r2);
                if (must_one & forbidden) continue;

                int rem_need = 9 - mb_cnt;
                int m1_cnt = std::popcount(must_one);
                // Check parity / exact count: 2*rem_need == m1_cnt + left_sp (always holds by identity!)
                if (2 * rem_need != m1_cnt + left_sp) continue;

                // Build eligible rows for gen9:
                //   - must_one rows cost 0 spare for first hit
                //   - other non-forbidden rows cost +1 spare (only allowed if left_sp >= 1!)
                std::vector<int> elig;
                std::vector<uint8_t> elig_sp; // 0 if in must_one, 1 if extra
                for (int r = 0; r < 22; ++r) {
                    if ((forbidden >> r) & 1u) continue;
                    bool is_m1 = ((must_one >> r) & 1u) != 0;
                    if (!is_m1 && left_sp == 0) continue;
                    elig.push_back(r);
                    elig_sp.push_back(is_m1 ? 0 : 1);
                }
                if ((int)elig.size() < rem_need) continue;

                // Generate all valid 9-columns containing must_both, with extra-row count <= left_sp!
                std::vector<std::pair<Mask, uint8_t>> cand9;
                int E = int(elig.size());
                auto gen9 = [&](auto& self, int idx, int rem, int sp_left, Mask cur) -> void {
                    if (rem == 0) { cand9.push_back({cur | must_both, uint8_t(left_sp - sp_left)}); return; }
                    if (E - idx < rem) return;
                    int r = elig[idx];
                    int cost = elig_sp[idx];
                    if (cost <= sp_left) {
                        Mask ncur = cur | (1u << r);
                        bool ok = true;
                        for (Mask p : rem_p2) if (std::popcount(ncur & p) >= 2) { ok = false; break; }
                        if (ok) for (Mask p : rem_p3) if (std::popcount(ncur & p) >= 3) { ok = false; break; }
                        if (ok) self(self, idx + 1, rem - 1, sp_left - cost, ncur);
                    }
                    self(self, idx + 1, rem, sp_left, cur);
                };
                gen9(gen9, 0, rem_need, left_sp, 0u);
                if (cand9.size() < 2) continue;

                // Enumerate K33-compatible pairs (n5, n6) from cand9!
                Mask r9_mask = (1u << r1) | (1u << r2);
                for (size_t a = 0; a < cand9.size(); ++a) {
                    Mask n5 = cand9[a].first;
                    int sp5 = cand9[a].second;
                    std::array<Mask, 11> n5_col{};
                    int n5_hc = 0;
                    for (int c = 0; c < 11; ++c) {
                        Mask ab = n5 & col_rows[c];
                        if (std::popcount(ab) >= 3) n5_col[n5_hc++] = ab;
                    }
                    for (size_t b = a + 1; b < cand9.size(); ++b) {
                        int sp56 = sp5 + cand9[b].second;
                        if (sp56 > left_sp) continue;
                        Mask n6 = cand9[b].first;
                        // MUST cover ALL of must_one!
                        if (((n5 | n6) & must_one) != must_one) continue;
                        // Double-hits on must_one also spend +1 spare each!
                        int dbl_m1 = std::popcount(n5 & n6 & must_one);
                        if (sp56 + dbl_m1 != left_sp) continue;
                        // Check s12 + hits on {r1, r2} <= 3!
                        int r9_hits = ((n5 >> r1) & 1) + ((n6 >> r1) & 1) + ((n5 >> r2) & 1) + ((n6 >> r2) & 1);
                        if (s12 + r9_hits > 3) continue;
                        // Check K33 of {n5, n6} with all 11 marked columns!
                        if (std::popcount(n5 & n6) >= 3) {
                            bool ok = true;
                            for (int k = 0; k < n5_hc; ++k)
                                if (std::popcount(n6 & n5_col[k]) >= 3) { ok = false; break; }
                            if (!ok) continue;
                        }

                        // Exact rem_deg check BEFORE calling get_layer10()!
                        std::array<int, 23> rem_deg{};
                        bool deg_ok = true;
                        int sum_rem = 0;
                        for (int r = 0; r < 22; ++r) {
                            int d_r = (r == i2 || r == i3) ? 11 : ((r == r1 || r == r2) ? 9 : 10);
                            int used = r_wt[r] + ((n5 >> r) & 1) + ((n6 >> r) & 1);
                            rem_deg[r] = d_r - used;
                            if (rem_deg[r] < 0 || rem_deg[r] > 11) { deg_ok = false; break; }
                            sum_rem += rem_deg[r];
                        }
                        if (!deg_ok || sum_rem != 110) continue;

                        Lines f13 = fixed;
                        f13.push_back(n5);
                        f13.push_back(n6);
                        std::vector<Mask> new_p;
                        for (int k = 11; k < 13; ++k)
                            for (int j = 0; j < k; ++j) {
                                Mask ab = f13[k] & f13[j];
                                if (std::popcount(ab) >= 3) new_p.push_back(ab);
                            }
                        Lines fpool;
                        std::array<int, 22> avail{};
                        for (Mask col : get_layer10()) {
                            int h11 = std::popcount(col & h23_mask);
                            int h9  = std::popcount(col & r9_mask);
                            if (h11 > h9) continue; // no 9^9 10^1, no L>=92, no 8 9^7 10^2!
                            bool ok = true;
                            for (Mask m = col; m; m &= m - 1)
                                if (rem_deg[std::countr_zero(m)] <= 0) { ok = false; break; }
                            if (!ok) continue;
                            for (Mask np : new_p) if (std::popcount(col & np) >= 3) { ok = false; break; }
                            if (!ok) continue;
                            fpool.push_back(col);
                            for (Mask m = col; m; m &= m - 1) ++avail[std::countr_zero(m)];
                        }
                        for (int r = 0; r < 22; ++r) if (avail[r] < rem_deg[r]) { deg_ok = false; break; }
                        if (!deg_ok) continue;

                        ExactColChoose ecc(f13, fpool);
                        if (ecc.solve(11, rem_deg)) {
                            if (print_sol) print_completion(ecc.solution);
                            return true;
                        }
                    }
                }
            }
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
        if (blocks.size() != 22) return 2;
        if (test_h1(blocks, true)) return 0;
        ++seen;
    }
    std::cout << "excluded " << seen << '\n';
}
