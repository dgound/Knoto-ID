# Retrying difficult knotoids with smaller cuts

This report covers the initial 32-way search. See the [follow-up
measurements](R35_WIDER_RETRIES.md) for the wider retry and DBC reuse.

On 72 R35 curves the new order recovered 48 of 98 open timeouts. It
also recovered 20 of 39 DBC resource failures. No projection solved by
the previous build was lost. The extra work has a measurable cost for
DBC, where a resource failure can stop the previous build well before
the one-second deadline.

## What changed

The normal frontier ordering and staged scheduler are unchanged.
Only after all ordinary candidates hit a storage limit, the evaluator
can retry a diagram with 64–512 crossings. For DBC this count refers to
the lifted diagram. At each crossing the search keeps at most 32 distinct
sets of processed crossings and favors smaller cuts between those sets
and the remaining crossings. It counts parallel arcs separately, ignores
self-loops and charges each endpoint only once its incident crossing
is processed.

This produces one linear order per eligible candidate. There is no
tree decomposition or join of independently evaluated pieces. The exact
frontier still tracks the terminals, signed cusp words and marked-arc
parity. No geometry, planar face, simplification or exterior marker changes.
The retry shares the original clock and storage limits. Classical Jones
evaluation bypasses it.

## Replay of the 72-curve panel

The reference is the full build at `6c171b4` from the [holdout
report](R35_HOLDOUT.md). These curves informed development of the retry.
We reused the saved reference results, directions and seeds. We ran the
candidate once on each projection. Both macOS ARM64 Release builds used
protected pass moves, random Reidemeister III and automatic evaluation.
Times in seconds include all polynomial attempts, including failures and
DBC lift construction. They exclude projection and diagram simplification.
The DBC clock starts inside lifted evaluation.

| Mode | Attempts | Unresolved before | Unresolved after | Before s | After s |
|---|---:|---:|---:|---:|---:|
| Planar loop arrow | 2,688 | 52 | 30 | 72.572 | 61.110 |
| Spherical arrow | 2,688 | 46 | 20 | 66.275 | 52.883 |
| Planar DBC | 264 | 39 | 19 | 4.092 | 9.612 |

The two open modes together took 17.9% less polynomial time. On chr1315
alone the planar timeouts went from 27 to 18 and spherical timeouts from
22 to 11, each over 40 directions. All four chr1315 DBC lifts still hit
resource limits. Across the panel the DBC failures exhausted the frontier
and exceeded the exhaustive fallback's mask width. None was a deadline
exception.

### Already solved projections

On projections solved by both builds the first comparison showed a
roughly 5% increase in each mode. The reference and candidate were timed
at different times under different background workloads. We therefore
ran a second comparison, alternating build order by curve. It replayed
all simplifications in sequence to preserve random state and evaluated
only the 5,503 projections solved by both builds in the first comparison.

| Mode | Common | Saved reference s | First retry build s | Paired reference s | Paired retry build s |
|---|---:|---:|---:|---:|---:|
| Planar loop arrow | 2,636 | 20.400 | 21.408 | 20.815 | 20.561 |
| Spherical arrow | 2,642 | 20.181 | 21.181 | 19.499 | 19.555 |
| Planar DBC | 225 | 1.805 | 1.892 | 1.815 | 1.782 |

Every paired replay completed and matched the reference. The second
comparison did not reproduce the general slowdown. A single paired
measurement cannot rule out small regressions. The main benefit is
completing harder directions.

## Additional traces

After freezing the search, we took ranks 13–24 from the original
183-trace pilot, excluding every curve from the first panel. We used
12 fresh uniform directions per trace and the first three for DBC.
Both builds ran on each curve, alternating which ran first.

| Mode | Attempts | Unresolved before | Unresolved after | Before s | After s |
|---|---:|---:|---:|---:|---:|
| Planar loop arrow | 144 | 2 | 1 | 4.344 | 3.715 |
| Spherical arrow | 144 | 1 | 1 | 3.076 | 3.081 |
| Planar DBC | 36 | 16 | 3 | 2.297 | 3.218 |

A second paired run using the replay script reproduced all 324 outcomes
and polynomials for each build. Planar time went from 4.342 to 3.682 s,
spherical time from 3.050 to 3.068 s and DBC time from 2.242 to 3.166 s.

Only three open cases failed in the reference build on this sample.
It gives little information about the population rate of open timeouts.
The DBC improvement in completion and increase in total time both
recurred on these traces.

## Correctness

- All 5,808 paired polynomials solved by both builds across the two
  panels agreed exactly. No previously solved projection was lost.
- A separate diagnostic regenerated the selected diagrams for all 82
  new solves and compared the results with the previous full-width
  frontier implementation. We supplied the new crossing permutations,
  allowed four seconds for verification and tried reverse traversal first.
  The reverse order verified 38 results and the same order verified the
  remaining 44. All coefficients matched. This checks evaluation and
  replay, with shared algorithmic assumptions. It provides no reference
  for directions that remain unresolved.
- The original 13 CLI cases, including chr1190, completed all 1,300
  directions with byte-identical direction files and distributions.
- The classification audit passed 5,016 cases under its existing
  normalization rules. All 25 Python tests and both address and
  undefined-behavior sanitizer suites passed. Of 905 CTest cases,
  904 passed initially. The unseeded ray test `knotted_core_56.sh`
  reproduced the same search tie in both builds at seed 1797165426
  and passed on rerun.

## Reproduction

Use [the holdout procedure](R35_HOLDOUT.md#reproduction) to prepare the
original sample. Reuse the same `sample.tsv` seeds, coordinates and
directions in both builds of `benchmark_r35_holdout`. For the second
sample run the following from the repository root, with a new output
directory. All coordinates and direction-level outputs stay outside Git.

```sh
python3 tests/benchmark_r35_separators.py --sample "$SAMPLE" \
  --baseline "$REFERENCE" --candidate "$CANDIDATE" --output "$REPLAY"
```
