# Adaptive pass selection on R35

Measured December 12, 2026 on macOS ARM64. The baseline was the native
Release executable for `98a4761`. The candidate used the same protected
simplification pipelines with endpoint-aware ordering, resumable probes
and candidate switching. Both used `--pass-moves --polynomial-method=auto
--timeout=1 --names-db=internal`. No live executable or analysis was changed.

## End-to-end results

Each case reused its original coordinates, seed and 100 weighted projections.
Open curves used planar loop arrow. Ray closures used classical Jones.
Each run wrote a distribution and the per-direction polynomial and Gauss code.
Times include process launch, projection, simplification, evaluation, naming
and output. The table compares one fresh baseline replay with the median of
three candidate replays. Group medians are computed from whole-run sums.
Timeout counts are unweighted. The corresponding weighted fractions matched
the reported histograms.

| Case | Baseline s | Adaptive s | Speedup | Timeouts before | Timeouts after |
|---|---:|---:|---:|---:|---:|
| chr1190 rep09 planar | 84.945 | 18.816 | 4.51× | 67/100 | 0/100 |
| Other planar cases | 20.864 | 10.070 | 2.07× | 4/700 | 0/700 |
| All planar cases | 105.809 | 28.771 | 3.68× | 71/800 | 0/800 |
| Ray closures | 8.265 | 7.973 | 1.04× | 0/500 | 0/500 |
| **All cases** | **114.073** | **36.732** | **3.11×** | **71/1,300** | **0/1,300** |

| Individual case | Baseline s | Adaptive s | Timeouts before | Timeouts after |
|---|---:|---:|---:|---:|
| Random 6 | 0.010 | 0.012 | 0 | 0 |
| Random 20 | 0.037 | 0.024 | 0 | 0 |
| Random 40 | 3.393 | 1.327 | 1 | 0 |
| chr0015 rep10 planar | 1.749 | 1.246 | 0 | 0 |
| chr0433 rep01 planar | 4.079 | 2.151 | 1 | 0 |
| chr1190 rep09 planar | 84.945 | 18.816 | 67 | 0 |
| chr2257 rep05 planar | 0.132 | 0.141 | 0 | 0 |
| chr2273 rep10 planar | 11.463 | 5.157 | 2 | 0 |
| chr0015 rep10 closure | 0.679 | 0.712 | 0 | 0 |
| chr0433 rep01 closure | 1.047 | 1.033 | 0 | 0 |
| chr1190 rep09 closure | 3.775 | 3.580 | 0 | 0 |
| chr2257 rep05 closure | 0.133 | 0.147 | 0 | 0 |
| chr2273 rep10 closure | 2.631 | 2.533 | 0 | 0 |

The candidate took 18.874, 18.689 and 18.816 seconds on chr1190.
Whole-suite times were 36.689, 36.732 and 37.255 seconds. Closure selection
was unchanged. Small changes on short cases and the closure controls should
be interpreted with timing variability in mind. This is a fixed sample
used in development, not a prediction for all R35 chains.

## Selection and verification

- The ordinary, early-pass and late-cleanup results remain available for
  eligible open diagrams. For the decorated frontier with 16–256 crossings,
  fixed terminal connections contribute to the estimated width only once
  touched. The actual smoothing state always retains the two terminals and,
  for planar evaluations, each candidate's own exterior-to-head markings.
- The lowest estimated work goes first. At 8,192 and 65,536 cumulative
  transitions per candidate, the solver can pause after a complete crossing
  and rank remaining work using measured state growth. A finished candidate
  immediately wins. Identical diagrams share one trial. Paused diagrams
  count against the frontier budgets. A single monotonic clock covers
  ordering, all probes, resumed work and any automatic recursive fallback.
  Projection and simplification remain outside the polynomial clock.
- The saved Gauss codes for chr1190 matched a protected candidate from the
  prior three-strategy study in all 100 directions. There were 35 unique
  early, 29 unique late and 30 unique ordinary matches. Six matched both
  ordinary and late. The output changed relative to the old selector on
  55 directions. A different diagram does not by itself establish a speedup.
- All three candidate runs produced identical direction tables. All 1,229
  previously solved results agreed exactly in polynomial text and name.
  All 500 ray-closure diagrams agreed as well.
- All 100 chr1190 polynomials matched saved calculations on the old selected
  diagrams, including the 67 newly solved directions. Those references used
  alternative smoothing orders with the same exact arithmetic. Three more
  recoveries agreed with the old executable on the emitted Gauss code
  at four seconds. For chr0433 direction 46 the regular frontier agreed on
  both old and new diagrams with expanded limits (262,144 states, 16,777,216
  coefficient slots and 15 seconds). These verification runs are excluded
  from all benchmark timings.
- The classification audit passed 5,016 comparisons, including the existing
  inversion of A for historical closure conventions. The small catalogue
  diagrams exercise the original selection path. Larger spherical and
  planar fixtures test adaptive results, the returned diagram, RNG state,
  pause/resume equality and rejection of expired deadlines. All 905 CTest
  cases and 25 Python tests passed.

## Polynomial time on matched chr1190 directions

The separate paired benchmark replays the old selector and ordinary frontier
order (`--structural`) and the adaptive evaluator (`--adaptive`) in the same
Release build. It generates all 100 projections in sequence and times only
the 33 directions solved in the initial baseline replay. Timing begins after
simplification and includes polynomial setup, ordering and any probes. Each
evaluation has one second. Three pairs ran in alternating order.

The structural runs finished 31, 32 and 33 directions. Directions 9 and 11
were close enough to the limit to time out in some repetitions. All adaptive
runs finished 33. To avoid counting timeouts as polynomial completions, the
comparison below uses the 31 directions solved in all six runs.

| Evaluator | Run 1 s | Run 2 s | Run 3 s | Median s |
|---|---:|---:|---:|---:|
| Structural | 13.428 | 12.914 | 12.952 | 12.952 |
| Adaptive | 2.532 | 2.527 | 2.518 | 2.527 |

The median total fell by a factor of **5.13×**. By per-direction median,
30 of 31 improved. Direction 64 regressed from 114 ms to 176 ms. The
selector is a heuristic and cannot guarantee a faster diagram every time.

## Reproduction

Use separate baseline and candidate Release builds. Set WORK to a fresh
output directory. BINTU and RANDOM_ROOT are read-only study inputs.
Repeat the candidate replay with a fresh label for each repetition.

```sh
python3 tests/benchmark_r35.py --work "$WORK" --bintu "$BINTU" --random "$RANDOM_ROOT" --binary "$OLD" --label base
python3 tests/benchmark_r35.py --work "$WORK" --bintu "$BINTU" --random "$RANDOM_ROOT" --binary "$NEW" --label candidate
python3 tests/benchmark_r35.py --work "$WORK" --binary "$OLD" --label candidate --compare base --adaptive
cmake --build "$BUILD" --target benchmark_r35_polynomial
for mode in structural adaptive
do
  "$BUILD/tests/benchmark_r35_polynomial" "$WORK/base/chr1190_r950_rep09_knotoid" 4289629807 "--$mode"
done
```

The comparison command retries recovered directions with the old binary.
For the saved chr1190 checks above, append `--chr1190-references` followed
by the prior order experiments' TSV files. Each line contains the one-based
projection number, polynomial and baseline Gauss code. The verifier checks
coverage, agreement between references and the baseline diagram. Private
coordinates and raw study outputs stay outside the repository.
