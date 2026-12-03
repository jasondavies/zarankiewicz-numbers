// Enumerate block multisets on seven to thirteen points with a prescribed total-size floor and load range.
#include "../z16x18-k33/block_families.hpp"
#include <array>
#include <iostream>
#include <sstream>
#include <string>

constexpr int max_points = 13;
int points = 10;
using Loads = std::array<int, max_points>;
std::array<Blocks,6> by_size;
std::set<Blocks> large_seen, answers;
int maximum_load = 9;
int block_count = 17, minimum_total = 70, minimum_load = 7, triple_cap = 120;

inline int balanced_triples(int bins, int total) {
    if (bins <= 0 || total <= 0) return 0;
    int a = total / bins, r = total % bins;
    return bins * a * (a - 1) * (a - 2) / 6 + r * a * (a - 1) / 2;
}

void tails(Blocks& base, const Blocks& pool, size_t start, int weight, Loads loads, int used_triples) {
    int left = block_count - base.size();
    if (weight + 3 * left < minimum_total) return;
    if (used_triples + balanced_triples(left, minimum_total - weight) > triple_cap) return;
    for (int j = 0; j < points; ++j)
        if (loads[j] > maximum_load || loads[j] + left < minimum_load) return;
    if (!left) {
        answers.insert(canonical_blocks(points,base));
        return;
    }
    for (size_t i = start; i < pool.size(); ++i) {
        unsigned b = pool[i];
        int d = std::popcount(b);
        if (weight + d*left < minimum_total) break;
        int next_triples = used_triples + (d == 3);
        if (next_triples + balanced_triples(left - 1, minimum_total - weight - d) > triple_cap) continue;
        auto next = loads;
        bool ok = true;
        for (int j=0; j<points; ++j) {
            next[j] += b >> j & 1u;
            if (next[j] > maximum_load || next[j] + left - 1 < minimum_load) { ok = false; break; }
        }
        if (!ok) continue;
        base.push_back(b);
        tails(base,pool,i+int(d==3),weight+d,next,next_triples);
        base.pop_back();
    }
}

void fours(Blocks& base, const Blocks& pool, int need, int weight, const Loads& loads,
           const Loads& four_loads, int p, int used_triples) {
    if (int(pool.size()) < need) return;
    int remaining = block_count - base.size();
    int tail_count = remaining - need;
    if (used_triples + 4 * need + balanced_triples(tail_count, minimum_total - weight - 4 * need) > triple_cap)
        return;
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
        auto key = canonical_blocks(points, base);
        if (!large_seen.insert(key).second) return;
        Loads key_loads{};
        for (unsigned b : key)
            for (int j = 0; j < points; ++j) key_loads[j] += b >> j & 1u;
        Blocks small;
        if (remaining)
            for (int d=3; d>=0 && weight+d+3*(remaining-1)>=minimum_total; --d)
                for (unsigned b : by_size[d]) if (fits(b,key)) small.push_back(b);
        tails(key,small,0,weight,key_loads,used_triples);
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
    for (size_t i=0; i+need<=pool.size(); ++i) {
        unsigned b = pool[i];
        auto degrees = loads;
        auto fdegrees = four_loads;
        unsigned full_mask = 0;
        bool ok = true;
        for (int j=0; j<points; ++j) {
            if (b >> j & 1u) {
                if (++degrees[j] > maximum_load || ++fdegrees[j] > p) { ok = false; break; }
            }
            if (degrees[j] == maximum_load || fdegrees[j] == p) full_mask |= 1u << j;
        }
        if (!ok) continue;
        Blocks next;
        for (size_t j=i+1; j<pool.size(); ++j)
            if (!(pool[j] & full_mask) && std::popcount(b & pool[j]) <= 2) next.push_back(pool[j]);
        base.push_back(b);
        fours(base,next,need-1,weight+4,degrees,fdegrees,p,used_triples+4);
        base.pop_back();
    }
}

void explore(const Blocks& fives) {
    int m = fives.size(), weight = 0, triples = 0;
    for (unsigned mask : fives) {
        int size = std::popcount(mask);
        if (size < 5 || size > 6 || mask >= (1u << points))
            throw std::invalid_argument("expected fixed blocks of size five or six");
        weight += size;
        triples += size * (size-1) * (size-2) / 6;
    }
    int qmin = std::max(0, minimum_total-weight-3*(block_count-m)), qmax = block_count-m;
    int pmin = (4 * qmin + points - 1) / points;
    Loads five_loads{};
    for (unsigned b : fives)
        for (int j=0; j<points; ++j) five_loads[j] += b >> j & 1u;
    if (*std::max_element(five_loads.begin(), five_loads.end()) > maximum_load) return;
    std::set<Blocks> level;
    for (int point=0; point<points; ++point) {
        if (five_loads[point] + pmin > maximum_load) continue;
        Blocks marked=fives;
        marked.push_back(1u<<point);
        level.insert(canonical_blocks(points,marked));
    }
    for (int p=0; p<=maximum_load && !level.empty(); ++p) {
        if (triples + 4 * p > triple_cap) break;
        std::set<Blocks> next;
        for (const auto& state : level) {
            Blocks base=state;
            auto it=std::find_if(base.begin(),base.end(),[](unsigned x){return std::popcount(x)==1;});
            unsigned pivot=*it;
            int pivot_idx = std::countr_zero(pivot);
            base.erase(it);
            Blocks off, on;
            Loads loads{}, four_loads{};
            for (unsigned b : base) {
                bool is_four = std::popcount(b) == 4;
                for (int j=0; j<points; ++j) {
                    int bit = b >> j & 1u;
                    loads[j] += bit;
                    if (is_four) four_loads[j] += bit;
                }
            }
            if (*std::max_element(loads.begin(),loads.end())>maximum_load) continue;
            unsigned max_mask = 0, full_mask = 0;
            for (int j=0; j<points; ++j) {
                if (loads[j] == maximum_load) max_mask |= 1u << j;
                if (loads[j] == maximum_load || four_loads[j] == p) full_mask |= 1u << j;
            }
            int need_more_p = std::max(1, pmin - p);
            bool can_grow = (p < qmax && triples + 4*(p+1) <= triple_cap &&
                             loads[pivot_idx] + need_more_p <= maximum_load);
            for (unsigned b : by_size[4]) {
                if (!fits(b,base)) continue;
                if (!(b & pivot)) {
                    if (!(b & full_mask)) off.push_back(b);
                } else if (can_grow && !(b & max_mask)) {
                    on.push_back(b);
                }
            }
            if (int(on.size()) >= need_more_p) {
                for (unsigned b : on) {
                    Blocks child=state;
                    child.push_back(b);
                    next.insert(canonical_blocks(points,child));
                }
            }
            // Choose a point of maximum four-block frequency. The q fours
            // contribute 4*q incidences, at most p at each of the points.
            for (int q=std::max(p,qmin); q<=qmax && 4*q<=points*p; ++q) {
                if (triples + 4*q + balanced_triples(block_count-m-q, minimum_total-weight-4*q) > triple_cap)
                    continue;
                fours(base,off,q-p,weight+4*p,loads,four_loads,p,triples+4*p);
            }
        }
        level.swap(next);
    }
}

int main(int argc, char** argv) {
    if (argc != 1 && argc != 2 && argc != 5 && argc != 6) return 2;
    if (argc >= 2) maximum_load = std::stoi(argv[1]);
    if (argc >= 5) {
        block_count = std::stoi(argv[2]);
        minimum_total = std::stoi(argv[3]);
        minimum_load = std::stoi(argv[4]);
    }
    if (argc == 6) points = std::stoi(argv[5]);
    if (points < 7 || points > max_points) return 2;
    triple_cap = points * (points - 1) * (points - 2) / 6;
    // At or below total 4*block_count the caller must include a blank line for the empty five-block family.
    if (block_count < 1 || block_count > 30 || points + block_count + 1 > WORDSIZE ||
        minimum_total < 3*block_count ||
        minimum_total > 5*block_count || minimum_load < 0 ||
        maximum_load < minimum_load || maximum_load > block_count) return 2;
    for (unsigned b=0; b<(1u<<points); ++b) if (std::popcount(b)<=5) by_size[std::popcount(b)].push_back(b);
    std::string line;
    while (std::getline(std::cin,line)) {
        std::istringstream input(line);
        Blocks fives;
        for (unsigned b; input>>b;) fives.push_back(b);
        int best = 4 * (block_count - int(fives.size()));
        for (unsigned b : fives) best += std::popcount(b);
        if (best < minimum_total) return 2;
        explore(fives);
    }
    for (const auto& base : answers) {
        for (auto b : base) std::cout << b << ' ';
        std::cout << '\n';
    }
}
