# R35 holdout validation of staged frontier probes

**Keep the full changes for difficult knotoids and freeze the scheduler.**
The high-crossing panel benefited in both geometries. The broad panel
showed little change on most curves. Avoid treating the chr1190 speedup
as representative of all chains.

Across 5,376 open evaluations the baseline, storage and full builds took
142.460, 141.525 and 138.847 seconds including unsuccessful attempts.
The full build used 2.54% less polynomial time than baseline. On the
5,275 common solves it used 39.552 versus 41.187 seconds, a 3.97%
reduction. These totals combine deliberately different panels.

The gain was concentrated. Combining the two open modes per curve, the
full build was faster on 28 of 72 curves. Of the 44 slower curves, 38
added less than 1 ms across all their directions. The largest increase
was 1.37 ms per curve. Two traces, chr1315 and chr3670, accounted for
about 62% of the aggregate saving. The broad planar maximum increased
on the first pass. Three extra paired runs on its slowest direction
(chr1315 direction 7) gave a baseline median of 937 ms and a full
median of 909 ms. We kept the original observations in the tables.

The changes recovered three open evaluations and lost none. Most of the
hard timeouts remain. The sample supports a targeted benefit on difficult
inputs. It is too small to predict a population-wide change in timeout
rates. DBC and ray-closure completion did not improve. In particular,
DBC exhausted available state space on 22 of 24 stress directions.

## Sampling and builds

This test asks whether changes developed on [the original R35 sample](R35_STAGED_PROBES.md)
transfer to different curves. All three builds used protected pass moves,
the standard 3D reduction, random Reidemeister III and the same one-second
polynomial deadline. The engine was frozen before sampling.

- **Baseline** (`26823ec`) is the [pipeline engine](R35_PIPELINE.md) immediately
  before the staged probes. It includes the earlier optimizations on top of
  `9d9c81b`. A checkout of that commit alone gives a different baseline.
- **Storage** (`d0fb515`) adds the inline winding row, consumed-page reuse, boundary
  indexing and identical-smoothing lookup changes, with the original
  ordering, scoring and candidate scheduler.
- **Full** (`6c171b4`) also adds the cost of remaining cuts, staged candidate probes
  and the revised tie rule. The crossing order within each diagram stays
  fixed. Ray closures and DBC bypass the adaptive scheduler, so these
  controls compare baseline and full only.

The broad panel includes 48 distinct Bintu traces, 12 per perturbation
radius of 150, 500, 800 and 1,000 nm, plus 12 Arsuaga random chains,
four each of lengths 20, 30 and 40. We excluded all variants of the five
original Bintu trace IDs and one trace used to check the benchmark harness.
Each selected Bintu trace uses one randomly chosen replicate. The broad
sample is balanced by design and does not estimate the prevalence of
difficult curves in the full R35 analysis.

For a separate stress test, we used one 1,000 nm replicate from each of
the other 183 traces. We ranked them by the sum of planar crossings after
ordinary simplification on six independent pilot directions. We took the
top 12 without using any polynomial timings or outcomes. No pilot
direction contributed to the reported timings.

The 72 distinct curves and 2,688 fresh uniform spherical directions
were disjoint from the tuning sample. The same directions were reused
across builds and modes. Each broad curve used 40 directions for planar
loop arrow and spherical arrow, the first 20 for ray-closure Jones and
the first four for planar DBC. Stress curves used 24, 10 and two,
respectively. We used one timed observation per build per projection.
For open and DBC runs the build order rotated through all permutations
by curve within each panel. The corrected ray runs alternated build order
by curve. The measurement used macOS ARM64 Release builds and isolated
input copies. Background workload and small timing differences can
affect which side of the deadline a projection lands on.

Polynomial time starts after projection and simplification. It includes
ordering, probes, any fallback and construction of the DBC lift. The
DBC evaluator starts its deadline inside the lifted evaluation. All
attempts contribute their measured time, including failures. Quantiles
use nearest ranks on directions completed by every build within a mode.
A timeout is a deadline exception. A DBC resource failure means that
the frontier exceeded its budget and the lift was too large for the
exhaustive fallback's machine-word state mask. The CLI's generic error
handler can label both conditions as timeouts.

## Polynomial time and completion

Each time is the sum of the measured polynomial seconds across the same
directions. Lower is faster. A dash indicates a control that bypasses the
new scheduler. Counts in the last two columns are unresolved attempts.
They are deadline expirations except in DBC, where they are resource
failures. Storage counts are reported separately below.

| Panel | Mode | Attempts | Baseline s | Storage s | Full s | Baseline unresolved | Full unresolved |
|---|---|---:|---:|---:|---:|---:|---:|
| Broad | Planar loop arrow | 2400 | 36.423 | 36.401 | 36.324 | 28 | 28 |
| Broad | Spherical arrow | 2400 | 32.368 | 32.022 | 30.791 | 24 | 22 |
| Broad | Planar DBC | 240 | 2.541 | – | 2.475 | 17 | 17 |
| Broad | Ray closure | 1200 | 28.609 | – | 28.633 | 22 | 22 |
| Stress | Planar loop arrow | 288 | 37.507 | 37.268 | 36.248 | 25 | 24 |
| Stress | Spherical arrow | 288 | 36.162 | 35.833 | 35.484 | 24 | 24 |
| Stress | Planar DBC | 24 | 1.668 | – | 1.617 | 22 | 22 |
| Stress | Ray closure | 120 | 36.608 | – | 36.434 | 14 | 14 |

The ray rows replace an earlier run that left the input polygon open.
Both builds were rerun with cyclic polygons. The replay now checks
the closure and surface before simplification. The open and DBC rows
are unchanged.

### Runtime on the same solved projections

Each cell shows baseline → full in milliseconds. The common set contains
only projections that every compared build solved. It excludes timeouts
and resource failures, so read it alongside the completion counts.
Quantiles of a tiny solved subset do not characterize the full tail.

| Panel | Mode | Common | Median | p95 | p99 | Maximum |
|---|---|---:|---:|---:|---:|---:|
| Broad | Planar loop arrow | 2372 | 0.235 → 0.237 | 9.651 → 9.479 | 44.381 → 41.752 | 863.571 → 921.333 |
| Broad | Spherical arrow | 2376 | 0.220 → 0.225 | 7.806 → 7.826 | 49.515 → 46.517 | 774.631 → 791.634 |
| Broad | Planar DBC | 223 | 0.335 → 0.336 | 38.639 → 37.120 | 150.377 → 141.368 | 504.511 → 476.462 |
| Broad | Ray closure | 1178 | 0.127 → 0.125 | 16.902 → 17.294 | 117.443 → 121.137 | 773.257 → 780.565 |
| Stress | Planar loop arrow | 263 | 22.823 → 21.801 | 183.148 → 165.736 | 371.561 → 359.908 | 596.868 → 588.179 |
| Stress | Spherical arrow | 264 | 21.992 → 20.821 | 168.257 → 164.147 | 329.306 → 260.581 | 613.783 → 597.860 |
| Stress | Planar DBC | 2 | 25.940 → 25.519 | 75.688 → 72.767 | 75.688 → 72.767 | 75.688 → 72.767 |
| Stress | Ray closure | 106 | 138.015 → 137.414 | 653.619 → 669.484 | 972.768 → 944.026 | 975.660 → 965.736 |

### Isolating the scheduler

Changes compare **full against storage** for the same inputs. Negative
values mean less time. The 95% intervals are percentile ranges from
10,000 paired bootstrap resamples of whole curves within a panel,
keeping all directions on each curve together. They describe variation
across these curves and do not account for repeated-run timing noise.
These are exploratory comparisons.

| Panel | Mode | Eligible | Storage timeouts | Full timeouts | All attempts | Common solves | Faster curves |
|---|---|---:|---:|---:|---|---|---:|
| Broad | Planar loop arrow | 1506 | 28 | 28 | -0.21% [-2.76,+0.04] | -0.92% [-3.09,+0.24] | 26/60 |
| Broad | Spherical arrow | 1498 | 24 | 22 | -3.85% [-4.07,-0.03] | +0.58% [-2.61,+2.17] | 20/60 |
| Stress | Planar loop arrow | 288 | 25 | 24 | -2.74% [-8.51,-0.62] | -2.57% [-3.49,-1.82] | 12/12 |
| Stress | Spherical arrow | 288 | 24 | 24 | -0.97% [-1.77,-0.33] | -2.99% [-4.89,-1.09] | 11/12 |

## Invariant checks and retries

The 6,960 mode and direction pairs include 5,376 open evaluations,
1,320 ray closures and 264 DBC evaluations. All 6,784 results solved
by both baseline and full matched exactly. We found no mismatch with
the storage build on any common open result. The three extra solves
came from the scheduler. Storage alone had the same timeout set as
baseline. No prior solve was lost in any mode.

Twenty-one common open results had a different winning Gauss diagram.
For those 21 and the three extra solves, an additional check regenerated
the alternatives with the baseline simplifier, selected the matching
Gauss diagram and computed its polynomial with the baseline packed
sweep in endpoint-aware order. All 24 matched exactly. Regenerating the
candidates preserves the original crossing indices, which can change
when reading a serialized diagram. No such comparison can establish the
answer for directions unresolved by every build.

| Recovered evaluation | First full run | Three extra full runs | Baseline and storage retries |
|---|---:|---:|---|
| chr3670, 1,000 nm, rep08, planar 18 | 299 ms | 292–305 ms | All timed out |
| chr1315, 1,000 nm, rep02, spherical 7 | 463 ms | 461–489 ms | All timed out |
| chr1315, 1,000 nm, rep02, spherical 31 | 266 ms | 275–284 ms | All timed out |

Each retry kept the one-second deadline and the original random seed.
We rotated the order of the three builds across retries. These diagnostic
runs are excluded from the main timing results.

## Reproduction

Use [BenchmarkR35Holdout.cpp](BenchmarkR35Holdout.cpp) in each isolated
source snapshot. The CMake target is excluded from normal builds.
Use this report's version of the harness and its CMake target with
the `src` directory from each of the three commits above.
Build both the polynomial and DBC translation units against each version
of the decorated frontier. The timed builds used identical optimization
settings and the same unchanged geometry objects.

Set the three executable paths and use a fresh private work directory.
`BINTU` is the through-1,000 nm paired-jiggle directory. `RANDOM_ROOT`
is the Arsuaga 6–40 run containing the completed chunk archives.
The [replay script](benchmark_r35_holdout.py) checks Bintu coordinate
digests against the supplied manifest. No coordinates are in this report.

```sh
cmake -S . -B build-holdout -DCMAKE_BUILD_TYPE=Release
cmake --build build-holdout --target benchmark_r35_holdout -j1
python3 tests/benchmark_r35_holdout.py --prepare --work "$WORK" \
  --bintu "$BINTU" --random "$RANDOM_ROOT" \
  --base "$BASE" --storage "$STORAGE" --full "$FULL"
python3 tests/summarize_r35_holdout.py "$WORK"
```

The [summary script](summarize_r35_holdout.py) checks all direction
indices, adaptive eligibility, statuses and exact output strings on
common solves. To retry one direction, pass its one-based index as the
last argument. The harness prepares the preceding diagrams to preserve
the random-move sequence.

```sh
"$FULL" "$CASE/input.xyz" "$CASE/directions.txt" planar "$SEED" 18
```
