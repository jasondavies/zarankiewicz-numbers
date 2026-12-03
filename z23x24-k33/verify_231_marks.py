"""Exclude weight 231 on 23 x 24 when every row has degree at least ten.

The unique 11-row meets a 10-column. Mark that column. Its ten incident rows
have residual degrees 9^9 10^1 on the other 23 columns. A block of size six
would need 60 entries on six rows sharing two columns, whose capacity is 56.
The full replay exhausts 58,478 marks. --quick runs the control and 28 marks.
"""
from argparse import ArgumentParser
from collections import Counter
from pathlib import Path
from subprocess import run
import sys
from tempfile import TemporaryDirectory

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'z16x18-k33'))
from replay import compile_cpp, line_bytes, read_witness, reject
sys.path.insert(0, str(ROOT / 'z21x23-k33'))
from verify_209 import projections


def check_control(completion):
    rows = read_witness(ROOT / 'z24-k33/witness-240.txt', 24, 24, 240)[:-1]
    col = next(j for j in range(24) if sum(r >> j & 1 for r in rows) == 10)
    fixed = [r for r in rows if r >> col & 1]
    blocks = [sum(((r >> j) & 1) << i for i, r in enumerate(fixed))
              for j in range(24) if j != col]
    # Hide all thirteen outside rows and check the entire recovered rectangle.
    result = run([completion],
                 input=line_bytes(blocks) + b'\n', capture_output=True, check=True)
    header, *masks = result.stdout.split()
    assert header == b'completion' and len(masks) == 23
    rows = list(map(int, masks))
    assert all(r.bit_count() == 10 and 0 <= r < 1 << 24 for r in rows)
    assert all((r & s & t).bit_count() <= 2 for i, r in enumerate(rows)
               for j, s in enumerate(rows[:i]) for t in rows[:j])


def main(jobs, all_marks):
    with TemporaryDirectory() as folder:
        tmp = Path(folder)
        fives = compile_cpp(ROOT / 'z17x18-k33/fives.cpp', tmp, True)
        ten = compile_cpp(ROOT / 'z18-k33/ten_points.cpp', tmp, True)
        completion = compile_cpp(ROOT / 'z23x24-k33/ten_row_completion.cpp', tmp)
        check_control(completion)
        # A column touching 11 rows of degree >=10 would give this projection.
        assert not projections(fives, ten, 11, 23, 99, 9, 23)
        # All columns therefore have degree <=10. Their deficits sum to nine,
        # so at least two columns on the unique 11-row have degree exactly ten.
        marks = projections(fives, ten, 10, 23, 91, 9, 10)
        selected = []
        counts = Counter()
        for line in marks:
            sizes = [int(mask).bit_count() for mask in line.split()]
            if sum(sizes) != 91:
                continue
            count = sizes.count(5)
            counts[count] += 1
            if all_marks or count >= 3:
                selected.append(line)
        assert sum(counts.values()) == 58478
        print('Marks by number of size-five blocks:', sorted(counts.items()), flush=True)
        # Duplicate ten-rows would share ten columns, whose degrees sum to at
        # least 91 (all 24 column deficits from ten sum to nine). Two such
        # rows and 21 other rows can cover only 20 + 21*2 entries there.
        reject(completion, (), selected, 58478 if all_marks else 28, jobs)


if __name__ == '__main__':
    parser = ArgumentParser(description=__doc__)
    parser.add_argument('--jobs', type=int, default=4)
    selection = parser.add_mutually_exclusive_group()
    selection.add_argument('--quick', action='store_true')
    selection.add_argument('--all-marks', action='store_true', help='run the full replay (default)')
    args = parser.parse_args()
    if not __debug__ or args.jobs < 1:
        parser.error('enable assertions and use a positive job count')
    main(args.jobs, not args.quick)
