"""Every 224-one 22 x 24 K3,3-free matrix has an eight-one column.

The inputs are z(21,24) <= 216 and z(22,23) = 216. If a 231-one 23 x 24
matrix has a seven-row, deleting it and such a column leaves 216 on 22 x 23.
"""
from argparse import ArgumentParser
from math import comb
from pathlib import Path
import sys
from tempfile import TemporaryDirectory

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'z16x18-k33'))
from replay import compile_cpp, reject
sys.path.insert(0, str(ROOT / 'z21x23-k33'))
from verify_209 import compatible_group, projections
from verify_242 import check_positive_controls, gen_profiles


def balanced(total, bins, order):
    q, r = divmod(total, bins)
    return (bins - r) * comb(q, order) + r * comb(q + 1, order)


def check_profiles():
    # Assume all columns have degree >=9. Every pair of rows shares <=5
    # columns: six columns need 54 ones and the rows provide at most 52.
    # A row's load is between 8*d and 21*5, hence d <= 13.
    for rp in gen_profiles(22, 224 - 22 * 8, 5):
        rows = [d for d, count in enumerate(rp, 8) for _ in range(count)]
        for cp in gen_profiles(24, 224 - 24 * 9, 8):
            cols = [d for d, count in enumerate(cp, 9) for _ in range(count)]
            nines = cp[0]
            # All columns of degree >=11 contain at most ten rows of
            # degree >=10. If no row has degree eight, the stronger mark
            # below forces at least d-9 nine-rows in every such column.
            max_col = max(10, 9 + rp[1]) if rp[0] == 0 else 10 + rp[0] + rp[1]
            if max(cols) > max_col:
                continue
            # W is the sum of c-9 over columns incident with a row. The
            # degree-eight bound uses the total column excess of eight.
            caps = [{8: 8, 9: 7, 10: 5}.get(d, 0) for d in rows]
            if sum(c * (c - 9) for c in cols) > sum(caps):
                continue
            highcols = 24 - nines
            need = sorted((d - min(highcols, cap) for d, cap in zip(rows, caps)),
                          reverse=True)
            if sum(need) > 9 * nines:
                continue
            # On the nine-columns, count pairs and triples of rows covered.
            if any(balanced(sum(need[:k]), nines, 2) > 5 * comb(k, 2)
                   or balanced(sum(need[:k]), nines, 3) > 2 * comb(k, 3)
                   for k in range(2, 23)):
                continue
            # Every column above degree nine avoids all rows of degree
            # >=11. Count triples of these columns on the remaining rows.
            eligible = sum(d <= 10 for d in rows)
            if any(balanced(sum(cols[-k:]), eligible, 3) > 2 * comb(k, 3)
                   for k in range(3, highcols + 1)):
                continue
            raise AssertionError((rp, cp))


def main(jobs):
    with TemporaryDirectory() as directory:
        tmp = Path(directory)
        fives = compile_cpp(ROOT / 'z17x18-k33/fives.cpp', tmp, True)
        ten = compile_cpp(ROOT / 'z18-k33/ten_points.cpp', tmp, True)
        border = compile_cpp(ROOT / 'z16x18-k33/borders.cpp', tmp)
        check_positive_controls(border)
        # Eleven high rows on any column give 23 blocks on eleven points.
        # A size-six block would require 60 incidences, above capacity 56.
        assert not projections(fives, ten, 11, 23, 99, 9, 23)
        marks = projections(fives, ten, 11, 23, 98, 8, 12)
        strong = [line for line in marks
                  if [sum((int(b) >> i) & 1 for b in line.split())
                      for i in range(11)].count(8) <= 1]
        # Here we assume all rows have degree >=9. With at most one
        # nine-row, six shared rows need >=59 incidences. An extra row
        # through the marked column would require eight compatible blocks.
        assert all(not compatible_group(tuple(map(int, line.split())), 8) for line in strong)
        reject(border, ('inside', 11, 23, 11, 9, 13, 224, '--gain'), strong, 9, jobs)
        for d, excess, count in [(9, 8, 229), (10, 6, 81), (11, 1, 36509)]:
            marks = projections(fives, ten, d, 21, 8 * d + excess, 8, 16)
            marks = [line for line in marks
                     if sum(int(b).bit_count() for b in line.split()) <= 8 * d + 8]
            # Eight total excess units imply c <= 17. For a longer row,
            # select eleven entries containing a positive excess. An extra
            # column through this mark would need eight compatible blocks.
            assert all(not compatible_group(tuple(map(int, line.split())), 8) for line in marks)
            reject(border, ('inside', d, 21, 24 - d, 9, 17, 224, '--gain'),
                   marks, count, jobs)
    check_profiles()
    print('Every 224-one 22 x 24 matrix has a column of degree eight.')


if __name__ == '__main__':
    parser = ArgumentParser(description=__doc__)
    parser.add_argument('--jobs', type=int, default=4)
    args = parser.parse_args()
    if not __debug__ or args.jobs < 1:
        parser.error('enable assertions and use a positive job count')
    main(args.jobs)
