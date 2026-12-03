"""Exclude a row of score at least 29 in a 231-one rectangle."""
from argparse import ArgumentParser
from pathlib import Path
from subprocess import run
from tempfile import TemporaryDirectory

from verify_225_parents import canonical, transpose
from verify_231_incidence import ROOT, compile_cpp, projections, reject
from verify_232_small_marks import parents
from extend_eights import admissible, legal_supports
from replay import line_bytes, read_witness


def seven_control(parent):
    rows = list(read_witness(ROOT / 'z24-k33/witness-240.txt', 24, 24, 240)[:-1])
    j = next(j for j in range(24) if sum((r >> j) & 1 for r in rows) == 9)
    hits = [i for i, r in enumerate(rows) if (r >> j) & 1]
    for i in hits[:2]:
        rows[i] ^= 1 << j
    degrees = [sum((r >> k) & 1 for r in rows) for k in range(24)]
    scores = [sum(degrees[k]-7 for k in range(24) if (r >> k) & 1) for r in rows]
    i = scores.index(max(scores))
    points = [k for k in range(24) if k != j and (rows[i] >> k) & 1]
    blocks = [sum(((r >> k) & 1) << t for t, k in enumerate(points))
              for h, r in enumerate(rows) if h != i]
    assert parents(parent, len(points), 228, 0, 0, [line_bytes(blocks)], 1, (23, 3, 1))
    square = [sum(((r >> k) & 1) << i for i, r in enumerate(rows)) for k in range(24) if k != j]
    assert next(legal_supports(square, 23, 7), None) is not None


def square_classes(border, canon, points, marks):
    classes = set()
    count = 0
    for mark in marks:
        args = ['inside', str(points), '22', str(23-points), '8', '22', '224', '--enumerate']
        lines = run([border, *args], input=mark+b'\n', capture_output=True,
                    check=True).stdout.splitlines()
        assert lines.pop() == b'enumerated 1'
        for line in lines:
            tag, *words = line.split()
            columns = list(map(int, words))
            assert tag == b'completion' and len(columns) == 23
            assert all(0 <= c < 1 << 23 for c in columns)
            assert sum(c.bit_count() for c in columns) == 224 and admissible(columns)
            classes.add(min(canonical(canon, columns), canonical(canon, transpose(columns))))
        count += len(lines)
    return classes, count


def main(jobs):
    with TemporaryDirectory() as folder:
        tmp = Path(folder)
        fives = compile_cpp(ROOT / 'z17x18-k33/fives.cpp', tmp, True)
        ten = compile_cpp(ROOT / 'z18-k33/ten_points.cpp', tmp, True)
        parent = compile_cpp(ROOT / 'z23x24-k33/peak_row_parents.cpp', tmp)
        border = compile_cpp(ROOT / 'z16x18-k33/borders.cpp', tmp)
        canon = compile_cpp(ROOT / 'z20x21-k33/canonical.cpp', tmp, True)
        seven_control(parent)
        classes = set()
        squares = 0
        for d, expected in [(7, 0), (8, 10), (9, 699), (10, 1687), (11, 27)]:
            floor = 8 if d == 7 else 7
            marks = projections(fives, ten, d, 22, 6*d+29, floor, 22)
            assert len(marks) == expected, (d, len(marks))
            for seven in (0, 1):
                keep = parents(parent, d, 231, 0, 3, marks, jobs, (23, 3, seven))
                print(f'{d} points, {seven} seven-columns, {len(keep)} of {expected} parent marks.', flush=True)
                if seven:
                    found, count = square_classes(border, canon, d, keep)
                    squares += count
                    classes.update(found)
                elif keep:
                    reject(border, ('inside', d, 22, 24-d, 8, 22, 231, '--gain'), keep, len(keep), jobs)
        for rep in classes:
            columns = list(map(int, rep.split()))
            for lines in (columns, transpose(columns)):
                assert next(legal_supports(lines, 23, 7), None) is None
        print(f'Checked {squares} square completions in {len(classes)} classes.', flush=True)


if __name__ == '__main__':
    parser = ArgumentParser(description=__doc__)
    parser.add_argument('--jobs', type=int, default=1)
    args = parser.parse_args()
    if not __debug__ or args.jobs < 1:
        parser.error('enable assertions and use a positive job count')
    main(args.jobs)
