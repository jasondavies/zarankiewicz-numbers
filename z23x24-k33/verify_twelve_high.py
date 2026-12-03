"""In a 22 x 24 rectangle of weight 222 through 224, at most eleven entries
of any row are in columns of degree at least nine."""
from argparse import ArgumentParser
from itertools import combinations
from pathlib import Path
from subprocess import run
from tempfile import TemporaryDirectory

from verify_231_incidence import ROOT, border_args, compile_cpp, reject
from replay import catalogue, line_bytes


def supports(points, size):
    return [sum(1 << j for j in s) for s in combinations(range(points), size)]


def extensions(pool, needed, max_intersection):
    if needed == 0:
        yield ()
        return
    for i in range(len(pool) - needed + 1):
        a = pool[i]
        compatible = [b for b in pool[i + 1:] if (a & b).bit_count() <= max_intersection]
        for tail in extensions(compatible, needed - 1, max_intersection):
            yield (a,) + tail


def canonical(canon, families, points=12):
    result = run([canon, str(points)], input=b''.join(line_bytes(f) + b'\n' for f in families),
                 capture_output=True, check=True)
    return sorted(set(result.stdout.splitlines()))


def fill_fours(pool, deficits, needed):
    if needed == 0:
        yield ()
        return
    for i in range(len(pool) - needed + 1):
        a = pool[i]
        rest = [v - ((a >> j) & 1) for j, v in enumerate(deficits)]
        if min(rest) < 0 or max(rest) >= needed:
            continue
        filled = sum(1 << j for j, v in enumerate(rest) if v == 0)
        next_pool = [b for b in pool[i + 1:] if not (b & filled) and (a & b).bit_count() <= 2]
        for tail in fill_fours(next_pool, rest, needed - 1):
            yield (a,) + tail


def maximal_five_families(fives, canon):
    # Six high columns would need 54 ones, but two rows sharing them
    # could supply only 12+20*2. Thus every block has size at most five.
    # Thirteen fives on twelve points have a point of degree at most five.
    # At least eight fives avoid that point. The fives containing it give
    # four-sets on the other eleven points meeting pairwise at most once.
    # For twelve fives the analogous lower bound is seven avoiding sets.
    fours = supports(11, 4)
    families = []
    for line in catalogue(fives, 11, 7):
        base = tuple(map(int, line.split()))
        pool = [a for a in fours if all((a & b).bit_count() <= 2 for b in base)]
        if len(base) >= 8:
            assert next(extensions(pool, 13 - len(base), 1), None) is None
        for ext in extensions(pool, 12 - len(base), 1):
            families.append(base + tuple(b | (1 << 11) for b in ext))
    large = canonical(canon, families)
    assert len(large) == 11
    return large


def marks(fives, canon):
    large = maximal_five_families(fives, canon)
    # At least 12*8=96 incidences among 21 blocks now force twelve fives
    # and nine fours, with each point load exactly eight.
    families = []
    for line in large:
        base = tuple(map(int, line.split()))
        pool = [a for a in supports(12, 4) if all((a & b).bit_count() <= 2 for b in base)]
        deficits = [8 - sum(b >> j & 1 for b in base) for j in range(12)]
        if min(deficits) >= 0:
            families.extend(base + ext for ext in fill_fours(pool, deficits, 9))
    result = canonical(canon, families)
    assert len(result) == 4
    return result


def main(jobs):
    with TemporaryDirectory() as folder:
        tmp = Path(folder)
        fives = compile_cpp(ROOT / 'z17x18-k33/fives.cpp', tmp, True)
        canon = compile_cpp(ROOT / 'z20x21-k33/canonical.cpp', tmp, True)
        border = compile_cpp(ROOT / 'z16x18-k33/borders.cpp', tmp)
        entries = marks(fives, canon)
        for weight in (222, 223, 224):
            reject(border, border_args(12, 21, 12, weight - 216, weight), entries, 4, jobs)
        # Each outside row has four or five marked entries. In a column
        # repeated twice, every marked column meets the repeated support
        # at most twice. Its 24 available incidences therefore cover at
        # most six rows. A repeated six is possible only at weight 222.
        # Removing both sixes leaves a 210 square with minimum column
        # degree nine (deleting another column leaves at most 201).
        reject(border, border_args(12, 21, 10, 9, 210), entries, 4, jobs)
    print('At most eleven high columns on a row at weights 222, 223, and 224.')


if __name__ == '__main__':
    parser = ArgumentParser(description=__doc__)
    parser.add_argument('--jobs', type=int, default=4)
    args = parser.parse_args()
    if not __debug__ or args.jobs < 1:
        parser.error('enable assertions and use a positive job count')
    main(args.jobs)
