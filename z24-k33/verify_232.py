"""Verify z(23,24;3,3) <= 232 (given z(22,24;3,3) <= 224 and z(23,23;3,3) <= 225).

Proof outline at weight 233 on 23 rows x 24 columns:
1. By z(22,24;3,3) <= 224 (verified in verify_242.py) and z(23,23;3,3) <= 225 (from
   z(22,23;3,3) = 216 in z22x23-k33 by row deletion), every row has degree >= 233 - 224 = 9 and every column has
   degree >= 233 - 225 = 8.
2. Large shared blocks:
   - Column side (23 remaining cols, row deg >= 9): s shared rows satisfy 9s <= 2s + 44 => s <= 6.
     A 6-block B has total load <= 50, forcing k_9 >= 4 (also 2*k_9 + z_10 >= 10 and sum_{r>=12} z_r <= c - 6,
     which the linear program below does not use).
     Multi-six-block loads: d=10 <= 84 <= 91. At d=11, two six-blocks sharing one point give
     <= 92; two six-blocks sharing two points cover 10 points; with r0 the eleventh point, in a
     blocks, and t_b = |b n (B1 u B2)| <= 4 for the other blocks, sum t_b <= 72 and the blocks
     through r0 use distinct pairs of the 10, so sum_(b ni r0) t_b <= 15 + 2a (C(t,2) >= 3t - 6)
     and load <= 12 + min(72 + a, 99 - a) <= 97.
     1-six-block exact integer Farkas bounds: d=8 <= 75, d=9 <= 81, d=10 <= 91, d=11 <= 97.
   - Row side (22 remaining rows, col deg >= 8): s shared cols satisfy 8s <= 2s + 42 => s <= 7.
     A 6-block B has total load <= 48, forcing 2*k_8 + k_9 >= 6 (and 3*k_8 + 2*k_9 + z_10 >= 12, unused below).
     A 7-block B has total load = 49 (all 7 cols have deg 8, so k_8 >= 7, automatically satisfying
     the 6-block inequalities).
     Multi-large-block loads: d=10 <= 82 <= 88. At d=11, two six-blocks sharing one point give
     <= 89; two six-blocks sharing two points cover 10 points; with r0 the eleventh point, in a
     blocks, and t_b = |b n (B1 u B2)| <= 4 for the other blocks, sum t_b <= 70 and the blocks
     through r0 use distinct pairs of the 10, so sum_(b ni r0) t_b <= 15 + 2a (C(t,2) >= 3t - 6)
     and load <= 12 + min(70 + a, 95 - a) <= 94;
     a six-block and a seven-block give <= 48 + 49 - 14 = 83. So the load is <= 94, and <= 93
     if k_8 = 0 by the argument below, which holds for any six-block.
     1-six-block exact integer Farkas bounds: d=9 <= 78, d=10 <= 88, d=11 <= 94 (loads >= 7),
     and d=11 <= 93 when k_8 = 0 (loads >= 8: every remaining block hits 2 points of B, so each
     p in B has degree 7 and 2*sum_{b ni p} t_b <= 10 + 3*7 = 31 => sum t_b <= 15 => total <= 48 + 45 = 93).
     1-seven-block exact integer Farkas bounds (unrestricted other block sizes): d=9 <= 78,
     d=10 <= 88, d=11 <= 94.
3. No-6-block mark exclusions via small_points / ten_points + compatible_groups + borders:
   - Column side (inside p 23 (23-p) 9 23 233 --gain):
     * 8pt/23blk/loads 8..23/total>=79: 721 marks -> C_8 <= 78.
     * 9pt/23blk/loads 8..23/total>=86: 1,217 marks (0 eight-cliques) -> C_9 <= 85.
     * 10pt/23blk/loads 8..23/total>=92: 26,435 marks (0 eight-cliques) -> C_10 <= 91.
     * 11pt/23blk/loads 8..23/total>=98: 1,193 marks (0 eight-cliques) -> C_11 <= 97.
     * 11pt/23blk/loads 8..9/total>=97: 6,034 marks (0 eight-cliques) -> col_mk11 = 3.
     * 11pt/23blk/loads = 8^3 9^7 10^1: 68,645 marks (0 eight-cliques) -> C11_k3 <= 96.
   - Row side (inside p 22 (24-p) 8 22 233 --gain):
     * 9pt/22blk/loads 7..22/total>=83: 699 marks -> R_9 <= 82.
     * 10pt/22blk/loads 7..22/total>=89: 1,687 marks -> R_10 <= 88.
     * 10pt/22blk/loads in {7^1 9^9, 8^2 9^8} (including 0 five-blocks): 25,141 marks ->
       every deg-10 row has 2*k_8 + k_9 >= 3 (no 6-block possible since 2*k_8 + k_9 <= 2 < 6).
     * 10pt/22blk/loads = 8^3 9^6 10^1 (including 0 five-blocks): 129,226 marks ->
       every deg-10 row with k_8 = 0, k_9 = 3 has load <= 87 (no 6-block since 2*k_8 + k_9 = 3 < 6).
     * 11pt/22blk/loads 7..22/total>=94: 13,765 marks (0 seven-cliques) -> R_11 <= 93 (no 6-block),
       extending by averaging over 11-subsets to all rows of degree d >= 12.
4. For every arithmetically valid triple (m_9, n_8, n_9) (0 <= m_9 <= 23, 0 <= n_8 + n_9 <= 24,
   unrestricted row deg <= 24 and col deg <= 23), exact integer Farkas LP certification rules
   out the coupled two-sided incidence system at weight 233.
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
from verify import catalogue, compile_cpp, reject
sys.path.insert(0, str(ROOT / 'z20x21-k33'))
from verify_bounds import compatible_groups
sys.path.insert(0, str(ROOT / 'z21x23-k33'))
from verify_209 import projections
sys.path.insert(0, str(ROOT / 'z23-k33'))
from verify_linear import try_certify_infeasible
sys.path.insert(0, str(HERE))
from verify_240 import certify_one_six_block_bounds, parallel_eleven_marks
from verify_242 import check_positive_controls


def certify_large_block_bounds_23x24():
    """Certify all 1-six-block and 1-seven-block projection bounds for 23x24 @ 233 in exact arithmetic."""
    # Column side d = 9, 10, 11 (23 blocks, loads >= 8): <= 81, 91, 97.
    certify_one_six_block_bounds()

    def build_1six(d, n_other, min_load, forbidden_min):
        blocks = []
        for s in range(3):
            for bs in combinations(range(6), s):
                ms = sum(1 << i for i in bs)
                for t in range(min(d - 6, 5 - s) + 1):
                    for bt in combinations(range(6, d), t):
                        blocks.append((ms | sum(1 << i for i in bt), s + t))
        upper = [1 if sz >= 3 else n_other for _, sz in blocks]
        ineqs = [
            (tuple((i, 1) for i in range(len(blocks))), n_other),
            (tuple((i, -1) for i in range(len(blocks))), -n_other),
        ]
        for p in range(6):
            ineqs.append((tuple((i, -1) for i, (m, _) in enumerate(blocks) if (m >> p) & 1), -(min_load - 1)))
        for p in range(6, d):
            ineqs.append((tuple((i, -1) for i, (m, _) in enumerate(blocks) if (m >> p) & 1), -min_load))
        for tr in combinations(range(d), 3):
            if tr[2] < 6:
                continue
            tmask = (1 << tr[0]) | (1 << tr[1]) | (1 << tr[2])
            terms = tuple((i, 1) for i, (m, _) in enumerate(blocks) if (m & tmask) == tmask)
            if terms:
                ineqs.append((terms, 1))
        ineqs.append((tuple((i, -sz) for i, (_, sz) in enumerate(blocks) if sz > 0), 6 - forbidden_min))
        return blocks, upper, ineqs

    # Col d=8 <= 75; Row d=9 <= 78; Row d=10 <= 88 (all single root Farkas certificates).
    for d, n_other, min_load, forbidden in ((8, 22, 8, 76), (9, 21, 7, 79), (10, 21, 7, 89)):
        _, upper, ineqs = build_1six(d, n_other, min_load, forbidden)
        assert try_certify_infeasible(upper, ineqs), f'1-six-block ({d},{n_other}) Farkas failed'

    # Row d=11 (loads >= 7) <= 94: all 6 symmetry cases are root Farkas infeasible.
    blocks, upper, ineqs = build_1six(11, 21, 7, 95)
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
    for extra in (
        [(((s0_t5, -1),), -1)],
        [(((s0_t4, -1),), -1), (((b_a2_rep, -1),), -1)],
        [(((s0_t3, -1),), -1)],
        [(tuple((i, -1) for i in s0_le2), -1)],
        [(tuple((i, 1) for i in s0_idx), 0), (((b14_rep, -1),), -1)],
        [(tuple((i, 1) for i in s0_idx), 0), (tuple((i, 1) for i in b14_idx), 0), (((b23_rep, -1),), -1)],
    ):
        assert try_certify_infeasible(upper, ineqs + extra)

    # Row d=11 (loads >= 8, k_8 = 0) <= 93:
    # Since sum_{p in B} load(p) >= 6*8 = 48 = 6 + 21*2, every remaining block hits exactly 2
    # points of B = {0..5}, so every p in B appears in exactly 7 blocks whose C = {6..10} parts
    # cover disjoint pairs of C (at most C(5,2) = 10 pairs). Since 2*t - 3 <= C(t,2) for all
    # integers t >= 0, we have 2 * sum_{b ni p} t_b <= 10 + 3*7 = 31 => sum_{b ni p} t_b <= 15.
    # Summing over all 6 points p in B gives 2 * sum_b t_b <= 90 => sum_b t_b <= 45 => total <= 93.
    for t in range(6):
        assert 2 * t - 3 <= comb(t, 2)
    assert 48 + (6 * (31 // 2)) // 2 == 93

    # Row 1-seven-block bounds (unrestricted other block sizes, <= 2 in {0..6}, loads >= 7):
    # d=9 <= 78, d=10 <= 88, d=11 <= 94.
    for d, bound in ((9, 78), (10, 88), (11, 94)):
        sblocks = []
        for s in range(3):
            for bs in combinations(range(7), s):
                ms = sum(1 << i for i in bs)
                for t in range(d - 6):
                    for bt in combinations(range(7, d), t):
                        sblocks.append((ms | sum(1 << i for i in bt), s + t))
        supper = [1 if sz >= 3 else 21 for _, sz in sblocks]
        sineqs = [
            (tuple((i, 1) for i in range(len(sblocks))), 21),
            (tuple((i, -1) for i in range(len(sblocks))), -21),
        ]
        for p in range(7):
            sineqs.append((tuple((i, -1) for i, (m, _) in enumerate(sblocks) if (m >> p) & 1), -6))
        for p in range(7, d):
            sineqs.append((tuple((i, -1) for i, (m, _) in enumerate(sblocks) if (m >> p) & 1), -7))
        for tr in combinations(range(d), 3):
            if tr[2] < 7:
                continue
            tmask = (1 << tr[0]) | (1 << tr[1]) | (1 << tr[2])
            terms = tuple((i, 1) for i, (m, _) in enumerate(sblocks) if (m & tmask) == tmask)
            if terms:
                sineqs.append((terms, 1))
        sineqs.append((tuple((i, -sz) for i, (_, sz) in enumerate(sblocks) if sz > 0), 7 - (bound + 1)))
        assert try_certify_infeasible(supper, sineqs), f'Row 1-seven-block d={d} <= {bound} failed'

    print('All 23x24 large-block bounds certified (Col <= 75,81,91,97; Row 6-blk & 7-blk <= 78,88,93/94).', flush=True)


def parallel_row10_marks_88(fives, ten, max_load, min_load, target_loads_set, jobs):
    """Generate all 10pt/22blk/total=88 marks (including 0 five-blocks) matching exact sorted loads."""
    fams = [b''] + catalogue(fives, 10, 1)

    def worker(fam):
        res = run([ten, str(max_load), '22', '88', str(min_load), '10'],
                  input=fam + b'\n', capture_output=True, check=True)
        out = []
        for l in res.stdout.splitlines():
            blks = tuple(map(int, l.split()))
            ls = tuple(sorted(sum((b >> j) & 1 for b in blks) for j in range(10)))
            if ls in target_loads_set:
                out.append(l)
        return out

    with ThreadPoolExecutor(max_workers=jobs) as ex:
        batches = list(ex.map(worker, fams))
    return sorted({m for b in batches for m in b})


def check_local_exclusions_233(small, fives, ten, border, jobs):
    """Exclude all required column-side and row-side no-6-block marks on 23x24 at weight 233."""
    # Column side: marked col of deg p -> 23 remaining cols, (23 - p) extra rows of deg 9..23.
    col8 = catalogue(small, 8, 79, 23, 8)
    assert len(col8) == 721, len(col8)
    reject(border, ('inside', 8, 23, 15, 9, 23, 233, '--gain'), col8, 721, jobs)
    print('Excluded Col 8pt>=79 (721 marks) -> C_8 <= 78.', flush=True)

    for p, tot, expected in ((9, 86, 1217), (11, 98, 1193), (10, 92, 26435)):
        marks = projections(fives, ten, p, 23, tot, 8, 23)
        assert len(marks) == expected, f'Col {p}pt/23blk/total>={tot}: {len(marks)} != {expected}'
        for line in marks:
            assert next(compatible_groups(tuple(map(int, line.split())), 8), None) is None
        reject(border, ('inside', p, 23, 23 - p, 9, 23, 233, '--gain'), marks, expected, jobs)
    print('Excluded Col 9pt>=86 (1,217), 10pt>=92 (26,435), and 11pt>=98 (1,193) at weight 233.', flush=True)

    m_mk11 = parallel_eleven_marks(fives, ten, 9, 97, None, jobs)
    assert len(m_mk11) == 6034, len(m_mk11)
    for line in m_mk11:
        assert next(compatible_groups(tuple(map(int, line.split())), 8), None) is None
    reject(border, ('inside', 11, 23, 12, 9, 23, 233, '--gain'), m_mk11, 6034, jobs)
    print('Excluded Col 11pt/8..9/total>=97 (6,034 marks) -> col_mk11 = 3.', flush=True)

    m_k3 = parallel_eleven_marks(fives, ten, 10, 97, [8, 8, 8, 9, 9, 9, 9, 9, 9, 9, 10], jobs)
    assert len(m_k3) == 68645, len(m_k3)
    for line in m_k3:
        assert next(compatible_groups(tuple(map(int, line.split())), 8), None) is None
    reject(border, ('inside', 11, 23, 12, 9, 23, 233, '--gain'), m_k3, 68645, jobs)
    print('Excluded Col 11pt/8^3 9^7 10^1 (68,645 marks) -> C11_k3 <= 96.', flush=True)

    # Row side: marked row of deg p -> 22 remaining rows, (24 - p) extra cols of deg 8..22.
    for p, tot, expected in ((9, 83, 699), (10, 89, 1687), (11, 94, 13765)):
        marks = projections(fives, ten, p, 22, tot, 7, 22)
        assert len(marks) == expected, f'Row {p}pt/22blk/total>={tot}: {len(marks)} != {expected}'
        if p == 11:
            for line in marks:
                assert next(compatible_groups(tuple(map(int, line.split())), 7), None) is None
        reject(border, ('inside', p, 22, 24 - p, 8, 22, 233, '--gain'), marks, expected, jobs)
    print('Excluded Row 9pt>=83 (699), 10pt>=89 (1,687), and 11pt>=94 (13,765, 0 seven-cliques) at weight 233.', flush=True)

    m_le2 = parallel_row10_marks_88(
        fives, ten, 9, 7, {(7, 9, 9, 9, 9, 9, 9, 9, 9, 9), (8, 8, 9, 9, 9, 9, 9, 9, 9, 9)}, jobs
    )
    assert len(m_le2) == 25141, len(m_le2)
    reject(border, ('inside', 10, 22, 14, 8, 22, 233, '--gain'), m_le2, 25141, jobs)
    print('Excluded Row 10pt (7^1 9^9 + 8^2 9^8, 25,141 marks) -> deg-10 rows satisfy 2*k8 + k9 >= 3.', flush=True)

    m_r10_k3 = parallel_row10_marks_88(fives, ten, 10, 8, {(8, 8, 8, 9, 9, 9, 9, 9, 9, 10)}, jobs)
    assert len(m_r10_k3) == 129226, len(m_r10_k3)
    reject(border, ('inside', 10, 22, 14, 8, 22, 233, '--gain'), m_r10_k3, 129226, jobs)
    print('Excluded Row 10pt (8^3 9^6 10^1, 129,226 marks) -> deg-10 rows with (k8=0, k9=3) have load <= 87.', flush=True)


def certify_triple_233(m9, n8, n9):
    """Certify (m9, n8, n9) infeasible at weight 233 on 23x24 via exact integer Farkas LP."""
    rmax = min(24, 13 + m9)
    cmax = 10 if m9 <= 2 else min(23, 3 + 2 * n8 + n9, m9 + 8)
    r_degs = ([9] if m9 > 0 else []) + list(range(10, rmax + 1))
    c_degs = ([8] if n8 > 0 else []) + ([9] if n9 > 0 else []) + (list(range(10, cmax + 1)) if n8 + n9 < 24 else [])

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

    for dr in r_degs:
        var(('r', dr), 23)
    for dc in c_degs:
        var(('c', dc), 24)
    for dr in r_degs:
        for dc in c_degs:
            var(('x', dr, dc), 23 * 24)

    row_st = {}
    for dr in r_degs:
        sts = []
        for k8 in range(min(dr, n8) + 1):
            for k9 in range(min(dr - k8, n9) + 1):
                if dr - k8 - k9 > 24 - n8 - n9:
                    continue
                if dr == 10 and (2 * k8 + k9) <= 2:
                    continue
                sts.append((k8, k9))
        row_st[dr] = sts
        for st in sts:
            var(('yr', dr, st), 23)

    col_st = {}
    for dc in c_degs:
        kmin = max(0, dc - (23 - m9), (dc - 8) if dc >= 11 else 0)
        kmax = min(dc, m9)
        sts = list(range(kmin, kmax + 1))
        col_st[dc] = sts
        for st in sts:
            var(('yc', dc, st), 24)

    equal([(('r', d), 1) for d in r_degs], 23)
    equal([(('r', d), d) for d in r_degs], 233)
    if m9 > 0:
        equal([(('r', 9), 1)], m9)
    equal([(('c', d), 1) for d in c_degs], 24)
    equal([(('c', d), d) for d in c_degs], 233)
    if n8 > 0:
        equal([(('c', 8), 1)], n8)
    if n9 > 0:
        equal([(('c', 9), 1)], n9)

    for dr in r_degs:
        equal([(('r', dr), -dr)] + [(('x', dr, dc), 1) for dc in c_degs], 0)
        equal([(('r', dr), -1)] + [(('yr', dr, st), 1) for st in row_st[dr]], 0)
        if n8 > 0:
            equal([(('x', dr, 8), -1)] + [(('yr', dr, st), st[0]) for st in row_st[dr]], 0)
        if n9 > 0:
            equal([(('x', dr, 9), -1)] + [(('yr', dr, st), st[1]) for st in row_st[dr]], 0)
        terms = [(('x', dr, dc), dc - 1) for dc in c_degs]
        for k8, k9 in row_st[dr]:
            if dr == 9:
                ml = 82
            elif dr == 10:
                ml = 87 if (k8 == 0 and k9 == 3) else 88
            elif dr == 11:
                ml = 93 if k8 == 0 else 94
            else:
                ml = (dr * (93 if k8 == 0 else 94)) // 11
            terms.append((('yr', dr, (k8, k9)), -ml))
        bound(terms, 0)

    for dc in c_degs:
        equal([(('c', dc), -dc)] + [(('x', dr, dc), 1) for dr in r_degs], 0)
        equal([(('c', dc), -1)] + [(('yc', dc, st), 1) for st in col_st[dc]], 0)
        if m9 > 0:
            equal([(('x', 9, dc), -1)] + [(('yc', dc, st), st) for st in col_st[dc]], 0)
        terms = [(('x', dr, dc), dr - 1) for dr in r_degs]
        for k9 in col_st[dc]:
            if dc == 8:
                ml = 78
            elif dc == 9:
                ml = 85
            elif dc == 10:
                ml = 91
            else:
                k11 = k9 - (dc - 11)
                ml = (96 if k11 <= 3 else 97) + 8 * (dc - 11)
            terms.append((('yc', dc, k9), -ml))
        bound(terms, 0)

    if n8 > 0:
        bound([(('yr', dr, st), comb(st[0], 3)) for dr in r_degs for st in row_st[dr]], 2 * comb(n8, 3))
        bound([(('yr', dr, st), comb(st[0], 2)) for dr in r_degs for st in row_st[dr]], 6 * comb(n8, 2))
    if n9 > 0:
        bound([(('yr', dr, st), comb(st[1], 3)) for dr in r_degs for st in row_st[dr]], 2 * comb(n9, 3))
        bound([(('yr', dr, st), comb(st[1], 2)) for dr in r_degs for st in row_st[dr]], 6 * comb(n9, 2))
    if n8 > 0 and n9 > 0:
        bound([(('yr', dr, st), comb(st[0] + st[1], 3)) for dr in r_degs for st in row_st[dr]], 2 * comb(n8 + n9, 3))
        bound([(('yr', dr, st), comb(st[0] + st[1], 2)) for dr in r_degs for st in row_st[dr]], 6 * comb(n8 + n9, 2))
    if m9 > 0:
        bound([(('yc', dc, st), comb(st, 3)) for dc in c_degs for st in col_st[dc]], 2 * comb(m9, 3))
        bound([(('yc', dc, st), comb(st, 2)) for dc in c_degs for st in col_st[dc]], 7 * comb(m9, 2))

    return try_certify_infeasible(upper, ineqs)


def certify_all_233_triples():
    """Certify every arithmetically valid triple (m9, n8, n9) infeasible by exact integer Farkas LP."""
    certified = 0
    for m9 in range(24):
        for n8 in range(25):
            for n9 in range(25 - n8):
                # Arithmetic feasibility:
                # 8*n8 + 9*n9 + 10*(24 - n8 - n9) <= 233 => 2*n8 + n9 >= 7.
                if 2 * n8 + n9 < 7:
                    continue
                # col_mk11 = 3 => if m9 <= 2, no col has degree >= 11 => 2*n8 + n9 == 7.
                if m9 <= 2 and 2 * n8 + n9 != 7:
                    continue
                if n8 + n9 == 24 and 8 * n8 + 9 * n9 != 233:
                    continue
                if m9 == 23:
                    continue  # 23 * 9 = 207 < 233
                assert certify_triple_233(m9, n8, n9), f'Unexpected feasible triple {(m9, n8, n9)}'
                certified += 1
    print(f'All {certified} triples (m9, n8, n9) certified infeasible by exact Farkas LP.', flush=True)


def main():
    parser = ArgumentParser(description='Verify z(23,24;3,3) <= 232 (given z(22,24) <= 224 and z(23,23) <= 225).')
    parser.add_argument('--jobs', type=int, default=min(4, os.cpu_count() or 1))
    args = parser.parse_args()
    with TemporaryDirectory() as directory:
        tmp = Path(directory)
        small = compile_cpp(ROOT / 'z18x19-k33/small_points.cpp', tmp, True)
        fives = compile_cpp(ROOT / 'z17x18-k33/fives.cpp', tmp, True)
        ten = compile_cpp(ROOT / 'z18-k33/ten_points.cpp', tmp, True)
        border = compile_cpp(ROOT / 'z16x18-k33/borders.cpp', tmp)
        check_positive_controls(border)
        certify_large_block_bounds_23x24()
        check_local_exclusions_233(small, fives, ten, border, args.jobs)
        certify_all_233_triples()
    print('z(23,24;3,3) <= 232 verified.', flush=True)


if __name__ == '__main__':
    if not __debug__:
        sys.exit('Enable Python assertions to verify this bound.')
    main()
