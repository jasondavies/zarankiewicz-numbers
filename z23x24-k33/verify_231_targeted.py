"""Replay the 5 targeted peak-27 profile closures at weight 231 (P1, P2, P7, 8^2 9^5 10^17, 8^1 9^7 10^16)."""
from argparse import ArgumentParser
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
from subprocess import run
from tempfile import TemporaryDirectory

from verify_231_incidence import ROOT, compile_cpp, projections, reject
from verify_twelve_high import catalogue


def gen_exact(te_bin, args, seeds, allowed_lines, tmp, jobs, chunk_size=6):
    af = tmp / f'allow_{abs(hash((tuple(args), tuple(allowed_lines)))) & 0xffffffff}.txt'
    af.write_text('\n'.join(allowed_lines) + '\n')
    chunks = [seeds[i:i + chunk_size] for i in range(0, len(seeds), chunk_size)]
    def work(ch):
        return run([te_bin, *map(str, args), str(af)], input=b'\n'.join(ch) + b'\n',
                   capture_output=True, check=True).stdout.splitlines()
    with ThreadPoolExecutor(max_workers=jobs) as pool:
        parts = list(pool.map(work, chunks))
    return sorted({m for p in parts for m in p})


def controls(tmp):
    """Verify ExactColChoose::set_spares on all 24 columns of witness-230 (positive & negative)."""
    ctrl_cpp = tmp / 'ctrl_ecc.cpp'
    ctrl_cpp.write_text(r'''
#define MARKED_BORDER_LIBRARY
#include "''' + str(ROOT / 'z16x18-k33/borders.cpp') + r'''"
#include "''' + str(ROOT / 'z23x24-k33/exact_col_choose.hpp') + r'''"
#include <iostream>
#include <sstream>
int main() {
    std::vector<Mask> rows;
    std::string s;
    while (std::getline(std::cin, s)) {
        if (s.size() != 24) continue;
        Mask m = 0;
        for (int c = 0; c < 24; ++c) if (s[c] == '1') m |= 1u << c;
        rows.push_back(m);
    }
    if (rows.size() != 23) return 2;
    int pass_pos = 0, pass_neg = 0;
    for (int mc = 0; mc < 24; ++mc) {
        Lines fixed, outside_true;
        for (Mask r : rows) {
            Mask sub = 0; int bit = 0;
            for (int c = 0; c < 24; ++c) if (c != mc) { if ((r >> c) & 1u) sub |= 1u << bit; ++bit; }
            if ((r >> mc) & 1u) fixed.push_back(sub | (1u << 23));
            else outside_true.push_back(sub);
        }
        if (fixed.size() != 10) continue;
        std::array<int, 23> rem{};
        for (Mask r : outside_true) for (int j = 0; j < 23; ++j) if ((r >> j) & 1u) ++rem[j];
        Lines pairs;
        for (size_t i = 0; i < fixed.size(); ++i)
            for (size_t j = 0; j < i; ++j)
                pairs.push_back(fixed[i] & fixed[j] & ((1u << 23) - 1));
        SupportGenerator gen(23, pairs);
        Lines pool = gen.layer(10, 0);
        // Positive test: assign spare=1 to first 2 true outside rows, max_sp=2 -> MUST succeed!
        std::vector<uint8_t> sp_pos(pool.size(), 0);
        for (size_t i = 0; i < pool.size(); ++i)
            if (pool[i] == outside_true[0] || pool[i] == outside_true[1]) sp_pos[i] = 1;
        ExactColChoose ecc1(fixed, pool);
        ecc1.set_spares(sp_pos);
        if (ecc1.solve(int(outside_true.size()), rem, 2)) ++pass_pos;
        // Negative test: assign spare=1 to EVERY pool row, max_sp=2 (need >= 13 rows) -> MUST fail!
        std::vector<uint8_t> sp_neg(pool.size(), 1);
        ExactColChoose ecc2(fixed, pool);
        ecc2.set_spares(sp_neg);
        if (!ecc2.solve(int(outside_true.size()), rem, 2)) ++pass_neg;
    }
    std::cout << pass_pos << ' ' << pass_neg << '\n';
}
''')
    ctrl_bin = compile_cpp(ctrl_cpp, tmp)
    out = run([ctrl_bin], input=(ROOT / 'z23x24-k33/witness-230.txt').read_bytes(),
              capture_output=True, check=True).stdout.decode().split()
    assert out == ['14', '14'], out
    print('Positive & negative controls PASSED (ExactColChoose::set_spares: 14/14 pos, 14/14 neg).', flush=True)


def main(jobs, part):
    with TemporaryDirectory() as folder:
        tmp = Path(folder)
        controls(tmp)
        if part == 'controls':
            return

        fives = compile_cpp(ROOT / 'z17x18-k33/fives.cpp', tmp, True)
        ten = compile_cpp(ROOT / 'z18-k33/ten_points.cpp', tmp, True)
        te = compile_cpp(ROOT / 'z23x24-k33/ten_points_exact.cpp', tmp, True)

        if part in ('all', 'p1', 'p2', 'p7', 'p8197_cols'):
            f9 = [b''] + catalogue(fives, 9, 1)

        if part in ('all', 'p1'):
            c9_p1 = compile_cpp(ROOT / 'z23x24-k33/c9_q0_p1.cpp', tmp)
            m96103 = gen_exact(te, (10, 23, 84, 84, 9, 9), f9, ['9 9 9 9 9 9 10 10 10'], tmp, jobs)
            reject(c9_p1, ('231',), m96103, 844684, jobs)

        if part in ('all', 'p2'):
            c9_p2 = compile_cpp(ROOT / 'z23x24-k33/c9_p2.cpp', tmp)
            m96103 = gen_exact(te, (10, 23, 84, 84, 9, 9), f9, ['9 9 9 9 9 9 10 10 10'], tmp, jobs)
            for mode in ('A', 'B', 'B2'):
                reject(c9_p2, (mode, '231'), m96103, 844684, jobs)
            m971011 = gen_exact(te, (11, 23, 84, 84, 9, 9), f9, ['9 9 9 9 9 9 9 10 11'], tmp, jobs)
            reject(c9_p2, ('C', '231'), m971011, 419666, jobs)
            # Mode D: all 7 c=10 D >= 1 multisets for m=(0,0,3,16,4,0)
            f10 = [b''] + catalogue(fives, 10, 1)
            for mult, exp in [
                ('9 9 9 9 9 9 9 9 9 10', 58478),
                ('8 9 9 9 9 9 9 9 10 10', 725267),
                ('8 9 9 9 9 9 9 10 10 10', 5331),
                ('8 9 9 9 9 9 10 10 10 10', 6),
                ('8 8 9 9 9 9 9 10 10 10', 1835986),
                ('8 8 9 9 9 9 10 10 10 10', 5275),
                ('8 8 8 9 9 9 10 10 10 10', 1162599),
            ]:
                tot = sum(map(int, mult.split()))
                marks = gen_exact(te, (10, 23, tot, tot, 8, 10), f10, [mult], tmp, jobs)
                reject(c9_p2, ('D', '231'), marks, exp, jobs)

        if part in ('all', 'p7'):
            c9_p7 = compile_cpp(ROOT / 'z23x24-k33/c9_p7.cpp', tmp)
            m971011 = gen_exact(te, (11, 23, 84, 84, 9, 9), f9, ['9 9 9 9 9 9 9 10 11'], tmp, jobs)
            reject(c9_p7, ('231',), m971011, 419666, jobs)

        if part in ('all', 'p8295'):
            c10_bin = compile_cpp(ROOT / 'z23x24-k33/c10_cmax10.cpp', tmp)
            f10 = [b''] + catalogue(fives, 10, 1)
            m9910 = gen_exact(te, (10, 23, 91, 91, 9, 10), f10, ['9 9 9 9 9 9 9 9 9 10'], tmp, jobs)
            reject(c10_bin, ('1', '231'), m9910, 58478, jobs)
            m897102 = gen_exact(te, (10, 23, 91, 91, 8, 10), f10, ['8 9 9 9 9 9 9 9 10 10'], tmp, jobs)
            reject(c10_bin, ('1', '231'), m897102, 725267, jobs)

        if part in ('all', 'p8197_cols'):
            c10_bin = compile_cpp(ROOT / 'z23x24-k33/c10_cmax10.cpp', tmp)
            c10_897 = compile_cpp(ROOT / 'z23x24-k33/c10_81_97_897102.cpp', tmp)
            c9_8197 = compile_cpp(ROOT / 'z23x24-k33/c9_81_97.cpp', tmp)
            f10 = [b''] + catalogue(fives, 10, 1)
            m9910 = gen_exact(te, (10, 23, 91, 91, 9, 10), f10, ['9 9 9 9 9 9 9 9 9 10'], tmp, jobs)
            reject(c10_bin, ('2b', '231'), m9910, 58478, jobs)
            reject(c10_bin, ('2c', '231'), m9910, 58478, jobs)
            m897102 = gen_exact(te, (10, 23, 91, 91, 8, 10), f10, ['8 9 9 9 9 9 9 9 10 10'], tmp, jobs)
            reject(c10_897, (), m897102, 725267, jobs)
            m96103 = gen_exact(te, (10, 23, 84, 84, 9, 9), f9, ['9 9 9 9 9 9 10 10 10'], tmp, jobs)
            reject(c9_8197, (), m96103, 844684, jobs)

        if part in ('all', 'p8197_h1'):
            gen_h1 = compile_cpp(ROOT / 'z23x24-k33/gen_h1_81_97.cpp', tmp, True)
            h1_bin = compile_cpp(ROOT / 'z23x24-k33/h1_81_97.cpp', tmp)
            f11_4 = catalogue(fives, 11, 4)
            assert len(f11_4) == 97
            marks_h1 = gen_exact(gen_h1, (9, 22, 92, 92, 7, 11), f11_4,
                                 ['7 8 8 8 8 8 9 9 9 9 9'], tmp, jobs, chunk_size=1)
            reject(h1_bin, (), marks_h1, 8405361, jobs)


if __name__ == '__main__':
    parser = ArgumentParser(description=__doc__)
    parser.add_argument('--jobs', type=int, default=4)
    parser.add_argument('--part', choices=('all', 'p1', 'p2', 'p7', 'p8295',
                                           'p8197_cols', 'p8197_h1', 'controls'), default='all')
    args = parser.parse_args()
    if not __debug__ or args.jobs < 1:
        parser.error('enable assertions and use a positive job count')
    main(args.jobs, args.part)
