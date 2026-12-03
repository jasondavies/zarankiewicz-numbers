# Exact value $z(24,24;3,3) = 240$ and order-24 rectangular bounds

For matrices avoiding an all-ones 3 × 3, the cyclic witness and computer-verified exhaustions in this directory establish:

- **$z(24,24;3,3) = 240$** (exact),
- **$z(23,24;3,3) = 230$** (upper bound 232 proved below; exact exclusion of 232 and 231 in [`z23x24-k33`](../z23x24-k33/README.md)),
- **$220 \le z(22,24;3,3) \le 224$**,
- **$210 \le z(21,24;3,3) \le 216$**.

## Witness (240 ones on 24 × 24)

Index both coordinates modulo 24. In row $i$, put ones at $i+S$ for $S=\{0,1,2,3,5,8,11,13,17,18\}$. This gives the 10-regular, $K_{3,3}$-free binary matrix stored in [witness-240.txt](witness-240.txt) with 240 ones. Removing one, two, or three rows gives 230, 220, and 210 ones on 23 × 24, 22 × 24, and 21 × 24.

## Stage 1: Quick bounds ($z(23,24)\le234$, $z(24,24)\le243$)

Delete each column in turn. Every entry survives 23 deletions, giving $23w\le24\cdot225$ by the [23 × 23 result](../z23-k33/README.md). (As a sanity check, `verify_bounds.py` also confirms that the stored 225-one square has no six-point extension in either orientation. The bound $z(23,24)\le233$ in Stage 2 does not depend on this.)

A square with more than 240 ones has a row of degree at least eleven. Suppose all columns have degree at least ten, and mark eleven columns on that row. Each other row restricts to a block of size at most five (six common columns would require 60 ones, above the capacity $12+22\cdot2=56$). Each marked point occurs in at least nine of the 23 blocks, so their total size is at least 99. Enumerating the 21 compatible five-block families on eleven points with $m\ge7$ shows only $m=7$ admits $30-2m$ compatible four-blocks, and all 18 selections on those representatives have minimum point load 7 or 8 (none reaches 9). Hence every square above 240 has a line of degree at most nine in both orientations, giving
$$
z(24,24)\le \max\{240,z(23,24)+9\}\le243.
$$

Run `python3 verify_bounds.py` in this directory with C++20 and nauty installed to replay the cyclic construction, the extensions of the stored 225-one square, and the quick eleven-point obstruction. [Quick verifier](verify_bounds.py)

## Stage 2: Rectangular ladder ($z(21,24)\le216$, $z(22,24)\le224$, $z(23,24)\le233$, $z(24,24)\le242$)

1. **Excluding 217 on 21 × 24.** From $z(21,23;3,3)\le208$, every column has degree at least $217-208=9$ (exact column profile $9^{23}10^1$). No two rows share six columns ($6\cdot9=54>12+19\cdot2=50$). Since $21\cdot10=210<217$, some row has degree at least eleven; marking eleven of its columns yields 20 blocks of size at most five on eleven points with loads in $\{8,9\}$ and total load at least 88. No such projection exists, so $z(21,24;3,3)\le216$.
2. **Excluding 225 on 22 × 24.** From $z(21,24;3,3)\le216$ and $z(22,23;3,3)=216$, every row and column has degree at least nine, and column degrees lie in $[9,18]$. No two rows share six columns ($6\cdot9=54>12+20\cdot2=52$), forcing $d_r\le13$. Writing $W_r=\sum_{c\in r}(c_j-9)$, enumerating projections with loads in $[8,17]$ and excluding them with `borders` (after verifying zero 8-cliques) yields $W_r\le7$ for 9-rows (234 marks), $W_r\le5$ for 10-rows (81 marks), and $W_r\le1$ for rows of degree $\ge11$ (338 marks). On the column side, excluding 9 projections at load $\ge98$ (zero 8-cliques) proves every column of degree $c\ge11$ meets at least $c-9$ nine-rows. Exhausting all $214\times30$ degree-profile pairs with $K_{3,3}$ convexity and exact integer Farkas LP certificates leaves zero survivors, giving $z(22,24;3,3)\le224$.
3. **Excluding 234 on 23 × 24.** From $z(22,24;3,3)\le224$ and $z(23,23;3,3)=225$, every row has degree at least ten and every column has degree at least nine. By the eleven-point obstruction (zero 23-block projections on eleven points with loads in $[9,23]$ and total load $\ge99$), no column has degree at least eleven, forcing exact column profile $9^610^{18}$. Excluding all 388 row projections on eleven points with loads in $\{8,9\}$ and total load $\ge94$ (zero 8-cliques) forces every row of degree $\ge11$ to meet all six 9-columns and at most five 10-columns (hence degree 11). Since $23\cdot10=230<234$, at least four 11-rows share all six 9-columns, forming $K_{4,6}\supset K_{3,3}$. Thus $z(23,24;3,3)\le233$, and $z(24,24;3,3)\le\max\{240,233+9\}=242$.

Run `python3 verify_242.py --jobs 4` in this directory (with C++20, nauty, SciPy, and NumPy installed) to replay Stage 2 end-to-end. [Verifier for ≤ 242](verify_242.py)

## Stage 3: Excluding 233 on 23 × 24 ($z(23,24;3,3)\le232$)

At weight 233 on 23 rows × 24 columns, $z(22,24;3,3)\le224$ forces every row to have degree at least 9, and $z(23,23;3,3)=225$ forces every column to have degree at least 8.

1. **Large shared blocks (exact integer Farkas certification).**
   - *Column side (23 remaining columns, row degrees $\ge9$):* any $s$ shared rows satisfy $9s\le2s+44\implies s\le6$. A 6-block has total load $\le50$ and contains at least four 9-rows. Multi-six-block loads are at most 84 ($d=10$) and 97 ($d=11$); see below. For 1-six-block projections (every triple of points covered at most once among the 23 blocks since the marked column already contains all $d$ points), exact integer Farkas certificates prove load $\le75$ ($d=8$), $\le81$ ($d=9$), $\le91$ ($d=10$), and $\le97$ ($d=11$).
   - *Row side (22 remaining rows, column degrees $\ge8$):* any $s$ shared columns satisfy $8s\le2s+42\implies s\le7$. A 6-block has total load $\le48$ (forcing $2k_8+k_9\ge6$), and a 7-block has total load 49 (forcing $k_8\ge7$). Multi-large-block loads are at most 82 ($d=10$) and 94 ($d=11$); see below. Exact integer Farkas certificates prove 1-six-block loads $\le78$ ($d=9$), $\le88$ ($d=10$), and $\le94$ ($d=11$, loads $\ge7$), and 1-seven-block loads $\le78$ ($d=9$), $\le88$ ($d=10$), and $\le94$ ($d=11$, unrestricted remaining block sizes). For a 1-six-block 11-row with $k_8=0$ (all point loads $\ge8$), $\sum_{p\in B}\mathrm{load}(p)=48$ forces every remaining block to hit exactly two points of $B$, so each $p\in B$ lies in 7 blocks whose remaining parts cover disjoint pairs of the 5 outside points; using $2t-3\le\binom{t}{2}$ gives $2\sum_{b\ni p} t_b\le10+21=31\implies\sum_{b\ni p} t_b\le15$, and summing over $p\in B$ gives total load $\le48+45=93$.
   - *Two six-blocks at $d=11$:* two six-blocks $B_1,B_2$ meet in at most two points. Sharing one point, they cover all eleven, giving load at most $50+50-8=92$ on a column ($48+48-7=89$ on a row). Sharing the two points of $I$, let $U=B_1\cup B_2$ (ten points), let $r_0$ be the eleventh, lying in $a$ blocks, and let $t_b=|b\cap U|\le4$ for each other block $b$. On a column, $\sum_b|b\cap B_i|\le42$ and $\sum_b|b\cap I|\ge12$, so $\sum_b t_b\le72$, and the blocks through $r_0$ use distinct pairs of $U$, so $\sum_{b\ni r_0}\binom{t_b}{2}\le45$. As $\binom{t}{2}\ge3t-6$ for $0\le t\le4$, the blocks through $r_0$ give $\sum_{b\ni r_0}t_b\le15+2a$ and the other $21-a$ give at most $4(21-a)$, so the load $12+\sum_bt_b+a$ is at most $12+\min(72+a,99-a)\le97$. On a row the same steps give $12+\min(70+a,95-a)\le94$. A six-block and a seven-block give at most $48+49-14=83$. These are exactly the values the linear programs below assume for $d=11$ lines with a large block.

2. **No-6-block mark exclusions (`small_points` / `ten_points` + `compatible_groups` + `borders`).**
   - *Column side (`inside p 23 (23-p) 9 23 233 --gain`, zero 8-cliques on $p\ge9$):*
     - `8pt/23blk/loads 8..23/total>=79`: 721 marks $\implies C_8\le78$.
     - `9pt/23blk/loads 8..23/total>=86`: 1,217 marks $\implies C_9\le85$.
     - `10pt/23blk/loads 8..23/total>=92`: 26,435 marks $\implies C_{10}\le91$.
     - `11pt/23blk/loads 8..23/total>=98`: 1,193 marks $\implies C_{11}\le97$.
     - `11pt/23blk/loads 8..9/total>=97`: 6,034 marks $\implies$ every $d\ge11$ column meets at least $d-8$ nine-rows.
     - `11pt/23blk/loads = 8^3 9^7 10^1`: 68,645 marks $\implies$ every 11-subset with 3 nine-rows has load $\le96$.
   - *Row side (`inside p 22 (24-p) 8 22 233 --gain`):*
     - `9pt/22blk/loads 7..22/total>=83`: 699 marks $\implies R_9\le82$.
     - `10pt/22blk/loads 7..22/total>=89`: 1,687 marks $\implies R_{10}\le88$.
     - `10pt/22blk/loads in {7^1 9^9, 8^2 9^8}` (including 0 five-blocks): 25,141 marks $\implies$ every 10-row satisfies $2k_8+k_9\ge3$ (no 6-block/7-block can occur with $2k_8+k_9\le2$).
     - `10pt/22blk/loads = 8^3 9^6 10^1` (including 0 five-blocks): 129,226 marks $\implies$ every 10-row with $k_8=0,k_9=3$ has load $\le87$ (no 6-block/7-block since $2k_8+k_9=3<6$).
     - `11pt/22blk/loads 7..22/total>=94`: 13,765 marks (zero 7-cliques) $\implies$ every no-6-block 11-subset has load $\le93$, extending by averaging over 11-subsets to all rows of degree $d\ge12$.
3. **Global exact integer Farkas certification.** For every arithmetically valid triple $(m_9,n_8,n_9)$ (all 5,692 triples; row degrees up to $\min(24,13+m_9)$ from the row excess, and column degrees up to $\min(23,3+2n_8+n_9,m_9+8)$ from the column excess and the nine-row count of long columns, or 10 if $m_9\le2$; with $K_{3,3}$-free triple bounds and pair bounds $6\binom{n_8}{2},6\binom{n_9}{2},6\binom{n_8+n_9}{2},7\binom{m_9}{2}$), exact integer Farkas duals certify the coupled two-sided degree-load LP infeasible. Hence $z(23,24;3,3)\le232$.

Run `python3 verify_232.py --jobs 4` in this directory to replay Stage 3 end-to-end. [Verifier for ≤ 232](verify_232.py)

## Stage 4: Excluding 241 on 24 × 24 ($z(24,24;3,3)=240$)

At weight 241 on 24 × 24, $z(23,24;3,3)\le232$ forces every row and column to have degree at least $241-232=9$. Any $s$ columns shared by two rows satisfy $9s\le2s+44\implies s\le6$, and any 6-block has load $\le50$ (containing at least four 9-lines, with $2k+z_{10}\ge10$ and $\sum_{c\ge12}z_c\le d-6$). Multi-six-block loads are at most 84 ($d=10$) and 97 ($d=11$), as at 233.

1. **Exact 1-six-block bounds:** exact integer Farkas certification proves $d=9\le81$, $d=10\le91$, and $d=11\le97$.
2. **No-6-block mark exclusions (`ten_points` + zero 8-cliques + `borders` with `high = 23` at weight 241):**
   - `9pt/23blk/loads 8..23/total>=86`: 1,217 marks excluded $\implies L_9\le85$.
   - `10pt/23blk/loads 8..23/total>=92`: 26,435 marks excluded $\implies L_{10}\le91$.
   - `11pt/23blk/loads 8..23/total>=98`: 1,193 marks excluded $\implies L_{11}\le97$.
   - `11pt/23blk/loads 8..9/total>=97`: 6,034 marks excluded $\implies$ every line of degree $d\ge11$ meets at least $d-8$ nine-lines. Since $24\cdot10=240<241$, both sides contain a line of degree $\ge11$, forcing $3\le m_9,n_9\le23$.
   - `11pt/23blk/loads = 8^3 9^7 10^1`: 68,645 marks excluded $\implies$ every 11-subset with 3 nine-lines has load $\le96$ (and dropping $d-11$ nine-lines from any $d$-line with $k=d-8$ gives load $\le96+8(d-11)$).
3. **Global exact integer Farkas certification.** For every pair $(m_9,n_9)$ with $3\le m_9\le n_9\le23$ (231 pairs, degrees up to 24), exact integer Farkas duals certify the coupled two-sided incidence LP infeasible at weight 241. Together with [witness-240.txt](witness-240.txt), this establishes **$z(24,24;3,3)=240$**.

Run `python3 verify_240.py --jobs 4` in this directory to replay Stage 4 end-to-end. [Verifier for = 240](verify_240.py)
