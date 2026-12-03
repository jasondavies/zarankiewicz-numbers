"""Exclude 232 on 23 x 24 when all row and column degrees are at least nine."""
from argparse import ArgumentParser
from itertools import combinations_with_replacement, product
from math import comb, prod
from pathlib import Path
import sys
from tempfile import TemporaryDirectory

from verify_231_incidence import ROOT, border_args, compile_cpp, projections, reject
from verify_242 import gen_profiles
from verify_240 import certify_one_six_block_bounds
sys.path.insert(0, str(ROOT / 'z23-k33'))
from verify_linear import try_certify_infeasible


def degree_list(profile):
    return [d for d, count in enumerate(profile, 9) for _ in range(count)]


def balanced(total, bins, k):
    q, r = divmod(total, bins)
    return (bins-r) * comb(q, k) + r * comb(q+1, k)


def capacity(excesses, degree, cap, high_limit):
    used = count = 0
    for e in excesses:
        if used + e > cap or count >= (high_limit if degree >= 11 else degree):
            break
        used += e
        count += 1
    return count


def possible(lines, opposite, caps, high_limit):
    nines = opposite.count(9)
    high = [c-9 for c in opposite if c > 9]
    local = [caps[min(d, 11)-9] for d in lines]
    if sum(c*(c-9) for c in opposite) > sum(local):
        return False
    needed = [max(0, d-capacity(high, d, cap, high_limit)) for d, cap in zip(lines, local)]
    if max(needed) > nines or sum(needed) > 9*nines:
        return False
    if nines:
        total = 0
        for n, v in enumerate(sorted(needed, reverse=True), 1):
            total += v
            if balanced(total, nines, 2) > 6*comb(n, 2) or balanced(total, nines, 3) > 2*comb(n, 3):
                return False
    for k in range(1, len(high)+1):
        group = high[-k:]
        if sum(e+9 for e in group) > sum(capacity(group, d, cap, high_limit)
                                       for d, cap in zip(lines, local)):
            return False
    return True


def ways(counts, indices):
    return prod(comb(counts[i], indices.count(i)) for i in set(indices))


def certify_pair(rp, cp):
    degrees = [[i for i, q in enumerate(prof, 9) if q] for prof in (rp, cp)]
    counts = [[q for q in prof if q] for prof in (rp, cp)]
    upper = []
    constraints = []
    edges = {}
    for side in (0, 1):
        ds, bs = degrees[1-side], counts[1-side]
        cap = ((9, 7, 5), (13, 11, 9))[side]
        tuples = {}
        for i, (d, q) in enumerate(zip(degrees[side], counts[side])):
            group = []
            for k in product(*(range(min(d, b)+1) for b in bs)):
                if sum(k) != d or sum(x*(c-9) for x, c in zip(k, ds)) > cap[min(d, 11)-9]:
                    continue
                if d >= 11 and sum(x for x, c in zip(k, ds) if c >= 10) > (5, 8)[side]:
                    continue
                idx = len(upper)
                upper.append(q)
                group.append((idx, 1))
                for j, x in enumerate(k):
                    if x:
                        key = (i, j) if side == 0 else (j, i)
                        edges.setdefault(key, []).append((idx, x if side == 0 else -x))
                for size in (2, 3):
                    for sel in combinations_with_replacement(range(len(ds)), size):
                        n = ways(k, sel)
                        if n:
                            tuples.setdefault(sel, []).append((idx, n, d))
            if not group:
                return
            constraints += [(group, q), ([(idx, -1) for idx, _ in group], -q)]
        for sel, terms in tuples.items():
            n = ways(bs, sel)
            constraints.append(([(i, v) for i, v, _ in terms], n*(6 if len(sel) == 2 else 2)))
            if len(sel) == 2:
                constraints.append(([(i, v*(d-2)) for i, v, d in terms], n*2*(sum(bs)-2)))
    for terms in edges.values():
        constraints += [(terms, 0), ([(i, -v) for i, v in terms], 0)]
    assert try_certify_infeasible(upper, constraints), (rp, cp)


def check_profiles():
    rows = [(p, degree_list(p)) for p in gen_profiles(23, 25, 7)]
    cols = [(p, degree_list(p)) for p in gen_profiles(24, 16, 8)]
    count = 0
    for (rp, r), (cp, c) in product(rows, cols):
        if possible(r, c, (9, 7, 5), 5) and possible(c, r, (13, 11, 9), 8):
            certify_pair(rp, cp)
            count += 1
    assert count == 18, count
    print('All 18 surviving pairs of degree profiles excluded in integer arithmetic.')


def main(jobs):
    # The six-block column bounds in Stage 3 depend only on the local
    # dimensions and minimum incident degrees. On the row side the six
    # points all have load eight; the local bounds are 78, 87, and 93.
    certify_one_six_block_bounds()
    with TemporaryDirectory() as folder:
        tmp = Path(folder)
        fives = compile_cpp(ROOT / 'z17x18-k33/fives.cpp', tmp, True)
        ten = compile_cpp(ROOT / 'z18-k33/ten_points.cpp', tmp, True)
        border = compile_cpp(ROOT / 'z16x18-k33/borders.cpp', tmp)
        for n, size, entries in [(22, 24, [(9, 82, 60469), (10, 88, 453448), (11, 94, 1696)]),
                                 (23, 23, [(9, 86, 1217), (10, 92, 26435), (11, 98, 1193)])]:
            for d, total, expected in entries:
                marks = projections(fives, ten, d, n, total, 8, n)
                args = (border_args(d, n, size-d, 9, 232) if d == 11 else
                        ('inside', d, n, size-d, 9, n, 232, '--gain'))
                reject(border, args, marks, expected, jobs)
    # A column of degree at least eleven has at most eight neighbors of
    # degree at least ten, by the separate verify_231_incidence.py replay.
    check_profiles()


if __name__ == '__main__':
    parser = ArgumentParser(description=__doc__)
    parser.add_argument('--jobs', type=int, default=4)
    args = parser.parse_args()
    if not __debug__ or args.jobs < 1:
        parser.error('enable assertions and use a positive job count')
    main(args.jobs)
