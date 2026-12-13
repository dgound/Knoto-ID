# R35 performance across the full pipeline

On chr1190, the largest avoidable cost was in random Reidemeister III
simplification. The old code scanned the whole diagram for arc extrema
and allocated three ordered sets even for many triples that could never
form a triangle. The new code checks adjacency locally, walks the two
possible turns, and picks the same lexicographically first arc triple.
It computes arc extrema only when needed and invalidates them on
reductions. Type I fallback, endpoint exclusions, the exterior check,
random draws and stopping conditions remain in place.

## Measurement

We compared the native Release build at `9d9c81b` with the updated engine
on macOS ARM64 on December 12, 2026. We used isolated copies of 13 R35
cases with their original seeds, 100 weighted directions per case,
`--pass-moves --polynomial-method=auto --timeout=1 --names-db=internal`,
and default 3D reduction and random moves. Eight cases used open planar
loop arrow and five used ray closure with classical Jones.

Each time is a median over three runs per engine. We alternated engine
order between pairs. A group time is the median of the three sums for
that group. Speedups use unrounded times. The phase and CLI runs are
separate. CLI time includes launch, naming, formatting and output. The
one-second limit applies to the whole polynomial evaluation per direction,
including ordering, candidate probes, resumptions and any fallback.
Projection and simplification run before that deadline.

## End-to-end runtime

| CLI group | Before s | After s | Speedup |
|---|---:|---:|---:|
| chr1190 planar | 5.551 | 2.135 | 2.60× |
| Other seven planar cases | 6.930 | 1.833 | 3.78× |
| All planar cases | 12.510 | 3.964 | 3.16× |
| Ray closures | 8.151 | 3.845 | 2.12× |
| All 13 cases | 20.614 | 7.808 | 2.64× |

## chr1190 by phase for 100 directions

| Phase | Before s | After s | Speedup |
|---|---:|---:|---:|
| Projection and 3D preprocessing | 0.067 | 0.068 | 0.99× |
| Simplification and selection setup | 3.080 | 0.273 | 11.28× |
| Polynomial evaluation | 2.376 | 1.708 | 1.39× |

The polynomial totals for chr1190 were 2.368, 2.396, 2.376 s and 1.708, 1.715,
1.703 s in baseline and updated runs, respectively. All 100 directions
improved by median polynomial time.

## Selected chr1190 polynomial times

| Direction | Before ms | After ms | Speedup |
|---|---:|---:|---:|
| 3 | 113.0 | 82.5 | 1.37× |
| 41 | 81.8 | 58.9 | 1.39× |
| 46 | 100.8 | 71.4 | 1.41× |
| 47 | 82.0 | 56.3 | 1.46× |
| 57 | 80.6 | 59.3 | 1.36× |
| 63 | 53.7 | 38.6 | 1.39× |
| 64 | 17.0 | 12.4 | 1.37× |
| 72 | 93.9 | 70.7 | 1.33× |
| 73 | 83.9 | 62.9 | 1.33× |

## Polynomial evaluation across open cases

| Planar loop arrow | Before s | After s | Speedup |
|---|---:|---:|---:|
| chr1190 rep09 | 2.376 | 1.708 | 1.39× |
| Other seven cases | 0.981 | 0.703 | 1.40× |
| All eight cases | 3.360 | 2.412 | 1.39× |

## Individual CLI runs over 100 directions

| Case | Before ms | After ms | Speedup |
|---|---:|---:|---:|
| chr1190 rep09 | 5550.72 | 2134.81 | 2.60× |
| chr0015 rep10 | 1000.19 | 295.16 | 3.39× |
| chr0433 rep01 | 1592.74 | 405.19 | 3.93× |
| chr2257 rep05 | 128.89 | 77.18 | 1.67× |
| chr2273 rep10 | 2898.47 | 729.96 | 3.97× |
| Random 6 | 10.38 | 10.60 | 0.98× |
| Random 20 | 39.91 | 20.07 | 1.99× |
| Random 40 | 1215.37 | 295.59 | 4.11× |
| chr0015 rays | 726.09 | 241.58 | 3.01× |
| chr0433 rays | 1095.56 | 295.78 | 3.70× |
| chr1190 rays | 3625.75 | 1920.22 | 1.89× |
| chr2257 rays | 126.19 | 77.59 | 1.63× |
| chr2273 rays | 2576.94 | 1320.69 | 1.95× |

## Individual open curves by phase

| Case | Simplification before ms | After ms | Speedup | Polynomial before ms | After ms | Speedup |
|---|---:|---:|---:|---:|---:|---:|
| chr1190 rep09 | 3080.43 | 273.09 | 11.28× | 2375.831 | 1707.933 | 1.39× |
| chr0015 rep10 | 826.89 | 122.95 | 6.73× | 114.531 | 87.413 | 1.31× |
| chr0433 rep01 | 1271.78 | 160.69 | 7.91× | 217.350 | 152.081 | 1.43× |
| chr2257 rep05 | 87.63 | 29.42 | 2.98× | 2.445 | 2.214 | 1.10× |
| chr2273 rep10 | 2182.34 | 224.24 | 9.73× | 569.643 | 405.082 | 1.41× |
| Random 6 | 0.23 | 0.23 | 1.00× | 0.112 | 0.112 | 1.00× |
| Random 20 | 13.35 | 8.24 | 1.62× | 0.528 | 0.475 | 1.11× |
| Random 40 | 1080.91 | 147.81 | 7.31× | 74.478 | 55.707 | 1.34× |

Across the 800 open directions, 699 polynomial medians decreased, 36 tied and
65 increased. The largest increase was 8.9 microseconds.

## What changed inside the polynomial evaluator

- Crossing refinement stops searching in a direction once the movement
  delta reaches the maximum possible cut change of four. Every further
  step in that direction has nonpositive gain. The ordering seeds, tie
  breaks, selection rules and candidate budgets are unchanged.
- Two incoming and two outgoing arcs can share the same pair of boundary
  slots. This avoids renumbering unaffected partners. The two terminals
  stay fixed. Local loops still use the general splice.
- With no local loop and at most one incoming arc the new pairings
  distinguish the smoothings. With two adjacent incoming arcs only the
  through smoothing can leave the outputs unpaired with one another.
  In those cases the added cusp letters and parity changes are reversible,
  so the source is unique. Only those outputs skip the merge lookup.
  All possible merges compare the full decorated key.
- Winding terms and keys reuse pages. One evaluator reuses scratch space
  across serialized candidate probes, keeping each exact checkpoint
  independent. A failed candidate releases its partial sums.
- The evaluator multiplies a new sum directly in its destination and adds
  aligned coefficients as contiguous spans. The same bounds guard native
  arithmetic and the same arbitrary-precision promotion handles overflow.

Direction 3 still spends most of its time smoothing states. An instrumented
replay counted 1,099,926 transitions in the winning sweep plus 166,324 in
two other candidates. The simplifier left 110 crossings in this projection
of the 60-vertex curve. The number and decorations of reachable boundary
states depend on the projected diagram, so these timings do not establish
a universal upper bound on evaluation time.

## Memory on chr1190

Three additional instrumented runs per build counted scalar C++ allocation
calls and bytes during evaluation. Peak resident memory covers the whole
harness process. Medians use decimal MB. These runs are excluded from timing
results.

| Measure | Before | After | Reduction |
|---|---:|---:|---:|
| Allocation calls | 2,406,642 | 1,432,364 | 40.5% |
| Cumulative allocation (MB) | 1,696.71 | 615.04 | 63.8% |
| Peak resident memory (MB) | 63.26 | 53.48 | 15.5% |
| Direction 3 calls | 129,236 | 74,183 | 42.6% |
| Direction 3 allocation (MB) | 99.01 | 33.13 | 66.5% |

## Invariant checks and regressions

- All 3,900 paired CLI projections matched. Every pair of direction
  files and every pair of weighted distribution files were byte-identical.
  Both engines had zero timeouts and zero resource-limit failures.
  All 2,400 timed open evaluations per build also matched the saved
  polynomials. All 600 additional memory measurements matched.
- The independent classification audit matched 5,016 stored invariant
  values, covering 1,137 planar loop arrows, 1,137 DBC polynomials, 156
  spherical arrows and 2,586 over/under closure polynomials. The audit
  uses a separate ten-second limit and the historical inversion of A for
  stored closures. The R35 timing tables cover planar knotoids and ray
  closures. Spherical and DBC checks here measure correctness.
- In 225 comparisons of the ordinary simplifier across 25 seeds, three
  public curves and planar, spherical and cyclic modes, the output
  Gauss codes and next random numbers matched the previous implementation.
  The crossing-order comparison matched all 330 permutations and scores.
- A differential test generated 4,000 synthetic arc pairings with one to
  ten crossings, including open and cyclic cases, local loops, arbitrary
  marked arcs and varying sweep orders. Both versions agreed on every
  layer's state and coefficient counts, transition counts, peak states
  and final exact terms. These are combinatorial tests, independent of
  whether the input is a realizable planar projection.
- All 905 CTest cases and 25 Python tests passed. The enhanced invariant
  and frontier selection suites also passed with AddressSanitizer and
  UndefinedBehaviorSanitizer. A separate sanitizer stress test matched
  40,000 arithmetic operations against dense arbitrary precision.
- The only higher end-to-end case median was Random 6, up 0.22 ms over
  all 100 directions. The unchanged projection stage on chr1190 varied
  by less than 1 ms in total. The fixed R35 sample was used during
  development. System load and launch costs can affect small differences.

## Reproduction

Follow the [R35 CLI replay instructions](R35_LOCAL_SMOOTHING.md#reproduction)
with `9d9c81b` as the baseline. Build each engine in a separate Release
directory. For phase measurements use this revision of
[BenchmarkR35Polynomial.cpp](BenchmarkR35Polynomial.cpp) with each engine's
own headers and objects. Use the same complete saved reference for both.
The phase harness skips reference rows that previously timed out, so check
that all 100 rows are present and have status `ok` for each case.

```sh
for case_dir in "$REFERENCE"/*_knotoid; do
  seed=$(python3 -c 'import json, sys; print(json.load(open(sys.argv[1]))["seed"])' "$case_dir/time.json")
  "$POLY" "$case_dir" "$seed" --phases > "$OUTPUT/$(basename "$case_dir").tsv"
done
```

Use a fresh output directory per engine and repeat. The `seconds` column
records polynomial time. The other two time columns cover projection
including 3D reduction and simplification including candidate preparation.
The report contains no private coordinates or raw analysis files.
