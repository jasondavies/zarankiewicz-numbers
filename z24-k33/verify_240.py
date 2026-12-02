"""Verify z(24,24;3,3) = 240 (excluding weight 241 on 24x24, given z(23,24;3,3) <= 232).

Proof outline:
0. Lower bound: the circulant 24x24 matrix with seed (0,1,2,3,5,8,11,13,17,18) is
   10-regular, K_{3,3}-free, and has weight 240.
1. By z(23,24;3,3) <= 232 (verified in verify_232.py), every row and every column at
   weight 241 on 24x24 has degree >= 241 - 232 = 9.
2. Any s columns shared by two rows have degree sum <= 2s + 22*2 = 2s + 44, forcing s <= 6.
   For s = 6, sum_{c in B} d_c <= 56 (load <= 50), so B contains at least four 9-lines,
   2k + z_10 >= 10, and sum_{c>=12} z_c <= d - 6.
3. Multi-six-block lines: a 9-line has <= 1 six-block; a 10-line with >= 2 six-blocks has
   load <= 50 + 50 - 16 = 84 <= 91. On an 11-subset with >= 2 six-blocks, two sharing one point
   give load <= 50 + 50 - 8 = 92; two six-blocks sharing two points cover 10 points; with r0 the eleventh point, in a
   blocks, and t_b = |b n (B1 u B2)| <= 4 for the other blocks, sum t_b <= 72 and the blocks
   through r0 use distinct pairs of the 10, so sum_(b ni r0) t_b <= 15 + 2a (C(t,2) >= 3t - 6)
   and load <= 12 + min(72 + a, 99 - a) <= 97.
   Either way the load is <= 97, the bound used for 11-lines below.
4. Exact integer Farkas certification of 1-six-block projections (block 0 = {0..5}, 22 blocks
   of size <= 5 meeting {0..5} in <= 2 points, loads >= 8, every triple covered <= 1 time):
   - d = 9:  max load <= 81
   - d = 10: max load <= 91
   - d = 11: max load <= 97
5. No-6-block mark exclusions via ten_points + compatible_groups(8) + borders (high = 23):
   - 9pt/23blk/loads 8..23/total>=86: 1,217 marks, 0 eight-cliques -> all excluded (L_9 <= 85).
   - 10pt/23blk/loads 8..23/total>=92: 26,435 marks, 0 eight-cliques -> all excluded (L_10 <= 91).
   - 11pt/23blk/loads 8..23/total>=98: 1,193 marks, 0 eight-cliques -> all excluded (L_11 <= 97).
   - 11pt/23blk/loads 8..9/total>=97: 6,034 marks, 0 eight-cliques -> all excluded.
     Since any 11-subset with <= 2 nine-lines has no 6-block (4*10+2*9 = 58 > 56) and load >= 97,
     every line of degree d >= 11 meets at least d - 8 nine-lines. At weight 241 > 24*10, both
     sides have at least one line of degree >= 11, forcing 3 <= m_9, n_9 <= 23.
   - 11pt/23blk/loads = 8^3 9^7 10^1: 68,645 marks, 0 eight-cliques -> all excluded.
     Since any 11-subset with 3 nine-lines has no 6-block (3*10+3*9 = 57 > 56), every 11-subset
     with 3 nine-lines has load <= 96 (L11_k3 <= 96), and dropping d - 11 nine-lines from any
     d-line (d >= 11) with k = d - 8 nine-lines gives total load <= 96 + 8*(d - 11).
6. For every pair (m_9, n_9) with 3 <= m_9 <= n_9 <= 23 (231 pairs, unrestricted d_max = 24),
   exact integer Farkas LP certification rules out the coupled two-sided incidence system at
   weight 241.
"""
from argparse import ArgumentParser
from concurrent.futures import ThreadPoolExecutor
from itertools import combinations
from math import comb
import os
from pathlib import Path
from subprocess import run
import sys
from tempfile import TemporaryDirectory

HERE = Path(__file__).resolve().parent
ROOT = HERE.parent
sys.path.insert(0, str(ROOT / 'z17x18-k33'))
from verify import catalogue, compile_cpp, read_witness, reject
sys.path.insert(0, str(ROOT / 'z20x21-k33'))
from verify_bounds import compatible_groups
sys.path.insert(0, str(ROOT / 'z21x23-k33'))
from verify_209 import projections
sys.path.insert(0, str(ROOT / 'z23-k33'))
from verify_linear import reject_integer_system, try_certify_infeasible
sys.path.insert(0, str(HERE))
from verify_242 import check_positive_controls


def verify_witness_240():
    """Verify the stored 240-one 24x24 K_{3,3}-free circulant witness."""
    square = read_witness(HERE / 'witness-240.txt', 24, 24, 240)
    assert len(square) == 24 and all(r.bit_count() == 10 for r in square)
    print('240-one 24x24 circulant witness (witness-240.txt) verified (10-regular, K_{3,3}-free).', flush=True)


def certify_one_six_block_bounds():
    """Certify in exact integer arithmetic that any 1-six-block projection on 9, 10, 11 points
    with 22 other blocks of size <= 5 (<= 2 in {0..5}) and loads >= 8 has total load <= 81, 91, 97.
    """
    def build_system(d, forbidden_min):
        blocks = []
        for s in range(3):
            for bs in combinations(range(6), s):
                ms = sum(1 << i for i in bs)
                for t in range(min(d - 6, 5 - s) + 1):
                    for bt in combinations(range(6, d), t):
                        blocks.append((ms | sum(1 << i for i in bt), s + t))
        upper = [1 if sz >= 3 else 22 for _, sz in blocks]
        ineqs = [
            (tuple((i, 1) for i in range(len(blocks))), 22),
            (tuple((i, -1) for i in range(len(blocks))), -22),
        ]
        for p in range(6):
            ineqs.append((tuple((i, -1) for i, (m, _) in enumerate(blocks) if (m >> p) & 1), -7))
        for p in range(6, d):
            ineqs.append((tuple((i, -1) for i, (m, _) in enumerate(blocks) if (m >> p) & 1), -8))
        for tr in combinations(range(d), 3):
            if tr[2] < 6:
                continue
            tmask = (1 << tr[0]) | (1 << tr[1]) | (1 << tr[2])
            terms = tuple((i, 1) for i, (m, _) in enumerate(blocks) if (m & tmask) == tmask)
            if terms:
                ineqs.append((terms, 1))
        ineqs.append((tuple((i, -sz) for i, (_, sz) in enumerate(blocks) if sz > 0), 6 - forbidden_min))
        return blocks, upper, ineqs

    for d, forbidden in ((9, 82), (10, 92)):
        _, upper, ineqs = build_system(d, forbidden)
        assert try_certify_infeasible(upper, ineqs), f'1-six-block d={d} Farkas failed'

    blocks, upper, ineqs = build_system(11, 98)
    s0_idx = [i for i, (m, _) in enumerate(blocks) if (m & 63) == 0]
    s0_t5 = [i for i in s0_idx if blocks[i][1] == 5][0]
    s0_t4 = [i for i in s0_idx if blocks[i][1] == 4][0]
    s0_t3 = [i for i in s0_idx if blocks[i][1] == 3][0]
    s0_le2 = [i for i in s0_idx if blocks[i][1] <= 2]
    b_a2_rep = [i for i, (m, _) in enumerate(blocks)
                if m == ((1 << 0) | (1 << 1) | (1 << 6) | (1 << 7) | (1 << 10))][0]
    b14_idx = [i for i, (m, sz) in enumerate(blocks) if (m & 63).bit_count() == 1 and sz == 5]
    b14_rep = [i for i, (m, sz) in enumerate(blocks)
               if m == ((1 << 0) | (1 << 6) | (1 << 7) | (1 << 8) | (1 << 9))][0]
    b23_rep = [i for i, (m, sz) in enumerate(blocks)
               if m == ((1 << 0) | (1 << 1) | (1 << 6) | (1 << 7) | (1 << 8))][0]

    assert try_certify_infeasible(upper, ineqs + [(((s0_t5, -1),), -1)])
    reject_integer_system(upper, ineqs + [(((s0_t4, -1),), -1), (((b_a2_rep, -1),), -1)])
    assert try_certify_infeasible(upper, ineqs + [(((s0_t3, -1),), -1)])
    assert try_certify_infeasible(upper, ineqs + [(tuple((i, -1) for i in s0_le2), -1)])
    reject_integer_system(upper, ineqs + [(tuple((i, 1) for i in s0_idx), 0), (((b14_rep, -1),), -1)])
    reject_integer_system(upper, ineqs + [
        (tuple((i, 1) for i in s0_idx), 0),
        (tuple((i, 1) for i in b14_idx), 0),
        (((b23_rep, -1),), -1),
    ])
    print('1-six-block exact integer bounds certified: d=9 <= 81, d=10 <= 91, d=11 <= 97.', flush=True)


def parallel_eleven_marks(fives, ten, max_load, total, filter_loads, jobs):
    """Run ten_points across fives(11, 5) families in parallel, optionally filtering exact sorted loads."""
    families = [line.decode() for line in catalogue(fives, 11, 5)]

    def worker(fam_line):
        res = run([ten, str(max_load), '23', str(total), '8', '11'],
                  input=fam_line + '\n', text=True, capture_output=True, check=True)
        if filter_loads is None:
            return res.stdout.splitlines()
        kept = []
        for l in res.stdout.splitlines():
            blocks = tuple(map(int, l.split()))
            if sorted(sum((b >> j) & 1 for b in blocks) for j in range(11)) == filter_loads:
                kept.append(l)
        return kept

    with ThreadPoolExecutor(max_workers=jobs) as ex:
        results = list(ex.map(worker, families))
    return sorted({m.encode() for batch in results for m in batch})


def check_local_exclusions_241(fives, ten, border, jobs):
    """Exclude all required no-6-block mark classes at weight 241 on 24x24 (high = 23)."""
    for p, tot, expected in ((9, 86, 1217), (11, 98, 1193), (10, 92, 26435)):
        marks = projections(fives, ten, p, 23, tot, 8, 23)
        assert len(marks) == expected, f'{p}pt/23blk/total>={tot}: got {len(marks)} != {expected}'
        for line in marks:
            assert next(compatible_groups(tuple(map(int, line.split())), 8), None) is None
        reject(border, ('inside', p, 23, 24 - p, 9, 23, 241, '--gain'), marks, expected, jobs)
    print('Excluded 9pt>=86 (1,217), 10pt>=92 (26,435), and 11pt>=98 (1,193) at weight 241.', flush=True)

    m_mk11 = parallel_eleven_marks(fives, ten, 9, 97, None, jobs)
    assert len(m_mk11) == 6034, len(m_mk11)
    for line in m_mk11:
        assert next(compatible_groups(tuple(map(int, line.split())), 8), None) is None
    reject(border, ('inside', 11, 23, 13, 9, 23, 241, '--gain'), m_mk11, 6034, jobs)
    print('Excluded 11pt/23blk/loads 8..9/total>=97 (6,034 marks) -> mk11 = 3.', flush=True)

    target_loads = [8, 8, 8, 9, 9, 9, 9, 9, 9, 9, 10]
    m_k3 = parallel_eleven_marks(fives, ten, 10, 97, target_loads, jobs)
    assert len(m_k3) == 68645, len(m_k3)
    for line in m_k3:
        assert next(compatible_groups(tuple(map(int, line.split())), 8), None) is None
    reject(border, ('inside', 11, 23, 13, 9, 23, 241, '--gain'), m_k3, 68645, jobs)
    print('Excluded 11pt/23blk/loads=8^3 9^7 10^1 (68,645 marks) -> L11_k3 <= 96.', flush=True)


def certify_all_241_pairs():
    """Certify in exact integer arithmetic that every (m9, n9) with 3 <= m9 <= n9 <= 23 is infeasible at weight 241."""
    r_degs = list(range(9, 25))
    c_degs = list(range(9, 25))
    certified = 0

    for m9 in range(3, 24):
        for n9 in range(m9, 24):
            upper, ineqs, idx = [], [], {}

            def var(key, u):
                idx[key] = len(upper)
                upper.append(u)
                return idx[key]

            def bound(terms, rhs):
                ineqs.append((tuple((idx[k], c) for k, c in terms if c), rhs))

            def equal(terms, rhs):
                bound(terms, rhs)
                bound([(k, -c) for k, c in terms], -rhs)

            for r in r_degs:
                var(('mr', r), 24)
            for c in c_degs:
                var(('nc', c), 24)
            for r in r_degs:
                for c in c_degs:
                    var(('x', r, c), 24 * 24)

            def states_for(d, n_other9):
                kmin = (d - 8) if d >= 11 else 0
                kmax = min(d, n_other9)
                if kmin > kmax:
                    return []
                res = []
                for k in range(kmin, kmax + 1):
                    res.append((k, 0))
                    if k >= 4:
                        res.append((k, 1))
                return res

            row_st, col_st = {}, {}
            for r in r_degs:
                row_st[r] = states_for(r, n9)
                for st in row_st[r]:
                    var(('yr', r, st), 24)
                    for c in c_degs:
                        if c >= 10:
                            var(('zr', r, st, c), 24 * 24)
            for c in c_degs:
                col_st[c] = states_for(c, m9)
                for st in col_st[c]:
                    var(('yc', c, st), 24)
                    for r in r_degs:
                        if r >= 10:
                            var(('zc', c, st, r), 24 * 24)

            equal([(('mr', 9), 1)], m9)
            equal([(('nc', 9), 1)], n9)
            equal([(('mr', r), 1) for r in r_degs], 24)
            equal([(('nc', c), 1) for c in c_degs], 24)
            equal([(('mr', r), r) for r in r_degs], 241)
            equal([(('nc', c), c) for c in c_degs], 241)

            def add_side(is_row, degs, other_degs, st_map):
                ym, zm, mm = ('yr', 'zr', 'mr') if is_row else ('yc', 'zc', 'nc')
                for d in degs:
                    if not st_map[d]:
                        equal([((mm, d), 1)], 0)
                        for o in other_degs:
                            equal([(('x', d, o) if is_row else ('x', o, d), 1)], 0)
                        continue
                    equal([(('x', d, o) if is_row else ('x', o, d), 1) for o in other_degs] + [((mm, d), -d)], 0)
                    equal([((ym, d, st), 1) for st in st_map[d]] + [((mm, d), -1)], 0)
                    equal([(('x', d, 9) if is_row else ('x', 9, d), 1)] + [((ym, d, st), -st[0]) for st in st_map[d]], 0)
                    for o in other_degs:
                        if o >= 10:
                            equal([(('x', d, o) if is_row else ('x', o, d), 1)] + [((zm, d, st, o), -1) for st in st_map[d]], 0)
                    for st in st_map[d]:
                        k, has6 = st
                        equal([((zm, d, st, o), 1) for o in other_degs if o >= 10] + [((ym, d, st), -(d - k))], 0)
                        if has6 == 0:
                            if d == 9:
                                ml = 85
                            elif d == 10:
                                ml = 91
                            else:
                                k11 = k - (d - 11)
                                ml = (96 if k11 <= 3 else 97) + 8 * (d - 11)
                        else:
                            bound([((zm, d, st, 10), -1), ((ym, d, st), 10 - 2 * k)], 0)
                            bound([((zm, d, st, o), 1) for o in other_degs if o >= 12] + [((ym, d, st), -(d - 6))], 0)
                            if d == 9:
                                ml = 81
                            elif d == 10:
                                ml = 91
                            else:
                                k11 = k - (d - 11)
                                ml = (96 if k11 <= 3 else 97) + 8 * (d - 11)
                        bound([((zm, d, st, o), o - 1) for o in other_degs if o >= 10] + [((ym, d, st), 8 * k - ml)], 0)

            add_side(True, r_degs, c_degs, row_st)
            add_side(False, c_degs, r_degs, col_st)
            bound([(('yr', r, st), comb(st[0], 3)) for r in r_degs for st in row_st[r]], 2 * comb(n9, 3))
            bound([(('yr', r, st), comb(st[0], 2)) for r in r_degs for st in row_st[r]], 6 * comb(n9, 2))
            bound([(('yc', c, st), comb(st[0], 3)) for c in c_degs for st in col_st[c]], 2 * comb(m9, 3))
            bound([(('yc', c, st), comb(st[0], 2)) for c in c_degs for st in col_st[c]], 6 * comb(m9, 2))
            assert try_certify_infeasible(upper, ineqs), f'Unexpected feasible pair {(m9, n9)}'
            certified += 1

    print(f'All {certified} pairs (3 <= m9 <= n9 <= 23, dmax = 24) at weight 241 certified infeasible by exact Farkas LP.', flush=True)


def main():
    parser = ArgumentParser(description='Verify z(24,24;3,3) = 240 (given z(23,24;3,3) <= 232).')
    parser.add_argument('--jobs', type=int, default=min(4, os.cpu_count() or 1))
    args = parser.parse_args()
    verify_witness_240()
    with TemporaryDirectory() as directory:
        tmp = Path(directory)
        fives = compile_cpp(ROOT / 'z17x18-k33/fives.cpp', tmp, True)
        ten = compile_cpp(ROOT / 'z18-k33/ten_points.cpp', tmp, True)
        border = compile_cpp(ROOT / 'z16x18-k33/borders.cpp', tmp)
        check_positive_controls(border)
        certify_one_six_block_bounds()
        check_local_exclusions_241(fives, ten, border, args.jobs)
        certify_all_241_pairs()
    print('z(24,24;3,3) = 240 verified (given z(23,24;3,3) <= 232).', flush=True)


if __name__ == '__main__':
    if not __debug__:
        sys.exit('Enable Python assertions to verify this bound.')
    main()
