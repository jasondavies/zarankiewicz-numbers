"""Verify the sharper K3,3 upper bounds at order 24:
  z(21,24;3,3) <= 216
  z(22,24;3,3) <= 224
  z(23,24;3,3) <= 233
  z(24,24;3,3) <= 242
"""
from argparse import ArgumentParser
from math import comb
import os
from pathlib import Path
from subprocess import run
import sys
from tempfile import TemporaryDirectory

HERE = Path(__file__).resolve().parent
ROOT = HERE.parent
sys.path.insert(0, str(ROOT / 'z17x18-k33'))
from verify import compile_cpp, reject
sys.path.insert(0, str(ROOT / 'z20x21-k33'))
from extend_eights import admissible
from verify_bounds import compatible_groups
sys.path.insert(0, str(ROOT / 'z21x23-k33'))
from verify_209 import projections
sys.path.insert(0, str(ROOT / 'z23-k33'))
from verify_linear import try_certify_infeasible


def check_positive_controls(border):
    """Check the 240-one cyclic 24x24 square and confirm borders recovers completions at n=23."""
    seed = (0, 1, 2, 3, 5, 8, 11, 13, 17, 18)
    square = tuple(sum(1 << ((j + i) % 24) for j in seed) for i in range(24))
    assert admissible(square) and sum(r.bit_count() for r in square) == 240
    # Mark row 0 (10 ones at seed) and project the remaining 23 rows onto those 10 columns.
    mark = [sum(((r >> col) & 1) << idx for idx, col in enumerate(seed)) for r in square[1:]]
    text = (' '.join(map(str, mark)) + '\n').encode()
    res = run([border, 'inside', '10', '23', '2', '10', '10', '120', '--gain'],
              input=text, capture_output=True, check=True)
    lines = res.stdout.splitlines()
    assert lines and lines[0].startswith(b'completion ')
    recovered = tuple(int(x) for x in lines[0].split()[1:])
    assert len(recovered) == 12 and sum(r.bit_count() for r in recovered) == 120
    assert admissible(recovered)
    print('Positive control OK: borders recovers a 12-column completion at n=23 from the 240-one square.', flush=True)


def check_21x24(fives, ten):
    """Prove z(21,24;3,3) <= 216 from z(21,23;3,3) <= 208.

    At weight 217 on 21x24 every column has degree >= 217 - 208 = 9 (exact column profile 9^23 10^1).
    No two rows share 6 columns since 6*9 = 54 > 12 + 19*2 = 50. Since 21*10 = 210 < 217, some row
    has degree >= 11; marking 11 of its columns gives 20 blocks of size <= 5 with loads in {8,9} and
    total load >= 88. No such projection exists.
    """
    marks = projections(fives, ten, 11, 20, 88, 8, 9)
    assert len(marks) == 0
    print('z(21,24;3,3) <= 216 verified (0 projections for 11pt/20blk/loads 8..9/total>=88).')


def gen_profiles(n, excess, max_step):
    out = []

    def rec(rem_n, rem_e, cur_e, counts):
        if rem_e == 0:
            out.append(tuple([rem_n] + counts + [0] * (max_step - len(counts))))
            return
        if cur_e > max_step or rem_n == 0:
            return
        for c in range(min(rem_n, rem_e // cur_e) + 1):
            rec(rem_n - c, rem_e - c * cur_e, cur_e + 1, counts + [c])

    rec(n, excess, 1, [])
    return out


def min_comb_sum(total, bins, k):
    if bins <= 0 or total <= 0:
        return 0
    q, r = divmod(total, bins)
    return (bins - r) * comb(q, k) + r * comb(q + 1, k)


def certify_22x24_profiles(W9, W10, W11):
    """Exhaust all (row profile, col profile) pairs at weight 225 on 22x24."""
    rprofs = gen_profiles(22, 27, 4)  # row degrees in [9, 13]
    cprofs = gen_profiles(24, 9, 9)   # col degrees in [9, 18]
    assert len(rprofs) == 214 and len(cprofs) == 30

    def valid_rprof(rp):
        degs = []
        for i in range(len(rp) - 1, -1, -1):
            degs.extend([9 + i] * rp[i])
        s = 0
        for t, d in enumerate(degs, 1):
            s += d
            if t >= 2 and min_comb_sum(s, 24, 2) > 5 * comb(t, 2):
                return False
            if t >= 3 and min_comb_sum(s, 24, 3) > 2 * comb(t, 3):
                return False
        return True

    def valid_cprof(cp):
        if sum(cp[i] * comb(9 + i, 2) for i in range(len(cp))) > 5 * comb(22, 2):
            return False
        if sum(cp[i] * comb(9 + i, 3) for i in range(len(cp))) > 2 * comb(22, 3):
            return False
        return True

    rprofs_ok = [rp for rp in rprofs if valid_rprof(rp)]
    cprofs_ok = [cp for cp in cprofs if valid_cprof(cp)]
    lp_certified = 0

    for rp in rprofs_ok:
        m9 = rp[0]
        for cp in cprofs_ok:
            n9 = cp[0]
            # Every column of degree c >= 11 meets at least c - 9 nine-rows.
            if any(cp[i] and (9 + i) > m9 + 9 for i in range(2, len(cp))):
                continue
            if sum(cp[i] * i for i in range(2, len(cp))) > 9 * m9:
                continue
            # Double count sum_r W_r = sum_c c_j * (c_j - 9).
            lhs = sum(cp[e] * (9 + e) * e for e in range(1, len(cp)))
            max_rhs = rp[0] * W9 + rp[1] * W10 + sum(rp[i] * W11 for i in range(2, len(rp)))
            if lhs > max_rhs:
                continue
            heavy_cols = 24 - n9
            min_k = {}
            for i, cnt in enumerate(rp):
                if cnt:
                    d = 9 + i
                    wd = W9 if d == 9 else (W10 if d == 10 else W11)
                    min_k[d] = max(0, d - wd, d - heavy_cols)
            # Prefix packing of minimum nine-column hits across the n9 nine-columns.
            ks_desc = []
            for i in range(len(rp) - 1, -1, -1):
                if rp[i]:
                    ks_desc.extend([min_k[9 + i]] * rp[i])
            ks_desc.sort(reverse=True)
            s = 0
            bad = False
            for t, k in enumerate(ks_desc, 1):
                s += k
                if t >= 2 and min_comb_sum(s, n9, 2) > 5 * comb(t, 2):
                    bad = True
                    break
                if t >= 3 and min_comb_sum(s, n9, 3) > 2 * comb(t, 3):
                    bad = True
                    break
            if bad or s > 9 * n9:
                continue

            # Exact Farkas LP certificate on (y_{d,k}, z_{d,k,c}).
            upper, ineqs = [], []

            def var(u):
                upper.append(u)
                return len(upper) - 1

            def bound(terms, rhs):
                ineqs.append((tuple((i, c) for i, c in terms if c), rhs))

            def equal(terms, rhs):
                bound(terms, rhs)
                bound([(i, -c) for i, c in terms], -rhs)

            r_degs = [9 + i for i, v in enumerate(rp) if v]
            c_heavy = [9 + i for i, v in enumerate(cp) if v and i >= 1]
            y, z = {}, {}
            for d in r_degs:
                for k in range(min_k[d], min(d, n9) + 1):
                    y[(d, k)] = var(rp[d - 9])
                    for c in c_heavy:
                        z[(d, k, c)] = var(rp[d - 9] * cp[c - 9])
            for d in r_degs:
                ks = [k for k in range(min_k[d], min(d, n9) + 1)]
                equal([(y[(d, k)], 1) for k in ks], rp[d - 9])
                wd = W9 if d == 9 else (W10 if d == 10 else W11)
                for k in ks:
                    equal([(z[(d, k, c)], 1) for c in c_heavy] + [(y[(d, k)], -(d - k))], 0)
                    bound([(z[(d, k, c)], c - 9) for c in c_heavy] + [(y[(d, k)], -wd)], 0)
                    for c in c_heavy:
                        bound([(z[(d, k, c)], 1), (y[(d, k)], -cp[c - 9])], 0)
            equal([(y[dk], dk[1]) for dk in y], 9 * n9)
            for c in c_heavy:
                equal([(z[(d, k, c)], 1) for (d, k) in y], c * cp[c - 9])
                if c >= 11 and 9 in r_degs:
                    ks9 = [k for k in range(min_k[9], min(9, n9) + 1)]
                    bound([(z[(9, k, c)], -1) for k in ks9], -(c - 9) * cp[c - 9])
            bound([(y[dk], comb(dk[1], 3)) for dk in y], 2 * comb(n9, 3))
            # Two 9-columns sharing 6 rows require sum d_r <= 12 + 22*2 = 56, hence >= 4 nine-rows;
            # sharing 7 rows is impossible since 7*9 = 63 > 14 + 22*2 = 58.
            pair_cap = 5 if m9 <= 3 else 6
            bound([(y[dk], comb(dk[1], 2)) for dk in y], pair_cap * comb(n9, 2))
            assert try_certify_infeasible(upper, ineqs), f'Unexpected feasible profile {(rp, cp)}'
            lp_certified += 1

    print(f'z(22,24;3,3) <= 224 profile exhaustion OK (0 survivors; {lp_certified} exact Farkas LP certs).')


def check_22x24(fives, ten, border, jobs):
    """Prove z(22,24;3,3) <= 224 from z(21,24;3,3) <= 216 and z(22,23;3,3) = 216."""
    # Row marks (no 6-blocks since 6*9 = 54 > 12 + 20*2 = 52; row deg in [9,13], col deg in [9,18]):
    for p, tot, expected in ((9, 80, 234), (10, 86, 81), (11, 90, 338)):
        marks = projections(fives, ten, p, 21, tot, 8, 17)
        assert len(marks) == expected, f'{p}pt/21blk/total>={tot}: got {len(marks)} != {expected}'
        for line in marks:
            blocks = tuple(map(int, line.split()))
            assert next(compatible_groups(blocks, 8), None) is None
        reject(border, ('inside', p, 21, 24 - p, 9, 18, 225, '--gain'), marks, expected, jobs)
    # 11-column mark with <= 1 nine-row (no 6-block since 5*10 + 9 = 59 > 12 + 22*2 = 56):
    m11c = projections(fives, ten, 11, 23, 98, 8, 12)
    m11c_le1 = [
        line for line in m11c
        if [sum((b >> j) & 1 for b in map(int, line.split())) for j in range(11)].count(8) <= 1
    ]
    assert len(m11c_le1) == 9
    for line in m11c_le1:
        blocks = tuple(map(int, line.split()))
        assert next(compatible_groups(blocks, 8), None) is None
    reject(border, ('inside', 11, 23, 11, 9, 13, 225, '--gain'), m11c_le1, 9, jobs)
    # Exhaust all 214 x 30 degree profile pairs under W9 <= 7, W10 <= 5, W11 <= 1 and col11 rule.
    certify_22x24_profiles(7, 5, 1)


def check_23x24_and_24x24(fives, ten, border, jobs):
    """Prove z(23,24;3,3) <= 233 and z(24,24;3,3) <= 242."""
    # Proposition 6 obstruction (unrestricted max_load = 23):
    # No 11-point, 23-block K3,3-free projection with block sizes <= 5, loads >= 9, total >= 99 exists.
    assert len(projections(fives, ten, 11, 23, 99, 9, 23)) == 0
    # At weight 234 on 23x24: row deg >= 234 - 224 = 10, col deg >= 234 - 225 = 9.
    # No column has degree >= 11 (since 6*10 = 60 > 56 => block sizes <= 5, loads >= 9, total >= 99).
    # Hence exact column profile is 9^6 10^18.
    # Any row of degree >= 11 meeting >= 6 ten-columns gives an 11-subset with <= 5 nine-columns
    # (no 6-block since 5*9 + 10 = 55 > 12 + 21*2 = 54), loads in {8,9}, total >= 94.
    marks = projections(fives, ten, 11, 22, 94, 8, 9)
    assert len(marks) == 388
    for line in marks:
        blocks = tuple(map(int, line.split()))
        assert next(compatible_groups(blocks, 8), None) is None
    reject(border, ('inside', 11, 22, 13, 9, 10, 234, '--gain'), marks, 388, jobs)
    # Thus every row of degree >= 11 meets <= 5 ten-columns and <= 6 nine-columns, forcing degree 11
    # hitting all 6 nine-columns. Since 23*10 = 230 < 234, there are at least 4 eleven-rows, giving
    # K_{4,6} containing K_{3,3}. Contradiction!
    assert 23 * 10 + 4 == 234
    print('z(23,24;3,3) <= 233 verified (0 Prop-6 marks + 388 row marks excluded).')
    # By the same 11-point obstruction, any 24x24 matrix above weight 240 has a column of degree <= 9.
    assert max(240, 233 + 9) == 242
    print('z(24,24;3,3) <= 242 verified (max(240, 233 + 9) = 242).')


def main():
    parser = ArgumentParser(description='Verify z(21,24)<=216, z(22,24)<=224, z(23,24)<=233, z(24,24)<=242.')
    parser.add_argument('--jobs', type=int, default=min(4, os.cpu_count() or 1))
    args = parser.parse_args()
    with TemporaryDirectory() as directory:
        tmp = Path(directory)
        fives = compile_cpp(ROOT / 'z17x18-k33/fives.cpp', tmp, True)
        ten = compile_cpp(ROOT / 'z18-k33/ten_points.cpp', tmp, True)
        border = compile_cpp(ROOT / 'z16x18-k33/borders.cpp', tmp)
        check_positive_controls(border)
        check_21x24(fives, ten)
        check_22x24(fives, ten, border, args.jobs)
        check_23x24_and_24x24(fives, ten, border, args.jobs)
    print('All sharper order-24 bounds verified: z(21,24)<=216, z(22,24)<=224, z(23,24)<=233, z(24,24)<=242.')


if __name__ == '__main__':
    if not __debug__:
        sys.exit('Enable Python assertions to verify these bounds.')
    main()
