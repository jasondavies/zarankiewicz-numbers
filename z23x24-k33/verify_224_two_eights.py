"""Exclude exactly one eight-column on 22 x 24 at weight 224."""
from argparse import ArgumentParser
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
from subprocess import run
from tempfile import TemporaryDirectory

from verify_231_incidence import ROOT, compile_cpp, projections, reject


def main(jobs):
    with TemporaryDirectory() as folder:
        tmp = Path(folder)
        parent = compile_cpp(ROOT/'z23x24-k33/peak_row_parents.cpp',tmp)
        fives = compile_cpp(ROOT/'z17x18-k33/fives.cpp',tmp,True)
        ten = compile_cpp(ROOT/'z18-k33/ten_points.cpp',tmp,True)
        border = compile_cpp(ROOT/'z16x18-k33/borders.cpp',tmp)
        for d,total,count in [(8,73,3543),(11,90,338)]:
            marks = projections(fives,ten,d,21,total,8,21)
            reject(border,('either',d,21,24-d,8,22,224,'--gain'),marks,count,jobs)
        for d,count in [(11,18),(10,40220),(9,30146)]:
            marks = []
            for line in projections(fives,ten,d,21,6*d+25,7,17):
                blocks = list(map(int,line.split()))
                loads = [sum((b>>i)&1 for b in blocks) for i in range(d)]
                if loads.count(7) <= 1 and sum(max(0,v-8) for v in loads) <= 9:
                    marks.append(line)
            assert len(marks) == count
            def batch(lines):
                out = run([parent,str(d),'224','1','1','22'],input=b'\n'.join(lines)+b'\n',
                          check=True,capture_output=True).stdout.splitlines()
                assert out.pop() == f'tested {len(lines)}'.encode()
                for entry in out:
                    word,short,mark = entry.split(maxsplit=2)
                    assert word == b'parent' and short == b'1'
                    yield mark
            with ThreadPoolExecutor(jobs) as pool:
                kept = [mark for part in pool.map(lambda x:list(batch(x)),
                                                  [marks[i:i+64] for i in range(0,count,64)])
                        for mark in part]
            if kept:
                reject(border,('inside',d,21,24-d,8,21,224,'--gain'),kept,len(kept),jobs)
            print(f'{d} points: excluded {count} marks, including {len(kept)} restored parents.',flush=True)


if __name__ == '__main__':
    parser = ArgumentParser(description=__doc__)
    parser.add_argument('--jobs',type=int,default=4)
    args = parser.parse_args()
    if not __debug__ or args.jobs < 1:
        parser.error('enable assertions and use a positive job count')
    main(args.jobs)
