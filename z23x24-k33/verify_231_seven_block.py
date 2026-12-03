"""Exclude a pair sharing seven columns on a row of score at least 28 at weight 231."""
from functools import lru_cache
from itertools import combinations, permutations
from pathlib import Path
from subprocess import run
from tempfile import TemporaryDirectory

from verify_231_incidence import ROOT, compile_cpp, reject
from replay import line_bytes


def six_row_bounds():
    pairs = {p: i for i, p in enumerate(combinations(range(6), 2))}
    large = [(sum(1 << pairs[p] for p in combinations(s, 2)), k)
             for k in range(3, 7) for s in combinations(range(6), k)]

    @lru_cache(None)
    def capacity(free, left):
        if left == 0:
            return 0
        best = left + min(left, free.bit_count())
        for used, k in large:
            if free & used == used:
                best = max(best, k + capacity(free ^ used, left - 1))
        return best

    return [capacity((1 << 15) - 1, u) for u in range(18)]


def seven_block_marks():
    lines = tuple(sorted(sum(1 << (i - 1) for i in t)
                         for t in combinations(range(1, 8), 3) if t[0] ^ t[1] ^ t[2] == 0))
    planes = {tuple(sorted(sum(1 << p[i] for i in range(7) if b >> i & 1) for b in lines))
              for p in permutations(range(7))}
    triples = [sum(1 << i for i in t) for t in combinations(range(7), 3)]

    def steiner(prefix, options):
        if len(prefix) == 7:
            yield prefix
            return
        for i, b in enumerate(options):
            tail = [a for a in options[i+1:] if (a & b).bit_count() <= 1]
            if len(prefix) + 1 + len(tail) >= 7:
                yield from steiner(prefix + (b,), tail)

    assert {tuple(sorted(f)) for f in steiner((), triples)} == planes
    choices = [[tuple(t for t in f if t != b) for f in planes if b in f] for b in lines]
    assert len(planes) == 30 and all(len(options) == 6 for options in choices)

    def assign(vertex, owners):
        if vertex == 7:
            if all(len(v) == 2 for v in owners.values()):
                blocks = [127] + [sum(1 << i for i in v) | (t << 7) for t, v in owners.items()]
                if all((a & b).bit_count() <= 2 for a, b in combinations(blocks, 2)):
                    yield line_bytes(sorted(blocks))
            return
        for family in choices[vertex]:
            if any(len(owners.get(t, ())) == 2 for t in family):
                continue
            updated = owners.copy()
            for t in family:
                updated[t] = updated.get(t, ()) + (vertex,)
            yield from assign(vertex + 1, updated)

    return list(assign(0, {}))


def main():
    bounds = six_row_bounds()
    assert [u for u, value in enumerate(bounds) if 7 * value // 2 >= 21 + 6*u] == [7]
    assert bounds[7] == 18
    marks = seven_block_marks()
    assert len(marks) == 8
    with TemporaryDirectory() as folder:
        temp = Path(folder)
        canon = compile_cpp(ROOT/'z20x21-k33/canonical.cpp', temp, True)
        border = compile_cpp(ROOT/'z16x18-k33/borders.cpp', temp)
        representatives = set(run([canon, '14'], input=b'\n'.join(marks)+b'\n',
                                  capture_output=True, check=True).stdout.splitlines())
        assert len(representatives) == 1
        # The fixed lines have weight 126. A single further column can attain thirteen.
        mark, = representatives
        control = run([border, 'inside', '14', '22', '1', '13', '13', '139'],
                      input=mark+b'\n', capture_output=True, check=True).stdout.split()
        assert len(control) == 16 and control[0] == b'completion'
        columns = list(map(int, control[1:]))
        assert sum(c.bit_count() for c in columns) == 139
        assert all((a & b & c).bit_count() <= 2 for a, b, c in combinations(columns, 3))
        reject(border, ('inside', 14, 22, 10, 8, 17, 231, '--gain'), [mark], 1, 1)
    print('Eight assignments give one class. It cannot reach 231.')


if __name__ == '__main__':
    if not __debug__:
        raise RuntimeError('enable assertions')
    main()
