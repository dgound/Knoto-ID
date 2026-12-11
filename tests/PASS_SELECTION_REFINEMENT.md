# Bounded late-pass selection

The two polynomial regressions came from choosing a different reduction trajectory. Early passes alter the subsequent random RIII moves; the final single-search pass cleanup can also change frontier order. The ordinary no-pass result was already available, but selection did not try pass cleanup on that result.

Selection now tries one pass-only cleanup of the ordinary result when RIII is enabled and that result has at most 256 crossings. It reuses the computed baseline and does not rerun RIII. The late candidate replaces the current choice only when both maximum frontier width and estimated work improve. Conflicting scores and ties keep the incumbent. DBC candidates are scored on the actual solid-torus lifts.

The 256-crossing limit is an implementation work budget, not a mathematical cutoff. Larger residual diagrams, calls without RIII, and already trivial candidates skip this extra attempt. The single-search pass engine, local scheduling, endpoint/planar exclusions and disk certificates are unchanged. The raw simplifier executable is byte-identical to the frozen baseline. CLI and Python share the selection policy.

## Regression controls

All measurements below were rerun sequentially with the same Release compiler, SDK and Boost settings. “Older” is the in-place engine before the loop-collapse/local-scheduling changes; “Local” is the fast single-search engine before this selection fix. Mean milliseconds over three polynomial runs; total includes preprocessing.

| Case | Older polynomial | Local polynomial | Fixed polynomial | Older total | Local total | Fixed total |
|---|---:|---:|---:|---:|---:|---:|
| curve-32-2 / dbc / default | 185.526 | 632.399 | 54.861 | 201.951 | 646.929 | 69.656 |
| curve-60-0 / knot / default | 63.447 | 524.645 | 19.523 | 81.609 | 542.412 | 37.627 |

Selected frontier widths for curve-32-2 / dbc (older/local/fixed): 16/18/16.

Selected frontier widths for curve-60-0 / knot (older/local/fixed): 18/20/16.

## Simplification runtime

Sequential jobs; same projection (.23,.47,1). Raw simplification excludes projection, cloning and serialization. Closed knots and inputs up to 100000 crossings: one warmup and three measured samples. Larger open diagrams: one sample, 90-second external cap, no extrapolated speedups. Polynomial stages: three repetitions, mean timings, 3-second evaluation timeout and 10-second worker cap. Failures/timeouts are not successful measurements. Knoodle level 5 is only applied to closed knots, never open knotoids or DBC lifts.

The monotone inputs are constructed one-bridge unknots when closed, not a representative hard-knot sample. Knoodle uses the actual CLI simplify-5 preset. It is only a closed-knot control: this upstream invocation lacks the required endpoint/planar/annular protections. The two native raw simplifier binaries are identical, so their timing differences measure run-to-run variation rather than a code change. Milliseconds below.

| Input | Mode | Crossings | Local ms | Fixed ms | Knoodle 5 ms |
|---|---|---:|---:|---:|---:|
| monotone-128 | knot | 1,887 | 1.122 | 1.144 | 0.054 |
| monotone-128 | sphere | 1,849 | 14.737 | 14.394 | not_applicable |
| monotone-128 | plane | 1,849 | 14.529 | 15.054 | not_applicable |
| monotone-256 | knot | 6,469 | 4.260 | 4.622 | 0.186 |
| monotone-256 | sphere | 6,365 | 133.412 | 131.342 | not_applicable |
| monotone-256 | plane | 6,365 | 130.034 | 130.570 | not_applicable |
| monotone-512 | knot | 29,833 | 25.294 | 24.333 | 0.948 |
| monotone-512 | sphere | 29,755 | 1449.177 | 1448.236 | not_applicable |
| monotone-512 | plane | 29,755 | 1172.750 | 1154.544 | not_applicable |
| monotone-1024 | knot | 121,618 | 119.793 | 116.564 | 9.098 |
| monotone-1024 | sphere | 121,305 | 23454.375 | 22038.838 | not_applicable |
| monotone-1024 | plane | 121,305 | 25901.287 | 25333.253 | not_applicable |
| curve-32-1 | knot | 110 | 0.159 | 0.159 | 0.018 |
| curve-32-1 | sphere | 107 | 0.191 | 0.175 | not_applicable |
| curve-32-1 | plane | 107 | 0.188 | 0.185 | not_applicable |
| curve-32-2 | knot | 178 | 0.257 | 0.265 | 0.030 |
| curve-32-2 | sphere | 170 | 0.290 | 0.289 | not_applicable |
| curve-32-2 | plane | 170 | 0.301 | 0.296 | not_applicable |
| curve-60-0 | knot | 394 | 0.838 | 0.829 | 0.061 |
| curve-60-0 | sphere | 382 | 0.725 | 0.726 | not_applicable |
| curve-60-0 | plane | 382 | 0.749 | 0.731 | not_applicable |

Serialized outputs match for 21/21 comparable raw simplification pairs.

## Full polynomial suite

All use frontier evaluation. `default` enables 3D reduction and RIII; `isolated` disables both. Mean milliseconds over three completed runs, with a three-second evaluation timeout and ten-second worker cap. Input diagrams have 107–394 crossings before DBC lifting. The much larger protected stress cases above measure simplification only; their full polynomials were not computed. Timeouts and resource limits are not successful timings.

| Input | Profile | Mode | No-pass polynomial | Local polynomial | Fixed polynomial | No-pass total | Local total | Fixed total |
|---|---|---|---:|---:|---:|---:|---:|---:|
| curve-32-1 | default | knot | 0.254 | 0.201 | 0.220 | 3.365 | 4.202 | 4.238 |
| curve-32-1 | default | sphere | 4.193 | 0.417 | 0.415 | 6.388 | 5.298 | 5.329 |
| curve-32-1 | default | plane | 7.899 | 0.682 | 0.691 | 10.165 | 5.547 | 5.539 |
| curve-32-1 | default | dbc | 6.870 | 1.613 | 1.584 | 9.289 | 6.969 | 7.092 |
| curve-32-1 | isolated | knot | 71.168 | 0.108 | 0.104 | 71.552 | 0.674 | 0.629 |
| curve-32-1 | isolated | sphere | 214.531 | 14.438 | 14.603 | 214.945 | 15.168 | 15.287 |
| curve-32-1 | isolated | plane | 481.232 | 30.267 | 30.048 | 481.764 | 31.111 | 30.858 |
| curve-32-1 | isolated | dbc | 301.999 | 58.947 | 59.286 | 302.525 | 61.201 | 61.566 |
| curve-32-2 | default | knot | 2.798 | 0.308 | 0.329 | 11.048 | 10.188 | 9.828 |
| curve-32-2 | default | sphere | 8.195 | 8.301 | 8.131 | 16.001 | 21.881 | 21.974 |
| curve-32-2 | default | plane | 15.377 | 15.456 | 15.495 | 23.302 | 28.940 | 29.560 |
| curve-32-2 | default | dbc | 613.135 | 632.399 | 54.861 | 621.881 | 646.929 | 69.656 |
| curve-32-2 | isolated | knot | timeout | 0.508 | 0.514 | timeout | 1.295 | 1.339 |
| curve-32-2 | isolated | sphere | 267.397 | 16.521 | 16.750 | 267.939 | 17.526 | 17.780 |
| curve-32-2 | isolated | plane | 559.197 | 32.225 | 32.405 | 559.924 | 33.396 | 33.608 |
| curve-32-2 | isolated | dbc | timeout | resource_limit | resource_limit | timeout | resource_limit | resource_limit |
| curve-60-0 | default | knot | 538.341 | 524.645 | 19.523 | 552.132 | 542.412 | 37.627 |
| curve-60-0 | default | sphere | 785.780 | 85.378 | 85.679 | 799.470 | 108.661 | 108.702 |
| curve-60-0 | default | plane | 1579.035 | 171.777 | 172.096 | 1593.273 | 195.447 | 196.204 |
| curve-60-0 | default | dbc | resource_limit | timeout | resource_limit | resource_limit | timeout | resource_limit |
| curve-60-0 | isolated | knot | resource_limit | 62.114 | 61.984 | resource_limit | 64.314 | 64.120 |
| curve-60-0 | isolated | sphere | resource_limit | resource_limit | resource_limit | resource_limit | resource_limit | resource_limit |
| curve-60-0 | isolated | plane | resource_limit | resource_limit | resource_limit | resource_limit | resource_limit | resource_limit |
| curve-60-0 | isolated | dbc | resource_limit | resource_limit | resource_limit | resource_limit | resource_limit | resource_limit |

All three main variants returned matching polynomials in 17 groups. Every other available completed polynomial, including the older regression controls, also matched.

## Validation

- All 903 native CTest cases passed.
- All 23 Python tests passed against a freshly rebuilt extension, including the two frontier regression fixtures.
- All three focused AddressSanitizer/UndefinedBehaviorSanitizer tests passed: pass invariance, frontier selection (including the new bounded refinement), and the full topology audit.
- Both regression fixtures now require selected frontier width at most 16 and equal polynomial invariants. Existing acceptance/rejection, exact baseline retention, and subsequent RNG-state tests pass.
- The bounded-refinement tests verify that large residual diagrams and no-RIII calls make only the original two cost evaluations. An exception during late scoring restores the baseline RNG and leaves the ordinary diagram intact.
- All 5016 stored classification rows matched in raw and frontier-selected output: 1137 planar loop-arrow, 1137 DBC, 156 spherical arrow, and 2586 closure rows. The first 2430 use stored values directly; closure rows retain the previously documented A -> A^-1 convention conversion.
- 3529 pass-move test diagrams and 458 invariant comparisons passed, including successful protected loop collapses and direct DBC checks.
- 3729 randomized topology cases passed, with 45396 accepted passes/shortcuts and 23382 local reductions. Independent face traversals, reference shortest distances, disk certificates, exhaustive scheduler fixed points and forced bounded-memory fallback were checked.
- The 2982-diagram certificate audit passed, including 596400 disk-certificate comparisons.
- All seven actual Knoodle simplify-5 closed controls matched the native output Jones polynomials.
- The raw simplifier executable is byte-identical to the frozen local-engine baseline; the single-search pass engine and protections have no changes in this fix.

## Limits and reproduction

The refinement prevents a worse pair of frontier estimates from replacing an accepted candidate, but these estimates remain heuristics for actual polynomial runtime. The bounded extra pass attempt adds preprocessing work on eligible small diagrams. It does not promise improvement on every input or Knoodle-equivalent simplification speed.

The frozen Local source is reconstructed by applying `pass_selection_results/baseline.patch` to `1d1eebe`; the patch was verified against the recorded source hashes. The older control uses the baseline documented in `LOCAL_PASS_MOVES.md`. Binary hashes and full build settings are included in the measurement JSON.

```sh
python3 tests/benchmark_pass_selection.py LOCAL_BASELINE_BUILD build-pass-local tests/pass_selection_results/benchmarks.json --legacy OLDER_INPLACE_BUILD
build-pass-local/tests/classification_pass_audit tests/classification_pass_audit/inputs.tsv classification.tsv
python3 tests/verify_native_knoodle.py build-pass-local knoodle_invariants.json
python3 tests/report_selection_refinement.py tests/pass_selection_results/benchmarks.json tests/PASS_SELECTION_REFINEMENT.md
```
