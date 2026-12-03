"""Check all maximizing rows of degrees 12 through 17, and the six-block marks at 10 and 11."""
from argparse import ArgumentParser
from math import comb
from pathlib import Path
from subprocess import run
from tempfile import TemporaryDirectory

from ortools.sat.python import cp_model

from verify_231_incidence import ROOT, compile_cpp, reject
from verify_twelve_high import canonical, catalogue, supports


def generate(binary, args, seeds):
    if not seeds:
        return []
    result = run([binary, *map(str, args)], input=b'\n'.join(seeds)+b'\n',
                 capture_output=True, check=True)
    return result.stdout.splitlines()


def lift(binary, levels, d, size, k):
    # Delete a least-used point. It occurs at most floor(size*k/d) times.
    seeds = [row for n in range(k-size*k//d, k+1) for row in levels.get((d-1,n), [])]
    return generate(binary, ('lift', d, size, k), seeds)


def max_sixes(d):
    # Sum the intersections of pairs of six-blocks by point.
    possible = []
    for m in range(23):
        s, r = divmod(6*m, d)
        if (d-r)*comb(s,2) + r*comb(s+1,2) <= 2*comb(m,2):
            possible.append(m)
    return max(possible)


def fill_fours(pool, left, loads, max_short=4):
    if left == 0:
        if min(loads) >= 7 and loads.count(7) <= max_short:
            yield ()
        return
    if min(loads)+left < 7:
        return
    must = sum(1 << j for j,v in enumerate(loads) if v+left == 7)
    for i in range(len(pool)-left+1):
        block = pool[i]
        if block & must != must:
            continue
        next_pool = [b for b in pool[i+1:] if (b & block).bit_count() <= 2]
        next_loads = [v + ((block >> j) & 1) for j,v in enumerate(loads)]
        for tail in fill_fours(next_pool, left-1, next_loads, max_short):
            yield (block,) + tail


def large_five_marks(families, fives, ten, canon, max_short):
    levels = {}
    for line in catalogue(fives, 11, 1):
        levels.setdefault((11,len(line.split())), []).append(line)
    for d, counts in [(12, range(8,14)), (13, range(14,20)), (14, (21,22))]:
        for k in counts:
            levels[d,k] = lift(families, levels, d, 5, k)
    assert not levels[12,13] and not levels[13,19]
    # Nonexistence of k blocks excludes all larger k by deletion.
    assert [len(levels[12,k]) for k in range(8,13)] == [7629,4777,1053,95,11]
    assert [len(levels[13,k]) for k in range(14,19)] == [107187,1189,22,2,1]
    assert [len(levels[14,k]) for k in (21,22)] == [73643,6882]

    for d in (10,11,12,13,14):
        total = 6*d+28
        if d < 12:
            base = catalogue(fives, d, 1)
        else:
            base = [row for (dim,_), rows in levels.items() if dim == d for row in rows]
        raw = generate(families, ('inflate', d, 5, total-88), base)
        if d <= 11:
            marks = generate(ten, (22,22,total,7,d), raw)
        elif d == 14:
            # For two or three sixes we need at least 21 blocks of size >=5.
            # All such families were obtained by shrinking each six to five.
            assert len(raw) == 1 and len(raw[0].split()) == 22
            marks = raw
        else:
            assert max_sixes(d) == 4
            completions = []
            for row in raw + levels[d, total-88]:
                fixed = tuple(map(int, row.split()))
                assert sum(b.bit_count() for b in fixed) + 4*(22-len(fixed)) == total
                pool = [b for b in supports(d,4) if all((b&a).bit_count() <= 2 for a in fixed)]
                loads = [sum((b >> j)&1 for b in fixed) for j in range(d)]
                completions.extend(fixed + tail for tail in fill_fours(pool,22-len(fixed),loads,max_short))
            marks = canonical(canon, completions, d)
        expected = {10:216, 11:21, 12:283, 13:191, 14:1}[d]
        if max_short == 8:
            expected = {10:216, 11:21, 12:296, 13:199, 14:1}[d]
            # This also checks the upper endpoint of the catalogue for the
            # 231-one argument, including marks containing a six-block.
            assert all(sum(int(b).bit_count() for b in row.split()) == total for row in marks)
        assert len(marks) == expected, (d, len(marks))
        yield d, marks


def large_fives(families, fives, ten, canon, border, jobs, weight=232, max_short=4):
    for d, marks in large_five_marks(families, fives, ten, canon, max_short):
        reject(border, ('inside', d, 22, 24-d, 8, 22, weight, '--gain'), marks, len(marks), jobs)


def exclude_small_blocks(d, sixes, max_short=4):
    # Each other block has size at most five. A triple used by a six-block
    # cannot occur again, and every other triple is available at most once.
    need = 22-len(sixes)
    slack = 6*len(sixes)+5*need-(6*d+28)
    pool = [b for size in range(max(0,5-slack),6) for b in supports(d,size)
            if all((a & b).bit_count() <= 2 for a in sixes)]
    model = cp_model.CpModel()
    mult = [model.new_int_var(0, 1 if b.bit_count() >= 3 else need, '') for b in pool]
    model.add(sum(mult) == need)
    model.add(sum((5-b.bit_count())*x for b,x in zip(pool,mult)) <= slack)
    for triple in supports(d,3):
        containing = [x for b,x in zip(pool,mult) if b & triple == triple]
        if len(containing) >= 2:
            model.add(sum(containing) <= 1)
    high = []
    for j in range(d):
        load = sum(x for b,x in zip(pool,mult) if (b>>j)&1) + sum((b>>j)&1 for b in sixes)
        model.add(load >= 7)
        flag = model.new_bool_var('')
        model.add(load >= 8).only_enforce_if(flag)
        high.append(flag)
    model.add(sum(high) >= d-max_short)
    solver = cp_model.CpSolver()
    solver.parameters.num_workers = 1
    assert solver.solve(model) == cp_model.INFEASIBLE, (d, sixes)


def large_sixes(binary, max_short=4):
    levels = {}
    for d in (14,15):
        level = [b'']
        for k in range(1,max_sixes(d)+1):
            level = generate(binary, ('add',d,6,k), level)
            levels[d,k] = level
    for d, counts in [(16, range(13,17)), (17, range(20,23))]:
        for k in counts:
            levels[d,k] = lift(binary, levels, d, 6, k)
    assert [max_sixes(d) for d in (14,15,16)] == [7,10,16]
    assert [len(levels[16,k]) for k in range(13,17)] == [18,8,3,3]
    assert not any(levels[17,k] for k in range(20,23))
    for d in range(14,18):
        # 22 blocks of size at most five, except for m sixes, have load <=110+m.
        start = max(4 if d == 14 else 0, 6*d+28-110)
        for k in range(start,max_sixes(d)+1):
            for row in levels[d,k]:
                exclude_small_blocks(d, tuple(map(int,row.split())), max_short)
        print(f'Checked six-block families on {d} points.', flush=True)


def main(jobs):
    with TemporaryDirectory() as folder:
        tmp = Path(folder)
        families = compile_cpp(ROOT / 'z23x24-k33/projection_families.cpp', tmp, True)
        fives = compile_cpp(ROOT / 'z17x18-k33/fives.cpp', tmp, True)
        ten = compile_cpp(ROOT / 'z18-k33/ten_points.cpp', tmp, True)
        canon = compile_cpp(ROOT / 'z20x21-k33/canonical.cpp', tmp, True)
        border = compile_cpp(ROOT / 'z16x18-k33/borders.cpp', tmp)
        large_fives(families, fives, ten, canon, border, jobs)
        large_sixes(families)


if __name__ == '__main__':
    parser = ArgumentParser(description=__doc__)
    parser.add_argument('--jobs', type=int, default=4)
    args = parser.parse_args()
    if not __debug__ or args.jobs < 1:
        parser.error('enable assertions and use a positive job count')
    main(args.jobs)
