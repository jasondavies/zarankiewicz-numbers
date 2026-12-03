"""Exclude 208 ones on 20 x 24 using the 19 x 24 and 20 x 23 bounds."""
from argparse import ArgumentParser
from concurrent.futures import ThreadPoolExecutor
from itertools import combinations
from pathlib import Path
from subprocess import run
from tempfile import TemporaryDirectory

from verify_231_incidence import ROOT, compile_cpp, projections, reject
from replay import line_bytes, read_witness


def core_args(binary, points, target, floor, squares):
    return [binary, '0', str(points), str(target), '2', '0', str(squares), '20', '24',
            str(floor), '-1', '--ten-column-search']


def positive_control(binary):
    square = read_witness(ROOT / 'z24-k33/witness-240.txt', 24, 24, 240)
    original = square[:20]
    degrees = [sum(row >> j & 1 for row in original) for j in range(24)]
    mark = degrees.index(max(degrees))
    fixed = [row for row in original if row >> mark & 1]
    blocks = [sum(((row >> j) & 1) << i for i, row in enumerate(fixed))
              for j in range(24) if j != mark]
    result = run(core_args(binary, len(fixed), 200, min(degrees), 0),
                 input=line_bytes(blocks) + b'\n', capture_output=True, check=True).stdout.split()
    assert len(result) == 21 and result[0] == b'solution'
    rows = list(map(int, result[1:]))
    assert all(0 <= row < (1 << 24) and row.bit_count() == 10 for row in rows)
    assert all((x & y & z).bit_count() <= 2 for x, y, z in combinations(rows, 3))


def main(jobs):
    with TemporaryDirectory() as directory:
        temp = Path(directory)
        fives = compile_cpp(ROOT / 'z17x18-k33/fives.cpp', temp, True)
        ten = compile_cpp(ROOT / 'z18-k33/ten_points.cpp', temp, True)
        border = compile_cpp(ROOT / 'z16x18-k33/borders.cpp', temp)
        core = compile_cpp(ROOT / 'z18x19-k33/marked_core.cpp', temp)
        positive_control(core)
        for d, threshold, count in [(8, 78, 35941), (9, 85, 14769), (10, 92, 1719)]:
            marks = projections(fives, ten, d, 23, threshold, 9, 17)
            assert len(marks) == count
            args = core_args(core, d, 208, 8, 64)

            def check(batch):
                out = run(args, input=b'\n'.join(batch) + b'\n', capture_output=True,
                          check=True).stdout.split()
                assert out[:2] == [b'excluded', str(len(batch)).encode()], out

            with ThreadPoolExecutor(max_workers=jobs) as pool:
                list(pool.map(check, [marks[i::jobs] for i in range(min(jobs, count))]))
            print(f'Excluded {count} maximizing marks on {d} rows.', flush=True)

        # In the equality case one of the eight eleven-rows meets at most
        # five eight-columns. There is at most one ten-column.
        equality = []
        for line in projections(fives, ten, 11, 19, 83, 7, 9):
            blocks = list(map(int, line.split()))
            loads = [sum(b >> j & 1 for b in blocks) for j in range(11)]
            if loads.count(7) <= 5 and loads.count(9) <= 1:
                equality.append(line)
        reject(border, ('inside', 11, 19, 13, 8, 10, 208, '--gain'), equality, 43, jobs)
    print('z(20,24) <= 207. A 232-one rectangle has at most two eight-rows.')


if __name__ == '__main__':
    parser = ArgumentParser(description=__doc__)
    parser.add_argument('--jobs', type=int, default=4)
    args = parser.parse_args()
    if not __debug__ or args.jobs < 1:
        parser.error('enable assertions and use a positive job count')
    main(args.jobs)
