# Deterministic protected search and randomized RIII

**Keep randomized RIII enabled by default.** The deterministic search recovered 75 of the previous 90 open-knotoid timeouts with randomization disabled, including 21 of 23 on unseen curves. Randomization still gave the new engine the shortest total time and the most completed open evaluations. The two settings sometimes solve different directions.

## What changed

1. Each residual diagram qualifies for the endpoint-aware frontier independently. A large ordinary diagram can no longer disqualify a smaller protected result.
2. A legal neutral RIII flip can be tried on a copy before rerunning the strictly reducing pass queue. The strict pass API keeps its immediate cancellation rule.
3. Additional searches vary the initial pass queue after RI/II using reverse, under-first and over-first order. They preserve the orientation and consume no random numbers.
4. When one flip does not unlock a reduction, the search retains up to four distinct intermediate states per layer for up to three flips. It ranks by frontier width and estimated work. A restart requires a strict reduction. The trial cap is twice the initial crossing count.

The search retains the endpoint and marked exterior checks. It starts new speculative searches only in the first quarter of the shared polynomial budget. DBC retries after a frontier storage failure. Each new lift comes from a protected planar knotoid with both annular markers reconstructed. All alternatives, exact sweeps and fallback share the original one-second polynomial clock. Initial projection and preparation are timed separately. There are no curve, family, seed or direction tests in the production policy.

## Results

Each arrow compares the previous engine at `9b1cdbc` with this revision under the same randomization setting. Polynomial seconds include failed calls. The shared column sums polynomial time only for cases solved by both builds. All stages includes projection, preparation and polynomial time. Gains and losses count directions solved by just one of the two builds in that row. Storage limits here were DBC frontier exhaustion followed by a lift too large for the exhaustive mask.

### Randomized RIII off

| Sample | Mode | Cases | Timeouts | Storage limits | Polynomial seconds | Shared successes, seconds | All stages, seconds | Gained / lost |
|---|---|---:|---:|---:|---:|---:|---:|---:|
| 120 curves | Planar | 1248 | 34 → 8 | 0 → 0 | 44.371 → 25.836 | 10.269 → 11.875 | 46.102 → 27.627 | 26 / 0 |
| 120 curves | Spherical | 1248 | 31 → 5 | 0 → 0 | 39.369 → 20.722 | 8.313 → 9.548 | 40.971 → 22.387 | 26 / 0 |
| 120 curves | DBC | 240 | 0 → 1 | 23 → 13 | 9.823 → 16.957 | 4.252 → 4.611 | 10.576 → 17.727 | 10 / 1 |
| 120 curves | Ray closure | 240 | 14 → 14 | 0 → 0 | 21.630 → 22.497 | 7.556 → 8.387 | 21.808 → 22.681 | 0 / 0 |
| chr1190 | Planar | 100 | 1 → 0 | 0 → 0 | 2.950 → 2.138 | 1.948 → 1.865 | 3.275 → 2.462 | 1 / 0 |
| chr1190 | Spherical | 100 | 1 → 0 | 0 → 0 | 2.289 → 1.363 | 1.288 → 1.278 | 2.607 → 1.679 | 1 / 0 |
| chr1190 | DBC | 100 | 0 → 1 | 15 → 8 | 10.502 → 16.065 | 7.870 → 7.817 | 11.097 → 16.658 | 6 / 0 |
| 48 unseen | Planar | 384 | 13 → 1 | 0 → 0 | 17.793 → 7.179 | 4.741 → 4.393 | 18.364 → 7.745 | 12 / 0 |
| 48 unseen | Spherical | 384 | 10 → 1 | 0 → 0 | 14.479 → 6.214 | 4.459 → 3.790 | 15.012 → 6.747 | 9 / 0 |
| 48 unseen | DBC | 96 | 0 → 0 | 5 → 4 | 2.667 → 4.703 | 2.011 → 1.993 | 2.924 → 4.957 | 1 / 0 |

### Randomized RIII on

| Sample | Mode | Cases | Timeouts | Storage limits | Polynomial seconds | Shared successes, seconds | All stages, seconds | Gained / lost |
|---|---|---:|---:|---:|---:|---:|---:|---:|
| 120 curves | Planar | 1248 | 7 → 7 | 0 → 0 | 16.124 → 16.768 | 9.109 → 9.749 | 18.994 → 19.740 | 0 / 0 |
| 120 curves | Spherical | 1248 | 3 → 4 | 0 → 0 | 11.866 → 12.496 | 7.903 → 8.488 | 14.537 → 15.258 | 0 / 1 |
| 120 curves | DBC | 240 | 0 → 6 | 14 → 5 | 6.714 → 16.869 | 4.534 → 5.000 | 7.638 → 17.815 | 3 / 0 |
| 120 curves | Ray closure | 240 | 10 → 10 | 0 → 0 | 15.822 → 16.481 | 5.790 → 6.416 | 16.178 → 16.844 | 0 / 0 |
| chr1190 | Planar | 100 | 0 → 0 | 0 → 0 | 1.154 → 1.150 | 1.154 → 1.150 | 1.657 → 1.651 | 0 / 0 |
| chr1190 | Spherical | 100 | 0 → 0 | 0 → 0 | 0.822 → 0.816 | 0.822 → 0.816 | 1.323 → 1.310 | 0 / 0 |
| chr1190 | DBC | 100 | 0 → 2 | 11 → 5 | 8.277 → 13.489 | 6.836 → 6.788 | 8.997 → 14.206 | 4 / 0 |
| 48 unseen | Planar | 384 | 0 → 0 | 0 → 0 | 3.679 → 3.706 | 3.679 → 3.706 | 4.627 → 4.648 | 0 / 0 |
| 48 unseen | Spherical | 384 | 0 → 0 | 0 → 0 | 3.171 → 3.177 | 3.171 → 3.177 | 4.058 → 4.062 | 0 / 0 |
| 48 unseen | DBC | 96 | 0 → 1 | 5 → 1 | 2.668 → 5.070 | 1.664 → 1.613 | 2.984 → 5.385 | 3 / 0 |

## Interpretation

- **Open knotoids.** Across 3,464 cases with randomization disabled, polynomial time dropped from 121.25 to 63.45 seconds. The largest saving came from avoiding timeouts. On shared successes the original 120-curve panel took 18.58 → 21.42 seconds, while the unseen curves took 9.20 → 8.18 seconds. With randomization enabled the combined total was 36.82 → 38.11 seconds, with 10 → 11 timeouts. On the new build alone, enabling randomization gained six open answers and lost two relative to disabling it.
- **DBC.** Across 436 cases, randomized RIII on gave 406 → 416 answers and 17.66 → 35.43 polynomial seconds. Off gave 393 → 409 answers and 22.99 → 37.73 seconds. Additional lifts can replace a quick mask-width failure with a result or a timeout. This is a coverage improvement with a material runtime cost.
- **Cutoff sensitivity.** Two previously successful cases timed out. The baseline needed 0.959 seconds on the spherical case with RIII on and 0.867 seconds on the DBC case with it off. On three [paired repeats](staged_passes/results/repeat.csv) per case the candidate succeeded six times and the baseline five. The original losses remain in the tables. These single runs cannot establish a small speed difference. The unchanged ray control also showed timing variation.
- **Deadline.** The longest successful candidate call was 0.977 seconds. The longest failed call returned after 1.029 seconds. Cooperative checks allow some cleanup and work between checks. No candidate received a fresh second.

## Correctness

There were 16,560 timed evaluations and 16,266 returns with a polynomial. All exact comparisons agreed. Both builds solved 4,094 distinct cases in at least one setting. Eight cases were solved only by the new build and one only by the baseline. All nine agreed on [diagnostic rechecks](staged_passes/results/recheck.csv) including [supplementary checks](staged_passes/results/supplement.csv) on opposite-build diagrams. One DBC case required an alternative baseline seed for the separate check. All four arms failed on 37 cases, so the benchmark cannot verify their invariants.

The [catalogue](staged_passes/results/catalogue.csv) matched all 5,016 stored answers separately with randomized RIII on and off, for both direct and guarded paths. It includes planar loop arrow, spherical arrow, DBC and both closure conventions. The native suite passed 907 tests, the Python suite passed 27, and five targeted suites passed under AddressSanitizer and UndefinedBehaviorSanitizer. The new [regression test](StagedPassTest.cpp) exercises a 19-to-9 crossing reduction on both surfaces, compares exact invariants, checks the RNG and expired clock, and tests the oversized ordinary diagram case. The empirical checks cover only the diagrams tested.

See the [methods and reproduction instructions](staged_passes/METHODS.md), [summary](staged_passes/results/summary.csv), [paired comparisons](staged_passes/results/comparisons.csv), [coverage](staged_passes/results/coverage.csv) and [anonymous measurements](staged_passes/results/paired.csv.gz).
