# Protected pass engine: face storage and reduction queue

Frozen baseline: `4e2684d79f8007f80dea625ebe471fe381c6d64c`. Full build settings, binary/input hashes and samples are in `pass_face_storage_results/benchmarks.json`.

Knotoids are the primary workload. Closed knots are included for closure compatibility and comparison with upstream Knoodle. No box-knot workload is used.

Three changes: face head/length storage traverses existing ribbon successors instead of allocating a vector per face; an indexed binary heap replaces the dirty-crossing tree while retaining exact `(order, crossing ID)` priority; nonplanar input skips the redundant region rebuild before engine import. Planar input retains that rebuild to initialize the marked exterior.

Endpoint-face and exterior exclusions, disk certificates, RI/II rules, bidirectional search, dependency invalidation, reduction order, and frontier selection are unchanged. DBC selection still scores the actual lift; bounded late cleanup and the prior polynomial regression controls remain.

## Native simplification

Sequential jobs; same projection (.23,.47,1). Raw simplification excludes projection, cloning and serialization. Closed knots and inputs up to 100000 crossings: one warmup and three measured samples. Larger open diagrams: one sample, 90-second external cap, no extrapolated speedups. Polynomial stages: three repetitions, mean timings, 3-second evaluation timeout and 10-second worker cap. Failures/timeouts are not successful measurements. Knoodle level 5 is only applied to closed knots, never open knotoids or DBC lifts.

The monotone fixtures are one-bridge unknots when closed, not representative hard knots. The two largest open cases are single samples. Times are milliseconds.

| Input | Mode | Crossings | Before | After | Speedup |
|---|---|---:|---:|---:|---:|
| monotone-128 | knot | 1,887 | 0.986 | 0.652 | 1.51× |
| monotone-128 | sphere | 1,849 | 7.615 | 7.709 | 0.99× |
| monotone-128 | plane | 1,849 | 7.761 | 7.846 | 0.99× |
| monotone-256 | knot | 6,469 | 3.150 | 2.433 | 1.29× |
| monotone-256 | sphere | 6,365 | 61.857 | 64.925 | 0.95× |
| monotone-256 | plane | 6,365 | 61.291 | 62.863 | 0.98× |
| monotone-512 | knot | 29,833 | 15.553 | 10.960 | 1.42× |
| monotone-512 | sphere | 29,755 | 556.510 | 553.708 | 1.01× |
| monotone-512 | plane | 29,755 | 452.980 | 451.018 | 1.00× |
| monotone-1024 | knot | 121,618 | 65.614 | 48.681 | 1.35× |
| monotone-1024 | sphere | 121,305 | 8391.688 | 8030.333 | 1.04× |
| monotone-1024 | plane | 121,305 | 9737.560 | 9473.056 | 1.03× |
| curve-32-1 | knot | 110 | 0.146 | 0.132 | 1.11× |
| curve-32-1 | sphere | 107 | 0.153 | 0.138 | 1.11× |
| curve-32-1 | plane | 107 | 0.141 | 0.152 | 0.93× |
| curve-32-2 | knot | 178 | 0.245 | 0.273 | 0.90× |
| curve-32-2 | sphere | 170 | 0.261 | 0.221 | 1.18× |
| curve-32-2 | plane | 170 | 0.254 | 0.246 | 1.03× |
| curve-60-0 | knot | 394 | 0.694 | 0.667 | 1.04× |
| curve-60-0 | sphere | 382 | 0.545 | 0.522 | 1.04× |
| curve-60-0 | plane | 382 | 0.579 | 0.550 | 1.05× |

Serialized native diagrams match in 21/21 groups.

## Knoodle controls

Upstream commit `88eae5389fcaba0314e87862f1f97c590cf82fda`. The benchmark calls the real CLI preset builder. Level 5 uses its unchanged settings; 5 + local 2 overrides only `local_opt_level=2`. Budgeted 6 overrides `embedding_trials=1` and `rotation_trials=5`, with a 60-second external cap for the four-run job. These are per-reembedding budgets, not a global elapsed-time guarantee. ReAPR is stochastic; no complete deterministic seed is asserted. Projection, cloning and serialization are outside the timer.

All three upstream variants run only on closed controls. They do not implement our endpoint, planar-exterior or annular-axis protections and therefore are not substitutes for spherical/planar knotoid or DBC simplification. Every output from each completed four-run job is polynomial-checked against native output. The largest input polynomials are checked after simplification, not by evaluating the original 121k-crossing diagrams.

| Input | Native after | Knoodle 5 | 5 + local 2 | Budgeted 6 | Final crossings: native / 5 / local2 / 6 |
|---|---:|---:|---:|---:|---|
| monotone-128 | 0.652 | 0.064 | 0.214 | 0.068 | 0 / 0 / 0 / 0 |
| monotone-256 | 2.433 | 0.182 | 0.719 | 0.162 | 0 / 0 / 0 / 0 |
| monotone-512 | 10.960 | 0.819 | 3.650 | 0.816 | 0 / 0 / 0 / 0 |
| monotone-1024 | 48.681 | 4.378 | 16.472 | 4.105 | 0 / 0 / 0 / 0 |
| curve-32-1 | 0.132 | 0.019 | 0.029 | 0.239 | 15 / 15 / 15 / 15 |
| curve-32-2 | 0.273 | 0.045 | 0.074 | 0.853 | 28 / 28 / 28 / 23 |
| curve-60-0 | 0.667 | 0.081 | 0.089 | 1.901 | 68 / 70 / 72 / 63/65/66/70 |

## Frontier polynomial calculations

Default includes 3D reduction and RIII; isolated disables both. Three repetitions per job; mean milliseconds. The evaluator has a 3-second timeout and workers a 10-second cap. Resource limits/timeouts are failures to finish, never extrapolated speedups. These inputs have 107–394 crossings before DBC lifting; the largest stress inputs measure simplification only.

| Input | Profile | Mode | No-pass polynomial | Before polynomial | After polynomial | No-pass total | Before total | After total |
|---|---|---|---:|---:|---:|---:|---:|---:|
| curve-32-1 | default | knot | 0.277 | 0.211 | 0.305 | 4.005 | 4.299 | 5.313 |
| curve-32-1 | default | sphere | 4.290 | 0.379 | 0.387 | 6.557 | 5.006 | 4.866 |
| curve-32-1 | default | plane | 7.270 | 0.640 | 0.679 | 9.396 | 5.261 | 5.301 |
| curve-32-1 | default | dbc | 6.584 | 1.613 | 1.532 | 8.743 | 6.617 | 6.827 |
| curve-32-1 | isolated | knot | 61.695 | 0.107 | 0.106 | 62.034 | 0.583 | 0.593 |
| curve-32-1 | isolated | sphere | 155.125 | 13.758 | 13.734 | 155.440 | 14.371 | 14.322 |
| curve-32-1 | isolated | plane | 364.557 | 28.608 | 28.160 | 365.028 | 29.342 | 28.821 |
| curve-32-1 | isolated | dbc | 252.620 | 54.047 | 54.394 | 253.043 | 56.040 | 56.386 |
| curve-32-2 | default | knot | 2.650 | 0.310 | 0.314 | 10.317 | 9.540 | 9.471 |
| curve-32-2 | default | sphere | 7.750 | 7.586 | 7.527 | 15.126 | 19.990 | 19.847 |
| curve-32-2 | default | plane | 14.004 | 14.006 | 13.813 | 21.553 | 26.900 | 26.555 |
| curve-32-2 | default | dbc | 471.792 | 46.863 | 46.014 | 479.335 | 61.203 | 59.775 |
| curve-32-2 | isolated | knot | mixed | 0.484 | 0.498 | mixed | 1.247 | 1.244 |
| curve-32-2 | isolated | sphere | 207.693 | 15.407 | 15.418 | 208.130 | 16.215 | 16.194 |
| curve-32-2 | isolated | plane | 420.902 | 29.624 | 29.771 | 421.510 | 30.653 | 30.714 |
| curve-32-2 | isolated | dbc | resource_limit | resource_limit | resource_limit | resource_limit | resource_limit | resource_limit |
| curve-60-0 | default | knot | 363.803 | 17.252 | 16.850 | 376.948 | 34.464 | 34.301 |
| curve-60-0 | default | sphere | 551.061 | 72.237 | 73.008 | 563.714 | 93.671 | 94.658 |
| curve-60-0 | default | plane | 1117.657 | 143.623 | 143.891 | 1130.981 | 166.015 | 165.797 |
| curve-60-0 | default | dbc | resource_limit | resource_limit | resource_limit | resource_limit | resource_limit | resource_limit |
| curve-60-0 | isolated | knot | resource_limit | 48.641 | 48.171 | resource_limit | 50.473 | 50.030 |
| curve-60-0 | isolated | sphere | resource_limit | resource_limit | resource_limit | resource_limit | resource_limit | resource_limit |
| curve-60-0 | isolated | plane | resource_limit | resource_limit | resource_limit | resource_limit | resource_limit | resource_limit |
| curve-60-0 | isolated | dbc | resource_limit | resource_limit | resource_limit | resource_limit | resource_limit | resource_limit |

Frontier selections/scores match in 24/24 groups. All available completed polynomials agree. These changes reduce preprocessing overhead while preserving the polynomial workload.

## Alternating repeat controls

Six alternating before/after blocks. Raw: one warmup then three measured repetitions for monotone inputs (200 measured for the small curve), median of six worker medians. Polynomial: five repetitions per worker, median of six worker means. All pairs retain equal polynomial and selection.

| Input / mode / profile | Metric | Before ms | After ms |
|---|---|---:|---:|
| monotone-256 / sphere / raw | seconds | 62.091 | 62.672 |
| monotone-256 / plane / raw | seconds | 61.906 | 63.083 |
| monotone-512 / sphere / raw | seconds | 555.030 | 548.657 |
| monotone-512 / plane / raw | seconds | 452.501 | 446.661 |
| curve-32-2 / knot / raw | seconds | 0.181 | 0.163 |
| curve-60-0 / plane / default | polynomial_seconds | 144.348 | 144.114 |
| curve-60-0 / plane / default | pipeline_seconds | 166.483 | 166.111 |
| curve-32-2 / dbc / default | polynomial_seconds | 45.972 | 45.806 |
| curve-32-2 / dbc / default | pipeline_seconds | 59.924 | 60.068 |
| curve-60-0 / knot / default | polynomial_seconds | 16.738 | 16.751 |
| curve-60-0 / knot / default | pipeline_seconds | 33.728 | 33.720 |
| curve-32-1 / dbc / isolated | polynomial_seconds | 54.350 | 54.278 |
| curve-32-1 / dbc / isolated | pipeline_seconds | 56.336 | 56.261 |

The alternating runs show small, mixed changes for the primary knotoid workload: the 6365-crossing spherical/planar cases are about 1–2% slower, while the 29755-crossing cases are about 1% faster. The largest open cases improved about 4% and 3%, respectively, but each is a single measurement. The 121618-crossing closed control improved 1.35×; Knoodle 5 remains about 11.1× faster than the modified native engine in this matched run.

Repeated planar, DBC and knot polynomial evaluation and total pipeline medians are all within 0.5% of baseline. No polynomial-workload regression was observed. Five of the 24 native polynomial groups still exceed existing resource budgets; 19 complete with both native engines, and 17 complete in every no-pass/before/after repetition. The no-pass isolated curve-32-2 knot group has mixed successful and timed-out repetitions.

Local level 2 was slower than level 5 on these closed controls. Budgeted 6 sometimes reduced nontrivial closed controls further, with extra work and varying outcomes; fewer crossings alone does not establish better frontier complexity. The zero-crossing monotone outputs finish before ReAPR is needed, so their level-6 times do not measure re-embedding.

## Validation

- All 903 native CTest cases passed.
- All 23 Python tests passed against a fresh native extension.
- All three focused AddressSanitizer/UndefinedBehaviorSanitizer tests passed, including the full topology audit.
- All 5016 stored classification rows match for both raw and frontier-selected outputs: 1137 planar loop-arrow, 1137 DBC, 156 spherical arrow, and 2586 over/under-closure rows. Closure rows retain the documented A -> A^-1 reference-convention conversion.
- 3729 randomized topology cases retained the exact frozen fingerprint 3308c4199b2bf3b0, with 45396 passes, 23382 local reductions, 502692 searches, 2566759 queue pops, and 3012145 locally retraced darts.
- Independent face reconstruction, shortest-path and disk-certificate oracles, exhaustive fixed-point checks and zero-subscription fallback passed. Endpoint and exterior protections remain audited after each mutation.
- 50000 deterministic indexed-heap operations matched a std::set reference, including priority ties, duplicate insertion, arbitrary deletion, recycled IDs and independent copies.
- 3529 pass-move test diagrams and 458 invariant comparisons passed, including protected loop cases and DBC. The 2982-diagram disk audit passed 596400 certificate comparisons.
- All seven closed controls matched native Jones polynomials under each of Knoodle 5, 5 + local 2 and budgeted 6 (21 separate comparisons). Timed-run output checks are also recorded in benchmarks.json.
- The explicit DBC curve-32-2 and closed curve-60-0 frontier/polynomial regression fixtures passed.
- All 84 timed Knoodle outputs (7 controls × 3 variants × 4 runs) matched native Jones polynomials; all 21 raw native outputs and all 24 frontier selections/scores matched the frozen baseline.

## Limits and reproduction

The remaining face traversal, protected dual searches, dependency tracking and pass scheduling still cost time. This change does not implement persistent pass-walk continuation or eliminate affected-face retracing. There is no claim of Knoodle-equivalent or million-vertex end-to-end performance.

Build the frozen baseline and modified code with matching Release settings, then:

```sh
python3 tests/benchmark_pass_selection.py BASELINE_BUILD build-pass-local tests/pass_face_storage_results/benchmarks.json --require-identical --knoodle-variants
ctest --test-dir build-pass-local --output-on-failure
build-pass-local/tests/classification_pass_audit tests/classification_pass_audit/inputs.tsv classification.tsv
python3 tests/verify_native_knoodle.py build-pass-local knoodle_invariants.json --variants
python3 tests/repeat_pass_face_storage.py BASELINE_BUILD build-pass-local repeated_controls.json
python3 tests/report_pass_face_storage.py tests/pass_face_storage_results/benchmarks.json tests/PASS_FACE_STORAGE.md
```
