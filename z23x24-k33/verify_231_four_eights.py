"""Exclude four through eight columns of degree eight in a 231-one rectangle."""
from argparse import ArgumentParser
from pathlib import Path
from tempfile import TemporaryDirectory

from verify_231_incidence import ROOT, compile_cpp, projections, reject
from verify_232_large_marks import large_fives, large_sixes
from verify_232_small_marks import control, parents


def main(jobs, part):
    with TemporaryDirectory() as folder:
        tmp = Path(folder)
        fives = compile_cpp(ROOT/'z17x18-k33/fives.cpp', tmp, True)
        ten = compile_cpp(ROOT/'z18-k33/ten_points.cpp', tmp, True)
        border = compile_cpp(ROOT/'z16x18-k33/borders.cpp', tmp)
        if part in ('small', 'four', 'all'):
            parent = compile_cpp(ROOT/'z23x24-k33/peak_row_parents.cpp', tmp)
            control(parent, border, (23, 3))
            for d, expected in [(7,13), (8,3433), (9,85350), (10,966436), (11,13765)]:
                # A seven-row meets only columns of degree at least nine.
                floor = 8 if d == 7 else 7
                marks = projections(fives, ten, d, 22, 6*d+28, floor, 22)
                assert len(marks) == expected, (d,len(marks))
                if part in ('small', 'all'):
                    assert not parents(parent, d, 231, 5, 8, marks, jobs, (23, 3))
                    print(f'{d} points, {expected} projections, no parent with five to eight eights.', flush=True)
                if part in ('four', 'all'):
                    keep = parents(parent, d, 231, 4, 4, marks, jobs, (23, 3))
                    assert len(keep) == (4 if d == 10 else 0), (d, len(keep))
                    if keep:
                        reject(border, ('inside', d, 22, 24-d, 8, 22, 231, '--gain'), keep, len(keep), jobs)
                    print(f'{d} points, {len(keep)} parent marks with four eights, no completion.', flush=True)
        if part in ('large', 'all'):
            families = compile_cpp(ROOT/'z23x24-k33/projection_families.cpp', tmp, True)
            canon = compile_cpp(ROOT/'z20x21-k33/canonical.cpp', tmp, True)
            large_fives(families, fives, ten, canon, border, jobs, weight=231, max_short=8)
            large_sixes(families, max_short=8)


if __name__ == '__main__':
    parser = ArgumentParser(description=__doc__)
    parser.add_argument('--jobs', type=int, default=4)
    parser.add_argument('--part', choices=('small','four','large','all'), default='all')
    args = parser.parse_args()
    if not __debug__ or args.jobs < 1:
        parser.error('enable assertions and use a positive job count')
    main(args.jobs, args.part)
