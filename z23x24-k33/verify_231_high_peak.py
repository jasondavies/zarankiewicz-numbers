"""Bound the number of high columns on a maximizing row at weight 231."""
from argparse import ArgumentParser
from pathlib import Path
from tempfile import TemporaryDirectory

from verify_231_incidence import ROOT, border_args, compile_cpp, projections, reject, survivors
from verify_232_large_marks import catalogue, generate, lift, max_sixes


def main(jobs):
    with TemporaryDirectory() as folder:
        tmp = Path(folder)
        fives = compile_cpp(ROOT / 'z17x18-k33/fives.cpp', tmp, True)
        ten = compile_cpp(ROOT / 'z18-k33/ten_points.cpp', tmp, True)
        families = compile_cpp(ROOT / 'z23x24-k33/projection_families.cpp', tmp, True)
        border = compile_cpp(ROOT / 'z16x18-k33/borders.cpp', tmp)
        for d, total, count in [(9,83,630), (10,89,1391), (11,94,1696)]:
            marks = projections(fives, ten, d, 22, total, 8, 22)
            assert len(marks) == count
            reject(border, border_args(d, 22, 24-d, 8, 231), marks, count, jobs)
            kept = survivors(border, border_args(d, 22, 23-d, 8, 224), marks, jobs)
            assert len(kept) == (4 if d == 10 else 0)
            if kept:
                reject(border, border_args(d, 22, 24-d, 7, 231), kept, len(kept), jobs)

        levels = {}
        for row in catalogue(fives, 11, 1):
            levels.setdefault((11, len(row.split())), []).append(row)
        # Eleven neighbors with positive excess above degree ten would give
        # load at least 100 on 23 blocks. Each point has load at least six.
        assert max_sixes(11) == 2
        base = [row for (_, k), rows in levels.items() if k >= 6 for row in rows]
        special = generate(families, ('inflate', 11, 5, 8), base)
        special.extend(row for row in base if len(row.split()) >= 8)
        assert len(special) == 7 and not generate(ten, (23, 23, 100, 6, 11), special)
        base = [row for (_, k), rows in levels.items() if k >= 5 for row in rows]
        special = generate(families, ('inflate', 11, 5, 7), base)
        special.extend(row for row in base if len(row.split()) >= 7)
        assert len(special) == 25
        equal = generate(ten, (23, 23, 99, 6, 11), special)
        reject(border, ('inside', 11, 23, 12, 7, 23, 231, '--gain'), equal, 6, jobs)
        for d, ks in [(12, range(7,14)), (13, range(13,20))]:
            for k in ks:
                levels[d,k] = lift(families, levels, d, 5, k)
            assert not levels[d, max(ks)] and max_sixes(d) == 4
            total = {12:99, 13:105}[d]
            base = [row for k in ks for row in levels[d,k]]
            sixes = generate(families, ('inflate', d, 5, total-88), base)
            ordinary = [row for row in base if len(row.split()) >= total-88]
            marks = generate(ten, (22, 22, total, 8, d), ordinary + sixes)
            assert len(marks) == {12:1059, 13:21}[d]
            for width, weight in [(24, 231), (23, 224)]:
                reject(border, border_args(d, 22, width-d, 8, weight), marks, len(marks), jobs)
            if d == 13:
                # The last possible thirteen-row at peak 27 without a seven
                # meets one eight, ten nines and two tens.
                full = generate(ten, (9, 22, 105, 7, 13), ordinary + sixes)
                assert len(full) == 14588
                keep = []
                for mark in full:
                    blocks = list(map(int, mark.split()))
                    loads = sorted(sum(b >> j & 1 for b in blocks) for j in range(d))
                    if loads == [7]+[8]*10+[9]*2:
                        keep.append(mark)
                reject(border, ('inside', 13, 22, 11, 10, 11, 231, '--gain'), keep, 635, jobs)


if __name__ == '__main__':
    parser = ArgumentParser(description=__doc__)
    parser.add_argument('--jobs', type=int, default=4)
    args = parser.parse_args()
    if not __debug__ or args.jobs < 1:
        parser.error('enable assertions and use a positive job count')
    main(args.jobs)
