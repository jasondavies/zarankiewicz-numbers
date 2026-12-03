// Exact load-multiset filtered version of z18-k33/ten_points.cpp.
// Prunes by maximum_total and componentwise order-statistic bounds of allowed sorted load multisets.
#include "../z16x18-k33/block_families.hpp"
#include <algorithm>
#include <array>
#include <fstream>
#include <iostream>
#include <set>
#include <sstream>
#include <string>
#include <vector>

constexpr int max_points = 13;
int points = 10;
using Loads = std::array<int, max_points>;
std::array<Blocks, 6> by_size;
std::set<Blocks> large_seen, answers;
int maximum_load = 9, minimum_load = 7;
int block_count = 17, minimum_total = 70, maximum_total = 999, triple_cap = 120;
bool use_allowed = false;
std::set<std::vector<int>> allowed_multisets;
Loads cap_sorted{}, min_sorted{};

inline int balanced_triples(int bins, int total) {
    if (bins <= 0 || total <= 0) return 0;
    int a = total / bins, r = total % bins;
    return bins * a * (a - 1) * (a - 2) / 6 + r * a * (a - 1) / 2;
}

inline bool loads_compatible(const Loads& loads, int rem_blocks) {
    if (!use_allowed) return true;
    Loads s = loads;
    std::sort(s.begin(), s.begin() + points);
    for (int k = 0; k < points; ++k) {
        if (s[k] > cap_sorted[k]) return false;
        if (s[k] + rem_blocks < min_sorted[k]) return false;
    }
    return true;
}


// Exact permutation-invariant pre-filter for #17 (8^1 9^7 10^16, m=(0,0,2,18,3)) on h1 = 7 8^5 9^5:
inline bool passes_h1_r9_filter(const Blocks& base, const Loads& loads) {
    int c8 = -1;
    unsigned nines5 = 0, tens5 = 0;
    for (int i = 0; i < 11; ++i) {
        if (loads[i] == 7) c8 = i;
        else if (loads[i] == 8) nines5 |= 1u << i;
        else if (loads[i] == 9) tens5 |= 1u << i;
        else return false;
    }
    if (c8 < 0 || std::popcount(nines5) != 5 || std::popcount(tens5) != 5) return false;
    int h_c8[8], nh = 0;
    int r_a8[22], r_b5[22];
    for (int r = 0; r < 22; ++r) {
        r_a8[r] = (base[r] >> c8) & 1u;
        r_b5[r] = std::popcount(base[r] & nines5);
        if (r_a8[r]) h_c8[nh++] = r;
    }
    if (nh != 7) return false;
    for (int a = 0; a < 7; ++a) {
        int i2 = h_c8[a];
        unsigned n2 = base[i2] & nines5;
        if (std::popcount(n2) != 3) continue;
        for (int b = a + 1; b < 7; ++b) {
            int i3 = h_c8[b];
            unsigned n3 = base[i3] & nines5;
            if (std::popcount(n3) != 3) continue;
            unsigned cs = n2 & n3;
            if (std::popcount(cs) != 1 || (n2 | n3) != nines5) continue;
            if (tens5 & base[i2] & base[i3]) continue;
            int cstar = std::countr_zero(cs);
            unsigned k2_tens = tens5 & (base[i2] | base[i3]);
            int forced9[4], nf9 = 0, cand9[22], nc9 = 0, base_sp = 0;
            bool ok_pre = true;
            for (int r = 0; r < 22; ++r) {
                if (r == i2 || r == i3) continue;
                int s = r_a8[r] + r_b5[r];
                int val = 2 * r_a8[r] + r_b5[r];
                if (val == 0) { if (nf9 < 4) forced9[nf9++] = r; else { ok_pre = false; break; } }
                if (val > 3) {
                    if (val - 3 > 2) { ok_pre = false; break; }
                    base_sp += val - 3;
                }
                if ((base[r] & k2_tens) == k2_tens && s <= 3 && val <= 3) cand9[nc9++] = r;
            }
            if (!ok_pre || nf9 > 2 || base_sp > 2 || nc9 < 2) continue;
            for (int u = 0; u < nc9; ++u) {
                int r1 = cand9[u];
                for (int v = u + 1; v < nc9; ++v) {
                    int r2 = cand9[v];
                    if (((base[r1] | base[r2]) & tens5) != tens5) continue;
                    if (!(((base[r1] | base[r2]) >> cstar) & 1u)) continue;
                    if (r_a8[r1] + r_b5[r1] + r_a8[r2] + r_b5[r2] > 3) continue;
                    bool fok = true;
                    for (int k = 0; k < nf9; ++k) if (forced9[k] != r1 && forced9[k] != r2) { fok = false; break; }
                    if (!fok) continue;
                    int sum_need = 0, fsp = 0;
                    for (int r = 0; r < 22; ++r) {
                        if (r == i2 || r == i3) continue;
                        int val = 2 * r_a8[r] + r_b5[r];
                        int bs = (r == r1 || r == r2) ? 1 : 3;
                        if (val < bs) sum_need += bs - val;
                        else fsp += val - bs;
                    }
                    if (sum_need <= 14 && fsp <= 2) return true;
                }
            }
        }
    }
    return false;
}

inline bool loads_exact(const Loads& loads) {
    if (!use_allowed) return true;
    std::vector<int> s(loads.begin(), loads.begin() + points);
    std::sort(s.begin(), s.end());
    return allowed_multisets.count(s) > 0;
}

void tails(Blocks& base, const Blocks& pool, size_t start, int weight, Loads loads, int used_triples) {
    int left = block_count - int(base.size());
    if (weight > maximum_total) return;
    if (weight + 3 * left < minimum_total) return;
    if (used_triples + balanced_triples(left, minimum_total - weight) > triple_cap) return;
    for (int j = 0; j < points; ++j)
        if (loads[j] > maximum_load || loads[j] + left < minimum_load) return;
    if (!loads_compatible(loads, left)) return;
    if (!left) {
        if (weight < minimum_total || weight > maximum_total) return;
        if (!loads_exact(loads)) return;
        if (!passes_h1_r9_filter(base, loads)) return;
        answers.insert(canonical_blocks(points, base));
        return;
    }
    for (size_t i = start; i < pool.size(); ++i) {
        unsigned b = pool[i];
        int d = std::popcount(b);
        if (weight + d * left < minimum_total) break;
        if (weight + d > maximum_total) continue;
        int next_triples = used_triples + (d == 3);
        if (next_triples + balanced_triples(left - 1, minimum_total - weight - d) > triple_cap) continue;
        auto next = loads;
        bool ok = true;
        for (int j = 0; j < points; ++j) {
            next[j] += b >> j & 1u;
            if (next[j] > maximum_load || next[j] + left - 1 < minimum_load) { ok = false; break; }
        }
        if (!ok) continue;
        base.push_back(b);
        tails(base, pool, i + int(d == 3), weight + d, next, next_triples);
        base.pop_back();
    }
}

void fours(Blocks& base, const Blocks& pool, int need, int weight, const Loads& loads,
           const Loads& four_loads, int p, int used_triples) {
    if (int(pool.size()) < need) return;
    if (weight + 4 * need > maximum_total) return;
    int remaining = block_count - int(base.size());
    int tail_count = remaining - need;
    if (used_triples + 4 * need + balanced_triples(tail_count, minimum_total - weight - 4 * need) > triple_cap)
        return;
    if (!loads_compatible(loads, remaining)) return;
    Loads avail{};
    if (need)
        for (unsigned b : pool)
            for (int j = 0; j < points; ++j) avail[j] += b >> j & 1u;
    int cap_sum = 0;
    Loads cap{};
    for (int j = 0; j < points; ++j) {
        if (loads[j] > maximum_load) return;
        cap[j] = std::min({need, avail[j], p - four_loads[j], maximum_load - loads[j]});
        if (loads[j] + cap[j] + tail_count < minimum_load) return;
        cap_sum += cap[j];
    }
    int global_slack = cap_sum - 4 * need;
    if (global_slack < 0) return;
    if (!need) {
        if (!remaining) {
            if (weight < minimum_total || weight > maximum_total) return;
            if (!loads_exact(loads)) return;
            if (!passes_h1_r9_filter(base, loads)) return;
            answers.insert(canonical_blocks(points, base));
            return;
        }
        auto key = canonical_blocks(points, base);
        if (!large_seen.insert(key).second) return;
        Loads key_loads{};
        for (unsigned b : key)
            for (int j = 0; j < points; ++j) key_loads[j] += b >> j & 1u;
        Blocks small;
        if (remaining)
            for (int d = 3; d >= 0 && weight + d + 3 * (remaining - 1) >= minimum_total; --d)
                for (unsigned b : by_size[d]) if (fits(b, key)) small.push_back(b);
        tails(key, small, 0, weight, key_loads, used_triples);
        return;
    }
    int pivot = -1, best_slack = int(pool.size()) + 1;
    for (int j = 0; j < points; ++j) {
        int req = std::max(minimum_load - loads[j] - tail_count, cap[j] - global_slack);
        if (req <= 0) continue;
        int slack = avail[j] - req;
        if (slack < 0) return;
        if (slack < best_slack) { best_slack = slack; pivot = j; }
    }
    if (pivot >= 0) {
        unsigned pbit = 1u << pivot;
        Blocks hit, miss;
        hit.reserve(avail[pivot]);
        miss.reserve(pool.size() - avail[pivot]);
        for (unsigned b : pool) (b & pbit ? hit : miss).push_back(b);
        for (int t = 0; t <= best_slack; ++t) {
            unsigned b = hit[t];
            auto degrees = loads;
            auto fdegrees = four_loads;
            unsigned full_mask = 0;
            bool ok = true;
            for (int j = 0; j < points; ++j) {
                if (b >> j & 1u) {
                    if (++degrees[j] > maximum_load || ++fdegrees[j] > p) { ok = false; break; }
                }
                if (degrees[j] == maximum_load || fdegrees[j] == p) full_mask |= 1u << j;
            }
            if (!ok) continue;
            Blocks next;
            next.reserve(miss.size() + hit.size() - t - 1);
            for (unsigned c : miss)
                if (!(c & full_mask) && std::popcount(b & c) <= 2) next.push_back(c);
            for (size_t k = t + 1; k < hit.size(); ++k)
                if (!(hit[k] & full_mask) && std::popcount(b & hit[k]) <= 2) next.push_back(hit[k]);
            base.push_back(b);
            fours(base, next, need - 1, weight + 4, degrees, fdegrees, p, used_triples + 4);
            base.pop_back();
        }
        return;
    }
    for (size_t i = 0; i + need <= pool.size(); ++i) {
        unsigned b = pool[i];
        auto degrees = loads;
        auto fdegrees = four_loads;
        unsigned full_mask = 0;
        bool ok = true;
        for (int j = 0; j < points; ++j) {
            if (b >> j & 1u) {
                if (++degrees[j] > maximum_load || ++fdegrees[j] > p) { ok = false; break; }
            }
            if (degrees[j] == maximum_load || fdegrees[j] == p) full_mask |= 1u << j;
        }
        if (!ok) continue;
        Blocks next;
        for (size_t j = i + 1; j < pool.size(); ++j)
            if (!(pool[j] & full_mask) && std::popcount(b & pool[j]) <= 2) next.push_back(pool[j]);
        base.push_back(b);
        fours(base, next, need - 1, weight + 4, degrees, fdegrees, p, used_triples + 4);
        base.pop_back();
    }
}

void explore(const Blocks& fives) {
    int m = int(fives.size()), weight = 0, triples = 0;
    for (unsigned mask : fives) {
        int size = std::popcount(mask);
        if (size < 5 || size > 6 || mask >= (1u << points))
            throw std::invalid_argument("expected fixed blocks of size five or six");
        weight += size;
        triples += size * (size - 1) * (size - 2) / 6;
    }
    if (weight > maximum_total) return;
    int qmin = std::max(0, minimum_total - weight - 3 * (block_count - m));
    int qmax = std::min(block_count - m, (maximum_total - weight) / 4);
    if (qmin > qmax) return;
    int pmin = (4 * qmin + points - 1) / points;
    Loads five_loads{};
    for (unsigned b : fives)
        for (int j = 0; j < points; ++j) five_loads[j] += b >> j & 1u;
    if (*std::max_element(five_loads.begin(), five_loads.begin() + points) > maximum_load) return;
    if (!loads_compatible(five_loads, block_count - m)) return;
    std::set<Blocks> level;
    for (int point = 0; point < points; ++point) {
        if (five_loads[point] + pmin > maximum_load) continue;
        Blocks marked = fives;
        marked.push_back(1u << point);
        level.insert(canonical_blocks(points, marked));
    }
    for (int p = 0; p <= maximum_load && !level.empty(); ++p) {
        if (triples + 4 * p > triple_cap || weight + 4 * p > maximum_total) break;
        std::set<Blocks> next;
        for (const auto& state : level) {
            Blocks base = state;
            auto it = std::find_if(base.begin(), base.end(), [](unsigned x) { return std::popcount(x) == 1; });
            unsigned pivot = *it;
            int pivot_idx = std::countr_zero(pivot);
            base.erase(it);
            Blocks off, on;
            Loads loads{}, four_loads{};
            for (unsigned b : base) {
                bool is_four = std::popcount(b) == 4;
                for (int j = 0; j < points; ++j) {
                    int bit = b >> j & 1u;
                    loads[j] += bit;
                    if (is_four) four_loads[j] += bit;
                }
            }
            if (*std::max_element(loads.begin(), loads.begin() + points) > maximum_load) continue;
            if (!loads_compatible(loads, block_count - m - p)) continue;
            unsigned max_mask = 0, full_mask = 0;
            for (int j = 0; j < points; ++j) {
                if (loads[j] == maximum_load) max_mask |= 1u << j;
                if (loads[j] == maximum_load || four_loads[j] == p) full_mask |= 1u << j;
            }
            int need_more_p = std::max(1, pmin - p);
            bool can_grow = (p < qmax && triples + 4 * (p + 1) <= triple_cap &&
                             weight + 4 * (p + 1) <= maximum_total &&
                             loads[pivot_idx] + need_more_p <= maximum_load);
            for (unsigned b : by_size[4]) {
                if (!fits(b, base)) continue;
                if (!(b & pivot)) {
                    if (!(b & full_mask)) off.push_back(b);
                } else if (can_grow && !(b & max_mask)) {
                    on.push_back(b);
                }
            }
            if (int(on.size()) >= need_more_p) {
                for (unsigned b : on) {
                    Blocks child = state;
                    child.push_back(b);
                    next.insert(canonical_blocks(points, child));
                }
            }
            for (int q = std::max(p, qmin); q <= qmax && 4 * q <= points * p; ++q) {
                if (triples + 4 * q + balanced_triples(block_count - m - q, minimum_total - weight - 4 * q) > triple_cap)
                    continue;
                fours(base, off, q - p, weight + 4 * p, loads, four_loads, p, triples + 4 * p);
            }
        }
        level.swap(next);
    }
}

int main(int argc, char** argv) {
    // Args: max_load block_count min_total max_total min_load points [allowed_file]
    if (argc != 7 && argc != 8) return 2;
    maximum_load = std::stoi(argv[1]);
    block_count = std::stoi(argv[2]);
    minimum_total = std::stoi(argv[3]);
    maximum_total = std::stoi(argv[4]);
    minimum_load = std::stoi(argv[5]);
    points = std::stoi(argv[6]);
    if (points < 7 || points > max_points) return 2;
    if (argc == 8) {
        use_allowed = true;
        std::ifstream fin(argv[7]);
        if (!fin) return 2;
        cap_sorted.fill(0);
        min_sorted.fill(999);
        std::string line;
        while (std::getline(fin, line)) {
            std::istringstream in(line);
            std::vector<int> v;
            for (int x; in >> x;) v.push_back(x);
            if (v.empty()) continue;
            if (int(v.size()) != points) return 2;
            std::sort(v.begin(), v.end());
            allowed_multisets.insert(v);
            for (int k = 0; k < points; ++k) {
                cap_sorted[k] = std::max(cap_sorted[k], v[k]);
                min_sorted[k] = std::min(min_sorted[k], v[k]);
            }
        }
        if (allowed_multisets.empty()) return 2;
        maximum_load = std::min(maximum_load, cap_sorted[points - 1]);
        minimum_load = std::max(minimum_load, min_sorted[0]);
    }
    triple_cap = points * (points - 1) * (points - 2) / 6;
    if (block_count < 1 || block_count > 30 || points + block_count + 1 > WORDSIZE ||
        minimum_total < 3 * block_count || minimum_total > maximum_total ||
        minimum_load < 0 || maximum_load < minimum_load || maximum_load > block_count) return 2;
    for (unsigned b = 0; b < (1u << points); ++b)
        if (std::popcount(b) <= 5) by_size[std::popcount(b)].push_back(b);
    std::string line;
    while (std::getline(std::cin, line)) {
        std::istringstream input(line);
        Blocks fives;
        for (unsigned b; input >> b;) fives.push_back(b);
        int best = 4 * (block_count - int(fives.size()));
        for (unsigned b : fives) best += std::popcount(b);
        if (best < minimum_total) continue;
        explore(fives);
    }
    for (const auto& base : answers) {
        for (auto b : base) std::cout << b << ' ';
        std::cout << '\n';
    }
}
