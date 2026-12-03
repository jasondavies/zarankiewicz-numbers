"""Classify extremal square parents for a six- or seven-column extension."""
from argparse import ArgumentParser
from itertools import combinations
from pathlib import Path
from subprocess import run
from tempfile import TemporaryDirectory

from verify_231_incidence import ROOT, border_args, compile_cpp, projections, reject, survivors
from replay import line_bytes, read_witness
from extend_eights import legal_supports


def transpose(rows):
    return [sum(((r >> j) & 1) << i for i, r in enumerate(rows)) for j in range(23)]


def canonical(binary, rows):
    return run([binary, '23'], input=line_bytes(rows), capture_output=True, check=True).stdout


def survives_one_deletion(lines, size):
    """Can one erase a one and then append a line of the specified size?"""
    pairs = [((a & b), (1 << i) | (1 << j))
             for (i, a), (j, b) in combinations(enumerate(lines), 2)
             if (a & b).bit_count() >= 3]
    pairs.sort(key=lambda item: item[0].bit_count(), reverse=True)
    for points in combinations(range(23), size):
        support = sum(1 << i for i in points)
        support_positions = line_positions = (1 << 23) - 1
        for common, indices in pairs:
            hit = common & support
            if hit.bit_count() < 3:
                continue
            if hit.bit_count() > 3:
                break
            support_positions &= hit
            line_positions &= indices
            if not support_positions or not line_positions:
                break
        else:
            return True
    return False


def inspect_parents(border, canon, marks, cap):
    args = ['inside', '10', '22', '13', '9', str(cap), '225', '--enumerate']
    output = run([border, *args], input=b'\n'.join(marks) + b'\n',
                 capture_output=True, check=True).stdout.splitlines()
    assert output.pop() == f'enumerated {len(marks)}'.encode()
    original = read_witness(ROOT / 'z23-k33/witness-225.txt', 23, 23, 225)
    known = {canonical(canon, original), canonical(canon, transpose(original))}
    for line in output:
        header, *words = line.split()
        assert header == b'completion'
        rows = list(map(int, words))
        assert len(rows) == 23 and all(0 <= r < 1 << 23 for r in rows)
        assert sum(r.bit_count() for r in rows) == 225
        assert all((r & s & t).bit_count() <= 2 for r, s, t in combinations(rows, 3))
        assert canonical(canon, rows) in known, rows
    return len(output)


def main(jobs, balanced):
    with TemporaryDirectory() as directory:
        tmp = Path(directory)
        fives = compile_cpp(ROOT / 'z17x18-k33/fives.cpp', tmp, True)
        ten = compile_cpp(ROOT / 'z18-k33/ten_points.cpp', tmp, True)
        border = compile_cpp(ROOT / 'z16x18-k33/borders.cpp', tmp)
        canon = compile_cpp(ROOT / 'z20x21-k33/canonical.cpp', tmp, True)
        # With at least six common columns, the six must have degree nine.
        # Their other 21 blocks each hit exactly two of them. Each point
        # occurs in seven such blocks, whose outside point pairs are disjoint.
        # This bounds total load by 78, 87, 93 at 9, 10, 11 marked points.
        long_marks = projections(fives, ten, 11, 22, 94, 8, 22)
        reject(border, border_args(11, 22, 12, 9, 225), long_marks, 1696, jobs)
        if balanced:
            # Five nine-columns force any eleven-row to have at least six
            # excess units. All rows are therefore nine or ten. The eighteen
            # ten-columns have 180 entries. If every ten-row met at most
            # seven of them they would have at most 18*7 + 5*9 = 171.
            cap = 10
            marks = projections(fives, ten, 10, 22, 88, 8, 9)
            expected = 23624
        else:
            # If every ten-row and ten-column had excess <=7, summing the
            # caps 10,7,5 over both sides would give
            # sum(2*s - s*s - 2 for long lines of degree 10+s) >= 8.
            nine_marks = projections(fives, ten, 9, 22, 83, 8, 22)
            reject(border, ('inside', 9, 22, 14, 9, 22, 225, '--gain'), nine_marks, 630, jobs)
            cap = 22
            marks = projections(fives, ten, 10, 22, 88, 8, cap)
            expected = 453448
        assert len(marks) == expected
        args = ('inside', 10, 22, 13, 9, cap, 225, '--gain')
        viable = survivors(border, args, marks, jobs)
        assert viable
        count = inspect_parents(border, canon, viable, cap)
        assert (len(viable), count) == (2, 3)
        print(f'{len(marks)} projections, {len(viable)} feasible, {count} labelled '
              'completions, all equivalent to the stored square up to transposition.')
        # A new column works precisely when no pair of old columns meets
        # its support three times.
        square = read_witness(ROOT / 'z23-k33/witness-225.txt', 23, 23, 225)
        for lines in (square, transpose(square)):
            assert len(list(legal_supports(lines, 23, 5))) == 1
            assert next(legal_supports(lines, 23, 6), None) is None
            assert survives_one_deletion(lines, 5)
            assert not survives_one_deletion(lines, 6)


if __name__ == '__main__':
    parser = ArgumentParser(description=__doc__)
    parser.add_argument('--jobs', type=int, default=4)
    parser.add_argument('--balanced', action='store_true', help='require five nine-columns and eighteen ten-columns')
    args = parser.parse_args()
    if not __debug__ or args.jobs < 1:
        parser.error('enable assertions and use a positive job count')
    main(args.jobs, args.balanced)
