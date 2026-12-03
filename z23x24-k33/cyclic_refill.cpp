// Can a 23 x 24 rectangle of weight 231 retain 14 rows of witness-240.txt?
// Compile with c++ -O3 -march=native -std=c++20 and feed the square on stdin.
#include "../z18x19-k33/seven_columns.hpp"
#include <algorithm>
#include <bitset>

constexpr int width = 24, retained = 14;
constexpr Mask full = (1u << width) - 1;

Mask rotate(Mask mask) {
    return (mask >> 1) | ((mask & 1u) << (width - 1));
}

bool canonical(Mask mask) {
    for (Mask other = rotate(mask); other != mask; other = rotate(other))
        if (other < mask) return false;
    return true;
}

bool admissible(const Lines& rows) {
    for (size_t i = 0; i < rows.size(); ++i)
        for (size_t j = 0; j < i; ++j)
            for (size_t k = 0; k < j; ++k)
                if (std::popcount(rows[i] & rows[j] & rows[k]) > 2) return false;
    return true;
}

// pool is sorted by decreasing weight. Repeated supports are allowed.
bool fill(Lines& fixed, const Lines& pool, int left, int need) {
    if (left == 0) return need <= 0;
    for (size_t i = 0; i < pool.size(); ++i) {
        Mask add = pool[i];
        int weight = std::popcount(add);
        if (left * weight < need) break;
        Lines next;
        if (left > 1) {
            for (size_t j = i; j < pool.size(); ++j) {
                if ((left - 1) * weight + std::popcount(pool[j]) < need) break;
                Mask both = add & pool[j];
                if (std::all_of(fixed.begin(), fixed.end(), [both](Mask r) {
                        return std::popcount(r & both) <= 2;
                    })) next.push_back(pool[j]);
            }
        }
        fixed.push_back(add);
        if (fill(fixed, next, left - 1, need - weight)) return true;
        fixed.pop_back();
    }
    return false;
}

bool complete(Lines& fixed, int target) {
    int left = 23 - retained, need = target - 10 * retained;
    int peak = (need + left - 1) / left;
    LineExtensions<width> extensions;
    extensions.fixed = fixed;
    extensions.run(0, peak);  // Build the table of triples used by two fixed rows.
    if (extensions.allowed.empty()) return false;
    while (peak < width) {
        extensions.allowed.clear();
        extensions.supports(full, 0, peak + 1);
        if (extensions.allowed.empty()) break;
        ++peak;
    }
    // Removing any row leaves at most 224 ones on 22 x 24.
    int minimum = std::max(target - 224, need - (left - 1) * peak);
    Lines pool;
    for (int d = peak; d >= minimum; --d) {
        extensions.allowed.clear();
        extensions.supports(full, 0, d);
        pool.insert(pool.end(), extensions.allowed.begin(), extensions.allowed.end());
    }
    return fill(fixed, pool, left, need);
}

int main() {
    Lines square;
    std::string line;
    while (std::cin >> line) {
        if (line.size() != width || line.find_first_not_of("01") != std::string::npos)
            throw std::runtime_error("expected 24 binary digits per row");
        Mask row = std::stoul(line, nullptr, 2);
        if (std::popcount(row) != 10 || (!square.empty() && row != rotate(square.back())))
            throw std::runtime_error("expected cyclic shifts of a weight-ten row");
        square.push_back(row);
    }
    if (square.size() != width || !admissible(square))
        throw std::runtime_error("expected a K3,3-free square");
    Lines control(square.begin(), square.begin() + retained);
    if (!complete(control, 230) || control.size() != 23 || !admissible(control))
        throw std::runtime_error("failed to recover a weight-230 completion");
    int control_weight = 0;
    for (Mask row : control) control_weight += std::popcount(row);
    if (control_weight < 230) throw std::runtime_error("underweight control");

    int cases = 0;
    for (Mask keep = 0; keep <= full; ++keep) {
        if (std::popcount(keep) != retained || !canonical(keep)) continue;
        ++cases;
        Lines fixed;
        for (int i = 0; i < width; ++i)
            if ((keep >> i) & 1u) fixed.push_back(square[i]);
        if (complete(fixed, 231)) {
            std::cout << "completion\n";
            for (Mask row : fixed) std::cout << std::bitset<width>(row) << '\n';
            return 0;
        }
    }
    std::cout << "Excluded " << cases << " rotation orbits retaining 14 rows.\n";
}
