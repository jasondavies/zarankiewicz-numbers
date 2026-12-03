"""Exclude 232 on 23 x 24 when every column has degree at least nine."""
from argparse import ArgumentParser
from collections import Counter
from itertools import combinations_with_replacement, product
from math import comb, prod
from pathlib import Path
from tempfile import TemporaryDirectory

import numpy as np
from scipy.optimize import linprog
from scipy.sparse import csr_matrix, hstack

from verify_231_incidence import ROOT, compile_cpp, projections, reject
from verify_242 import gen_profiles
from verify_twelve_high import canonical, extensions, maximal_five_families, supports


def fill_fours(pool, needed, loads):
    if not needed:
        if min(loads) >= 8:
            yield ()
        return
    if min(loads) + needed < 8:
        return
    required = sum(1 << i for i, degree in enumerate(loads) if degree + needed == 8)
    for pos in range(len(pool) - needed + 1):
        block = pool[pos]
        if block & required != required:
            continue
        next_pool = [b for b in pool[pos+1:] if (b & block).bit_count() <= 2]
        next_loads = [x + ((block >> i) & 1) for i, x in enumerate(loads)]
        for tail in fill_fours(next_pool, needed-1, next_loads):
            yield (block,) + tail


def large_marks(fives, canon, border, jobs):
    twelve = [tuple(map(int, line.split())) for line in maximal_five_families(fives, canon)]
    thirteen = []
    for family in twelve:
        pool = [b for b in supports(12, 4) if all((b & a).bit_count() <= 2 for a in family)]
        assert next(extensions(pool, 7, 1), None) is None
        for extra in extensions(pool, 6, 1):
            thirteen.append(family + tuple(b | (1 << 12) for b in extra))
    thirteen = [tuple(map(int, line.split())) for line in canonical(canon, thirteen, 13)]
    assert len(thirteen) == 1
    for d, families, expected in [(12, twelve, 19), (13, thirteen, 2)]:
        complete = []
        for family in families:
            pool = [b for b in supports(d, 4) if all((b & a).bit_count() <= 2 for a in family)]
            loads = [sum((b >> j) & 1 for b in family) for j in range(d)]
            for tail in fill_fours(pool, 22-len(family), loads):
                complete.append(family + tail)
        marks = canonical(canon, complete, d)
        reject(border, ('inside', d, 22, 24-d, 9, 22, 232, '--gain'), marks, expected, jobs)


def certify(equal, totals, at_most, bounds, count):
    # Solve with a common nonnegative slack. Only a recomputed integer
    # contradiction is accepted. Every variable counts at most 22 rows.
    matrix = csr_matrix(np.vstack([*at_most, *equal, *[-v for v in equal]]), dtype=np.int64)
    rhs = np.array([*bounds, *totals, *[-v for v in totals]], dtype=np.int64)
    relaxed = hstack([matrix, -np.ones((len(rhs), 1))], format='csr')
    solution = linprog([0]*count + [1], A_ub=relaxed, b_ub=rhs,
                       bounds=[(0, 22)]*count + [(0, None)], method='highs')
    assert solution.success
    for scale in (10**6, 10**8, 10**10, 10**12):
        weights = np.rint(scale*np.maximum(0, -solution.ineqlin.marginals)).astype(np.int64)
        assert np.all(weights >= 0)
        limit = max(abs(int(matrix.min())), abs(int(matrix.max())), max(abs(int(b)) for b in rhs))
        assert sum(map(int, weights))*limit < 2**63
        lower = 22*sum(min(0, int(value)) for value in matrix.T @ weights)
        if lower > int(rhs @ weights):
            return
    raise AssertionError('six-block system lacks an integer certificate')


def six_block(profile, mark, eights):
    # Column class zero is the shared six. Split all remaining degree
    # classes by incidence with the distinguished maximizing row.
    degrees, sizes, on_mark = [9], [6], [1]
    for (degree, size), hits in zip(profile.items(), mark):
        for number, flag in ((hits - 6*(degree == 9), 1), (size-hits, 0)):
            if number:
                degrees.append(degree)
                sizes.append(number)
                on_mark.append(flag)
    degrees, sizes, on_mark = map(np.array, (degrees, sizes, on_mark))
    d = sum(mark)
    peak = 2*d + sum((degree-9)*k for degree, k in zip(profile, mark))

    signatures = []
    for shared in (2, 6):
        for rest in product(*(range(int(size)+1) for size in sizes[1:])):
            if shared == 6 and any(hit and k for hit, k in zip(on_mark[1:], rest)):
                continue
            signatures.append((shared,) + rest)
    entries = np.array(signatures)
    degree = entries.sum(axis=1)
    excess = entries @ (degrees-9)
    intersection = entries @ on_mark
    cap = np.select([degree == 8, degree == 9, degree == 10], [11, 9, 7], 5)
    allowed = ((degree >= 8) & (degree <= 16) & (excess <= cap) &
               (2*degree + excess <= peak) & (entries @ (on_mark*(degrees-2)) <= 42))
    # An eight-row deletion leaves 224. At most eleven of the mark's
    # columns can still have degree nine or greater.
    allowed &= (degree != 8) | (d - entries @ (on_mark*(degrees == 9)) <= 11)
    # Removing the two rows and six shared columns leaves at most 170.
    allowed &= (intersection < 6) | (degree+d >= 20)
    entries, degree, intersection = entries[allowed], degree[allowed], intersection[allowed]
    if not len(degree):
        return
    equal = [np.ones(len(degree), dtype=int), degree, (degree == 8).astype(int),
             (entries[:, 0] == 6).astype(int)]
    totals = [22, 232-d, eights, 1]
    at_most, bounds = [], []

    def limit(values, cap):
        at_most.append(values)
        bounds.append(cap)

    for j, (c, num, hit) in enumerate(zip(degrees, sizes, on_mark)):
        column = entries[:, j]
        equal.append(column)
        totals.append((c-hit)*num)
        limit(column*(degree >= 10), (10-hit)*num)
        if c-eights >= 11:
            limit(column*(degree >= 10), (8-hit)*num)
    for size in (2, 3):
        for indices in combinations_with_replacement(range(len(sizes)), size):
            multiplicities = Counter(indices)
            number = prod(comb(int(sizes[j]), k) for j, k in multiplicities.items())
            if not number:
                continue
            covered = np.ones(len(degree), dtype=int)
            for j, k in multiplicities.items():
                x = entries[:, j]
                covered *= x if k == 1 else x*(x-1)//2 if k == 2 else x*(x-1)*(x-2)//6
            hit = int(all(on_mark[j] for j in indices))
            if size == 3:
                limit(covered, (2-hit)*number)
            else:
                limit(covered*(degree-2), (44-(d-2)*hit)*number)
                limit(covered, (7-hit)*number)
    limit(intersection*(intersection-1)*(intersection-2)//6, comb(d, 3))
    certify(equal, totals, at_most, bounds, len(degree))


def check_profiles():
    tested = 0
    for profile in gen_profiles(24, 16, 8):
        counts = {d: n for d, n in enumerate(profile, 9) if n}
        for mark in product(*(range(n+1) for n in counts.values())):
            degree = sum(mark)
            excess = sum((c-9)*k for c, k in zip(counts, mark))
            if not (12 <= degree <= 16 and mark[0] >= 6 and excess <= 5 and 2*degree+excess >= 28):
                continue
            for eights in (1, 2):
                six_block(counts, mark, eights)
                tested += 1
    print(f'Excluded {tested} cases with six shared columns.', flush=True)


def main(jobs, profiles_only):
    if not profiles_only:
        with TemporaryDirectory() as directory:
            temp = Path(directory)
            fives = compile_cpp(ROOT / 'z17x18-k33/fives.cpp', temp, True)
            ten = compile_cpp(ROOT / 'z18-k33/ten_points.cpp', temp, True)
            canon = compile_cpp(ROOT / 'z20x21-k33/canonical.cpp', temp, True)
            border = compile_cpp(ROOT / 'z16x18-k33/borders.cpp', temp)
            eight = projections(fives, ten, 8, 22, 76, 8, 22)
            reject(border, ('inside', 8, 22, 16, 9, 22, 232, '--gain'), eight, 2041, jobs)
            large_marks(fives, canon, border, jobs)
    check_profiles()


if __name__ == '__main__':
    parser = ArgumentParser(description=__doc__)
    parser.add_argument('--jobs', type=int, default=4)
    parser.add_argument('--profiles-only', action='store_true')
    args = parser.parse_args()
    if not __debug__ or args.jobs < 1:
        parser.error('enable assertions and use a positive job count')
    main(args.jobs, args.profiles_only)
