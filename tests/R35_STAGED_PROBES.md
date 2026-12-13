# R35 results for staged frontier probes

We compared two macOS ARM64 Release builds on December 12, 2026. The
baseline was the local engine described in [R35 pipeline](R35_PIPELINE.md),
at `26823ec`. The updated engine was `6c171b4`. Both builds
used pass moves and random Reidemeister III. This comparison isolates the
additional frontier changes.

## What changed

For eligible open diagrams the evaluator can pause after 16,384 transitions
between the original 8,192 and 65,536 probes. It finishes the current
crossing before pausing. It checks the leader first. When the leader is at least
halfway through its order or within four crossings of halfway, it skips
the extra probes of the other candidates.
It compares the cost of the remaining cuts, growth in the number of states
and storage for coefficients. Deferred candidates keep their exact sums.
After the longer probe, the previous leader keeps a near tie within the
12% range of the growth correction only when it also has at most 12%
more live states. A larger layer retains the previous 5% tie threshold.

Each boundary row stores one winding term inline. Additional winding
counts use a sorted vector. The index scales mixed hashes to bucket
numbers by multiplication. When both smoothings give the same boundary,
the second can reuse the first live row after a full key comparison.
Cancelled rows are excluded. Changed keys are hashed in full. The crossing order,
protected moves, marked arcs, arithmetic and fallback rules are unchanged.

## Measurement

Each build ran three times with the same recorded seeds, 100 weighted
directions per curve, `--pass-moves --polynomial-method=auto --timeout=1`
and internal names. We alternated which build ran first. Group times are
medians of three sums. Polynomial time includes setup and all candidate
probes under one shared deadline per direction. CLI time also includes
startup, projection, simplification, naming and file output.

| Polynomial evaluation | Before s | After s | Speedup |
|---|---:|---:|---:|
| chr1190 rep09 | 1.695 | 1.581 | 1.07× |
| Other seven planar curves | 0.693 | 0.691 | 1.00× |
| All eight planar curves | 2.388 | 2.272 | 1.05× |

| CLI wall time | Before s | After s | Speedup |
|---|---:|---:|---:|
| chr1190 rep09 | 2.104 | 1.964 | 1.07× |
| Other seven planar curves | 1.791 | 1.797 | 1.00× |
| All eight planar curves | 3.852 | 3.791 | 1.02× |
| Five ray closures | 3.779 | 3.865 | 0.98× |
| All 13 cases | 7.679 | 7.727 | 0.99× |

The chr1190 polynomial phase used 6.7% less time. The other seven
planar curves together changed by less than 0.3%. The complete CLI
workload took 0.6% longer, with 86 ms more time in the five ray
closures. Those classical Jones runs bypass the adaptive scheduler.
These runs show no overall CLI speedup across all 13 cases.

## Selected chr1190 directions

The two right columns count transitions in all candidate sweeps in a
separate instrumented replay. They include work on candidates that lost.

| Direction | Before ms | After ms | Before transitions | After transitions |
|---|---:|---:|---:|---:|
| 3 | 81.83 | 72.55 | 1,266,250 | 1,141,452 |
| 41 | 57.92 | 23.04 | 845,142 | 331,316 |
| 46 | 72.23 | 70.25 | 1,079,764 | 1,079,764 |
| 57 | 60.52 | 57.66 | 915,174 | 915,174 |
| 64 | 12.46 | 12.44 | 161,402 | 161,402 |
| 72 | 67.03 | 66.21 | 1,070,424 | 1,070,424 |
| 73 | 62.33 | 38.62 | 1,010,998 | 622,840 |
| 97 | 5.97 | 7.02 | 60,118 | 78,662 |

The winning diagrams and their 17,138,608 transitions were unchanged.
Across all candidates the total fell from 23,395,842 to 21,809,974.
Direction 97 was the only one with more transitions. Median polynomial time
improved for 76 of 100 directions. The slowest updated direction by median
was 3 at 72.55 ms. Direction 3 still requires 1,099,926 transitions in
the winning diagram alone.

A separate experiment sampled live pairings to reorder independent
crossings of equal width. The cheaper variant saved less than 0.2% of
transitions on chr1190 and showed no elapsed-time gain. We retained
the established crossing order. The reduction in transitions comes
from spending less time on losing diagrams.

## Polynomial time by planar curve

| Curve | Before s | After s | Speedup |
|---|---:|---:|---:|
| chr1190 rep09 | 1.69492 | 1.58113 | 1.07× |
| chr0015 rep10 | 0.08619 | 0.08627 | 1.00× |
| chr0433 rep01 | 0.15162 | 0.14971 | 1.01× |
| chr2257 rep05 | 0.00214 | 0.00217 | 0.99× |
| chr2273 rep10 | 0.39905 | 0.39817 | 1.00× |
| Random 6 | 0.00011 | 0.00011 | 1.02× |
| Random 20 | 0.00047 | 0.00048 | 0.99× |
| Random 40 | 0.05489 | 0.05457 | 1.01× |

## Memory and verification

Three additional instrumented chr1190 runs per build counted scalar C++
allocations during polynomial evaluation. Median calls fell from 1,432,364
to 1,384,889. Cumulative allocated bytes fell from 615.04 to 549.99 MB.
Peak resident memory for the whole replay fell from 53.20 to 49.55 MB.

- Across 3,900 paired CLI projections, both builds completed with zero
  timeouts. All direction and distribution files matched byte
  for byte, including invariant strings, names and Gauss codes.
- The separate phase runs compared every result with its saved reference.
- The classification audit matched 5,016 stored values, including 1,137
  planar loop arrows, 1,137 DBC polynomials, 156 spherical arrows and
  2,586 over/under closures. This audit uses a ten-second limit and the
  historical inversion of A for closures. DBC and spherical results here
  measure correctness only.
- Across 4,000 randomized open and cyclic sweeps, exact output coefficients,
  per-layer state counts, coefficient storage and transition counts matched.

Follow the [pipeline replay instructions](R35_PIPELINE.md#reproduction)
using the two builds described above. Use a complete reference for the
phase harness and check all 100 statuses for every curve. The R35 cases
were used during development. Small differences can reflect system load.
These measurements do not bound runtime for other curves.
