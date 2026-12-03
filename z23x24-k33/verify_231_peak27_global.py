"""Replay all universal peak-27, s=0 mark exclusions at weight 231.

Uses the bit-sliced Tomita-MCS solver (peak27_mcs5.cpp) and borders.cpp to prove:
  - No d=8@27, no d=12@27 (hence m_12 <= 1 universally), c_max <= 11, q <= 2;
  - Universal column load caps: c=9 load <= 84 (c9_cap = 93), c=11 load <= 96 (c11_cap = 107);
  - Excluded d=9@27 multisets (9^9, 7 9^7 11, 8^2 9^6 11, 7 9^6 10^2, 8 9^7 10);
  - Excluded d=11@27 multisets (all a8=0, 7^3 9^8, 7^2 8^2 9^7, 7 8^4 9^6, 7 8^6 9^2 10^2,
    and with min_super=1: 7^2 8^3 9^5 10 and 7 8^5 9^4 10).
"""
from argparse import ArgumentParser
from concurrent.futures import ThreadPoolExecutor
from itertools import combinations_with_replacement
from pathlib import Path
from subprocess import run
from tempfile import TemporaryDirectory

from verify_231_incidence import ROOT, compile_cpp, projections, reject
from verify_232_large_marks import generate, lift, max_sixes
from verify_twelve_high import catalogue


def gen_exact(te_bin, args, seeds, allowed_lines, tmp, jobs, chunk_size=6):
    af = tmp / f'allow_{abs(hash((tuple(args), tuple(allowed_lines)))) & 0xffffffff}.txt'
    af.write_text('\n'.join(allowed_lines) + '\n')
    chunks = [seeds[i:i + chunk_size] for i in range(0, len(seeds), chunk_size)]
    def work(ch):
        return run([te_bin, *map(str, args), str(af)], input=b'\n'.join(ch) + b'\n',
                   capture_output=True, check=True).stdout.splitlines()
    with ThreadPoolExecutor(max_workers=jobs) as pool:
        parts = list(pool.map(work, chunks))
    return sorted({m for p in parts for m in p})


def sweep_mcs(mcs_bin, d, marks, expected, label, qlo, qhi, mc, mmc, jobs, min_super=0, bsize=1024):
    assert len(marks) == expected, (label, len(marks), expected)
    batches = [marks[i:i + bsize] for i in range(0, len(marks), bsize)]
    def work(rows):
        out = run([mcs_bin, str(d), '231', '27', str(qlo), str(qhi), '3',
                   str(mc), str(mmc), '12', '1', str(min_super)],
                  input=b'\n'.join(rows) + b'\n', capture_output=True, check=True).stdout.splitlines()
        assert out.pop() == f'tested {len(rows)}'.encode(), out[-1:]
        return out
    kept = []
    with ThreadPoolExecutor(max_workers=jobs) as pool:
        for part in pool.map(work, batches):
            kept.extend(part)
    assert len(kept) == 0, (label, len(kept))
    print(f'[{label}] excluded 0/{expected} parents.', flush=True)


def controls(mcs_bin):
    """Positive & negative controls for peak27_mcs5 (q=0, q=1 missing eight, and negative checks)."""
    rows = [s.strip() for s in (ROOT / 'z23x24-k33/witness-230.txt').read_text().splitlines() if s.strip()]
    cdeg = [sum(r[c] == '1' for r in rows) for c in range(24)]
    rscores = [sum(cdeg[c] - 7 for c in range(24) if rows[r][c] == '1') for r in range(23)]
    rm = rscores.index(max(rscores))
    cols = [c for c in range(24) if rows[rm][c] == '1']
    blks = [sum((1 << j) for j, c in enumerate(cols) if rows[r][c] == '1') for r in range(23) if r != rm]
    inp = (' '.join(map(str, blks)) + '\n').encode()
    # 1. Positive control (q=0): finds parent 0 on witness-230 peak row!
    out = run([mcs_bin, '10', '230', str(rscores[rm]), '0', '0', '0', '10', '10', '10', '0', '0'],
              input=inp, capture_output=True, check=True).stdout.splitlines()
    assert len(out) == 2 and out[0].startswith(b'parent 0 ') and out[1] == b'tested 1', out
    # 2. Positive control (q=1 missing 8-column): erase 1 entry from an unmarked 9-column -> finds parent 1!
    c9 = next(c for c in range(24) if cdeg[c] == 9 and rows[rm][c] == '0')
    r_del = next(r for r in range(23) if r != rm and rows[r][c9] == '1')
    M = [[1 if ch == '1' else 0 for ch in r] for r in rows]
    M[r_del][c9] = 0
    cdeg2 = [sum(M[r][c] for r in range(23)) for c in range(24)]
    pk2 = max(sum(cdeg2[c] - 7 for c in range(24) if M[r][c]) for r in range(23))
    out_q1 = run([mcs_bin, '10', '229', str(pk2), '1', '1', '0', '10', '10', '10', '0', '0'],
                 input=inp, capture_output=True, check=True).stdout.splitlines()
    assert len(out_q1) == 2 and out_q1[0].startswith(b'parent 1 ') and out_q1[1] == b'tested 1', out_q1
    # 3. Negative controls: min_super=1 when mmc=10 rejects; peak=27 on witness-230 rejects!
    out_neg1 = run([mcs_bin, '10', '230', str(rscores[rm]), '0', '0', '0', '10', '10', '10', '0', '1'],
                   input=inp, capture_output=True, check=True).stdout.splitlines()
    assert out_neg1 == [b'tested 1'], out_neg1
    out_neg2 = run([mcs_bin, '10', '230', '27', '0', '0', '0', '10', '10', '10', '0', '0'],
                   input=inp, capture_output=True, check=True).stdout.splitlines()
    assert out_neg2 == [b'tested 1'], out_neg2
    print('Positive & negative controls PASSED (peak27_mcs5: q=0, q=1, min_super=1, peak=27).', flush=True)


def main(jobs, part):
    with TemporaryDirectory() as folder:
        tmp = Path(folder)
        fives = compile_cpp(ROOT / 'z17x18-k33/fives.cpp', tmp, True)
        fams = compile_cpp(ROOT / 'z23x24-k33/projection_families.cpp', tmp, True)
        te = compile_cpp(ROOT / 'z23x24-k33/ten_points_exact.cpp', tmp, True)
        border = compile_cpp(ROOT / 'z16x18-k33/borders.cpp', tmp)
        mcs = compile_cpp(ROOT / 'z23x24-k33/peak27_mcs5.cpp', tmp)

        controls(mcs)
        if part == 'controls':
            return

        if part in ('all', 'd8'):
            # All three d=8@27 multisets (load 75; 6-block bound <= 72 so 0 five-blocks upward suffices).
            f8 = [b''] + catalogue(fives, 8, 1)
            for label, mult, exp, qlo, qhi, mc, mmc in [
                ('d8_96_10_11', '9 9 9 9 9 9 10 11', 5501, 0, 2, 12, 12),
                ('d8_8_93_104', '8 9 9 9 10 10 10 10', 25389, 0, 2, 11, 11),
                ('d8_95_103', '9 9 9 9 9 10 10 10', 9095, 0, 2, 11, 11),
            ]:
                marks = gen_exact(te, (11, 22, 75, 75, 8, 8), f8, [mult], tmp, jobs)
                sweep_mcs(mcs, 8, marks, exp, label, qlo, qhi, mc, mmc, jobs)

        if part in ('all', 'd12'):
            # All 6 d=12@27 multisets with a8 in {1, 2} (load 99, incl. all 6-block families).
            levels = {}
            for line in catalogue(fives, 11, 1):
                levels.setdefault((11, len(line.split())), []).append(line)
            assert max_sixes(12) == 4
            for k in range(7, 13):
                levels[12, k] = lift(fams, levels, 12, 5, k)
            base = [m for k in range(7, 13) for m in levels[12, k]]
            seeds12 = generate(fams, ('inflate', 12, 5, 11), base) + levels[12, 11] + levels[12, 12]
            assert len(seeds12) == 144
            for label, mult, exp, qlo, qhi, mc in [
                ('d12_1_7_4_0', '7 8 8 8 8 8 8 8 9 9 9 9', 6073, 1, 2, 10),
                ('d12_1_8_2_1', '7 8 8 8 8 8 8 8 8 9 9 10', 4537, 1, 2, 11),
                ('d12_1_9_0_2', '7 8 8 8 8 8 8 8 8 8 10 10', 201, 1, 2, 11),
                ('d12_2_5_5_0', '7 7 8 8 8 8 8 9 9 9 9 9', 12423, 2, 2, 10),
                ('d12_2_6_3_1', '7 7 8 8 8 8 8 8 9 9 9 10', 19168, 2, 2, 11),
                ('d12_2_7_1_2', '7 7 8 8 8 8 8 8 8 9 10 10', 4238, 2, 2, 11),
            ]:
                marks = gen_exact(te, (10, 22, 99, 99, 7, 12), seeds12, [mult], tmp, jobs)
                sweep_mcs(mcs, 12, marks, exp, label, qlo, qhi, mc, 11, jobs)

        if part in ('all', 'c9_cap'):
            # Universal c=9 load >= 85 (0 six-blocks by README L310; loads in 6..11, row_def <= 3).
            f9 = [b''] + catalogue(fives, 9, 1)
            ms = []
            for comb in combinations_with_replacement([6, 7, 8, 9, 10, 11], 9):
                if sum(comb) >= 85 and sum(max(0, 8 - x) for x in comb) <= 3:
                    ms.append(' '.join(map(str, comb)))
            marks = gen_exact(te, (11, 23, 85, 99, 6, 9), f9, ms, tmp, jobs)
            assert len(marks) == 58023, len(marks)
            for lines, tgt in [(22, 224), (23, 231)]:
                reject(border, ('inside', 9, 23, lines - 9, 8, 23, tgt, '--gain'), marks, 58023, jobs)

        if part in ('all', 'c11_cap'):
            # Universal c=11 load 97..98 (d_i >= 8, remaining 8 multisets outside verify_231_incidence.py).
            f11_5 = catalogue(fives, 11, 5)
            f11_3 = catalogue(fives, 11, 3)
            six11 = generate(fams, ('inflate', 11, 5, 5), f11_3)
            seeds11 = f11_5 + six11
            m_a = gen_exact(te, (11, 23, 97, 98, 7, 11), seeds11,
                            ['7 9 9 9 9 9 9 9 9 9 9', '7 9 9 9 9 9 9 9 9 9 10'], tmp, jobs)
            assert len(m_a) == 714, len(m_a)
            m_b = gen_exact(te, (11, 23, 97, 98, 7, 11), seeds11, [
                '8 8 8 9 9 9 9 9 9 9 10',
                '8 8 8 9 9 9 9 9 9 10 10',
                '8 8 8 9 9 9 9 9 9 9 11',
                '7 8 9 9 9 9 9 9 9 9 10',
                '7 8 9 9 9 9 9 9 9 10 10',
                '7 8 9 9 9 9 9 9 9 9 11',
            ], tmp, jobs)
            assert len(m_b) == 99469, len(m_b)
            all_c11 = sorted(set(m_a + m_b))
            for lines, tgt in [(22, 224), (23, 231)]:
                reject(border, ('inside', 11, 23, lines - 11, 8, 23, tgt, '--gain'), all_c11, len(all_c11), jobs)

        if part in ('all', 'd9'):
            # Excluded d=9@27 multisets (load 81, 0 six-blocks since 6-block bound <= 78).
            f9 = [b''] + catalogue(fives, 9, 1)
            for label, mult, exp, qlo, qhi, mc, mmc in [
                ('d9_99', '9 9 9 9 9 9 9 9 9', 11648, 0, 3, 10, 11),
                ('d9_7_97_11', '7 9 9 9 9 9 9 9 11', 56367, 1, 1, 12, 12),
                ('d9_82_96_11', '8 8 9 9 9 9 9 9 11', 463672, 1, 1, 12, 12),
                ('d9_7_96_102', '7 9 9 9 9 9 9 10 10', 336192, 1, 2, 11, 11),
                ('d9_8_97_10', '8 9 9 9 9 9 9 9 10', 430610, 1, 3, 11, 11),
            ]:
                marks = gen_exact(te, (11, 22, 81, 81, 7, 9), f9, [mult], tmp, jobs)
                sweep_mcs(mcs, 9, marks, exp, label, qlo, qhi, mc, mmc, jobs)

        if part in ('all', 'd11_a8_0', 'd11_other', 'd11_final'):
            f11_5 = catalogue(fives, 11, 5)
            f11_3 = catalogue(fives, 11, 3)
            six11 = generate(fams, ('inflate', 11, 5, 5), f11_3)
            seeds11 = f11_5 + six11

        if part in ('all', 'd11_a8_0'):
            for label, mult, exp, qlo, qhi, mc, mmc in [
                ('d11_86_95', '8 8 8 8 8 8 9 9 9 9 9', 177818, 0, 2, 10, 12),
                ('d11_89_10_11', '8 8 8 8 8 8 8 8 8 10 11', 3285, 0, 2, 12, 12),
                ('d11_88_92_11', '8 8 8 8 8 8 8 8 9 9 11', 43411, 0, 2, 12, 12),
                ('d11_88_91_102', '8 8 8 8 8 8 8 8 9 10 10', 59168, 0, 2, 11, 12),
                ('d11_87_93_10', '8 8 8 8 8 8 8 9 9 9 10', 292979, 0, 2, 11, 12),
            ]:
                marks = gen_exact(te, (11, 22, 93, 93, 8, 11), seeds11, [mult], tmp, jobs)
                sweep_mcs(mcs, 11, marks, exp, label, qlo, qhi, mc, mmc, jobs)

        if part in ('all', 'd11_other'):
            for label, mult, exp, qlo, qhi, mc, mmc in [
                ('d11_73_98', '7 7 7 9 9 9 9 9 9 9 9', 10326, 3, 3, 10, 11),
                ('d11_72_82_97', '7 7 8 8 9 9 9 9 9 9 9', 246786, 2, 3, 10, 11),
                ('d11_7_84_96', '7 8 8 8 8 9 9 9 9 9 9', 522256, 1, 2, 10, 11),
                ('d11_7_86_92_102', '7 8 8 8 8 8 8 9 9 10 10', 892560, 1, 1, 11, 11),
            ]:
                marks = gen_exact(te, (10, 22, 93, 93, 7, 11), seeds11, [mult], tmp, jobs)
                sweep_mcs(mcs, 11, marks, exp, label, qlo, qhi, mc, mmc, jobs)

        if part in ('all', 'd11_final'):
            # Final two sweeps closing P7, P8, P9 (with min_super=1, valid since P5 & P6 are already closed!):
            for label, mult, exp, qlo, qhi in [
                ('d11_2351_minsup1', '7 7 8 8 8 9 9 9 9 9 10', 1749192, 2, 2),
                ('d11_1541_minsup1', '7 8 8 8 8 8 9 9 9 9 10', 1687734, 1, 2),
            ]:
                marks = gen_exact(te, (10, 22, 93, 93, 7, 11), seeds11, [mult], tmp, jobs, chunk_size=4)
                sweep_mcs(mcs, 11, marks, exp, label, qlo, qhi, 11, 11, jobs, min_super=1, bsize=2048)


if __name__ == '__main__':
    parser = ArgumentParser(description=__doc__)
    parser.add_argument('--jobs', type=int, default=4)
    parser.add_argument('--part', choices=('all', 'd8', 'd12', 'c9_cap', 'c11_cap', 'd9',
                                           'd11_a8_0', 'd11_other', 'd11_final', 'controls'), default='all')
    args = parser.parse_args()
    if not __debug__ or args.jobs < 1:
        parser.error('enable assertions and use a positive job count')
    main(args.jobs, args.part)
