"""Test the maximizing rows of degree eight through eleven with blocks of size at most five."""
from argparse import ArgumentParser
from itertools import combinations
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
from subprocess import run
from tempfile import TemporaryDirectory

from verify_231_incidence import ROOT, compile_cpp, projections, reject
from replay import line_bytes, read_witness


def parents(binary, d, weight, short_min, short_max, marks, jobs, extra=()):
    def batch(rows):
        out = run([binary,*map(str,(d,weight,short_min,short_max,*extra))],
                  input=b'\n'.join(rows)+b'\n',capture_output=True,check=True).stdout.splitlines()
        assert out.pop() == f'tested {len(rows)}'.encode()
        for line in out:
            label, q, rest = line.split(maxsplit=2)
            assert label == b'parent' and short_min <= int(q) <= short_max
            yield rest
    batches = [marks[i:i+96] for i in range(0,len(marks),96)]
    with ThreadPoolExecutor(max_workers=jobs) as pool:
        return sorted({mark for part in pool.map(lambda rows: list(batch(rows)), batches) for mark in part})


def control(binary, border, extra=()):
    rows = list(read_witness(ROOT/'z24-k33/witness-240.txt',24,24,240)[:-1])
    # Erase one entry in a nine-column. This gives a planted case with exactly one eight-column.
    c = next(j for j in range(24) if sum((r>>j)&1 for r in rows) == 9)
    i = next(i for i,r in enumerate(rows) if (r>>c)&1)
    rows[i] ^= 1 << c
    degrees = [sum((r>>j)&1 for r in rows) for j in range(24)]
    peak = max(sum(degrees[j]-7 for j in range(24) if (r>>j)&1) for r in rows)
    for on_short in (False,True):
        marks = []
        for i,r in enumerate(rows):
            cols = [j for j in range(24) if (r>>j)&1]
            if (c in cols) != on_short or sum(degrees[j]-7 for j in cols) != peak:
                continue
            d = len(cols)
            marks.append(line_bytes([sum(((b>>j)&1)<<k for k,j in enumerate(cols))
                                     for h,b in enumerate(rows) if h != i]))
        if marks:
            assert parents(binary,d,229,1,1,marks,1,extra)
            out = run([border,'inside',str(d),'22',str(24-d),'8','22','229','--gain'],
                      input=marks[0]+b'\n',capture_output=True,check=True).stdout.split()
            assert out[0] == b'completion'
            found = tuple(map(int,out[1:]))
            assert len(found) == 24 and sum(v.bit_count() for v in found) == 229
            assert all((a&b&c).bit_count()<=2 for a,b,c in combinations(found,3))
            return
    raise AssertionError('missing planted mark')


def main(jobs, points, only_control):
    with TemporaryDirectory() as folder:
        tmp = Path(folder)
        parent = compile_cpp(ROOT/'z23x24-k33/peak_row_parents.cpp',tmp)
        border = compile_cpp(ROOT/'z16x18-k33/borders.cpp',tmp)
        control(parent,border)
        if only_control:
            return
        fives = compile_cpp(ROOT/'z17x18-k33/fives.cpp',tmp,True)
        ten = compile_cpp(ROOT/'z18-k33/ten_points.cpp',tmp,True)
        for d in points:
            marks = projections(fives,ten,d,22,6*d+28,7,22)
            assert len(marks) == {8:3433,9:85350,10:966436,11:13765}[d]
            surviving = parents(parent,d,232,1,4,marks,jobs)
            assert len(surviving) == (5 if d == 10 else 0), (d, len(surviving))
            print(f'Degree {d} has {len(surviving)} distinct marks to restore.',flush=True)
            reject(border,('inside',d,22,24-d,8,22,232,'--gain'),surviving,len(surviving),jobs)


if __name__ == '__main__':
    parser = ArgumentParser(description=__doc__)
    parser.add_argument('--jobs', type=int, default=4)
    parser.add_argument('--points', type=int, nargs='+', choices=(8,9,10,11), default=(8,9,10,11))
    parser.add_argument('--control-only',action='store_true')
    args = parser.parse_args()
    if not __debug__ or args.jobs < 1:
        parser.error('enable assertions and use a positive job count')
    main(args.jobs,args.points,args.control_only)
