# R35 benchmark of local smoothing and adaptive pass scheduling

The comparison uses the native Release build of `926c8a4` and the updated
engine on macOS ARM64 on December 12, 2026. Both include the earlier
endpoint-aware crossing order and protected pass moves. All calculations
ran on isolated copies of the saved R35 inputs.

## End-to-end results

Each replay used the same seeds and 100 weighted projections per case.
The eight open cases used planar loop arrow. Five ray closures used
classical Jones as controls. Both builds used `--pass-moves --timeout=1
--polynomial-method=auto --names-db=internal`. The one-second polynomial
deadline includes ordering, probes, resumptions and any recursive fallback.

Wall times include launch, projection, simplification, polynomial evaluation,
naming and output. The table gives the median of three runs per build.
Groups use medians of the summed times per run. Timeout counts are unweighted
totals over three runs. The histogram check separately uses projection weights.

| Sample | Current s | Updated s | Speedup | Current timeouts | Updated timeouts |
|---|---:|---:|---:|---:|---:|
| chr1190 planar | 19.368 | 13.298 | 1.46× | 0 | 0 |
| Other planar cases | 10.065 | 8.761 | 1.15× | 0 | 0 |
| All planar cases | 29.181 | 22.126 | 1.32× | 0 | 0 |
| Ray closures | 8.139 | 8.010 | 1.02× | 0 | 0 |
| All 13 cases | 37.320 | 30.059 | 1.24× | 0 | 0 |

| Sample | Current s | Updated s | Speedup | Current timeouts | Updated timeouts |
|---|---:|---:|---:|---:|---:|
| chr0015 rep10 planar | 1.211 | 1.167 | 1.04× | 0 | 0 |
| chr0433 rep01 planar | 2.138 | 1.983 | 1.08× | 0 | 0 |
| chr1190 rep09 planar | 19.368 | 13.298 | 1.46× | 0 | 0 |
| chr2257 rep05 planar | 0.130 | 0.131 | 1.00× | 0 | 0 |
| chr2273 rep10 planar | 5.184 | 4.112 | 1.26× | 0 | 0 |
| Random 6 | 0.010 | 0.011 | 0.98× | 0 | 0 |
| Random 20 | 0.040 | 0.038 | 1.05× | 0 | 0 |
| Random 40 | 1.300 | 1.315 | 0.99× | 0 | 0 |
| chr0015 rep10 rays | 0.676 | 0.680 | 0.99× | 0 | 0 |
| chr0433 rep01 rays | 1.051 | 1.059 | 0.99× | 0 | 0 |
| chr1190 rep09 rays | 3.642 | 3.465 | 1.05× | 0 | 0 |
| chr2257 rep05 rays | 0.128 | 0.131 | 0.98× | 0 | 0 |
| chr2273 rep10 rays | 2.598 | 2.572 | 1.01× | 0 | 0 |

Small differences, particularly on short curves and the ray controls, can
reflect system load. This is a fixed sample used during development.
The scheduling heuristics do not guarantee a faster result on every input.

## Polynomial evaluation on chr1190

Each build also replayed the same 100 directions three times using the
paired timing harness. It starts timing after simplification, includes all
polynomial setup and probing, and checks every completed polynomial against
the saved reference. The two builds used the same one-second timeout.

The current engine completed 100, 98 and 98 directions. The update completed
all 100 in every run. Some timing runs overlapped builds or tests on the
same machine, so the available CPU time varied.
Across the 98 directions completed in all six runs, the median total
fell from **14.235 s to 9.420 s (1.51×)**. The updated median was faster on
all 98 directions.

| Direction | Current median ms | Updated median ms | Speedup |
|---|---:|---:|---:|
| 3 | 858.1 | 543.0 | 1.58× |
| 41 | 495.5 | 300.6 | 1.65× |
| 46 | 653.5 | 420.1 | 1.56× |
| 47 | 586.0 | 378.2 | 1.55× |
| 64 | 185.2 | 64.0 | 2.90× |
| 72 | 592.4 | 451.7 | 1.31× |
| 73 | 744.6 | 629.1 | 1.18× |

Direction 64 now finishes on the 92-crossing early-pass diagram. The previous
selector preferred the ordinary 104-crossing diagram at a transient peak.
Directions 57 and 63 retain their previous winning diagrams, ordinary and late
respectively. Both timed out in two of three baseline polynomial-only runs.
Their single completed baseline timings were 951 and 874 ms. Updated medians
were **352 and 223 ms**. These two directions are excluded from the matched
speedup. The new scheduler can pause the competing sweep when its state and
coefficient counts rise rapidly.

## What changed

- The estimate looks four crossings ahead and tracks recent changes in
  state count and coefficient storage. A lead within 5% can survive a
  transient reversal.
- Probe budgets remain cumulative. The scheduler can finish a promising
  sweep early, defer expensive alternatives and switch once during an
  accelerating sweep. Paused states count against the same memory limits.
- Each smoothing splices the four crossing ports directly. Unaffected
  pairings survive both smoothings. Single winding terms use inline storage.
  The second smoothing can reuse the source's exact coefficient buffer.
- The move generator, random Reidemeister trajectory, endpoint exclusions,
  planar exterior rules, marked arc convention and DBC lift are unchanged.

## Verification

- The paired CLI checks compared coordinates, seeds, projection directions,
  timeouts and weighted histograms. All 1,300 polynomials and catalogue names
  matched in each paired replay, including 500 ray closures. The selector
  changed 25 open output diagrams, nine of them on chr1190. The ray closure
  diagrams stayed identical. All 39 pairs of distribution files matched
  byte for byte.
- All 5,016 stored catalogue comparisons passed. These include planar loop
  arrow and DBC, spherical arrow, and over/under closures using the
  established inversion of A for the historical closure convention.
- All 905 CTest cases and 25 Python tests passed. The added tests exercise
  signed cusp reduction, marked and unmarked circles, exact overlapping
  Laurent coefficients, deadline accounting and predicted versus actual
  frontier widths. The independent recursive comparisons also exercise
  smaller diagrams that never enter the adaptive scheduler.
- The enhanced invariant and frontier selection tests passed in a full
  AddressSanitizer and UndefinedBehaviorSanitizer build. A preliminary build
  that mixed instrumented and ordinary objects reported a vector access
  during diagram loading. Rebuilding all linked project objects with the
  same instrumentation cleared that diagnostic.

## Reproduction

Build the baseline and the updated revision in separate Release directories.
Use `tests/benchmark_r35.py` to replay the saved inputs to a fresh directory.
Set OLD and NEW to their respective CLI executables and OLD_POLY and NEW_POLY
to the two `benchmark_r35_polynomial` test targets. For each of three pairs use
unique labels for OLD_LABEL and NEW_LABEL. Alternate the order of the builds.

```sh
python3 tests/benchmark_r35.py --work "$WORK" --bintu "$BINTU" --random "$RANDOM_ROOT" --binary "$OLD" --label "$OLD_LABEL"
python3 tests/benchmark_r35.py --work "$WORK" --bintu "$BINTU" --random "$RANDOM_ROOT" --binary "$NEW" --label "$NEW_LABEL"
python3 tests/benchmark_r35.py --work "$WORK" --binary "$OLD" --label "$NEW_LABEL" --compare "$OLD_LABEL" --adaptive
CASE="$WORK/$OLD_LABEL/chr1190_r950_rep09_knotoid"
"$OLD_POLY" "$CASE" 4289629807 --adaptive
"$NEW_POLY" "$CASE" 4289629807 --adaptive
```

Use one complete saved case for all polynomial-only timings. The harness
skips unresolved reference rows. This run used a previously verified
100-direction reference from the baseline. No private coordinates or raw
analysis outputs are included.
