// Delete unknown eight-columns outside a maximizing row and complete the remaining parent.
#define MARKED_BORDER_LIBRARY
#include "../z16x18-k33/borders.cpp"
#include <utility>

void search_parents(const Lines& blocks, int points, int target, int min_short, int max_short,
                    int height, int row_deficit, int sevens) {
    constexpr int width = 24;
    const int outside = height-1;
    const Mask marker = 1u << outside;
    Lines fixed(points, marker), pairs;
    for (int r = 0; r < outside; ++r) {
        if (blocks[r] >= (1u << points)) throw std::invalid_argument("block outside mark");
        for (int j = 0; j < points; ++j)
            if ((blocks[r] >> j) & 1u) fixed[j] |= 1u << r;
    }
    int mass = 0, squares = 0, short_on_mark = 0;
    for (int j = 0; j < points; ++j) {
        int degree = std::popcount(fixed[j]);
        if (degree < 8) throw std::invalid_argument("point below minimum degree");
        mass += degree;
        squares += (degree-9)*(degree-9);
        short_on_mark += degree == 8;
        for (int i = 0; i < j; ++i) {
            Mask common = fixed[i] & fixed[j];
            for (int k = 0; k < i; ++k)
                if (std::popcount(common & fixed[k]) >= 3) throw std::invalid_argument("invalid mark");
            pairs.push_back(common & (marker-1));
        }
    }
    if (short_on_mark > max_short) return;
    // For a pair of fixed columns, each missing column can cover at most two
    // of their common rows. Use a supplied bound on the total deficit below
    // row degree nine to bound the remaining demand on each such intersection.
    // This optional pruning also assumes every full column pair shares at most six rows.
    const int missing = width-points;
    auto demand = [&](Mask rows) {
        int result = 0;
        for (; rows; rows &= rows-1)
            result += 9-std::popcount(blocks[std::countr_zero(rows)]);
        return result;
    };
    std::vector<std::pair<Mask,int>> required;
    if (row_deficit >= 0) {
        for (Mask pair : pairs) {
            int minimum = demand(pair)-row_deficit-2*(missing-1);
            if (std::popcount(pair)>5 || minimum>2) return;
            if (minimum>0) required.emplace_back(pair,minimum);
        }
    }
    int peak = mass-7*points;
    // The distinguished row can meet the removed seven-column. Its contribution
    // to the row score is zero. All other missing high columns miss this row.
    int gap = target-7*sevens-mass-9*(width-points-sevens);
    int max_missing_short = max_short-short_on_mark;
    SupportGenerator generator(outside,pairs);
    auto layer_for = [&](int degree) {
        auto layer = generator.layer(degree,0u);
        if (row_deficit < 0) return layer;
        std::erase_if(layer,[&](Mask candidate) {
            for (auto [rows, minimum] : required)
                if (std::popcount(rows & candidate) < minimum) return true;
            for (Mask column : fixed) {
                Mask rows = column & candidate;
                int shared = std::popcount(rows);
                if (shared>6 || demand(rows)-shared > 2*(missing-1)+row_deficit) return true;
            }
            return false;
        });
        return layer;
    };
    Lines heavy, pool;
    for (int degree = std::min(outside,9+gap+max_missing_short); degree > 9; --degree) {
        auto layer = layer_for(degree);
        heavy.insert(heavy.end(),layer.begin(),layer.end());
    }
    bool have_nines = false;
    for (int k = std::max(0,min_short-short_on_mark); k <= max_missing_short; ++k) {
        int slots = width-points-sevens-k, excess = gap+k;
        if (slots <= 0 || excess < 0) continue;
        int quotient = excess/slots, remainder = excess%slots;
        int unseen_squares = 4*sevens + k + slots*quotient*quotient + remainder*(2*quotient+1);
        int score_sum = 2*target + 9*(target-9*width) + squares + unseen_squares;
        if (score_sum > height*peak) continue;
        // Increasing k increases the required gain and decreases the available slots.
        if (!can_gain(fixed,heavy,slots,excess,9)) break;
        if (!have_nines) {
            pool = heavy;
            auto nines = layer_for(9);
            pool.insert(pool.end(),nines.begin(),nines.end());
            have_nines = true;
        }
        if (choose(fixed,pool,slots,9*slots+excess,9)) {
            std::cout << "parent " << k+short_on_mark;
            for (auto b : blocks) std::cout << ' ' << b;
            std::cout << '\n';
            fixed.resize(points);
        }
    }
}

int main(int argc, char** argv) {
    if (argc < 5 || argc > 8) return 2;
    int height = argc >= 6 ? std::stoi(argv[5]) : 23;
    int row_deficit = argc >= 7 ? std::stoi(argv[6]) : -1;
    int sevens = argc == 8 ? std::stoi(argv[7]) : 0;
    if (sevens < 0 || sevens > 1) return 2;
    if (height < 2 || height > 24) return 2;
    int d = std::stoi(argv[1]), target = std::stoi(argv[2]);
    int low = std::stoi(argv[3]), high = std::stoi(argv[4]);
    if (d < 1 || d > 17 || target < 1 || low < 0 || high < low || high >= 24-d) return 2;
    size_t tested = 0;
    std::string line;
    while (std::getline(std::cin,line)) {
        std::istringstream input(line);
        Lines blocks;
        for (Mask b; input >> b;) blocks.push_back(b);
        if (int(blocks.size()) != height-1) return 2;
        search_parents(blocks,d,target,low,high,height,row_deficit,sevens);
        ++tested;
    }
    std::cout << "tested " << tested << '\n';
}
