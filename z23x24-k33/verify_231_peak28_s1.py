"""Exclude peak >= 28 (q <= 2, s in {0, 1}) and peak 27 with a 7-column (s = 1) at weight 231."""
from argparse import ArgumentParser
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
from subprocess import run
from tempfile import TemporaryDirectory

from verify_225_parents import transpose
from verify_231_incidence import ROOT, compile_cpp, projections, reject
from verify_231_row_score import square_classes
from verify_232_large_marks import large_five_marks
from verify_232_small_marks import parents
from extend_eights import legal_supports


def batch_parents(binary, args, marks, jobs, bsize=512):
    batches = [marks[i:i + bsize] for i in range(0, len(marks), bsize)]
    def work(rows):
        out = run([binary, *map(str, args)], input=b'\n'.join(rows) + b'\n',
                  capture_output=True, check=True).stdout.splitlines()
        assert out.pop() == f'tested {len(rows)}'.encode(), out[-1:]
        return out
    kept = []
    with ThreadPoolExecutor(max_workers=jobs) as pool:
        for part in pool.map(work, batches):
            kept.extend(part)
    return kept


def controls(peak28_bin, sq224_bin):
    """Positive controls on witness-230 (23x24, 230 ones, peak 28) and witness-224 square."""
    rows = [s.strip() for s in (ROOT / 'z23x24-k33/witness-230.txt').read_text().splitlines() if s.strip()]
    cdeg = [sum(r[c] == '1' for r in rows) for c in range(24)]
    rscores = [sum(cdeg[c] - 7 for c in range(24) if rows[r][c] == '1') for r in range(23)]
    r_max = rscores.index(max(rscores))
    assert rscores[r_max] == 28
    cols = [c for c in range(24) if rows[r_max][c] == '1']
    blks = [sum((1 << j) for j, c in enumerate(cols) if rows[r][c] == '1') for r in range(23) if r != r_max]
    line = (' '.join(map(str, blks)) + '\n').encode()
    out = run([peak28_bin, '10', '230', '0', '0', '0', '0', '10', '0'],
              input=line, capture_output=True, check=True).stdout.splitlines()
    assert len(out) == 2 and out[0].startswith(b'parent 0 ') and out[1] == b'tested 1', out

    # Delete 1 column of deg 9 from witness-230 -> 221 ones; better: delete 1 row & 1 col of witness-240:
    # Delete 1 column of deg 10 from witness-240 (leaves 24x23, 230 ones) -> wait: use 23x23 witness-225 minus 1 entry = 224!
    w225 = [s.strip() for s in (ROOT / 'z23-k33/witness-225.txt').read_text().splitlines() if s.strip()]
    assert len(w225) == 23 and all(len(r) == 23 for r in w225)
    # Erase one 1-entry from a 10-row & 10-column to get a 224-one 23x23 square with all degs in {9, 10, 11}:
    M = [[1 if ch == '1' else 0 for ch in r] for r in w225]
    rdeg = [sum(r) for r in M]
    cdeg2 = [sum(M[r][c] for r in range(23)) for c in range(23)]
    erased = False
    for r in range(23):
        if rdeg[r] != 10:
            continue
        for c in range(23):
            if cdeg2[c] == 10 and M[r][c]:
                M[r][c] = 0
                erased = True
                break
        if erased:
            break
    assert erased and sum(sum(r) for r in M) == 224
    cdeg2 = [sum(M[r][c] for r in range(23)) for c in range(23)]
    rscores2 = [sum(cdeg2[c] - 7 for c in range(23) if M[r][c]) for r in range(23)]
    rm2 = rscores2.index(max(rscores2))
    assert rscores2[rm2] >= 28
    cols2 = [c for c in range(23) if M[rm2][c]]
    blks2 = [sum((1 << j) for j, c in enumerate(cols2) if M[r][c]) for r in range(23) if r != rm2]
    line2 = (' '.join(map(str, blks2)) + '\n').encode()
    out2 = run([sq224_bin, str(len(cols2)), str(rscores2[rm2])],
               input=line2, capture_output=True, check=True).stdout.splitlines()
    assert out2[-1] == b'tested 1' and any(x.startswith(b'parent 0 ') for x in out2[:-1]), out2
    print('Positive controls PASSED (peak28_ultra and sq224_s1_p27).', flush=True)


def main(jobs, part):
    with TemporaryDirectory() as folder:
        tmp = Path(folder)
        fives = compile_cpp(ROOT / 'z17x18-k33/fives.cpp', tmp, True)
        ten = compile_cpp(ROOT / 'z18-k33/ten_points.cpp', tmp, True)
        fams = compile_cpp(ROOT / 'z23x24-k33/projection_families.cpp', tmp, True)
        canon = compile_cpp(ROOT / 'z20x21-k33/canonical.cpp', tmp, True)
        border = compile_cpp(ROOT / 'z16x18-k33/borders.cpp', tmp)
        prp = compile_cpp(ROOT / 'z23x24-k33/peak_row_parents.cpp', tmp)
        peak28 = compile_cpp(ROOT / 'z23x24-k33/peak28_ultra.cpp', tmp)
        sq224 = compile_cpp(ROOT / 'z23x24-k33/sq224_s1_p27.cpp', tmp)

        controls(peak28, sq224)
        if part == 'controls':
            return

        if part in ('all', 'peak28_small'):
            for d, expected in [(7, 13), (8, 3433), (9, 85350), (10, 966436), (11, 13765)]:
                marks = projections(fives, ten, d, 22, 6 * d + 28, 8 if d == 7 else 7, 22)
                assert len(marks) == expected, (d, len(marks))
                for sevens in (1, 0):
                    if sevens == 1 and d == 7:
                        continue
                    kept = batch_parents(peak28, (d, 231, 0, 2, 3, sevens, 14, 1), marks, jobs)
                    print(f'[P>=28 small] d={d} s={sevens}: {len(kept)}/{expected} parents', flush=True)
                    if kept:
                        uniq = sorted({b' '.join(line.split()[2:]) for line in kept})
                        assert d == 10 and sevens == 0 and len(uniq) == 3
                        reject(border, ('inside', 10, 22, 14, 8, 14, 231, '--gain'), uniq, len(uniq), jobs)

        if part in ('all', 'peak28_large'):
            # s=0 large marks are already excluded by verify_231_four_eights.py; check s=1 (q=0..3):
            for d, marks in large_five_marks(fams, fives, ten, canon, max_short=8):
                if d <= 13:
                    keep = parents(prp, d, 231, 0, 3, marks, jobs, (23, 3, 1))
                    assert len(keep) == 0, (d, len(keep))
                    print(f'[P>=28 large] d={d} s=1: 0/{len(marks)} parents', flush=True)
                else:
                    assert d == 14 and len(marks) == 1
                    reject(border, ('either', 14, 22, 9, 8, 22, 224, '--gain'), marks, 1, jobs)

        if part in ('all', 's1_p27'):
            # Transpose of the 224-one 23x23 square (s=1, P=27): row degs in {9,10,11}, col degs in {8..11}, q<=3, peak>=28.
            # No-6-block marks: d=9 (load>=82), d=10 (load>=88), d=11 (load>=94) with loads in 7..10 and <=3 sevens.
            def filter_sq(marks, d):
                out = []
                for m in marks:
                    blks = list(map(int, m.split()))
                    loads = [sum((b >> j) & 1 for b in blks) for j in range(d)]
                    if max(loads) <= 10 and loads.count(7) <= 3:
                        out.append(m)
                return out

            for d, tot, exp in [(9, 82, 6687), (10, 88, 490119), (11, 94, 8524)]:
                raw = projections(fives, ten, d, 22, tot, 7, 10)
                marks = filter_sq(raw, d)
                assert len(marks) == exp, (d, len(marks))
                kept = batch_parents(sq224, (d, 28), marks, jobs)
                print(f'[P=27 s=1 sq224] d={d}: {len(kept)}/{exp} parents', flush=True)
                if kept:
                    uniq = sorted({b' '.join(line.split()[2:]) for line in kept})
                    assert d == 10 and len(uniq) == 1
                    classes, count = square_classes(border, canon, 10, uniq)
                    print(f'  Checking {count} weight-224 square completions ({len(classes)} classes) for 7-extensions...', flush=True)
                    for rep in classes:
                        cols = list(map(int, rep.split()))
                        for lines in (cols, transpose(cols)):
                            assert next(legal_supports(lines, 23, 7), None) is None
            # Also check 6-block marks at d=10 (216) and d=11 (21):
            for d, marks in large_five_marks(fams, fives, ten, canon, max_short=8):
                if d in (10, 11):
                    kept = batch_parents(sq224, (d, 28), marks, jobs)
                    assert len(kept) == 0, (d, len(kept))
                    print(f'[P=27 s=1 sq224 6-blocks] d={d}: 0/{len(marks)} parents', flush=True)


if __name__ == '__main__':
    parser = ArgumentParser(description=__doc__)
    parser.add_argument('--jobs', type=int, default=4)
    parser.add_argument('--part', choices=('all', 'peak28_small', 'peak28_large', 's1_p27', 'controls'), default='all')
    args = parser.parse_args()
    if not __debug__ or args.jobs < 1:
        parser.error('enable assertions and use a positive job count')
    main(args.jobs, args.part)
