"""Check the two 224-one square profiles with row and column peaks at most 27."""
from argparse import ArgumentParser
from itertools import combinations
from pathlib import Path
from subprocess import run
from tempfile import TemporaryDirectory

from verify_231_incidence import ROOT, compile_cpp, projections
from extend_eights import admissible


def transpose(lines, n):
    return [sum(((line >> i) & 1) << j for j, line in enumerate(lines)) for i in range(n)]


def peak(rows, cols):
    return max(sum(c.bit_count()-7 for j, c in enumerate(cols) if r >> j & 1) for r in rows)


def completions(border, params, marks):
    result = run([border, 'inside', *map(str, params), '--enumerate'],
                 input=b'\n'.join(marks)+b'\n', capture_output=True, check=True).stdout.splitlines()
    assert result.pop() == f'enumerated {len(marks)}'.encode()
    for line in result:
        tag, *words = line.split()
        cols = list(map(int, words))
        assert tag == b'completion' and all(0 <= c < 1 << 23 for c in cols)
        assert len(cols) == params[0]+params[2] and admissible(cols)
        assert sum(c.bit_count() for c in cols) == params[-1]
        yield cols


def eligible_b(blocks):
    # Six nine-rows and five ten-rows share the eleven-column. Each nine-row
    # uses at least one nine-column and each of these ten-rows uses at least four.
    fixed = transpose(blocks, 11)
    low_rows = sum(1 << i for i, r in enumerate(fixed) if r.bit_count() == 8)
    if low_rows.bit_count() != 6:
        return False
    if any((a & b).bit_count() > 4 for a, b in combinations(fixed, 2)):
        return False
    small, middle = [], []
    for j, block in enumerate(blocks):
        n = (block & low_rows).bit_count()
        if n <= 1:
            small.append(j)
        elif n == 2:
            middle.append(j)
    if len(small) > 7 or len(small) + len(middle) < 7:
        return False
    for extra in combinations(middle, 7-len(small)):
        nines = sum(1 << j for j in (*small, *extra))
        gaps = [(r & nines).bit_count() - (1 if low_rows >> i & 1 else 4)
                for i, r in enumerate(fixed)]
        if min(gaps) >= 0 and sum(gaps) <= 1:
            return True
    return False


def profile_b(fives, ten, border):
    marks = projections(fives, ten, 11, 22, 93, 8, 9)
    assert len(marks) == 178197
    kept = [m for m in marks if eligible_b(list(map(int, m.split())))]
    print(f'{len(kept)} eligible eleven-column projections.', flush=True)
    profile = [9]*7 + [10]*15 + [11]
    squares = 0
    for cols in completions(border, (11, 22, 12, 9, 11, 224), kept):
        rows = transpose(cols, 23)
        if all(sorted(v.bit_count() for v in lines) == profile for lines in (rows, cols)):
            assert max(peak(rows, cols), peak(cols, rows)) > 27
        squares += 1
    print(f'Checked {squares} completions in the eleven-column search.', flush=True)


def profile_a(fives, ten, border):
    marks = projections(fives, ten, 9, 22, 81, 9, 9)
    assert len(marks) == 11648
    # Two tens cannot share six rows. All six would have degree nine,
    # making each ten-column spend three of the same total of three deficit units.
    kept = []
    for m in marks:
        fixed = transpose(list(map(int, m.split())), 9)
        if all((a & b).bit_count() <= 4 for a, b in combinations(fixed, 2)):
            kept.append(m)
    count = 0
    for start in range(0, len(kept), 64):
        for cols in completions(border, (9, 22, 8, 10, 10, 170), kept[start:start+64]):
            count += 1
            if any((a & b).bit_count() > 5 for a, b in combinations(cols, 2)):
                continue
            rows = transpose(cols, 23)
            if any(not 4 <= r.bit_count() <= 9 for r in rows):
                continue
            forced = [i for i, r in enumerate(rows) if r.bit_count() > 7]
            optional = [i for i, r in enumerate(rows) if 6 <= r.bit_count() <= 7]
            if 22 not in forced or not 5 <= len(forced) <= 6:
                continue
            # A nine-row meeting at most seven tens spends at least two deficit units.
            for extra in combinations(optional, 6-len(forced)):
                low = sum(1 << i for i in (*forced, *extra))
                assert any((c & low).bit_count() < 3 for c in cols), (cols, low)
    print(f'Checked {count} seventeen-column parents in the pure nine-row search.', flush=True)


def main(part):
    with TemporaryDirectory() as folder:
        tmp = Path(folder)
        fives = compile_cpp(ROOT/'z17x18-k33/fives.cpp', tmp, True)
        ten = compile_cpp(ROOT/'z18-k33/ten_points.cpp', tmp, True)
        border = compile_cpp(ROOT/'z16x18-k33/borders.cpp', tmp)
        if part in ('both', 'b'):
            profile_b(fives, ten, border)
        if part in ('both', 'a'):
            profile_a(fives, ten, border)


if __name__ == '__main__':
    parser = ArgumentParser(description=__doc__)
    parser.add_argument('--part', choices=('a', 'b', 'both'), default='both')
    if not __debug__:
        parser.error('enable assertions')
    main(parser.parse_args().part)
