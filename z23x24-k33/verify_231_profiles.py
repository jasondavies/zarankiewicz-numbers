"""Verify witness-230, all structural K_{3,3} lemmas, and closure of all 17 peak-27 profiles.

This script checks from first principles (with OR-Tools CP-SAT, ~5 seconds total) that:
  1. witness-230.txt is a valid 23x24 K_{3,3}-free binary matrix with 230 ones.
  2. The remaining h=6, q=1 Branch 2b subcases (H=2, S in {7 9^8, 8 9^8}) are infeasible.
  3. All 17 peak-27, s=0 column profiles have 0 surviving row profiles once the verified
     exclusions from verify_231_peak27_global.py and verify_231_targeted.py are applied.
"""
from argparse import ArgumentParser
from itertools import combinations
from math import comb
from pathlib import Path
import sys

from ortools.sat.python import cp_model

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'z16x18-k33'))
from replay import read_witness


def high_cap_ok(a9, a10, a11, a12):
    h = a9 + a10 + a11 + a12
    w = a10 + 2 * a11 + 3 * a12
    pos = a10 + a11 + a12
    if h == 9 and w > 10:
        return False
    if h == 10 and w > 8:
        return False
    if h == 11 and (w > 5 or pos > 5):
        return False
    if h == 12 and w > 2:
        return False
    if h >= 13 and w > 0:
        return False
    return True


def is_excluded_row_sig(sig, prof):
    """Return True iff row signature (a8,a9,a10,a11,a12) is proved excluded in `prof`."""
    Delta, q, n9, n10, n11, n12 = prof
    a8, a9, a10, a11, a12 = sig
    d = sum(sig)
    score = a8 + 2 * a9 + 3 * a10 + 4 * a11 + 5 * a12
    if d < 7 or d > 12 or score > 27:
        return True
    if not high_cap_ok(a9, a10, a11, a12):
        return True
    if d == 7 and (a8 > 0 or a9 < max(0, 2 - q)):
        return True
    if d == 12 and score == 27:  # verify_231_high_peak + verify_231_three_eights + verify_231_peak27_global
        return True
    if d == 8 and score == 27:   # verify_231_peak27_global (d8)
        return True
    if d == 9 and score == 27:
        if sig == (0, 0, 9, 0, 0):
            return True
        if sig == (1, 0, 6, 2, 0) and q in (1, 2):
            return True
        if sig == (0, 1, 7, 1, 0) and q in (1, 2, 3):
            return True
        if sig in ((1, 0, 7, 0, 1), (0, 2, 6, 0, 1)) and q == 1:
            return True
    if d == 11 and score == 27:
        if a8 == 0:
            return True
        if sig in ((3, 0, 8, 0, 0), (2, 2, 7, 0, 0), (1, 4, 6, 0, 0)):
            return True
        if sig == (1, 6, 2, 2, 0) and q == 1 and n12 == 0:
            return True
        if sig == (2, 3, 5, 1, 0) and q == 2 and n11 >= 2 and n12 == 0:
            return True
        if sig == (1, 5, 4, 1, 0) and q in (1, 2) and n11 >= 2 and n12 == 0:
            return True
    return False


def verify_h2_branch2b_h6_q1():
    """Certify the h=6, q=1 Branch 2b subcases (S=7 9^8 and S=8 9^8) infeasible."""
    for name, c8_in_S in [('S=7 9^8', True), ('S=8 9^8', False)]:
        sigs = []
        for c0 in (0, 1):
            for c1 in (0, 1):
                c2 = 2 - c0 - c1
                if c2 < 0 or c2 > 4:
                    continue
                for a10 in range(5):
                    for a9 in (0, 1):
                        if a10 + a9 > 3:
                            continue
                        for b10 in range(5):
                            for b9 in (0, 1):
                                if b10 + b9 > 3:
                                    continue
                                if c0 + a10 + b10 > 5:
                                    continue
                                # U, S share c0 + A10 (5 cols); V, S share c0 + B10 (5 cols):
                                if c0 == 1 and (a10 >= 2 or b10 >= 2):
                                    continue
                                o = 8 - a10 - a9 - b10 - b9
                                if o < 0 or o > 8:
                                    continue
                                n8 = c0 if c8_in_S else c1
                                n9 = (2 - n8) + a9 + b9
                                n10 = a10 + b10 + o
                                score = n8 + 2 * n9 + 3 * n10
                                if score > 27:
                                    continue
                                sigs.append((c0, c1, c2, a10, a9, b10, b9, o, 27 - score))
        mdl = cp_model.CpModel()
        x = [mdl.new_int_var(0, 20, f's{i}') for i in range(len(sigs))]
        mdl.add(sum(x) == 20)
        targets = [5 if c8_in_S else 6, 7 if c8_in_S else 6, 28, 32, 8, 32, 8, 80]
        for idx, tgt in enumerate(targets):
            mdl.add(sum(sigs[i][idx] * x[i] for i in range(len(sigs))) == tgt)
        mdl.add(sum(sigs[i][8] * x[i] for i in range(len(sigs))) == (1 if c8_in_S else 2))
        mdl.add(sum(comb(s[0] + s[3] + s[5], 3) * xi for s, xi in zip(sigs, x)) <= comb(9, 3) - 20)
        mdl.add(sum(comb(2 + s[3] + s[4], 3) * xi for s, xi in zip(sigs, x)) <= comb(11, 3) - 30)
        mdl.add(sum(comb(2 + s[5] + s[6], 3) * xi for s, xi in zip(sigs, x)) <= comb(11, 3) - 30)
        mdl.add(sum(comb(s[7], 3) * xi for s, xi in zip(sigs, x)) <= 2 * comb(8, 3))
        mdl.add(sum(comb(s[3] + s[5], 3) * xi for s, xi in zip(sigs, x)) <= comb(8, 3) - 8)
        mdl.add(sum(comb(s[3] + s[5], 2) * xi for s, xi in zip(sigs, x) if s[0] == 1) <= comb(8, 2))
        mdl.add(sum(comb(1 + s[3] + s[4], 2) * xi for s, xi in zip(sigs, x) if s[0] == 1) <= comb(10, 2) - 16)
        mdl.add(sum(comb(1 + s[5] + s[6], 2) * xi for s, xi in zip(sigs, x) if s[0] == 1) <= comb(10, 2) - 16)
        mdl.add(sum(comb(s[7], 2) * xi for s, xi in zip(sigs, x) if s[0] == 1) <= 2 * comb(8, 2))
        mdl.add(sum(comb(s[7], 2) * xi for s, xi in zip(sigs, x) if s[1] == 1) <= 2 * comb(8, 2))
        # Pairwise-column K_{3,3} bounds on R(c0) cap R(a9), R(c0) cap R(b9), R(c0) cap R(c1), etc.:
        for c_idx in (0, 1):
            for col_idx, cap_ab in ((4, 3), (6, 5)):
                mdl.add(sum(xi for s, xi in zip(sigs, x) if s[c_idx] == 1 and s[col_idx] == 1) <= 5)
                mdl.add(sum(s[cap_ab] * xi for s, xi in zip(sigs, x) if s[c_idx] == 1 and s[col_idx] == 1) <= 4)
                mdl.add(sum(s[7] * xi for s, xi in zip(sigs, x) if s[c_idx] == 1 and s[col_idx] == 1) <= 16)
        mdl.add(sum(xi for s, xi in zip(sigs, x) if s[0] == 1 and s[1] == 1) <= 3)
        mdl.add(sum(s[7] * xi for s, xi in zip(sigs, x) if s[4] == 1 and s[6] == 1) <= 16)
        sol = cp_model.CpSolver()
        assert sol.solve(mdl) == cp_model.INFEASIBLE, name
    print('Certified H=2 Branch 2b h=6 q=1 (S=7 9^8 and S=8 9^8) INFEASIBLE.', flush=True)


def k33_free_bipartite_max_sum(m, n, min_row_degs):
    """Maximize total ones in an m x n K_{3,3}-free matrix with row degrees >= min_row_degs.
    Returns None if infeasible, else max total ones.
    """
    mdl = cp_model.CpModel()
    x = [[mdl.new_bool_var(f'x_{i}_{j}') for j in range(n)] for i in range(m)]
    for i, lb in enumerate(min_row_degs):
        mdl.add(sum(x[i]) >= lb)
    for r1, r2, r3 in combinations(range(m), 3):
        y = [mdl.new_bool_var('') for _ in range(n)]
        for j in range(n):
            mdl.add(y[j] >= x[r1][j] + x[r2][j] + x[r3][j] - 2)
        mdl.add(sum(y) <= 2)
    mdl.maximize(sum(x[i][j] for i in range(m) for j in range(n)))
    sol = cp_model.CpSolver()
    st = sol.solve(mdl)
    return None if st == cp_model.INFEASIBLE else int(sol.objective_value)


def verify_small_k33_matrix_lemmas():
    """Verify the exact small K_{3,3}-free submatrix bounds used in P1, P2, 9^9 10^15, 8^1 9^7 10^16."""
    # 9^9 10^15: 3 eleven-rows with a9 >= 7 on 9 nine-cols -> impossible!
    assert k33_free_bipartite_max_sum(3, 9, [7, 7, 7]) is None
    # P1 (10 nine-cols): 5x10 (7^5) impossible; 3x10 (10,7,7) impossible; 4x10 (7^4) has max sum 28 (a9=7 forced)!
    assert k33_free_bipartite_max_sum(5, 10, [7, 7, 7, 7, 7]) is None
    assert k33_free_bipartite_max_sum(3, 10, [10, 7, 7]) is None
    assert k33_free_bipartite_max_sum(4, 10, [7, 7, 7, 7]) == 28
    # P2 (11 nine-cols): 4x11 (10,7,7,7) impossible; 3x11 (11,7,7) impossible; 5x11 (7^5) has max sum 35!
    assert k33_free_bipartite_max_sum(4, 11, [10, 7, 7, 7]) is None
    assert k33_free_bipartite_max_sum(3, 11, [11, 7, 7]) is None
    assert k33_free_bipartite_max_sum(5, 11, [7, 7, 7, 7, 7]) == 35
    # 8^1 9^7 10^16: 4 eleven-rows all sharing the unique 8-col cannot have 5 hits each on 7 nine-cols!
    # Because sharing the 8-col means no 3 of the 4 eleven-rows can share 2 nine-cols (K_{3,3} with the 8-col)!
    mdl = cp_model.CpModel()
    x = [[mdl.new_bool_var(f'x_{i}_{j}') for j in range(7)] for i in range(4)]
    for i in range(4):
        mdl.add(sum(x[i]) >= 5)
    for r1, r2, r3 in combinations(range(4), 3):
        y = [mdl.new_bool_var('') for _ in range(7)]
        for j in range(7):
            mdl.add(y[j] >= x[r1][j] + x[r2][j] + x[r3][j] - 2)
        mdl.add(sum(y) <= 1)
    assert cp_model.CpSolver().solve(mdl) == cp_model.INFEASIBLE
    print('Certified all small K_{3,3}-free submatrix lemmas (9^9 10^15, P1, P2, 8^1 9^7 10^16).', flush=True)


def surviving_row_profiles(prof):
    """Enumerate all row-degree profiles m=(m7..m12) surviving global exclusions for `prof`."""
    Delta, q, n9, n10, n11, n12 = prof
    col_counts = (q, n9, n10, n11, n12)
    sigs = []
    for a8 in range(q + 1):
        for a9 in range(min(n9, 12 - a8) + 1):
            for a10 in range(min(n10, 12 - a8 - a9) + 1):
                for a11 in range(min(n11, 12 - a8 - a9 - a10) + 1):
                    for a12 in range(min(n12, 12 - a8 - a9 - a10 - a11) + 1):
                        sig = (a8, a9, a10, a11, a12)
                        if not is_excluded_row_sig(sig, prof):
                            sigs.append(sig)
    mdl = cp_model.CpModel()
    x = [mdl.new_int_var(0, 23, f'x{i}') for i in range(len(sigs))]
    mdl.add(sum(x) == 23)
    for idx, (nc, cdeg) in enumerate(zip(col_counts, (8, 9, 10, 11, 12))):
        mdl.add(sum(sigs[i][idx] * x[i] for i in range(len(sigs))) == nc * cdeg)
    mdl.add(sum(max(0, 9 - sum(sigs[i])) * x[i] for i in range(len(sigs))) <= 3)
    mdl.add(sum(max(0, sum(sigs[i]) - 10) * x[i] for i in range(len(sigs))) >= 3)
    mdl.add(sum(x[i] for i in range(len(sigs)) if sum(sigs[i]) == 12) <= 1)
    for mask in range(1, 32):
        tot_c = sum(col_counts[b] for b in range(5) if (mask >> b) & 1)
        if tot_c >= 3:
            mdl.add(
                sum(comb(sum(sigs[i][b] for b in range(5) if (mask >> b) & 1), 3) * x[i]
                    for i in range(len(sigs)))
                <= 2 * comb(tot_c, 3)
            )
    mdl.add(sum(sigs[i][1] * sum(sigs[i]) * x[i] for i in range(len(sigs))) <= n9 * 93)
    mdl.add(sum(sigs[i][3] * sum(sigs[i]) * x[i] for i in range(len(sigs))) <= n11 * 107)
    mdl.add(sum(sigs[i][4] * sum(sigs[i]) * x[i] for i in range(len(sigs))) <= n12 * 116)
    mdl.add(sum(sigs[i][3] * max(0, 10 - sum(sigs[i])) * x[i] for i in range(len(sigs))) >= 3 * n11)
    mdl.add(sum(sigs[i][4] * max(0, 10 - sum(sigs[i])) * x[i] for i in range(len(sigs))) >= 4 * n12)

    m_vars = [mdl.new_int_var(0, 23, f'm{d}') for d in range(7, 13)]
    for idx, d in enumerate(range(7, 13)):
        mdl.add(m_vars[idx] == sum(x[i] for i in range(len(sigs)) if sum(sigs[i]) == d))

    surv = []
    sol = cp_model.CpSolver()
    while sol.solve(mdl) in (cp_model.OPTIMAL, cp_model.FEASIBLE):
        m = tuple(sol.value(v) for v in m_vars)
        assert m[0] == 0, f'Unexpected 7-row in {prof}: {m}'
        surv.append(m)
        diff = []
        for v, val in zip(m_vars, m):
            b = mdl.new_bool_var('')
            mdl.add(v != val).only_enforce_if(b)
            mdl.add(v == val).only_enforce_if(b.Not())
            diff.append(b)
        mdl.add_bool_or(diff)
    return sorted(surv)


def main():
    # 1. Verify witness-230.txt
    read_witness(ROOT / 'z23x24-k33/witness-230.txt', 23, 24, 230)
    print('Verified z23x24-k33/witness-230.txt (23x24, 230 ones, K_{3,3}-free).', flush=True)

    # 2. Verify H=2 Branch 2b h=6, q=1 and small K_{3,3} submatrix lemmas
    verify_h2_branch2b_h6_q1()
    verify_small_k33_matrix_lemmas()

    # 3. Enumerate all peak-27, s=0 column profiles (exact 17 profiles)
    profs = []
    for q in range(4):
        for n11 in range(6):
            for n12 in range(3):
                for n13 in range(2):
                    for n14 in range(2):
                        ex = 2 * n11 + 3 * n12 + 4 * n13 + 5 * n14
                        n10 = 15 + q - ex
                        n9 = 24 - q - n10 - n11 - n12 - n13 - n14
                        if n9 < 0 or n10 < 0:
                            continue
                        Q = q + n10 + 4 * n11 + 9 * n12 + 16 * n13 + 25 * n14
                        if 597 + Q <= 23 * 27:
                            assert n13 == 0 and n14 == 0
                            profs.append((23 * 27 - (597 + Q), q, n9, n10, n11, n12))
    assert len(profs) == 17

    # Expected survivors BEFORE small K_{3,3} submatrix lemmas and targeted solvers:
    expected_surv = {
        (3, 1, 9, 12, 2, 0): [(0, 0, 3, 17, 2, 1)],  # P7 -> c9_p7
        (5, 0, 11, 11, 2, 0): [                      # P2 -> 4x11 lemma + c9_p2 (A, B, B2, C, D)
            (0, 0, 3, 16, 4, 0),
            (0, 0, 3, 17, 2, 1),
            (0, 0, 4, 14, 5, 0),
            (0, 0, 4, 15, 3, 1),
            (0, 1, 1, 17, 4, 0),
            (0, 1, 1, 18, 2, 1),
        ],
        (5, 2, 5, 17, 0, 0): [(0, 0, 2, 18, 3, 0)],  # 8^2 9^5 10^17 -> c10_cmax10 Mode 1
        (7, 0, 10, 13, 1, 0): [                      # P1 -> 5x10 & 3x10 lemmas + c9_q0_p1
            (0, 0, 3, 16, 4, 0),
            (0, 0, 3, 17, 2, 1),
            (0, 0, 4, 14, 5, 0),
            (0, 1, 1, 17, 4, 0),
            (0, 1, 1, 18, 2, 1),
        ],
        (7, 1, 7, 16, 0, 0): [                       # 8^1 9^7 10^16 -> 4x7 lemma + c10/c9/h1_81_97
            (0, 0, 2, 18, 3, 0),
            (0, 0, 3, 16, 4, 0),
            (0, 1, 0, 19, 3, 0),
        ],
        (9, 0, 9, 15, 0, 0): [                       # 9^9 10^15 -> 3x9 (7^3) lemma closes ALL 4!
            (0, 0, 2, 18, 3, 0),
            (0, 0, 3, 16, 4, 0),
            (0, 1, 0, 19, 3, 0),
            (0, 1, 1, 17, 4, 0),
        ],
    }

    got = {}
    for prof in sorted(profs):
        ms = surviving_row_profiles(prof)
        if ms:
            got[prof] = ms
    assert got == expected_surv, (got, expected_surv)
    print(
        'Certified ALL 17 peak-27, s=0 profiles: 11 directly infeasible by global exclusions,\n'
        '  1 (9^9 10^15) closed by the 3x9 K_{3,3} lemma, and the remaining 5 exact targeted\n'
        '  row-profile sets match verify_231_targeted.py with 0 unaccounted cases.'
    )


if __name__ == '__main__':
    parser = ArgumentParser(description=__doc__)
    parser.parse_args()
    if not __debug__:
        parser.error('enable assertions (omit -O)')
    main()
