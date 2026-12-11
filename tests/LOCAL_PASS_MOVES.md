# Protected loop collapse and local pass scheduling

The native engine collapses uniform over/under loops before searching for a reroute. Endpoint faces and the planar exterior remain excluded; protected loops require the same supporting-disk certificate as ordinary pass moves. DBC simplifies the planar knotoid before lifting, preserving the solid-torus boundary data. The frontier guard is unchanged.

The second search for the legacy global route tie-break is removed. A single bidirectional search uses deterministic local arc ordering. A local queue revisits changed face boundaries and adjacent run starts, including starts created when protected faces grow. Failed searches subscribe to face changes, with a linear memory cap and exhaustive fallback sweeps for uncached failures. Watcher cleanup is amortized. Output is exported only after accepted moves.

Baseline: the immediately preceding in-place native engine, frozen before these changes. Reconstruct its source by applying `local_pass_results/baseline.patch` to `1d1eebe`. Source hashes, binary hashes and full build settings accompany the measurements. Both native builds use Release, the same compiler, SDK 27.2 and Boost.

## Simplification runtime

Sequential jobs; same projection (.23,.47,1). Raw simplification excludes projection, cloning and serialization. Up to 10000 crossings: one warmup and three measured samples. Larger diagrams: one sample, 25-second external cap (90 seconds above 100000 crossings), no extrapolated speedups. Polynomial stages: three repetitions, mean timings, 3-second evaluation timeout and 10-second worker cap. Failures/timeouts are not successful measurements. Knoodle level 5 is only applied to closed knots, never open knotoids or DBC lifts.

The monotone inputs have 128–1,024 vertices and are constructed one-bridge unknots when closed; they are stress tests, not representative hard-knot samples. Knoodle uses its actual CLI simplify-level-5 settings. Its closed-knot results are controls, not protected knotoid/DBC benchmarks. Milliseconds below; larger inputs have only one timed sample.

| Input | Mode | Crossings | Previous in-place ms | Optimized ms | Speedup | Knoodle 5 ms |
|---|---|---:|---:|---:|---:|---:|
| monotone-128 | knot | 1,887 | 3.191 | 1.109 | 2.88× | 0.057 |
| monotone-128 | sphere | 1,849 | 21.586 | 14.335 | 1.51× | not_applicable |
| monotone-128 | plane | 1,849 | 25.411 | 14.790 | 1.72× | not_applicable |
| monotone-256 | knot | 6,469 | 31.968 | 4.279 | 7.47× | 0.188 |
| monotone-256 | sphere | 6,365 | 342.359 | 127.536 | 2.68× | not_applicable |
| monotone-256 | plane | 6,365 | 347.088 | 128.583 | 2.70× | not_applicable |
| monotone-512 | knot | 29,833 | 453.588 | 25.466 | 17.81× | 0.987 |
| monotone-512 | sphere | 29,755 | 7454.016 | 1466.901 | 5.08× | not_applicable |
| monotone-512 | plane | 29,755 | 4571.256 | 1249.333 | 3.66× | not_applicable |
| monotone-1024 | knot | 121,618 | 1872.611 | 133.304 | 14.05× | 9.563 |
| monotone-1024 | sphere | 121,305 | wall_timeout | 23664.688 | — | not_applicable |
| monotone-1024 | plane | 121,305 | wall_timeout | 28098.597 | — | not_applicable |
| curve-32-1 | knot | 110 | 0.199 | 0.154 | 1.29× | 0.017 |
| curve-32-1 | sphere | 107 | 0.215 | 0.178 | 1.21× | not_applicable |
| curve-32-1 | plane | 107 | 0.199 | 0.173 | 1.15× | not_applicable |
| curve-32-2 | knot | 178 | 0.470 | 0.266 | 1.76× | 0.028 |
| curve-32-2 | sphere | 170 | 0.413 | 0.280 | 1.47× | not_applicable |
| curve-32-2 | plane | 170 | 0.449 | 0.303 | 1.48× | not_applicable |
| curve-60-0 | knot | 394 | 1.441 | 0.819 | 1.76× | 0.060 |
| curve-60-0 | sphere | 382 | 1.118 | 0.725 | 1.54× | not_applicable |
| curve-60-0 | plane | 382 | 0.999 | 0.703 | 1.42× | not_applicable |

Identical serialized reduced diagrams: 4/19 comparable pairs. Different reduction orders can yield different valid diagrams, especially for closed knots. The checks below compare invariants, rather than requiring every reduced diagram to be identical.

## Work counters

Measured separately from runtime, after ordinary RI/II simplification. A full sweep count of one means only the initial queue population; no fallback sweep was needed. Blocked loops below failed the disk certificate; endpoint/exterior exclusions can also reject loops before that check.

| Input | Mode | Final crossings | Loop collapses | Blocked loops | Path searches | Full sweeps |
|---|---|---:|---:|---:|---:|---:|
| monotone-128 | knot | 0 | 43 | 0 | 0 | 1 |
| monotone-512 | knot | 0 | 215 | 0 | 0 | 1 |
| monotone-1024 | knot | 0 | 466 | 0 | 0 | 1 |
| monotone-512 | sphere | 27,204 | 0 | 227 | 16,130 | 1 |
| monotone-512 | plane | 27,286 | 0 | 139 | 14,844 | 1 |

The large closed controls now need no path searches. On the 29,755-crossing open controls, loop certificates reject every potential collapse encountered; their gains come from the single search, local scheduling, and cache changes. Separate invariant fixtures exercise successful protected loop collapses.

## Polynomial and full-pipeline runtime

Mean milliseconds over three repetitions. `default` includes 3D reduction and RIII; `isolated` disables those. Each evaluation has a 3-second polynomial timeout and a 10-second worker cap. Only fully completed groups receive timings. Total time includes input/projection, simplification/selection, and polynomial evaluation. These polynomial inputs have 107–394 crossings before any DBC lift; the much larger stress inputs above measure simplification only. All engines below use frontier; both pass variants use the same cost guard. A faster simplifier need not accelerate the polynomial stage when the selected diagram is unchanged.

| Input | Profile | Mode | No-pass polynomial | Old-pass polynomial | Optimized polynomial | No-pass total | Old-pass total | Optimized total |
|---|---|---|---:|---:|---:|---:|---:|---:|
| curve-32-1 | default | knot | 0.281 | 0.119 | 0.246 | 3.362 | 4.130 | 4.378 |
| curve-32-1 | default | sphere | 4.291 | 0.453 | 0.421 | 6.524 | 5.123 | 5.139 |
| curve-32-1 | default | plane | 7.978 | 0.699 | 0.698 | 10.406 | 5.597 | 5.665 |
| curve-32-1 | default | dbc | 7.059 | 1.614 | 1.651 | 9.493 | 7.452 | 6.986 |
| curve-32-1 | isolated | knot | 78.257 | 0.165 | 0.105 | 78.650 | 0.767 | 0.652 |
| curve-32-1 | isolated | sphere | 232.640 | 230.377 | 14.356 | 233.035 | 231.157 | 15.079 |
| curve-32-1 | isolated | plane | 504.853 | 513.399 | 32.038 | 505.404 | 514.296 | 32.893 |
| curve-32-1 | isolated | dbc | 329.143 | 320.272 | 59.975 | 329.705 | 322.622 | 62.308 |
| curve-32-2 | default | knot | 2.855 | 0.749 | 0.334 | 11.060 | 10.221 | 9.779 |
| curve-32-2 | default | sphere | 8.620 | 8.457 | 8.349 | 16.611 | 23.996 | 22.065 |
| curve-32-2 | default | plane | 15.787 | 15.553 | 15.623 | 24.044 | 30.937 | 29.185 |
| curve-32-2 | default | dbc | 660.283 | 197.213 | 654.629 | 668.516 | 213.124 | 669.721 |
| curve-32-2 | isolated | knot | timeout | 0.723 | 0.511 | timeout | 1.874 | 1.368 |
| curve-32-2 | isolated | sphere | 286.617 | 17.190 | 16.929 | 287.186 | 18.393 | 17.973 |
| curve-32-2 | isolated | plane | 584.373 | 34.540 | 34.506 | 585.110 | 35.920 | 35.767 |
| curve-32-2 | isolated | dbc | resource_limit | timeout | resource_limit | resource_limit | timeout | resource_limit |
| curve-60-0 | default | knot | 646.479 | 73.362 | 647.814 | 660.365 | 91.742 | 666.080 |
| curve-60-0 | default | sphere | 875.468 | 852.113 | 88.524 | 888.792 | 884.940 | 111.785 |
| curve-60-0 | default | plane | 1654.638 | 1664.003 | 175.880 | 1668.561 | 1696.931 | 200.330 |
| curve-60-0 | default | dbc | resource_limit | resource_limit | timeout | resource_limit | resource_limit | timeout |
| curve-60-0 | isolated | knot | resource_limit | 86.237 | 71.959 | resource_limit | 89.100 | 74.136 |
| curve-60-0 | isolated | sphere | resource_limit | resource_limit | resource_limit | resource_limit | resource_limit | resource_limit |
| curve-60-0 | isolated | plane | resource_limit | resource_limit | resource_limit | resource_limit | resource_limit | resource_limit |
| curve-60-0 | isolated | dbc | resource_limit | resource_limit | resource_limit | resource_limit | resource_limit | resource_limit |

The frontier guard compares the new candidate with the ordinary no-pass diagram, not with the candidate produced by the previous pass engine. It therefore does not guarantee dominance over the previous pass implementation.

Polynomial regression: curve-32-2 / default / dbc changes from 197.21 to 654.63 ms (3.32× slower). Selected frontier width changes from 16 to 18; the new candidate was accepted. The guard preserves its comparison with the no-pass baseline but cannot recover the previous engine's different candidate.

Polynomial regression: curve-60-0 / default / knot changes from 73.36 to 647.81 ms (8.83× slower). Selected frontier width changes from 18 to 20; the new candidate was rejected, retaining the ordinary baseline. The guard preserves its comparison with the no-pass baseline but cannot recover the previous engine's different candidate.

All three variants returned matching polynomials in 17 groups. Every other available completed polynomial also matched. Timed-out/resource-limited cases are not completed invariant checks. Large protected stress diagrams retain tens of thousands of crossings; their full polynomials were not computed.

## Validation

- All 903 native CTest cases pass: 902 passed initially; the frontier-selection test passed after updating its obsolete fixed-choice fixtures. Acceptance, rejection, exact baseline retention, RNG continuity and invariant checks remain covered.
- All 22 Python tests pass against the freshly rebuilt native extension.
- AddressSanitizer and UndefinedBehaviorSanitizer checks passed for pass invariance, frontier selection and the full topology audit. The selection check was rerun after its fixed-choice fixtures were updated; the topology audit completed in 182.91 seconds.
- 3529 pass-move test diagrams and 458 invariant comparisons passed. Successful loop collapses are exercised in all three families, including a 19-crossing protected fixture checked for spherical Jones/arrow, planar Jones/loop-arrow and direct DBC equality.
- 3729 randomized topology cases passed, including 45396 accepted passes/shortcuts, 23382 local reductions, and 985/233/186 loop collapses for knots/spherical/planar knotoids. Independent full traversals validate the maintained faces and endpoints after each mutation; shortest distances and disk certificates are checked against reference algorithms.
- The local scheduler leaves no move for an exhaustive restart scheduler, both on the same graph and after export/reimport. Forced zero-subscription-budget cases verify the bounded-memory fallback. The audit includes the protected-face-growth run-splitting regression.
- All 5016 stored classification rows matched for both raw and frontier-selected output: 1137 planar loop-arrow, 1137 DBC, 156 spherical arrow, and 2586 closure rows. The primary 2430 rows use stored values directly; closure rows retain the documented A -> A^-1 convention conversion. Minimal catalogue rows do not exercise large reductions.
- The 2982-diagram frontier/certificate audit passed, including 596400 disk predicate comparisons.
- All seven closed control inputs matched actual Knoodle simplify-level-5 output Jones polynomials, including three nontrivial random curves.

## Limits

Knoodle 5 remains a closed-knot control: it does not preserve the endpoint and planar decorations required here. Its level-5 configuration disables ReAPR, so ReAPR does not explain the timing gap in these measurements. The native engine still maintains face boundaries, dependencies and local move queues; large touched boundaries, path searches and disk certificates can cost substantial work. These changes do not establish Knoodle-equivalent performance or prove invariance for all diagrams.

## Reproduction

```sh
python3 tests/benchmark_local_passes.py BASELINE_BUILD build-pass-local results.json
build-pass-local/tests/classification_pass_audit tests/classification_pass_audit/inputs.tsv classification.tsv
python3 tests/verify_native_knoodle.py build-pass-local knoodle_invariants.json
python3 tests/report_local_passes.py tests/local_pass_results/benchmarks.json tests/LOCAL_PASS_MOVES.md
```
