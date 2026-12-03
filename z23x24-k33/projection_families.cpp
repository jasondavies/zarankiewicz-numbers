// Build packings of fixed large blocks for a marked row. Every triple occurs at most once.
#include "../z16x18-k33/block_families.hpp"
#include <iostream>
#include <sstream>
#include <string>

using Families = std::set<Blocks>;

Blocks supports(int points, int size) {
    Blocks result;
    for (unsigned b = 0; b < (1u << points); ++b)
        if (std::popcount(b) == size) result.push_back(b);
    return result;
}

void lift(int points, Blocks& family, const Blocks& pool, int needed, Families& result) {
    if (!needed) {
        result.insert(canonical_blocks(points, family));
        return;
    }
    for (int i = 0; i + needed <= int(pool.size()); ++i) {
        Blocks next;
        for (size_t j = i+1; j < pool.size(); ++j)
            if (std::popcount(pool[i] & pool[j]) <= 1) next.push_back(pool[j]);
        if (int(next.size()) < needed-1) continue;
        family.push_back(pool[i] | (1u << (points-1)));
        lift(points, family, next, needed-1, result);
        family.pop_back();
    }
}

void inflate(int points, int bound, Blocks& family, int start, int sixes, Families& result) {
    // If k blocks have size at least five, their gain above four is k plus the number of sixes.
    int k = family.size();
    if (sixes && k+sixes >= bound) result.insert(canonical_blocks(points, family));
    for (int i = start; i < k && k+sixes+k-i >= bound; ++i) {
        unsigned allowed = ((1u << points)-1) ^ family[i];
        for (int j = 0; j < k; ++j)
            if (j != i && std::popcount(family[i] & family[j]) == 2) allowed &= ~family[j];
        for (unsigned rest = allowed; rest; rest &= rest-1) {
            unsigned bit = rest & -rest;
            family[i] |= bit;
            inflate(points, bound, family, i+1, sixes+1, result);
            family[i] ^= bit;
        }
    }
}

int main(int argc, char** argv) {
    if (argc != 5) return 2;
    std::string op = argv[1];
    int points = std::stoi(argv[2]), size = std::stoi(argv[3]), target = std::stoi(argv[4]);
    if (points < 1 || points > 17 || size < 4 || size > 6 || target < 0 || target > 32)
        return 2;
    Families result;
    Blocks candidates = supports(op == "lift" ? points-1 : points, op == "lift" ? size-1 : size);
    std::string line;
    while (std::getline(std::cin, line)) {
        std::istringstream input(line);
        Blocks family;
        for (unsigned b; input >> b;) {
            if (std::popcount(b) != size || b >= (1u << (points-(op == "lift"))) || !fits(b,family))
                return 2;
            family.push_back(b);
        }
        if (op == "inflate") {
            if (size != 5) return 2;
            inflate(points, target, family, 0, 0, result);
        } else if (op == "lift") {
            int needed = target - int(family.size());
            if (needed < 0 || needed > size*target/points) return 2;
            Blocks pool;
            for (auto b : candidates) if (fits(b,family)) pool.push_back(b);
            lift(points, family, pool, needed, result);
        } else if (op == "add") {
            for (auto b : candidates) if (fits(b,family)) {
                family.push_back(b);
                result.insert(canonical_blocks(points, family));
                family.pop_back();
            }
        } else return 2;
    }
    for (const auto& family : result) {
        for (auto b : family) std::cout << b << ' ';
        std::cout << '\n';
    }
}
