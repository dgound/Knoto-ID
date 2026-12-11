# Native pass-move optimization benchmarks

Baseline: commit `1d1eebe`. Both native builds use the same compiler, SDK, Boost, and Release optimization settings. Binary hashes and full build settings are in `native_pass_optimization_results/benchmarks.json`.

The protected endpoint faces, planar exterior exclusion, supporting-disk predicate, ascending-arc knotoid route tie-break, and frontier acceptance rule are unchanged. Optimizations replace global RI/II relabeling with local updates, use an ordered dirty queue and affected-neighborhood scheduling, use dense compact connectivity/face incidence, reuse disk-certificate indices, and compute identical frontier scores incrementally. Full diagram validation runs at the end; debug mode also validates intermediate steps.

**Remaining limitation:** each accepted pass still reconstructs the compact diagram and its faces. This is not yet Knoodle’s persistent, fully in-place pass engine. Endpoint constraints also prevent reductions that an unconstrained closed-knot reducer can make.

## Simplification only

Sequential jobs; same projection (.23,.47,1). Raw simplification excludes projection, cloning and serialization. Up to 10000 crossings: one warmup and three measured samples. Larger diagrams: one sample, 25-second external cap, no extrapolated speedups. Polynomial stages: three repetitions, mean timings, 3-second evaluation timeout and 10-second worker cap. Failures/timeouts are not successful measurements. Knoodle level 5 is only applied to closed knots, never open knotoids or DBC lifts.

The monotone curves are constructed one-bridge unknots when closed. They are stress tests, not a representative distribution of hard knots. Open diagrams are not passed to Knoodle. DBC uses the same protected planar pre-lift reducer; its distinct selection and evaluation costs appear in the next section.

| Input | Mode | Crossings | Old native ms | New native ms | Speedup | Knoodle level 5 ms |
|---|---|---:|---:|---:|---:|---:|
| monotone-128 | knot | 1,887 | 99.554 | 7.561 | 13.17× | 0.083 |
| monotone-128 | sphere | 1,849 | 221.532 | 44.063 | 5.03× | not_applicable |
| monotone-128 | plane | 1,849 | 209.195 | 41.711 | 5.02× | not_applicable |
| monotone-256 | knot | 6,469 | 759.275 | 48.034 | 15.81× | 0.246 |
| monotone-256 | sphere | 6,365 | 2169.768 | 524.956 | 4.13× | not_applicable |
| monotone-256 | plane | 6,365 | 2226.539 | 535.190 | 4.16× | not_applicable |
| monotone-512 | knot | 29,833 | 7035.195 | 380.637 | 18.48× | 2.229 |
| monotone-512 | sphere | 29,755 | wall_timeout | 14117.220 | — | not_applicable |
| monotone-512 | plane | 29,755 | wall_timeout | 12071.055 | — | not_applicable |
| monotone-1024 | knot | 121,618 | wall_timeout | 7148.413 | — | 13.105 |
| monotone-1024 | sphere | 121,305 | wall_timeout | wall_timeout | — | not_applicable |
| monotone-1024 | plane | 121,305 | wall_timeout | wall_timeout | — | not_applicable |
| curve-32-1 | knot | 110 | 2.956 | 0.436 | 6.78× | 0.041 |
| curve-32-1 | sphere | 107 | 1.393 | 0.390 | 3.57× | not_applicable |
| curve-32-1 | plane | 107 | 1.427 | 0.370 | 3.86× | not_applicable |
| curve-32-2 | knot | 178 | 6.176 | 1.126 | 5.48× | 0.064 |
| curve-32-2 | sphere | 170 | 3.532 | 0.851 | 4.15× | not_applicable |
| curve-32-2 | plane | 170 | 3.940 | 0.841 | 4.68× | not_applicable |
| curve-60-0 | knot | 394 | 22.107 | 3.170 | 6.97× | 0.157 |
| curve-60-0 | sphere | 382 | 9.689 | 2.078 | 4.66× | not_applicable |
| curve-60-0 | plane | 382 | 10.064 | 2.175 | 4.63× | not_applicable |

Identical serialized old/new reduced diagrams: **16** input/mode pairs (only pairs with output from both versions are counted).

## Frontier-cost calculation alone

One diagnostic sample per version on the original projected diagram, without simplification or polynomial evaluation. DBC includes construction of the actual lift. The old/new width and log-work values matched exactly wherever both completed.

| Input | Mode | Old score ms | New score ms |
|---|---|---:|---:|
| monotone-128 | sphere | 74.429 | 1.221 |
| monotone-128 | dbc | 334.743 | 63.164 |
| monotone-256 | sphere | 1234.735 | 6.515 |
| monotone-256 | dbc | 4467.351 | 486.292 |

## Frontier polynomial and total pipeline times

Milliseconds, means of three repetitions. `default` includes 3D reduction and random RIII (100000 attempts / 2000 unsuccessful); `isolated` disables both. Old/new columns both enable guarded pass moves. The saved measurements also include the old no-pass reference. Total includes input/projection, selection/simplification, and polynomial evaluation. No completed-time average is reported for failed or incomplete jobs. The reduced diagrams and resulting polynomial work are unchanged; small timing differences should not be read as an algorithmic polynomial speedup or slowdown.

| Input | Profile | Mode | Old preprocessing | New preprocessing | Old polynomial | New polynomial | Old total | New total |
|---|---|---|---:|---:|---:|---:|---:|---:|
| curve-32-1 | default | knot | 8.420 | 6.120 | 0.363 | 0.417 | 9.269 | 7.022 |
| curve-32-1 | default | sphere | 8.577 | 7.363 | 0.751 | 0.772 | 9.742 | 8.589 |
| curve-32-1 | default | plane | 8.696 | 7.414 | 1.394 | 1.393 | 10.661 | 9.387 |
| curve-32-1 | default | dbc | 9.753 | 8.145 | 3.212 | 3.276 | 13.565 | 11.995 |
| curve-32-1 | isolated | knot | 3.454 | 0.769 | 0.306 | 0.269 | 4.194 | 1.458 |
| curve-32-1 | isolated | sphere | 2.011 | 0.556 | 412.216 | 428.160 | 414.744 | 429.187 |
| curve-32-1 | isolated | plane | 1.578 | 0.650 | 839.790 | 862.081 | 841.990 | 863.394 |
| curve-32-1 | isolated | dbc | 4.208 | 2.924 | 577.138 | 567.542 | 581.957 | 571.058 |
| curve-32-2 | default | knot | 18.019 | 13.402 | 0.591 | 0.550 | 19.161 | 14.485 |
| curve-32-2 | default | sphere | 23.976 | 20.088 | 16.158 | 12.328 | 40.702 | 32.955 |
| curve-32-2 | default | plane | 22.572 | 19.873 | 25.253 | 23.077 | 48.566 | 43.693 |
| curve-32-2 | default | dbc | 24.745 | 22.340 | 328.584 | 332.903 | 354.170 | 356.011 |
| curve-32-2 | isolated | knot | 5.483 | 1.219 | 0.451 | 0.423 | 6.531 | 2.116 |
| curve-32-2 | isolated | sphere | 3.757 | 1.274 | 30.228 | 29.531 | 34.607 | 31.414 |
| curve-32-2 | isolated | plane | 4.159 | 1.097 | 51.611 | 62.175 | 56.598 | 64.046 |
| curve-32-2 | isolated | dbc | timeout | timeout | timeout | timeout | timeout | timeout |
| curve-60-0 | default | knot | 35.506 | 23.366 | 76.664 | 75.749 | 113.044 | 99.947 |
| curve-60-0 | default | sphere | 52.927 | 44.010 | 1437.693 | 1433.484 | 1491.551 | 1478.397 |
| curve-60-0 | default | plane | mixed | mixed | mixed | mixed | mixed | mixed |
| curve-60-0 | default | dbc | resource_limit | resource_limit | resource_limit | resource_limit | resource_limit | resource_limit |
| curve-60-0 | isolated | knot | 20.189 | 3.715 | 31.765 | 31.526 | 52.972 | 36.363 |
| curve-60-0 | isolated | sphere | resource_limit | resource_limit | resource_limit | resource_limit | resource_limit | resource_limit |
| curve-60-0 | isolated | plane | resource_limit | resource_limit | resource_limit | resource_limit | resource_limit | resource_limit |
| curve-60-0 | isolated | dbc | resource_limit | resource_limit | resource_limit | resource_limit | resource_limit | resource_limit |

All three versions produced matching polynomials in **17** input/profile/mode groups. Every other available completed polynomial also matched; resource-limited cases are not claimed as completed invariant checks.

## Correctness checks

- 902 C++ tests passed; all 22 rebuilt Python tests passed.
- 2982 deterministic diagram/orientation cases produced byte-identical ordinary and pass-reduced Gauss-code dumps against the old implementation.
- 596400 comparisons of the optimized and original disk predicate agreed, including endpoint/exterior exclusions, disconnected unions and non-disk boundaries.
- Incremental frontier costs matched the original full-scan calculation exactly on those diagrams.
- 30000 contracted-dual searches matched an independent BFS oracle.
- AddressSanitizer/UndefinedBehaviorSanitizer passed the search, pass-invariance, frontier-selection and new differential-certificate tests.
- All 5016 stored-reference rows matched for both raw and guarded outputs: 2430 primary loop-arrow/DBC/spherical-arrow rows without convention conversion, and 2586 closure rows with the already documented `A → A^-1` conversion. The primary minimal catalogues do not exercise crossing reduction; the random-diagram tests do.

## Reproduction

```sh
python3 tests/benchmark_native_optimizations.py OLD_BUILD NEW_BUILD results.json
python3 tests/report_native_optimizations.py results.json report.md
```

`OLD_BUILD` is built from `1d1eebe`; `NEW_BUILD` from the optimized sources. Build targets `simplifier_benchmark`, `pass_runtime_benchmark`, and (new build) `knoodle_benchmark`. The latter uses the upstream CLI configuration builder with explicit level 5 and checks all preset fields. Keep timing runs sequential and separate from compilation/tests.

Additional closed-control invariant comparison:

```sh
python3 tests/verify_native_knoodle.py NEW_BUILD knoodle_invariants.json
```

This separately compares native and upstream level-5 output Jones polynomials. All seven closed controls matched, including the three nontrivial random-curve examples. The frontier-score diagnostic uses `frontier_cost_benchmark INPUT.xyz sphere` or `dbc` (compile `BenchmarkFrontierCost.cpp` against each revision).
