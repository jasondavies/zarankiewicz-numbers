"""Verify four restrictions on which degrees can occur together on a line at 231."""
from argparse import ArgumentParser
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
from subprocess import run
import sys
from tempfile import TemporaryDirectory

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'z16x18-k33'))
from replay import compile_cpp, reject
sys.path.insert(0, str(ROOT / 'z21x23-k33'))
from verify_209 import projections


def short_points(line, points):
    blocks = list(map(int, line.split()))
    return sum(sum(b >> i & 1 for b in blocks) == 8 for i in range(points))


def border_args(points, blocks, extra, floor, target):
    return ('either', points, blocks, extra, floor, blocks + 1, target, '--gain')


def survivors(binary, parameters, marks, jobs):
    """The border oracle stops at its first completion. Bisect positive batches."""
    def search(batch):
        result = run([binary, *map(str, parameters)], input=b'\n'.join(batch) + b'\n',
                     capture_output=True, check=True).stdout.split()
        if result == [b'excluded', str(len(batch)).encode()]:
            return []
        assert result[0] == b'completion', result
        if len(batch) == 1:
            return batch
        mid = len(batch) // 2
        return search(batch[:mid]) + search(batch[mid:])

    with ThreadPoolExecutor(max_workers=jobs) as pool:
        return [line for part in pool.map(search, [marks[i::jobs] for i in range(min(jobs, len(marks)))])
                for line in part]


def main(jobs):
    with TemporaryDirectory() as folder:
        tmp = Path(folder)
        fives = compile_cpp(ROOT / 'z17x18-k33/fives.cpp', tmp, True)
        ten = compile_cpp(ROOT / 'z18-k33/ten_points.cpp', tmp, True)
        border = compile_cpp(ROOT / 'z16x18-k33/borders.cpp', tmp)
        # This completion must use the marked position in the missing line.
        control = run([border, 'either', '1', '3', '1', '4', '4', '6'],
                      input=b'1 0 0\n', capture_output=True, check=True)
        assert control.stdout.split() == [b'completion', b'9', b'15']

        for points, total, max_short, count in [(11, 94, 5, 389), (10, 89, 5, 1390)]:
            marks = [line for line in projections(fives, ten, points, 22, total, 8, 22)
                     if short_points(line, points) <= max_short]
            assert len(marks) == count
            # A pair of columns has total degree >=231-216=15. A column
            # of degree six or seven is outside the mark. Removing it
            # preserves the marked point loads; the other columns have
            # degree at least nine or eight respectively.
            for short, expected in [(6, int(points == 10)), (7, 4 * int(points == 10))]:
                args = border_args(points, 22, 23 - points, 15 - short, 231 - short)
                keep = survivors(border, args, marks, jobs)
                assert len(keep) == expected
                if keep:
                    reject(border, border_args(points, 22, 24 - points, short, 231),
                           keep, expected, jobs)
            reject(border, border_args(points, 22, 24 - points, 8, 231), marks, count, jobs)

        marks_98 = projections(fives, ten, 11, 23, 98, 8, 23)
        # At load 97 there are exactly two eights and nine nines.
        marks_97 = projections(fives, ten, 11, 23, 97, 8, 9)
        eleven = sorted({line for line in marks_98 + marks_97 if short_points(line, 11) <= 2})
        ten_high = projections(fives, ten, 10, 23, 92, 9, 23)
        for points, marks, count in [(11, eleven, 6210), (10, ten_high, 1719)]:
            # A pair of rows has total degree >=231-216=15. Removing a
            # seven-row outside the mark leaves weight 224 and minimum
            # row degree eight. Otherwise all rows already have degree >=8.
            for lines, target in [(22, 224), (23, 231)]:
                reject(border, border_args(points, 23, lines - points, 8, target),
                       marks, count, jobs)


if __name__ == '__main__':
    parser = ArgumentParser(description=__doc__)
    parser.add_argument('--jobs', type=int, default=4)
    args = parser.parse_args()
    if not __debug__ or args.jobs < 1:
        parser.error('enable assertions and use a positive job count')
    main(args.jobs)
