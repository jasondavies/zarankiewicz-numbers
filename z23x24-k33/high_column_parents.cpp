// Test a high-score row after retaining some incident eight-columns and deleting all other short columns.
#define MARKED_BORDER_LIBRARY
#include "../z16x18-k33/borders.cpp"

int balanced_squares(int sum, int count) {
    int a = sum/count, b = sum%count;
    return count*a*a + b*(2*a+1);
}

bool has_parent(const Lines& blocks, int points, int eights, int sevens, int target, bool& eligible) {
    constexpr int outside = 22;
    constexpr Mask marker = 1u << outside;
    Lines fixed(points, marker), pairs;
    for (int i = 0; i < outside; ++i) {
        if (blocks[i] >= (1u << points)) throw std::invalid_argument("point outside mark");
        for (int j = 0; j < points; ++j)
            if ((blocks[i] >> j) & 1u) fixed[j] |= 1u << i;
    }
    int high = 0, excess = 0, squares = 0;
    for (int j = 0; j < points; ++j) {
        int c = std::popcount(fixed[j]);
        if (c < 8 || c > 17) return false;
        if (c >= 9) {
            ++high;
            excess += c-9;
            squares += (c-9)*(c-9);
        }
        for (int k = 0; k < j; ++k) {
            Mask common = fixed[j] & fixed[k];
            if (std::popcount(common) > 6) return false;
            for (int i = 0; i < k; ++i)
                if (std::popcount(common & fixed[i]) > 2) throw std::invalid_argument("invalid projection");
            pairs.push_back(common & (marker-1));
        }
    }
    int high_width = 24-eights-sevens, high_mass = target-8*eights-7*sevens;
    int all_excess = high_mass-9*high_width;
    int slots = high_width-high, gap = all_excess-excess;
    if (points-high > eights || slots <= 0 || gap < 0 || high < 5 || high > 10) return false;
    if (points != 8 && high != points) return false;
    if (target == 231 && ((high >= 9 && excess > 10) || (high == 10 && excess > 8))) return false;
    int score = high+excess;
    if (high_mass+9*all_excess+squares+balanced_squares(gap,slots) > 23*score) return false;
    eligible = true;
    SupportGenerator generator(outside,pairs);
    Lines pool;
    int needed = 9*slots+gap;
    for (int degree = std::min(17,9+gap); degree >= 9; --degree) {
        if (needed > slots*degree && !can_gain(fixed,pool,slots,needed-slots*degree,degree))
            return false;
        auto layer = generator.layer(degree,0u);
        pool.insert(pool.end(),layer.begin(),layer.end());
    }
    return choose(fixed,pool,slots,needed,9);
}

int main(int argc, char** argv) {
    if (argc != 5) return 2;
    int d = std::stoi(argv[1]), q = std::stoi(argv[2]), s = std::stoi(argv[3]), target = std::stoi(argv[4]);
    if (d < 7 || d > 10 || q < 0 || q > 11 || s < 0 || s > 1 || q+s+d >= 24) return 2;
    size_t seen = 0, eligible = 0;
    std::string line;
    while (std::getline(std::cin,line)) {
        std::istringstream input(line);
        Lines blocks;
        for (Mask b; input >> b;) blocks.push_back(b);
        if (blocks.size() != 22) return 2;
        bool tested = false;
        if (has_parent(blocks,d,q,s,target,tested)) std::cout << "parent " << line << '\n';
        eligible += tested;
        ++seen;
    }
    std::cout << "tested " << eligible << " of " << seen << '\n';
}
