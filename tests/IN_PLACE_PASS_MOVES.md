# In-place protected pass moves

The native pass loop now keeps stable crossing/arc identities and face boundaries. Only affected faces are retraced after a pass or local RI/II reduction. Compact diagram construction happens at entry/exit, not after every pass. Failed searches subscribe to the faces they examined; a mutation invalidates those subscriptions. Cache storage is capped linearly in the initial diagram size. Search contracts only the moving strand, expands complete bidirectional distance layers, and recovers the original ascending-arc shortest-route tie-break for protected diagrams.

Endpoint faces and the planar exterior remain excluded from pass supports. Open/planar moves must pass the same supporting-disk certificate as before. Local RI/II reductions require an empty monogon/bigon and preserve the exterior marker. DBC simplifies the protected planar knotoid before constructing its solid-torus lift; the lift is not sent to an ordinary knot simplifier. The frontier acceptance rule is unchanged.

Baseline: the immediately preceding native optimization, including its local RI/II updates and incremental frontier score, but still rebuilding the diagram after each pass. This is **not** the older unoptimized commit. Reconstruct it by applying `in_place_pass_results/baseline.patch` to `1d1eebe`. Source hashes, binary hashes and full build settings accompany the measurements. Both native builds use Release, the same compiler, SDK 27.2 and Boost.

## Simplification runtime

Sequential jobs; same projection (.23,.47,1). Raw simplification excludes projection, cloning and serialization. Up to 10000 crossings: one warmup and three measured samples. Larger diagrams: one sample, 25-second external cap, no extrapolated speedups. Polynomial stages: three repetitions, mean timings, 3-second evaluation timeout and 10-second worker cap. Failures/timeouts are not successful measurements. Knoodle level 5 is only applied to closed knots, never open knotoids or DBC lifts.

The monotone inputs have 128–1,024 vertices and are constructed one-bridge unknots when closed; they are stress tests, not representative hard-knot samples. Knoodle uses its actual CLI simplify-level-5 settings. Its closed-knot results are controls, not protected knotoid/DBC benchmarks. Milliseconds below; larger inputs have only one timed sample.

| Input | Mode | Crossings | Rebuilding ms | In-place ms | Speedup | Knoodle 5 ms |
|---|---|---:|---:|---:|---:|---:|
| monotone-128 | knot | 1,887 | 5.826 | 3.696 | 1.58× | 0.076 |
| monotone-128 | sphere | 1,849 | 34.629 | 19.977 | 1.73× | not_applicable |
| monotone-128 | plane | 1,849 | 32.446 | 23.010 | 1.41× | not_applicable |
| monotone-256 | knot | 6,469 | 35.182 | 28.837 | 1.22× | 0.178 |
| monotone-256 | sphere | 6,365 | 402.686 | 287.978 | 1.40× | not_applicable |
| monotone-256 | plane | 6,365 | 406.079 | 291.230 | 1.39× | not_applicable |
| monotone-512 | knot | 29,833 | 249.036 | 352.079 | 0.71× | 0.819 |
| monotone-512 | sphere | 29,755 | 8704.155 | 5060.272 | 1.72× | not_applicable |
| monotone-512 | plane | 29,755 | 7443.115 | 2970.489 | 2.51× | not_applicable |
| monotone-1024 | knot | 121,618 | 3827.973 | 1407.825 | 2.72× | 4.150 |
| monotone-1024 | sphere | 121,305 | wall_timeout | wall_timeout | — | not_applicable |
| monotone-1024 | plane | 121,305 | wall_timeout | wall_timeout | — | not_applicable |
| curve-32-1 | knot | 110 | 0.255 | 0.196 | 1.30× | 0.017 |
| curve-32-1 | sphere | 107 | 0.180 | 0.183 | 0.99× | not_applicable |
| curve-32-1 | plane | 107 | 0.173 | 0.175 | 0.99× | not_applicable |
| curve-32-2 | knot | 178 | 0.552 | 0.544 | 1.02× | 0.026 |
| curve-32-2 | sphere | 170 | 0.357 | 0.541 | 0.66× | not_applicable |
| curve-32-2 | plane | 170 | 0.363 | 0.374 | 0.97× | not_applicable |
| curve-60-0 | knot | 394 | 1.396 | 1.451 | 0.96× | 0.057 |
| curve-60-0 | sphere | 382 | 0.935 | 0.955 | 0.98× | not_applicable |
| curve-60-0 | plane | 382 | 0.863 | 0.936 | 0.92× | not_applicable |

Regression: monotone-512 / knot takes 1.41× the previous runtime (249.0 → 352.1 ms).

Identical serialized reduced diagrams: 17/19 comparable pairs. Different reduction orders can yield different valid diagrams, especially for closed knots. The checks below compare invariants, rather than requiring every reduced diagram to be identical.

## Polynomial and full-pipeline runtime

Mean milliseconds over three repetitions. `default` includes 3D reduction and RIII; `isolated` disables those. Each evaluation has a 3-second polynomial timeout and a 10-second worker cap. Only fully completed groups receive timings. Total time includes input/projection, simplification/selection, and polynomial evaluation. All engines below use frontier; both pass variants use the same cost guard. A faster simplifier need not accelerate the polynomial stage when the selected diagram is unchanged.

| Input | Profile | Mode | No-pass polynomial | Old-pass polynomial | In-place polynomial | No-pass total | Old-pass total | In-place total |
|---|---|---|---:|---:|---:|---:|---:|---:|
| curve-32-1 | default | knot | 0.231 | 0.215 | 0.188 | 3.447 | 4.075 | 5.726 |
| curve-32-1 | default | sphere | 4.688 | 0.411 | 0.384 | 7.065 | 4.859 | 4.785 |
| curve-32-1 | default | plane | 7.228 | 0.634 | 0.663 | 9.354 | 4.961 | 5.591 |
| curve-32-1 | default | dbc | 6.772 | 1.519 | 1.472 | 8.950 | 6.857 | 6.267 |
| curve-32-1 | isolated | knot | 63.650 | 0.168 | 0.165 | 63.996 | 0.813 | 0.723 |
| curve-32-1 | isolated | sphere | 175.064 | 175.961 | 174.068 | 175.415 | 176.620 | 174.752 |
| curve-32-1 | isolated | plane | 389.049 | 417.756 | 408.663 | 389.546 | 418.520 | 409.509 |
| curve-32-1 | isolated | dbc | 260.484 | 261.831 | 262.380 | 260.948 | 263.928 | 264.629 |
| curve-32-2 | default | knot | 2.595 | 0.290 | 0.690 | 10.764 | 9.169 | 9.657 |
| curve-32-2 | default | sphere | 7.547 | 8.136 | 8.012 | 15.085 | 22.739 | 22.225 |
| curve-32-2 | default | plane | 14.934 | 15.380 | 14.582 | 23.016 | 30.205 | 29.038 |
| curve-32-2 | default | dbc | 507.808 | 156.892 | 162.170 | 515.767 | 172.009 | 177.540 |
| curve-32-2 | isolated | knot | timeout | 0.287 | 0.695 | timeout | 1.418 | 1.729 |
| curve-32-2 | isolated | sphere | 224.451 | 16.968 | 15.980 | 224.928 | 18.102 | 17.104 |
| curve-32-2 | isolated | plane | 438.290 | 31.871 | 31.892 | 438.930 | 33.039 | 33.182 |
| curve-32-2 | isolated | dbc | resource_limit | resource_limit | resource_limit | resource_limit | resource_limit | resource_limit |
| curve-60-0 | default | knot | 393.871 | 39.077 | 58.752 | 407.144 | 56.161 | 76.870 |
| curve-60-0 | default | sphere | 549.395 | 562.438 | 534.142 | 562.111 | 592.793 | 564.310 |
| curve-60-0 | default | plane | 1165.833 | 1129.479 | 1114.478 | 1179.095 | 1162.424 | 1145.860 |
| curve-60-0 | default | dbc | resource_limit | resource_limit | resource_limit | resource_limit | resource_limit | resource_limit |
| curve-60-0 | isolated | knot | resource_limit | 15.582 | 57.760 | resource_limit | 18.097 | 60.336 |
| curve-60-0 | isolated | sphere | resource_limit | resource_limit | resource_limit | resource_limit | resource_limit | resource_limit |
| curve-60-0 | isolated | plane | resource_limit | resource_limit | resource_limit | resource_limit | resource_limit | resource_limit |
| curve-60-0 | isolated | dbc | resource_limit | resource_limit | resource_limit | resource_limit | resource_limit | resource_limit |

The frontier guard compares the new candidate with the ordinary no-pass diagram, not with the candidate produced by the previous pass engine. It therefore does not guarantee dominance over the previous pass implementation.

On curve-60-0 / isolated / knot, selected candidate width changes from 16 to 18 (ordinary baseline 44). Polynomial time changes from 15.58 to 57.76 ms. Both candidates pass the guard against the ordinary baseline; the newer one is slower here.

All three variants returned matching polynomials in 17 groups. Every other available completed polynomial also matched. Timed-out/resource-limited cases are not completed invariant checks. Large protected stress diagrams retain tens of thousands of crossings; their full polynomials were not established by these bounded runs.

## Validation

- All 903 native CTest tests passed, including pass-move Jones/arrow/loop-arrow/DBC invariance and frontier selection.
- All 22 tests passed against a freshly rebuilt Python extension using the new native engine.
- AddressSanitizer and UndefinedBehaviorSanitizer passed all three focused tests: pass invariance, frontier selection and the new in-place topology audit.
- 3729 audited diagrams; 49018 passes; 24247 local reductions; 3126782 locally retraced darts. After every mutation, an independent full face traversal checks the maintained partition, incidence and endpoints. Search distances are checked against the original forward BFS, including exact protected-route tie-breaking; disk certificates are checked against the original predicate.
- Cached and uncached engines produced identical reduced diagrams on every randomized topology-audit case. Cases include knots, spherical/planar knotoids and both orientations, and every output was at a pass/RI/II fixed point.
- All 5,016 stored classification rows matched for both raw and frontier-selected output: 1,137 planar loop-arrow, 1,137 DBC, 156 spherical arrow, and 2,586 closure rows. The primary 2,430 rows use stored values directly; closure rows retain the existing documented A -> A^-1 convention conversion. Minimal catalogue rows do not exercise the large crossing reductions; randomized tests do.
- The existing 2,982-diagram frontier/certificate audit passed, including 596,400 disk predicate comparisons. Reduced-diagram identity with the older engine is not assumed.
- All seven closed control inputs matched actual Knoodle simplify-level-5 output Jones polynomials, including three nontrivial random curves.

## Limits

This removes per-pass global diagram/face reconstruction, but does not reproduce every Knoodle level-5 algorithm (including ReAPR and connected-summand processing). A touched face may itself have a large boundary, and shortest-path searches and disk checks can still cover a large part of the diagram. The 121,305-crossing open stress cases still time out under the 25-second benchmark cap. Endpoint/planar protections also forbid moves available to an unconstrained closed-knot reducer. No claim of Knoodle-equivalent performance or general invariant proof follows from these finite tests.

## Reproduction

```sh
python3 tests/benchmark_in_place_passes.py BASELINE_BUILD build-pass-inplace results.json
build-pass-inplace/tests/classification_pass_audit tests/classification_pass_audit/inputs.tsv classification.tsv
python3 tests/verify_native_knoodle.py build-pass-inplace knoodle_invariants.json
python3 tests/report_in_place_passes.py tests/in_place_pass_results/benchmarks.json tests/IN_PLACE_PASS_MOVES.md
```
