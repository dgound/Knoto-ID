# R35 planar knotoid and closure benchmark

Measured December 12, 2026 on macOS ARM64 with native Release builds.
The baseline at `68f1eb2` was Knoto-ID 2.1.1. Its executable matched both
R35 executables byte for byte. The candidate used a monotonic deadline
shared with fallback, a bounded search for a lower-cost decorated smoothing
order, compressed pairing and Laurent storage, and compiled name tables.
The pass selection policy, endpoint protections and planar exterior rules
were unchanged.

## End-to-end replay

One run per case per build. Each process used the original input coordinates,
seed, 100 weighted directions, `--pass-moves --timeout=1 --polynomial-method=auto
--names-db=internal`, and wrote both the distribution and Gauss diagram table.
The open cases used planar loop arrow and the paired closures used rays and
classical Jones. Times include launch, naming, projection, simplification,
polynomials and output. Timeout counts are unweighted projection counts.
Their weighted sums agreed with the CLI TIMEOUT rows. The CLI groups solver
exceptions under TIMEOUT, so these counts measure reported unresolved results.

| Sample | Baseline s | Candidate s | Speedup | Baseline timeouts | Candidate timeouts |
|---|---:|---:|---:|---:|---:|
| Random open chains | 7.519 | 3.502 | 2.15× | 4/300 | 1/300 |
| Bintu planar knotoids | 190.038 | 102.408 | 1.86× | 115/500 | 70/500 |
| Bintu ray closures | 8.642 | 7.904 | 1.09× | 3/500 | 0/500 |
| Total | 206.199 | 113.815 | 1.81× | 122/1,300 | 71/1,300 |

| Case | Baseline s | Candidate s | Timeouts before | Timeouts after |
|---|---:|---:|---:|---:|
| Random 6 | 0.616 | 0.184 | 0 | 0 |
| Random 20 | 0.398 | 0.041 | 0 | 0 |
| Random 40 | 6.505 | 3.277 | 4 | 1 |
| chr2257 rep05 planar | 0.452 | 0.132 | 0 | 0 |
| chr0015 rep10 planar | 3.128 | 1.657 | 2 | 0 |
| chr0433 rep01 planar | 9.187 | 3.840 | 6 | 1 |
| chr2273 rep10 planar | 23.514 | 11.409 | 17 | 2 |
| chr1190 rep09 planar | 153.757 | 85.371 | 90 | 67 |
| chr2257 rep05 closure | 0.346 | 0.132 | 0 | 0 |
| chr0015 rep10 closure | 0.847 | 0.623 | 0 | 0 |
| chr0433 rep01 closure | 1.232 | 1.007 | 0 | 0 |
| chr2273 rep10 closure | 2.599 | 2.506 | 1 | 0 |
| chr1190 rep09 closure | 3.618 | 3.636 | 2 | 0 |

The sample deliberately spans easy and difficult cases at 950 nm and the
first chain in chunk 000 for each random length. It does not estimate the
timeout rate for the entire project. The hardest planar case accounts for
67 of 71 remaining timeouts. Its paired closure took 18 ms longer and solved
two additional projections. System load and the baseline's whole-second
clock affect individual runs. Timed-out projections remain unresolved.

## Matched polynomial evaluation

For chr0433 rep01, the same 94 directions completed by both builds were
replayed three times with alternating build order and a 10-second guard.
Skipped directions still went through simplification to preserve the RNG
trajectory. Times cover the evaluator call only, excluding setup and output.

| Metric across 94 directions | Baseline | Candidate |
|---|---:|---:|
| Evaluation seconds, run 1 | 5.577 | 1.319 |
| Evaluation seconds, run 2 | 5.616 | 1.305 |
| Evaluation seconds, run 3 | 5.440 | 1.293 |
| Median seconds | 5.577 | 1.305 |
| Median peak boundary | 16 | 14 |
| Total transitions | 7,113,376 | 2,672,712 |

The ratio of median times was 4.27×. This comparison excludes timeout
censoring and catalog startup. It applies to this matched subset.

## Correctness

- All 1,300 direction vectors and simplified Gauss codes matched. All
  1,178 baseline successes had identical polynomial text and catalog names.
  No baseline success became unresolved.
- Of 51 newly solved projections, 32 matched a baseline CLI replay of the
  saved Gauss code with a four-second frontier allowance. Another eight
  matched the original evaluator with larger state and coefficient limits.
  For the remaining 11, the old uncompressed arithmetic and transition code
  matched when given the new smoothing order. That last check shares the
  schedule and is not an independent check of ordering. The replay used
  up to 8,388,608 coefficient slots and 10 seconds per direction.
- All 5,016 stored classification comparisons passed, including planar loop
  arrow, spherical arrow, DBC and both closures with the documented closure
  convention. All 905 CTest cases and 24 Python tests passed. The catalog
  test checks all 15,538 names against the original polynomial parser.

## Reproduction

Use a fresh working directory outside the live analyses. Set BINTU and
RANDOM_ROOT to the two R35 study folders. Only the replay reads these
folders. Each label must be new.

```sh
python3 tests/benchmark_r35.py --work "$WORK" --bintu "$BINTU" --random "$RANDOM_ROOT" --binary "$OLD" --label old
python3 tests/benchmark_r35.py --work "$WORK" --bintu "$BINTU" --random "$RANDOM_ROOT" --binary "$NEW" --label final
python3 tests/benchmark_r35.py --work "$WORK" --binary "$OLD" --label final --compare old
cmake --build "$BUILD" --target benchmark_r35_polynomial
"$BUILD/tests/benchmark_r35_polynomial" "$WORK/old/chr0433_r950_rep01_knotoid" 2437510573
```

The comparison script checks paired results and performs the four-second
retries. It records directions needing additional checks in each candidate
case's `retry_limits.json`. The larger-budget and shared-order checks were
separate diagnostic builds. For matched baseline timings, compile the same
`BenchmarkR35Polynomial.cpp` against the baseline headers and objects.
No study coordinates or raw output are included here.
