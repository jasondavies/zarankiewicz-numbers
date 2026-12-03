"""Test peak score at least 28 with exactly three columns of degree eight."""
from argparse import ArgumentParser
from pathlib import Path
from tempfile import TemporaryDirectory

from verify_225_parents import transpose
from verify_231_incidence import ROOT, compile_cpp, projections, reject
from verify_231_row_score import seven_control, square_classes
from verify_232_large_marks import generate, large_five_marks, lift, max_sixes
from verify_232_small_marks import parents
from verify_twelve_high import catalogue
from extend_eights import legal_supports


def twelve_row(families, fives, ten, border, jobs):
    levels = {}
    for line in catalogue(fives, 11, 1):
        levels.setdefault((11, len(line.split())), []).append(line)
    assert max_sixes(12) == 4
    for k in range(7, 13):
        levels[12, k] = lift(families, levels, 12, 5, k)
    base = [m for k in range(7, 13) for m in levels[12, k]]
    mixed = generate(families, ('inflate', 12, 5, 11), base)
    seeds = mixed + levels[12, 11] + levels[12, 12]
    assert len(seeds) == 144
    seen = kept = 0
    for start in range(0, len(seeds), 8):
        marks = generate(ten, (9, 22, 99, 7, 12), seeds[start:start+8])
        seen += len(marks)
        good = []
        for m in marks:
            blocks = list(map(int, m.split()))
            if sorted(sum(b >> j & 1 for b in blocks) for j in range(12)) == [7]*3+[8]*3+[9]*6:
                good.append(m)
        kept += len(good)
        if good:
            reject(border, ('inside', 12, 22, 12, 10, 10, 231, '--gain'), good, len(good), jobs)
    assert (seen, kept) == (26653, 6460)
    print(f'Checked {kept} twelve-row projections in the eighteen-ten profile.', flush=True)


def main(jobs, part):
    with TemporaryDirectory() as folder:
        tmp = Path(folder)
        fives = compile_cpp(ROOT / 'z17x18-k33/fives.cpp', tmp, True)
        ten = compile_cpp(ROOT / 'z18-k33/ten_points.cpp', tmp, True)
        parent = compile_cpp(ROOT / 'z23x24-k33/peak_row_parents.cpp', tmp)
        border = compile_cpp(ROOT / 'z16x18-k33/borders.cpp', tmp)
        canon = compile_cpp(ROOT / 'z20x21-k33/canonical.cpp', tmp, True)
        seven_control(parent)
        seen = set()

        def check(d, marks, seven):
            keep = parents(parent, d, 231, 3, 3, marks, jobs, (23, 3, seven))
            print(f'{d} points, {seven} sevens, {len(keep)} parent marks out of {len(marks)}.', flush=True)
            if not keep:
                return
            if not seven:
                reject(border, ('inside', d, 22, 24-d, 8, 22, 231, '--gain'), keep, len(keep), jobs)
                return
            classes, count = square_classes(border, canon, d, keep)
            for rep in classes - seen:
                cols = list(map(int, rep.split()))
                for lines in (cols, transpose(cols)):
                    assert next(legal_supports(lines, 23, 7), None) is None
            seen.update(classes)
            print(f'Checked {count} square completions, {len(classes)} classes.', flush=True)

        if part in ('all', 'small'):
            for d, expected in [(7, 13), (8, 3433), (9, 85350), (10, 966436), (11, 13765)]:
                marks = projections(fives, ten, d, 22, 6*d+28, 8 if d == 7 else 7, 22)
                assert len(marks) == expected, (d, len(marks))
                check(d, marks, 0)
                if d >= 8:  # Deleting a seven leaves a square of minimum degree eight.
                    check(d, marks, 1)
        if part in ('all', 'large', 'twelve'):
            families = compile_cpp(ROOT / 'z23x24-k33/projection_families.cpp', tmp, True)
        if part in ('all', 'large'):
            for d, marks in large_five_marks(families, fives, ten, canon, max_short=8):
                for seven in (0, 1):
                    check(d, marks, seven)
        if part in ('all', 'twelve'):
            twelve_row(families, fives, ten, border, jobs)
        if part in ('all', 'pure'):
            marks = projections(fives, ten, 9, 22, 81, 9, 9)
            assert len(marks) == 11648
            keep = parents(parent, 9, 231, 3, 3, marks, jobs, (23, 3, 0))
            if keep:
                reject(border, ('inside', 9, 22, 15, 8, 11, 231, '--gain'), keep, len(keep), jobs)
            print(f'Checked {len(marks)} pure nine-row marks on tens.', flush=True)
        if part in ('all', 'single'):
            completion = compile_cpp(ROOT / 'z23x24-k33/eighteen_tens.cpp', tmp)
            marks = projections(fives, ten, 10, 23, 91, 9, 10)
            single = [m for m in marks if sum(int(b).bit_count() for b in m.split()) == 91]
            reject(completion, (), single, 58478, jobs)


if __name__ == '__main__':
    parser = ArgumentParser(description=__doc__)
    parser.add_argument('--jobs', type=int, default=1)
    parser.add_argument('--part', choices=('all', 'small', 'large', 'twelve', 'pure', 'single'), default='all')
    args = parser.parse_args()
    if not __debug__ or args.jobs < 1:
        parser.error('enable assertions and use a positive job count')
    main(args.jobs, args.part)
