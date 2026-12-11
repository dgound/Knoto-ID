# Protected pass-engine bookkeeping

Frozen baseline: `1f4603e71a8d65ab14a78c89e9415c9dd37c7962`. Same Release compiler, SDK, Boost and inputs; full build settings and binary hashes are in `pass_bookkeeping_results/benchmarks.json`.

The engine now caches sorted face adjacency and arc-side/protection information. Uncontracted faces no longer sort outgoing edges for every search. Contracted components retain the same ascending-arc tie-break and single bidirectional search. Touched faces invalidate their adjacency; retracing updates arc sides on both sides of each changed arc.

Failed-search subscriptions use pooled fixed-size blocks with FIFO invalidation order, in-place pruning and reuse. The same linear subscription budget and exhaustive fallback remain. Support faces use stamped deduplication followed by one deterministic sort. Retracing schedules each crossing once at its first encounter, including the previous/next visits needed when protected faces grow. Dirty-crossing membership avoids duplicate tree insertions. Search and disk workspaces are allocated only when needed, and the constructor takes the input crossing vector by const reference.

Endpoint faces, planar exterior exclusions, disk certificates, local RI/II rules and frontier selection (including bounded late cleanup and scoring the actual DBC lift) are unchanged. Debug audits independently reconstruct cached adjacency and protections after mutations. Exact output compatibility is checked as well as polynomial equality.

## Simplification runtime

Sequential jobs; same projection (.23,.47,1). Raw simplification excludes projection, cloning and serialization. Closed knots and inputs up to 100000 crossings: one warmup and three measured samples. Larger open diagrams: one sample, 90-second external cap, no extrapolated speedups. Polynomial stages: three repetitions, mean timings, 3-second evaluation timeout and 10-second worker cap. Failures/timeouts are not successful measurements. Knoodle level 5 is only applied to closed knots, never open knotoids or DBC lifts.

The monotone inputs are constructed one-bridge unknots when closed, not a sample of hard knots. Knoodle runs the actual CLI simplify-5 preset (no ReAPR embedding trials). Its unprotected reducer is a closed-knot control only. Open spherical/planar knotoids and annular DBC lifts are not passed through it. DBC preprocessing uses the protected planar engine; its selection, lifting and evaluation appear below. Times are milliseconds.

| Input | Mode | Crossings | Before | After | Speedup | Knoodle 5 |
|---|---|---:|---:|---:|---:|---:|
| monotone-128 | knot | 1,887 | 1.322 | 0.941 | 1.40× | 0.062 |
| monotone-128 | sphere | 1,849 | 14.420 | 8.360 | 1.72× | not_applicable |
| monotone-128 | plane | 1,849 | 14.600 | 8.592 | 1.70× | not_applicable |
| monotone-256 | knot | 6,469 | 4.292 | 3.496 | 1.23× | 0.191 |
| monotone-256 | sphere | 6,365 | 129.228 | 79.023 | 1.64× | not_applicable |
| monotone-256 | plane | 6,365 | 129.952 | 74.827 | 1.74× | not_applicable |
| monotone-512 | knot | 29,833 | 23.376 | 19.532 | 1.20× | 1.327 |
| monotone-512 | sphere | 29,755 | 1433.232 | 924.596 | 1.55× | not_applicable |
| monotone-512 | plane | 29,755 | 1194.920 | 732.857 | 1.63× | not_applicable |
| monotone-1024 | knot | 121,618 | 124.874 | 103.504 | 1.21× | 9.210 |
| monotone-1024 | sphere | 121,305 | 24124.901 | 15880.631 | 1.52× | not_applicable |
| monotone-1024 | plane | 121,305 | 29278.033 | 18876.834 | 1.55× | not_applicable |
| curve-32-1 | knot | 110 | 0.164 | 0.167 | 0.99× | 0.018 |
| curve-32-1 | sphere | 107 | 0.166 | 0.231 | 0.72× | not_applicable |
| curve-32-1 | plane | 107 | 0.207 | 0.153 | 1.35× | not_applicable |
| curve-32-2 | knot | 178 | 0.275 | 0.258 | 1.07× | 0.027 |
| curve-32-2 | sphere | 170 | 0.303 | 0.265 | 1.14× | not_applicable |
| curve-32-2 | plane | 170 | 0.340 | 0.269 | 1.26× | not_applicable |
| curve-60-0 | knot | 394 | 0.933 | 0.826 | 1.13× | 0.065 |
| curve-60-0 | sphere | 382 | 0.708 | 0.612 | 1.16× | not_applicable |
| curve-60-0 | plane | 382 | 0.857 | 0.589 | 1.45× | not_applicable |

Identical serialized diagrams: 21/21. The two largest open cases are single samples, not medians.

An isolated dependency-storage comparison used the optimized engine with only its subscription lists reverted to the original vector implementation. One warmup and three measured samples on monotone-512; output diagrams matched:

| Mode | Vector dependencies ms | Pooled dependencies ms | Speedup |
|---|---:|---:|---:|
| sphere | 1046.519 | 934.446 | 1.12× |
| plane | 831.536 | 762.889 | 1.09× |

## Polynomial runtime and regression controls

All use frontier evaluation. `default` enables 3D reduction and RIII; `isolated` disables both. Three repetitions, mean milliseconds. Inputs have 107–394 crossings before DBC lifting. The 121k-crossing stress cases above measure simplification only; their full polynomials were not computed. Timeouts/resource limits remain explicit failures to complete, not speedups.

| Input | Profile | Mode | No-pass polynomial | Before polynomial | After polynomial | No-pass total | Before total | After total |
|---|---|---|---:|---:|---:|---:|---:|---:|
| curve-32-1 | default | knot | 0.267 | 0.212 | 0.255 | 3.446 | 4.109 | 4.473 |
| curve-32-1 | default | sphere | 4.205 | 0.406 | 0.424 | 6.390 | 5.352 | 5.168 |
| curve-32-1 | default | plane | 7.850 | 0.705 | 0.680 | 10.176 | 5.552 | 5.744 |
| curve-32-1 | default | dbc | 6.967 | 1.629 | 1.657 | 9.287 | 7.337 | 7.337 |
| curve-32-1 | isolated | knot | 74.729 | 0.114 | 0.115 | 75.192 | 0.663 | 0.683 |
| curve-32-1 | isolated | sphere | 257.407 | 14.745 | 15.148 | 257.829 | 15.489 | 15.895 |
| curve-32-1 | isolated | plane | 535.243 | 30.595 | 30.442 | 535.821 | 31.468 | 31.260 |
| curve-32-1 | isolated | dbc | 325.307 | 60.724 | 62.204 | 325.870 | 63.050 | 64.543 |
| curve-32-2 | default | knot | 2.805 | 0.320 | 0.337 | 11.124 | 9.722 | 9.805 |
| curve-32-2 | default | sphere | 8.398 | 8.368 | 8.497 | 16.285 | 21.539 | 21.715 |
| curve-32-2 | default | plane | 15.969 | 15.862 | 15.589 | 23.957 | 29.521 | 30.059 |
| curve-32-2 | default | dbc | 684.943 | 59.600 | 59.935 | 693.369 | 74.918 | 75.153 |
| curve-32-2 | isolated | knot | timeout | 0.515 | 0.538 | timeout | 1.383 | 1.395 |
| curve-32-2 | isolated | sphere | 313.304 | 16.999 | 17.448 | 313.888 | 18.072 | 18.454 |
| curve-32-2 | isolated | plane | 630.879 | 32.842 | 32.849 | 631.572 | 34.084 | 34.033 |
| curve-32-2 | isolated | dbc | resource_limit | timeout | resource_limit | resource_limit | timeout | resource_limit |
| curve-60-0 | default | knot | 605.593 | 20.561 | 20.106 | 619.654 | 38.937 | 38.245 |
| curve-60-0 | default | sphere | 907.858 | 91.493 | 89.106 | 921.130 | 115.195 | 112.062 |
| curve-60-0 | default | plane | 1695.008 | 173.747 | 182.383 | 1708.586 | 197.894 | 206.724 |
| curve-60-0 | default | dbc | resource_limit | timeout | resource_limit | resource_limit | timeout | resource_limit |
| curve-60-0 | isolated | knot | resource_limit | 72.224 | 71.666 | resource_limit | 74.475 | 73.749 |
| curve-60-0 | isolated | sphere | resource_limit | resource_limit | resource_limit | resource_limit | resource_limit | resource_limit |
| curve-60-0 | isolated | plane | resource_limit | resource_limit | resource_limit | resource_limit | resource_limit | resource_limit |
| curve-60-0 | isolated | dbc | resource_limit | resource_limit | resource_limit | resource_limit | resource_limit | resource_limit |

All three variants completed with equal polynomials in 17 groups. Every other available completed polynomial also matched. Frontier selections and scores match in 24/24 groups.

This optimization reduces simplification overhead. It intentionally preserves the selected diagrams and polynomial workload; it does not claim a new acceleration of frontier evaluation itself. The earlier DBC and knot regressions remain covered by explicit width-at-most-16 tests and the two default-profile benchmark fixtures.

The first sweep had a slower sub-millisecond raw sample and slightly slower planar/DBC polynomial samples. These were repeated with alternating run order; the original measurements above are retained.

Six alternating before/after blocks. Raw: 201 repetitions per worker, first discarded, median of six worker medians. Polynomial: five repetitions per worker, median of six worker means. All pairs retain equal polynomial and selection.

| Input / mode / profile | Metric | Before ms | After ms |
|---|---|---:|---:|
| curve-32-1 / sphere / raw | seconds | 0.135 | 0.115 |
| curve-60-0 / plane / default | polynomial_seconds | 175.129 | 173.477 |
| curve-60-0 / plane / default | pipeline_seconds | 199.066 | 197.456 |
| curve-32-1 / dbc / isolated | polynomial_seconds | 59.062 | 59.609 |
| curve-32-1 / dbc / isolated | pipeline_seconds | 61.368 | 61.820 |

On these repeats the raw slowdown did not persist. Both polynomial medians and their total runtimes were within 1% of the baseline; every selection and polynomial still matched.

## Validation

- All 903 native CTest cases passed.
- All 23 Python tests passed against a fresh native extension, including the existing DBC and knot frontier-regression fixtures.
- All three focused AddressSanitizer/UndefinedBehaviorSanitizer tests passed: pass invariance, frontier selection and the full topology audit.
- All 5016 stored classification rows matched for raw and frontier-selected output: 1137 planar loop-arrow, 1137 DBC, 156 spherical arrow and 2586 closure rows. The first 2430 use stored values directly; closure rows retain the documented A -> A^-1 convention conversion.
- 3529 pass-move test diagrams and 458 invariant comparisons passed, including protected loop collapses and direct DBC comparisons.
- 3729 randomized topology cases retained exactly the frozen engine output fingerprint 3308c4199b2bf3b0, with identical 45396 passes/shortcuts, 23382 local reductions, 502692 searches and 2566759 queue pops.
- Independent face reconstruction, shortest-distance and disk-certificate oracles, exhaustive fixed-point scheduling and zero-subscription-budget fallback all passed. Debug audits also validate cached arc sides, protected flags and sorted face adjacency after mutations.
- Pooled subscriptions passed 30000 deterministic operations against FIFO vectors, including cross-block pruning, block recycling, empty lists and copy independence.
- The 2982-diagram certificate audit passed all 596400 disk-certificate comparisons.
- All seven actual Knoodle simplify-5 closed controls matched the native output Jones polynomials.

## Remaining gap and reproduction

Knoodle still has a tighter closed-knot loop: it can continue discovering/collapsing loops in one pass walk and repair cached left-dart successors locally. This native engine retains face-boundary retracing, a dirty RI/II tree and work-queue traffic. Protected open searches still traverse large dual neighborhoods and record dependencies. The protections are retained; these measurements do not establish Knoodle-equivalent performance or million-vertex end-to-end performance.

Build the frozen baseline revision separately with identical Release settings, then:

```sh
python3 tests/benchmark_pass_selection.py BASELINE_BUILD build-pass-local tests/pass_bookkeeping_results/benchmarks.json --baseline-commit 1f4603e71a8d65ab14a78c89e9415c9dd37c7962 --require-identical
ctest --test-dir build-pass-local --output-on-failure
build-pass-local/tests/classification_pass_audit tests/classification_pass_audit/inputs.tsv classification.tsv
python3 tests/verify_native_knoodle.py build-pass-local knoodle_invariants.json
python3 tests/repeat_pass_bookkeeping.py BASELINE_BUILD build-pass-local tests/pass_bookkeeping_results/repeated_controls.json
python3 tests/report_pass_bookkeeping.py tests/pass_bookkeeping_results/benchmarks.json tests/PASS_BOOKKEEPING.md
```
