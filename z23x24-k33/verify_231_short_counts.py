"""Exclude nine, ten and eleven eight-columns at 231."""
from argparse import ArgumentParser
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
from subprocess import run
from tempfile import TemporaryDirectory

from verify_231_incidence import ROOT, compile_cpp, projections
from replay import line_bytes, read_witness


def control(parent):
    rows = read_witness(ROOT/'z24-k33/witness-240.txt', 24, 24, 240)[:-1]
    degrees = [sum((r>>j) & 1 for r in rows) for j in range(24)]
    i = max(range(23), key=lambda i: sum(degrees[j]-8 for j in range(24) if (rows[i]>>j)&1))
    points = [j for j in range(24) if (rows[i]>>j)&1]
    bs = [sum(((r>>j)&1)<<k for k,j in enumerate(points)) for h,r in enumerate(rows) if h != i]
    out = run([parent,'10','0','0','230'], input=line_bytes(bs)+b'\n',
              capture_output=True, check=True).stdout.splitlines()
    assert len(out) == 2 and out[0].startswith(b'parent ') and out[1] == b'tested 1 of 1'


def main(jobs, only_control):
    expected = {7:{9:261281,10:239478,11:66447},
                8:{9:513605,10:452478,11:74529},
                9:{9:59721,10:22592}}
    with TemporaryDirectory() as folder:
        tmp = Path(folder)
        parent = compile_cpp(ROOT/'z23x24-k33/high_column_parents.cpp',tmp)
        control(parent)
        if only_control:
            return
        fives = compile_cpp(ROOT/'z17x18-k33/fives.cpp',tmp,True)
        ten = compile_cpp(ROOT/'z18-k33/ten_points.cpp',tmp,True)
        for d,total,lo,cap,count in [(7,68,8,16,279624), (8,75,7,16,530804), (9,82,8,22,60469)]:
            marks = projections(fives,ten,d,22,total,lo,cap)
            assert len(marks) == count
            for q,eligible in expected[d].items():
                def batch(lines):
                    output = run([parent,str(d),str(q),'0','231'], input=b'\n'.join(lines)+b'\n',
                                 capture_output=True, check=True).stdout.split()
                    assert len(output) == 4 and output[0] == b'tested' and output[2] == b'of'
                    assert int(output[3]) == len(lines)
                    return int(output[1])
                with ThreadPoolExecutor(jobs) as pool:
                    assert sum(pool.map(batch,[marks[i:i+128] for i in range(0,count,128)])) == eligible
                print(f'{d} points, {q} eight-columns: excluded all {eligible} eligible marks.',flush=True)


if __name__ == '__main__':
    parser = ArgumentParser(description=__doc__)
    parser.add_argument('--jobs',type=int,default=4)
    parser.add_argument('--control-only',action='store_true')
    args = parser.parse_args()
    if not __debug__ or args.jobs < 1:
        parser.error('enable assertions and use a positive job count')
    main(args.jobs,args.control_only)
