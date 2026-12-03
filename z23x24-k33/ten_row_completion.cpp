// Complete a marked ten-column with thirteen rows of degree ten.
// Input lines contain the 23 block masks on the ten incident rows. The mark
// itself is bit 23. All further rows omit it. See verify_231_marks.py.
#include "../z18x19-k33/seven_columns.hpp"
#include <algorithm>
#include <cstdint>

using Words = std::vector<uint64_t>;

struct Triples {
    int index[23][23][23]{};
    int count = 0;

    Triples() {
        for (int i = 0; i < 23; ++i)
            for (int j = i + 1; j < 23; ++j)
                for (int k = j + 1; k < 23; ++k)
                    index[i][j][k] = count++;
    }

    template<class Function>
    void each(Mask mask, Function f) const {
        for (Mask a = mask; a; a &= a - 1)
            for (Mask b = a & (a - 1); b; b &= b - 1)
                for (Mask c = b & (b - 1); c; c &= c - 1)
                    f(index[std::countr_zero(a)][std::countr_zero(b)][std::countr_zero(c)]);
    }
};

class Completion {
    const Triples& triples;
    Lines pool;
    int words;
    Words containing, adjacent;
    std::vector<int> chosen;

    Words all_vertices() const {
        Words result(words, ~uint64_t{0});
        if (pool.size() % 64) result.back() = (uint64_t{1} << (pool.size() % 64)) - 1;
        return result;
    }

    void exclude_triple(uint64_t* available, int triple) const {
        const uint64_t* forbidden = containing.data() + size_t(triple) * words;
        for (int w = 0; w < words; ++w) available[w] &= ~forbidden[w];
    }

    // Build independent color classes. A clique on a prefix of order can
    // use at most one vertex of each color assigned to that prefix.
    void color(const Words& available, std::vector<int>& order, std::vector<int>& colors) const {
        Words uncolored = available;
        for (int color_number = 1; ; ++color_number) {
            Words candidates = uncolored;
            size_t before = order.size();
            for (int w = 0; w < words; ++w) {
                while (candidates[w]) {
                    int bit = std::countr_zero(candidates[w]);
                    int vertex = 64 * w + bit;
                    candidates[w] &= candidates[w] - 1;
                    uncolored[w] &= ~(uint64_t{1} << bit);
                    auto neighbors = adjacent.data() + size_t(vertex) * words;
                    for (int j = w; j < words; ++j) candidates[j] &= ~neighbors[j];
                    order.push_back(vertex);
                    colors.push_back(color_number);
                }
            }
            if (order.size() == before) return;
        }
    }

    bool search(Words available, int need) {
        if (!need) return true;
        int size = 0;
        for (uint64_t word : available) size += std::popcount(word);
        if (size < need) return false;
        std::vector<int> order, colors;
        color(available, order, colors);
        for (int i = int(order.size()) - 1; i >= 0 && colors[i] >= need; --i) {
            int vertex = order[i];
            Words next(words);
            auto neighbors = adjacent.data() + size_t(vertex) * words;
            for (int w = 0; w < words; ++w) next[w] = available[w] & neighbors[w];
            for (int prev : chosen)
                triples.each(pool[vertex] & pool[prev], [&](int t) { exclude_triple(next.data(), t); });
            chosen.push_back(vertex);
            if (search(std::move(next), need - 1)) return true;
            chosen.pop_back();
            available[vertex / 64] &= ~(uint64_t{1} << (vertex % 64));
        }
        return false;
    }

public:
    Completion(const Triples& t, const Lines& fixed) : triples(t) {
        LineExtensions<23> generator;
        generator.fixed = fixed;
        generator.run(0, 10);
        pool = std::move(generator.allowed);
        words = (pool.size() + 63) / 64;
        containing.assign(size_t(t.count) * words, 0);
        adjacent.resize(pool.size() * words);
        std::vector<bool> used(t.count);
        for (Mask r : fixed) triples.each(r, [&](int triple) { used[triple] = true; });
        for (size_t i = 0; i < pool.size(); ++i)
            triples.each(pool[i], [&](int triple) {
                containing[size_t(triple) * words + i / 64] |= uint64_t{1} << (i % 64);
            });
        Words all = all_vertices();
        for (size_t i = 0; i < pool.size(); ++i) {
            uint64_t* neighbors = adjacent.data() + i * words;
            std::copy(all.begin(), all.end(), neighbors);
            neighbors[i / 64] &= ~(uint64_t{1} << (i % 64));
            triples.each(pool[i], [&](int triple) {
                if (used[triple]) exclude_triple(neighbors, triple);
            });
        }
    }

    bool complete(Lines& rows) {
        if (!search(all_vertices(), 13)) return false;
        for (Mask& row : rows) row |= 1u << 23;
        for (int vertex : chosen) rows.push_back(pool[vertex]);
        return true;
    }
};

int main() {
    Triples triples;
    std::string line;
    int cases = 0;
    while (std::getline(std::cin, line)) {
        std::istringstream input(line);
        Lines fixed(10);
        int j = 0;
        for (Mask block; input >> block; ++j) {
            if (j >= 23 || block >= 1024) throw std::runtime_error("invalid block");
            for (int i = 0; i < 10; ++i) fixed[i] |= ((block >> i) & 1u) << j;
        }
        if (j != 23) throw std::runtime_error("expected 23 blocks");
        Completion test(triples, fixed);
        if (test.complete(fixed)) {
            std::cout << "completion";
            for (Mask r : fixed) std::cout << ' ' << r;
            std::cout << '\n';
            return 0;
        }
        ++cases;
    }
    std::cout << "excluded " << cases << '\n';
}
