# Protected pass reductions on R35

**Keep randomized RIII enabled.** On the 120-curve panel, the new engine with randomized RIII cut open-knotoid polynomial time from 60.315 to 28.973 seconds and reduced timeouts from 37 to 11. Turning off randomized RIII in the new engine raised polynomial time to 84.594 seconds and timeouts to 65.

The baseline is `e878d65`. Both versions used guarded passes, exact arithmetic, the same frontier selector and one shared second per polynomial evaluation. The new native engine tries four additional reductions when the ordinary queue stalls on an open diagram.

1. Fill holes unreachable from either endpoint or the planar exterior and repeat the disk proof.
2. Trim unchanged ends and try bounded shorter sections when the full route fails the proof.
3. Search on one side of the strand when the opposite side touches a protected face. The old strand must remain on the certified disk boundary.
4. Flip a legal triangle only when its new wiring predicts an immediate RII cancellation. This is deterministic and remains available with randomized RIII off.

## Timed results

Each cell shows **polynomial seconds / unsuccessful attempts** summed across matched directions. Times include failed attempts at actual elapsed time. Open and ray failures were timeouts. All DBC failures were storage limits followed by the exhaustive fallback's mask-width limit. DBC acts on the protected planar diagram before lifting.

| Sample | Directions | Baseline on | New on | Baseline off | New off |
|---|---:|---:|---:|---:|---:|
| Panel planar | 1,248 | 31.143 / 19 | 16.636 / 7 | 142.962 / 103 | 44.763 / 34 |
| Panel spherical | 1,248 | 29.172 / 18 | 12.337 / 4 | 138.556 / 101 | 39.832 / 31 |
| Panel DBC | 240 | 9.829 / 22 | 7.351 / 14 | 20.828 / 57 | 10.539 / 23 |
| Panel ray closure | 240 | 16.082 / 10 | 16.302 / 10 | 21.911 / 14 | 22.331 / 14 |
| chr1190 planar | 100 | 1.534 / 0 | 1.153 / 0 | 30.342 / 21 | 2.960 / 1 |
| chr1190 spherical | 100 | 3.258 / 0 | 0.818 / 0 | 29.214 / 20 | 2.279 / 1 |
| chr1190 DBC | 100 | 11.306 / 23 | 8.479 / 11 | 21.019 / 84 | 10.829 / 15 |

The extra searches cost time. With randomized RIII enabled, preparation across both open surfaces rose from 3.265 to 4.992 seconds on the panel. Including projection and preparation, elapsed time fell from 64.266 to 34.654 seconds. The 2,459 open cases both versions solved took 23.234 versus 12.530 polynomial seconds, a 1.85× speedup on shared answers. Mean selected crossings fell from 45.6 to 39.0. Ray closures bypass the new reductions. Their timings varied slightly with identical completion sets.

On chr1190 the two open surfaces together took 5.425 versus 2.967 seconds including preparation and projection with randomized RIII enabled. Without randomized RIII, direction 47 timed out on both surfaces. Both settings now solve directions 3 and 73 on both surfaces.

## Gains and regressions

- With randomized RIII enabled, the new engine gained 12 planar, 14 spherical and 8 DBC answers on the panel with no losses. On chr1190 DBC it gained 13 and lost direction 7. The selected diagram for direction 7 shrank from 92 to 79 crossings while its estimated lift width rose from 24 to 30. The new engine with randomized RIII disabled solved it and matched the baseline.
- With randomized RIII disabled, the panel gained 71 planar and 72 spherical answers and lost two on each surface. Panel DBC gained 34 with no losses. On chr1190 the engine gained 20 planar and 19 spherical answers with no losses. DBC gained 71 and lost directions 13 and 90. Both were solved with randomized RIII enabled.
- Taking the union of the two settings for each build gives 3,185 answers before and 3,234 after. This is a coverage comparison only. The timed algorithm does not run both settings or get a second deadline.

## Invariant checks

The 13,104 timed attempts on 3,276 mode/direction pairs produced 12,447 polynomials. All shared answers agreed exactly. Both builds answered 3,185 pairs. Of the 49 additional pairs solved only by the new build, separate diagnostics matched 24 on the old diagram and 25 on the successful diagram alone. Those 25 lack a cross-diagram check. No answer was available in any arm on 42 pairs, including 9 ray controls. No invariant agreement is inferred for them.

Direct and selected results both matched all 5,016 saved catalogue answers at each RIII setting, including both closure conventions. All 906 CTest cases passed across two invocations. The topology audit covered 3,729 eligible diagrams and exercised all four paths on both surfaces. The pass-invariance suite made 1,312 polynomial comparisons, including a marked DBC check on each new fixture. It and the exterior-marker suite passed in a fully instrumented AddressSanitizer and UndefinedBehaviorSanitizer build.

This stress panel is a single paired replay. Rates describe these directions and one machine. They do not establish minimality or predict the timeout rate of arbitrary curves.

[Methods and reproduction](protected_passes/METHODS.md) · [Timing and outcomes](protected_passes/results/summary.csv) · [Paired comparisons](protected_passes/results/comparisons.csv) · [Anonymized observations](protected_passes/results/paired.csv.gz) · [Coverage](protected_passes/results/coverage.csv) · [Additional checks](protected_passes/results/recheck.csv) · [Catalogue](protected_passes/results/catalogue.csv)
