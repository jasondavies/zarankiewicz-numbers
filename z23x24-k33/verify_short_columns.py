"""Check deletion bounds relevant to five degree-eight columns at weight 232."""
from argparse import ArgumentParser
from concurrent.futures import ThreadPoolExecutor
from itertools import combinations
from pathlib import Path
from subprocess import run
from tempfile import TemporaryDirectory

from verify_231_incidence import ROOT, compile_cpp, projections, reject
from replay import line_bytes, read_witness


def score_control(solver):
    rows = read_witness(ROOT / 'z19x21-k33/witness-177.txt', 19, 21, 177)
    degrees = [sum(r >> j & 1 for r in rows) for j in range(21)]
    excess = [sum(d-8 for j, d in enumerate(degrees) if r >> j & 1) for r in rows]
    scores = [2*r.bit_count()+w for r, w in zip(rows, excess)]
    assert min(degrees) >= 8 and scores[10] == max(scores)
    marked = [j for j in range(21) if rows[10] >> j & 1]
    blocks = [sum(((r >> j) & 1) << i for i, j in enumerate(marked))
              for k, r in enumerate(rows) if k != 10]
    required = max((w for r, w in zip(rows, excess) if r.bit_count() == 8), default=-1)
    args = [solver, '0', str(len(marked)), '177', '2', '0', '81', '21', '19', '8', str(required)]
    output = run(args, input=line_bytes(blocks) + b'\n', capture_output=True, check=True).stdout.split()
    assert output[0] == b'solution' and len(output) == 22
    result = list(map(int, output[1:]))
    assert all(0 <= r < 1 << 19 for r in result) and sum(r.bit_count() for r in result) == 177
    assert all((a & b & c).bit_count() <= 2 for a, b, c in combinations(result, 3))


def score_marks(solver, fives, ten, jobs):
    score_control(solver)
    for d, total, peak, expected in [(9, 70, False, 324), (10, 75, False, 24),
                                     (11, 79, True, 32), (10, 74, True, 20226)]:
        ms = projections(fives, ten, d, 18, total, 7, 18)
        if peak:
            ms = [s for s in ms if sum(int(b).bit_count() for b in s.split()) == total]
        assert len(ms) == expected
        # A score-24 upper bound forces sum(e_j^2) <= 14. This sum is
        # congruent to sum(e_j)=9 mod 2, so the upper input is 13.
        args = [solver, '0', str(d), '185', '2', '0', '13' if peak else '81', '22', '19', '8']
        def shard(batch):
            out = run(args, input=b'\n'.join(batch) + b'\n', capture_output=True, check=True).stdout.split()
            assert out[:2] == [b'excluded', str(len(batch)).encode()], out
        with ThreadPoolExecutor(max_workers=jobs) as pool:
            list(pool.map(shard, [ms[i::jobs] for i in range(min(jobs, len(ms)))]))
        print('185, maximizing degree', d, 'load', total, 'excluded', expected, flush=True)


def main(jobs):
    with TemporaryDirectory() as folder:
        tmp = Path(folder)
        fives = compile_cpp(ROOT / 'z17x18-k33/fives.cpp', tmp, True)
        ten = compile_cpp(ROOT / 'z18-k33/ten_points.cpp', tmp, True)
        core = compile_cpp(ROOT / 'z18x19-k33/marked_core.cpp', tmp)
        border = compile_cpp(ROOT / 'z16x18-k33/borders.cpp', tmp)
        score_marks(core, fives, ten, jobs)
        for d, total, cap, count in [(9, 70, 18, 324), (10, 75, 18, 24),
                                     (11, 79, 8, 28), (10, 74, 8, 11806)]:
            ms = projections(fives, ten, d, 18, total, 7, cap)
            if cap == 8:
                ms = [s for s in ms if sum(int(b).bit_count() for b in s.split()) == total]
            reject(border, ('inside', d, 18, 23-d, 8, 9 if cap == 8 else 18, 192, '--gain'),
                   ms, count, jobs)
        for d, total, count in [(9, 70, 324), (10, 75, 24)]:
            ms = projections(fives, ten, d, 18, total, 7, 18)
            reject(border, ('inside', d, 18, 24-d, 8, 15, 199, '--gain'), ms, count, jobs)
        for d, total, count in [(10, 90, 6), (9, 82, 514)]:
            ms = projections(fives, ten, d, 22, total, 9, 10)
            if d == 10:
                # All weights at least 91 were included in the generator.
                assert all(sum(int(b).bit_count() for b in s.split()) == 90 for s in ms)
            ms = [s for s in ms if sum(int(b).bit_count() for b in s.split()) == total]
            reject(border, ('inside', d, 22, 20-d, 10, 11, 201, '--gain'), ms, count, jobs)
    print('z(19,22) <= 184, z(19,23) <= 191, z(19,24) <= 198, z(20,23) <= 200. '
          'At most four eight-columns at weight 232 on 23 x 24.')


if __name__ == '__main__':
    parser = ArgumentParser(description=__doc__)
    parser.add_argument('--jobs', type=int, default=4)
    args = parser.parse_args()
    if not __debug__ or args.jobs < 1:
        parser.error('enable assertions and use a positive job count')
    main(args.jobs)
