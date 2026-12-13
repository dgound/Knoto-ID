# Wider retries, packed boundary keys and DBC lift reuse

The [first separator experiment](R35_SEPARATORS.md) measured a single
32-way retry against the earlier linear sweep. This report measures the
incremental changes against that 32-way engine. The earlier report and
this one cover overlapping projections. Their gains cannot be added.

## Open knotoids

We replayed the same 72 R35 curves with the same directions, seeds,
protected pass moves, random Reidemeister III, automatic evaluation and
a shared one-second polynomial deadline. The initial attempts are
unchanged. After *all* adaptive candidates and 32-way retries exhaust
storage, we try a beam of 128 on eligible open diagrams. We skip repeated
orders. All times are sums of polynomial seconds including failures.
The baseline uses saved timings from the original replay. Machine load
can affect both elapsed time and completion at the deadline.

| Mode | Directions | Previous timeouts | New timeouts | Previous s | New s |
|---|---:|---:|---:|---:|---:|
| Planar loop arrow | 2,688 | 30 | 22 | 61.110 | 57.000 |
| Spherical arrow | 2,688 | 20 | 17 | 52.883 | 50.042 |
| Both | 5,376 | 50 | 39 | 113.993 | 107.043 |

All 5,326 polynomials computed by both builds agreed exactly. No
previously completed direction was lost in this full replay. All 11 new
polynomials matched a separate full-width sweep on the selected diagram
with a four-second verification allowance and larger storage limits.
This shares the smoothing algebra with the production evaluator.

On chr1315 alone, 29 of 80 directions previously timed out and 21 timed
out in the new run. To check sensitivity to load, we replayed the eleven
changed directions in isolation, alternating build order and preserving
the preceding random simplifications. Nine gains repeated. Debug traces
confirmed that these nine reached the 128-way retry.

| Curve | Planar directions with repeated gains | Spherical directions with repeated gains |
|---|---|---|
| chr1315 | 12, 16, 19, 31, 38 | 39 |
| chr4269 | 16 | 24 |
| chr1251 | 12 | — |

The other two directions on chr1315 reached only the 32-way retry in
debug runs. Across four isolated pairs, planar 1 timed out in both
builds every time. Spherical 32 finished in four baseline runs and
two new runs. Completed times were 0.958–0.998 s. Two of the nine
repeated gains also timed out with debug logging enabled. Treat
near-deadline gains and losses as load sensitive.

## Planar double branched covers

For DBC we alternated build order by curve on 300 projections from all
84 curves. Both executables used the repaired marked-face logic. Both
tried only the 32-way retry after the ordinary order. The new build packs
keys through 1,024 lifted crossings and reuses the scored lift only on an
exact match of the oriented code, signs and exterior arcs.

| Lifted crossings | Attempts | Solved in both | Previous s | New s |
|---|---:|---:|---:|---:|
| Up to 256 | 282 | 273 | 7.531 | 7.497 |
| Above 256 | 18 | 5 | 5.364 | 4.934 |
| All | 300 | 278 | 12.895 | 12.431 |

All 300 selected diagrams matched. All 278 common results were exact
matches. The 22 unresolved lifts hit the frontier storage limit and
exceeded the mask width of the fallback. None was a deadline expiration.
Total polynomial time fell 3.6%. For the 278 successes alone it fell
from 7.646 to 7.501 s. Projection and preparation, including lift
scoring, took 0.907 and 0.879 s respectively. These are combined changes.
Only five larger lifts completed, so the 8.0% improvement in total time
on larger lifts includes substantial time spent on failures.

## Controls and reproduction

A paired replay on the 12 additional traces from the first experiment
matched all 319 common results with no change in completion. Planar
time was 3.744 vs 3.718 s, spherical 3.078 vs 3.109 s and DBC 3.316 vs
3.327 s. The 36 DBC inputs here are a repeat of a subset of the 300.
All 1,300 directions in the 13 original CLI controls, including chr1190
and the ray closures, produced byte-identical direction and distribution
files. All 5,016 classification comparisons passed under the existing
normalization conventions, including 1,137 DBC cases using the scored lift.

Use the [saved panel procedure](R35_HOLDOUT.md#reproduction) and
[additional replay script](benchmark_r35_separators.py) with Release
builds of `benchmark_r35_holdout`. The 32-way reference was an intermediate
build. To reconstruct its behavior from this revision, keep only breadth
32 in the adaptive retry loop, restore the packed limit to 256 and use
the standalone DBC cost and polynomial calls in the benchmark. Keep
the prior exterior-face fixes in both builds. The optional last argument
to the benchmark selects a one-based direction and replays preceding
simplifications. The R35 coordinates and per-direction output are local.

The release build passed 905 CTest cases and 27 Python tests. The
enhanced frontier, DBC and pass selection suites also passed with
AddressSanitizer and UndefinedBehaviorSanitizer enabled.
