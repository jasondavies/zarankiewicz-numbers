// Fast H=2 (row profile 9^1 10^20 11^2, col degrees <= 10) completion test on the 58,478 marks
// of a 10-column meeting nine 10-rows and one 11-row.
// Uses ten_row_completion.cpp's single-graph bitset + Tomita coloring architecture:
// build `containing` & `adjacent` ONCE for (elevens + tens), pick 1 eleven-row + 11 ten-rows,
// then check if a compatible 9-row exists with all column degrees in [8, 10].
#include "../z18x19-k33/seven_columns.hpp"
#include <algorithm>
#include <array>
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

class H2Completion {
    const Triples& triples;
    const Lines& fixed;
    Lines elevens, tens;
    int words;
    Words containing, adjacent;
    std::vector<int> chosen;
    Mask cur_r11 = 0;

    Words all_tens() const {
        Words res(words, ~uint64_t{0});
        if (tens.size() % 64) res.back() = (uint64_t{1} << (tens.size() % 64)) - 1;
        return res;
    }

    void exclude_triple(uint64_t* avail, int t) const {
        const uint64_t* forb = containing.data() + size_t(t) * words;
        for (int w = 0; w < words; ++w) avail[w] &= ~forb[w];
    }

    void color(const Words& available, std::vector<int>& order, std::vector<int>& colors) const {
        Words uncolored = available;
        for (int cn = 1; ; ++cn) {
            Words cand = uncolored;
            size_t before = order.size();
            for (int w = 0; w < words; ++w) {
                while (cand[w]) {
                    int bit = std::countr_zero(cand[w]);
                    int v = 64 * w + bit;
                    cand[w] &= cand[w] - 1;
                    uncolored[w] &= ~(uint64_t{1} << bit);
                    auto nbrs = adjacent.data() + size_t(v) * words;
                    for (int j = w; j < words; ++j) cand[j] &= ~nbrs[j];
                    order.push_back(v);
                    colors.push_back(cn);
                }
            }
            if (order.size() == before) return;
        }
    }

    // Verify if a legal 9-row exists extending fixed + cur_r11 + 11 chosen ten-rows,
    // with all 23 unmarked columns having degree in [8, 10]!
    bool check_nine_row() const {
        Lines all_rows = fixed;
        all_rows.push_back(cur_r11);
        for (int v : chosen) all_rows.push_back(tens[v]);
        // Column degrees on these 22 rows must be <= 10, >= 7; any col with degree 7 MUST be hit by the 9-row,
        // and any col with degree 10 CANNOT be hit by the 9-row!
        Mask must = 0, allow = 0;
        for (int j = 0; j < 23; ++j) {
            int c = 0;
            for (Mask r : all_rows) c += (r >> j) & 1u;
            if (c < 7 || c > 10) return false;
            if (c == 7) must |= 1u << j;
            if (c < 10) allow |= 1u << j;
        }
        if (std::popcount(must) > 9 || std::popcount(allow) < 9) return false;
        LineExtensions<23> gen;
        gen.fixed = all_rows;
        gen.run(0, 9);
        for (Mask r9 : gen.allowed) {
            if (!(r9 & ~allow) && (r9 & must) == must) return true;
        }
        return false;
    }

    bool search_tens(Words available, int need) {
        if (!need) return check_nine_row();
        int sz = 0;
        for (uint64_t w : available) sz += std::popcount(w);
        if (sz < need) return false;
        std::vector<int> order, colors;
        color(available, order, colors);
        for (int i = int(order.size()) - 1; i >= 0 && colors[i] >= need; --i) {
            int v = order[i];
            Words next(words);
            auto nbrs = adjacent.data() + size_t(v) * words;
            for (int w = 0; w < words; ++w) next[w] = available[w] & nbrs[w];
            triples.each(tens[v] & cur_r11, [&](int t) { exclude_triple(next.data(), t); });
            for (int prev : chosen)
                triples.each(tens[v] & tens[prev], [&](int t) { exclude_triple(next.data(), t); });
            chosen.push_back(v);
            if (search_tens(std::move(next), need - 1)) return true;
            chosen.pop_back();
            available[v / 64] &= ~(uint64_t{1} << (v % 64));
        }
        return false;
    }

public:
    H2Completion(const Triples& t, const Lines& fx) : triples(t), fixed(fx) {}

    bool has_completion() {
        LineExtensions<23> gen;
        gen.fixed = fixed;
        gen.run(0, 11);
        elevens = std::move(gen.allowed);
        std::erase_if(elevens, [&](Mask r) {
            for (Mask f : fixed) if (std::popcount(r & f) > 6) return true;
            return false;
        });
        if (elevens.empty()) return false;

        gen.allowed.clear();
        gen.supports((1u << 23) - 1, 0, 10);
        tens = std::move(gen.allowed);
        std::erase_if(tens, [&](Mask r) {
            for (Mask f : fixed) if (std::popcount(r & f) > 6) return true;
            return false;
        });
        if (tens.size() < 11) return false;

        words = (tens.size() + 63) / 64;
        containing.assign(size_t(triples.count) * words, 0);
        adjacent.resize(tens.size() * words);
        std::vector<bool> used(triples.count);
        for (Mask r : fixed) triples.each(r, [&](int tr) { used[tr] = true; });
        for (size_t i = 0; i < tens.size(); ++i)
            triples.each(tens[i], [&](int tr) {
                containing[size_t(tr) * words + i / 64] |= uint64_t{1} << (i % 64);
            });
        Words all = all_tens();
        for (size_t i = 0; i < tens.size(); ++i) {
            uint64_t* nbrs = adjacent.data() + i * words;
            std::copy(all.begin(), all.end(), nbrs);
            nbrs[i / 64] &= ~(uint64_t{1} << (i % 64));
            triples.each(tens[i], [&](int tr) { if (used[tr]) exclude_triple(nbrs, tr); });
            // Also forbid pair intersection > 6 among ten-rows
            for (size_t j = 0; j < tens.size(); ++j)
                if (std::popcount(tens[i] & tens[j]) > 6)
                    nbrs[j / 64] &= ~(uint64_t{1} << (j % 64));
        }

        for (Mask r11 : elevens) {
            cur_r11 = r11;
            Words avail = all;
            // Exclude any ten-row sharing a triple in `used` with r11, or sharing > 6 cols with r11
            triples.each(r11, [&](int tr) { if (used[tr]) exclude_triple(avail.data(), tr); });
            for (size_t i = 0; i < tens.size(); ++i)
                if (std::popcount(tens[i] & r11) > 6)
                    avail[i / 64] &= ~(uint64_t{1} << (i % 64));
            chosen.clear();
            if (search_tens(std::move(avail), 11)) return true;
        }
        return false;
    }
};

int main() {
    Triples triples;
    std::string line;
    size_t cases = 0;
    while (std::getline(std::cin, line)) {
        std::istringstream in(line);
        Lines fixed(10);
        int j = 0;
        for (Mask block; in >> block; ++j) {
            if (j >= 23 || block >= 1024) throw std::runtime_error("invalid block");
            for (int i = 0; i < 10; ++i) fixed[i] |= ((block >> i) & 1u) << j;
        }
        if (j != 23) throw std::runtime_error("expected 23 blocks");
        H2Completion test(triples, fixed);
        if (test.has_completion()) {
            std::cout << "completion\n";
            return 0;
        }
        ++cases;
    }
    std::cout << "excluded " << cases << '\n';
}
