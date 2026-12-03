// Complete ten marked rows in column profile 8^3 9^3 10^18 at weight 231.
// The marked column is a ten. The other 23 columns are the input blocks.
#define MARKED_BORDER_LIBRARY
#include "../z16x18-k33/borders.cpp"
#include <unordered_map>

struct ShortTriple {
    Mask columns;
    uint64_t counts;  // One four-bit digit per marked row.
};

bool complete_ten(const Lines& blocks) {
    constexpr Mask marker = 1u << 23;
    Lines fixed(10, marker), pairs;
    std::array<uint64_t,23> digits{};
    for (int j = 0; j < 23; ++j) {
        if (blocks[j] >= (1u << 10) || std::popcount(blocks[j]) > 5)
            throw std::invalid_argument("invalid block");
        for (Mask m = blocks[j]; m; m &= m-1) {
            int i = std::countr_zero(m);
            digits[j] |= uint64_t{1} << (4*i);
            fixed[i] |= 1u << j;
        }
    }
    int mass = 0;
    std::array<int,10> degree{};
    for (int i = 0; i < 10; ++i) {
        degree[i] = std::popcount(fixed[i]);
        if (degree[i] < 9 || degree[i] > 11) return false;
        mass += degree[i];
        for (int j = 0; j < i; ++j)
            pairs.push_back(fixed[i] & fixed[j] & (marker-1));
    }

    std::vector<ShortTriple> triples;
    std::unordered_map<uint64_t,Lines> by_counts;
    for (int a = 0; a < 23; ++a) for (int b = 0; b < a; ++b) for (int c = 0; c < b; ++c) {
        ShortTriple t{(1u << a) | (1u << b) | (1u << c), digits[a]+digits[b]+digits[c]};
        triples.push_back(t);
        by_counts[t.counts].push_back(t.columns);
    }

    SupportGenerator generator(23,pairs);
    std::array<Lines,12> available;
    bool generated = false;
    for (const auto& nines : triples) {
        std::array<int,10> twice_eights{};
        int spent = 0;
        for (int i = 0; i < 10; ++i) {
            int b = (nines.counts >> (4*i)) & 15;
            int minimum_loss = degree[i] == 9;
            int base = 3*(degree[i]-9) + minimum_loss - b;
            int parity = (base % 2 + 2) % 2;
            twice_eights[i] = base+parity;
            spent += minimum_loss+parity;
        }
        if (spent > 3) continue;
        // A larger admissible loss adds two units at a single point.
        for (int extra = -1; extra < (spent <= 1 ? 10 : 0); ++extra) {
            uint64_t key = 0;
            bool ok = true;
            for (int i = 0; i < 10; ++i) {
                int a = twice_eights[i]/2 + (extra == i);
                if (a < 0 || a > 3) { ok = false; break; }
                key |= uint64_t(a) << (4*i);
            }
            if (!ok) continue;
            auto it = by_counts.find(key);
            if (it == by_counts.end()) continue;
            for (Mask eights : it->second) {
                if (eights & nines.columns) continue;
                if (!generated) {
                    for (int d = 8; d <= 11; ++d) available[d] = generator.layer(d,0);
                    generated = true;
                }
                int remaining_loss = 3-spent-2*(extra >= 0);
                Lines pool;
                for (int d = 11; d >= 8; --d) for (Mask row : available[d]) {
                    int a = std::popcount(row & eights), b = std::popcount(row & nines.columns);
                    int loss = 27-3*d+2*a+b;
                    if (loss < 0 || loss > remaining_loss || d-a-b > 8) continue;
                    pool.push_back(row);
                }
                Lines solution = fixed;
                if (choose(solution,pool,13,231-mass,8)) {
                    print_completion(solution);
                    return true;
                }
            }
        }
    }
    return false;
}

int main() {
    int seen = 0;
    std::string line;
    while (std::getline(std::cin,line)) {
        std::istringstream input(line);
        Lines blocks;
        for (Mask b; input >> b;) blocks.push_back(b);
        if (blocks.size() != 23) return 2;
        if (complete_ten(blocks)) return 0;
        ++seen;
    }
    std::cout << "excluded " << seen << '\n';
}
