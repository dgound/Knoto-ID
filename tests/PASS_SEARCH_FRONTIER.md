# Protected searches and decorated frontier evaluation

Frozen baseline: `df46742cff1753238d008873c2bb129146064917`. Full build settings, hashes and samples are in `pass_search_results/benchmarks.json`.

Knotoids are the primary workload. Closed knots are included only as polynomial regression and closure-compatibility controls. No box-knot inputs are used.

## Changes and compatibility

The BFS loop relies on the existing component touch/root operation to record dependencies for traversable opposite faces. The current face is already watched. Blocked edges still explicitly watch the opposite face. This removes redundant dependency checks without changing expansion order, route tie-breaking, watched dependencies, endpoint exclusions or the planar exterior.

Subscription lists record the invalidation epoch at which their contents were validated. A prune with no intervening valid-to-invalid cache transition is provably a no-op and skips scanning. An invalidation conservatively makes all older validations stale. Actual pruning still uses the original predicate, FIFO compaction, thresholds and logical subscription counts, so the memory budget and exhaustive fallback remain unchanged. No eager removal or reverse subscription index changes the schedule.

The decorated frontier uses reusable, contiguous two-edge vertex storage and scratch buffers. Exposed-node mapping, fixed-connection parity and smoothing cusp words are computed once per crossing. Edge insertion and traversal order, cusp reduction, annular parity, exact coefficients, state/coefficient budgets and timeout checks remain. This optimization also benefits decorated evaluation without pass moves.

Frontier selection is unchanged: same baseline/early/late alternatives, RNG restoration, and strict improvement in both structural scores; DBC still scores the actual lift. The test timing driver adds sphere-arrow and plane-arrow. The baseline driver is linked against frozen production sources, with source equality checked before reusing unchanged objects; see baseline_driver.json.

## Raw knotoid simplification

Sequential jobs with alternating before/after order. Same projection (.23,.47,1). Raw simplification excludes projection, copying and serialization; one warmup plus three measured samples below 100000 crossings; one sample above that size, with a 90-second worker cap. Polynomial timings include engine construction (and the DBC lift), using three repetitions and mean timings. The evaluator timeout is 3 seconds; worker cap 10 seconds. Failed/partial jobs are not successful timings. Default includes 3D reduction and RIII; isolated disables both. Native knotoids are primary; closed cases are polynomial regression/closure-compatibility controls. No box-knot inputs.

Times below are milliseconds. The 121305-crossing rows are single samples, not medians. These largest stress cases measure simplification only, not their full polynomials.

| Input | Mode | Crossings | Before | After | Speedup |
|---|---|---:|---:|---:|---:|
| monotone-128 | sphere | 1,849 | 8.963 | 9.375 | 0.96× |
| monotone-128 | plane | 1,849 | 8.109 | 8.388 | 0.97× |
| monotone-256 | sphere | 6,365 | 63.639 | 61.494 | 1.03× |
| monotone-256 | plane | 6,365 | 66.457 | 62.295 | 1.07× |
| monotone-512 | sphere | 29,755 | 582.293 | 592.087 | 0.98× |
| monotone-512 | plane | 29,755 | 461.994 | 486.704 | 0.95× |
| monotone-1024 | sphere | 121,305 | 8557.296 | 7604.828 | 1.13× |
| monotone-1024 | plane | 121,305 | 9497.838 | 9061.692 | 1.05× |
| curve-32-1 | sphere | 107 | 0.143 | 0.137 | 1.05× |
| curve-32-1 | plane | 107 | 0.139 | 0.149 | 0.93× |
| curve-32-2 | sphere | 170 | 0.255 | 0.239 | 1.07× |
| curve-32-2 | plane | 170 | 0.239 | 0.230 | 1.04× |
| curve-60-0 | sphere | 382 | 0.524 | 0.548 | 0.96× |
| curve-60-0 | plane | 382 | 0.560 | 0.540 | 1.04× |

Serialized outputs match in 14/14 raw groups.

## Polynomial and pipeline timings

`sphere` is spherical Jones; `plane` is planar loop bracket. `sphere-arrow` and `plane-arrow` exercise spherical arrow and planar loop-arrow evaluation. `dbc` is the annular invariant of the double branched cover. `knot` is the closed compatibility control. Every row uses frontier evaluation.

Mean milliseconds over three repetitions. No-pass before/after uses the respective evaluator implementation; pass before/after also includes protected simplification and unchanged selection. Failed/partial workers are shown by status. `mixed` means not every repetition completed; successful repetitions are still invariant-checked.

| Input | Profile | Mode | No-pass polynomial before | No-pass polynomial after | Pass polynomial before | Pass polynomial after | Pass total before | Pass total after |
|---|---|---|---:|---:|---:|---:|---:|---:|
| curve-32-1 | default | sphere | 5.213 | 4.801 | 0.417 | 0.424 | 5.164 | 5.351 |
| curve-32-1 | default | plane | 7.638 | 3.242 | 0.649 | 0.325 | 5.170 | 4.811 |
| curve-32-1 | default | dbc | 6.614 | 3.599 | 1.587 | 0.931 | 6.716 | 6.579 |
| curve-32-1 | default | sphere-arrow | 10.352 | 4.444 | 0.910 | 0.474 | 5.354 | 4.933 |
| curve-32-1 | default | plane-arrow | 10.323 | 4.562 | 0.955 | 0.493 | 5.563 | 4.882 |
| curve-32-1 | default | knot | 0.190 | 0.199 | 0.188 | 0.192 | 3.762 | 3.786 |
| curve-32-1 | isolated | sphere | 160.356 | 155.240 | 13.306 | 13.266 | 13.837 | 13.824 |
| curve-32-1 | isolated | plane | 361.829 | 149.475 | 27.634 | 11.819 | 28.254 | 12.426 |
| curve-32-1 | isolated | dbc | 254.317 | 109.823 | 55.447 | 25.157 | 57.591 | 27.111 |
| curve-32-1 | isolated | sphere-arrow | 548.517 | 223.773 | 38.781 | 16.450 | 39.329 | 16.975 |
| curve-32-1 | isolated | plane-arrow | 563.419 | 222.169 | 38.737 | 16.685 | 39.387 | 17.308 |
| curve-32-1 | isolated | knot | 61.441 | 61.080 | 0.103 | 0.105 | 0.566 | 0.575 |
| curve-32-2 | default | sphere | 7.786 | 7.606 | 7.683 | 7.454 | 20.997 | 20.512 |
| curve-32-2 | default | plane | 13.957 | 6.944 | 13.935 | 6.986 | 26.541 | 20.021 |
| curve-32-2 | default | dbc | 469.880 | 313.469 | 45.676 | 29.441 | 59.690 | 43.922 |
| curve-32-2 | default | sphere-arrow | 14.286 | 7.130 | 14.074 | 7.135 | 26.870 | 19.645 |
| curve-32-2 | default | plane-arrow | 14.398 | 7.258 | 14.214 | 7.269 | 26.654 | 20.088 |
| curve-32-2 | default | knot | 2.604 | 2.629 | 0.289 | 0.294 | 9.015 | 9.457 |
| curve-32-2 | isolated | sphere | 213.225 | 213.748 | 16.545 | 16.274 | 17.462 | 17.182 |
| curve-32-2 | isolated | plane | 424.726 | 213.898 | 30.616 | 15.249 | 31.634 | 16.326 |
| curve-32-2 | isolated | dbc | resource_limit | resource_limit | resource_limit | resource_limit | resource_limit | resource_limit |
| curve-32-2 | isolated | sphere-arrow | 419.974 | 212.073 | 30.207 | 15.132 | 31.084 | 15.959 |
| curve-32-2 | isolated | plane-arrow | 423.967 | 212.263 | 29.891 | 15.385 | 30.820 | 16.312 |
| curve-32-2 | isolated | knot | mixed | mixed | 0.482 | 0.481 | 1.234 | 1.189 |
| curve-60-0 | default | sphere | 588.573 | 590.982 | 75.226 | 72.880 | 97.952 | 94.994 |
| curve-60-0 | default | plane | 1199.763 | 580.422 | 148.258 | 71.959 | 171.108 | 94.189 |
| curve-60-0 | default | dbc | resource_limit | resource_limit | resource_limit | resource_limit | resource_limit | resource_limit |
| curve-60-0 | default | sphere-arrow | 1209.202 | 635.942 | 156.572 | 77.266 | 178.916 | 99.239 |
| curve-60-0 | default | plane-arrow | 1284.519 | 694.867 | 162.970 | 78.667 | 186.257 | 100.754 |
| curve-60-0 | default | knot | 388.773 | 395.628 | 18.347 | 17.020 | 36.769 | 34.163 |
| curve-60-0 | isolated | sphere | resource_limit | resource_limit | resource_limit | resource_limit | resource_limit | resource_limit |
| curve-60-0 | isolated | plane | resource_limit | resource_limit | resource_limit | resource_limit | resource_limit | resource_limit |
| curve-60-0 | isolated | dbc | resource_limit | resource_limit | resource_limit | resource_limit | resource_limit | resource_limit |
| curve-60-0 | isolated | sphere-arrow | resource_limit | resource_limit | resource_limit | resource_limit | resource_limit | resource_limit |
| curve-60-0 | isolated | plane-arrow | resource_limit | resource_limit | resource_limit | resource_limit | resource_limit | resource_limit |
| curve-60-0 | isolated | knot | resource_limit | resource_limit | 52.571 | 50.689 | 54.455 | 52.570 |

Native pass selections/scores match in 36/36 groups. Both pass variants completed all repetitions in 29 groups; other statuses remain explicit. All available completed polynomials agree across all four variants.

## Alternating repeat controls

Six alternating before/after blocks. Raw: one warmup then three measured repetitions for monotone inputs (200 measured for the small curve), median of six worker medians. Polynomial: five repetitions per worker, median of six worker means. All pairs retain equal polynomial and selection.

| Input / mode / profile | Metric | Before ms | After ms | Speedup |
|---|---|---:|---:|---:|
| monotone-256 / sphere / raw | seconds | 62.579 | 59.860 | 1.05× |
| monotone-256 / plane / raw | seconds | 62.750 | 59.667 | 1.05× |
| monotone-512 / sphere / raw | seconds | 543.882 | 525.645 | 1.03× |
| monotone-512 / plane / raw | seconds | 446.251 | 425.079 | 1.05× |
| curve-32-2 / knot / raw | seconds | 0.167 | 0.165 | 1.01× |
| curve-60-0 / sphere / default | polynomial_seconds | 76.156 | 73.697 | 1.03× |
| curve-60-0 / sphere / default | pipeline_seconds | 98.970 | 96.129 | 1.03× |
| curve-60-0 / plane / default | polynomial_seconds | 151.138 | 71.907 | 2.10× |
| curve-60-0 / plane / default | pipeline_seconds | 174.374 | 94.208 | 1.85× |
| curve-32-1 / sphere-arrow / isolated | polynomial_seconds | 39.590 | 16.415 | 2.41× |
| curve-32-1 / sphere-arrow / isolated | pipeline_seconds | 40.192 | 16.932 | 2.37× |
| curve-32-1 / plane-arrow / isolated | polynomial_seconds | 38.801 | 16.782 | 2.31× |
| curve-32-1 / plane-arrow / isolated | pipeline_seconds | 39.429 | 17.394 | 2.27× |
| curve-32-2 / dbc / default | polynomial_seconds | 45.616 | 28.627 | 1.59× |
| curve-32-2 / dbc / default | pipeline_seconds | 59.636 | 42.450 | 1.40× |
| curve-60-0 / knot / default | polynomial_seconds | 16.892 | 17.378 | 0.97× |
| curve-60-0 / knot / default | pipeline_seconds | 34.072 | 34.946 | 0.97× |
| curve-32-1 / dbc / isolated | polynomial_seconds | 53.782 | 25.184 | 2.14× |
| curve-32-1 / dbc / isolated | pipeline_seconds | 55.722 | 27.131 | 2.05× |

## Extended closed-knot regression control

12 alternating before/after blocks. Raw: one warmup then three measured repetitions for monotone inputs (200 measured for the small curve), median of worker medians. Polynomial: 10 repetitions per worker, median of worker means. All pairs retain equal polynomial and selection.

| Input / mode / profile | Metric | Before ms | After ms | Speedup |
|---|---|---:|---:|---:|
| curve-60-0 / knot / default | polynomial_seconds | 17.051 | 17.077 | 1.00× |
| curve-60-0 / knot / default | pipeline_seconds | 34.324 | 34.234 | 1.00× |

## Interpretation

The alternating medium-sized raw knotoid controls improved about 3–5%. The two 121305-crossing single samples improved 1.13× (spherical) and 1.05× (planar). Small raw cases were mixed in the first sweep; this is not a claim of universal simplification speedup.

The repeated decorated-evaluation controls improved 2.10× for the default planar case, 2.41× for isolated spherical arrow, 2.31× for isolated planar loop-arrow, 1.59× for default DBC and 2.14× for isolated DBC. Corresponding complete pipeline speedups were 1.85×, 2.37×, 2.27×, 1.40× and 2.05×. Classical spherical Jones and closed Jones use the separate evaluator, so they do not receive this allocation optimization.

The six-block closed control initially showed about 3% slower evaluation. A dedicated 12-block, ten-repetition check gave 17.051 -> 17.077 ms for polynomial evaluation and 34.324 -> 34.234 ms for the full pipeline. The initial slowdown did not persist at that magnitude; both selected diagrams and evaluator workload remain identical. Both sets of measurements are retained.


## Validation

- 902 of 903 native CTest cases passed on the first run; the remaining unseeded knotted_core_60.sh passed on rerun. Its projection-frequency mismatch was reproduced identically in the frozen baseline and modified engine at seed 1797007571; the polynomial was unchanged. See projection_retry.json and both CTest logs.
- All 23 Python tests passed against a fresh native extension.
- All 5016 stored classification rows matched both raw and frontier-selected invariants: 1137 planar loop-arrow, 1137 DBC, 156 spherical arrow, and 2586 closure rows. The documented A -> A^-1 closure reference conversion is retained.
- 3729 audited random diagrams retained the baseline fingerprint 3308c4199b2bf3b0. The same 45396 passes, 23382 local reductions, 502692 searches, 2566759 queue pops and 3012145 retraced darts were observed.
- 50000 epoch-validation operations matched unconditional reference pruning, with identical FIFO contents and logical subscription counts across invalidations, generation reuse, clear/recycle and copies. Repeated validated prunes made zero predicate calls.
- The existing independent recursive/exhaustive checks for decorated and annular invariants passed, including cusp algebra, exact large coefficients, annular parity, budget exhaustion and reuse.
- The existing DBC and closed-knot frontier/polynomial regression fixtures passed; the selection policy and its resource budgets were not edited.
- All five ASan/UBSan checks passed: enhanced invariants, DBC frontier, pass invariance, frontier selection and the full randomized topology audit.
- All 14 raw serialized outputs and all 36 frontier selections/scores match the baseline. All completed polynomials match across before/after engines with and without passes, including spherical/planar arrow modes. Both pass engines completed every repetition in 29 groups; seven retained resource-limit outcomes.
- All 26 completed non-DBC frontier workloads retained identical peak state counts, boundary widths and transition counts. DBC frontier counters are not exposed by the diagnostic API; its polynomials, selections and resource outcomes were checked separately.

## Reproduction

Use matching Release compiler, SDK and Boost settings. Save the baseline executables and src tree before editing. To add arrow timing to an older baseline driver, rebuild the affected baseline objects with the helper below; it refuses to reuse objects if other production headers/sources differ.

```sh
python3 tests/build_pass_runtime_baseline.py BASELINE_BUILD build-pass-local
python3 tests/benchmark_pass_search.py BASELINE_BUILD build-pass-local tests/pass_search_results/benchmarks.json
ctest --test-dir build-pass-local --output-on-failure
build-pass-local/tests/classification_pass_audit tests/classification_pass_audit/inputs.tsv classification.tsv
python3 tests/repeat_pass_search.py BASELINE_BUILD build-pass-local repeated_controls.json
python3 tests/repeat_pass_search.py BASELINE_BUILD build-pass-local knot_repeat.json --case curve-60-0:knot:default --blocks 12 --polynomial-repeats 10
python3 tests/verify_frontier_work.py BASELINE_BUILD build-pass-local benchmarks.json frontier_work.json
python3 tests/report_pass_search.py tests/pass_search_results/benchmarks.json tests/PASS_SEARCH_FRONTIER.md
```

Timing changes are specific to these fixtures. Structural scores are heuristics, not general runtime guarantees. The endpoint and planar protections, annular markers and resource limits were not relaxed.
