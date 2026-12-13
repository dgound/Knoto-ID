# R35 benchmark of crossing ordering, coefficient reuse and packed keys

The comparison used native Release builds on macOS ARM64 on December 12,
2026. The baseline was `b33a389`. The new engine retained the existing
candidate probes, switching policy and shared deadline.

- The greedy ordering uses bitsets for each priority and preserves the
  alternating tie breaks. Each sift caches its four neighbor positions and
  updates only the affected cuts.
- Each thread can retain up to 4 MiB of unused native coefficient buffers.
  A shift to lower exponents uses the current allocation when it fits.
  Arithmetic bounds, promotion to arbitrary precision and cancellation
  are unchanged.
- For a diagram with n crossings, at most 2n+1 arcs and two fixed
  terminals can be on the boundary. Partner and parity fit within 4n+5,
  and at most 2n cusp letters can be introduced. Through 256 crossings,
  two signed 16-bit fields therefore suffice per port. Wide keys remain
  available above that limit. Both representations compare complete keys
  after hashing. The move generator, endpoint and exterior protections,
  marked arcs and DBC lift are unchanged.

## Method

The 13 cases used isolated copies of the same R35 inputs, original seeds
and 100 weighted projections per case. Both engines used `--pass-moves
--polynomial-method=auto --timeout=1 --names-db=internal`. Ordering,
probes, resumed sweeps and any fallback shared one second per projection.
Open curves used planar loop arrow. Ray closures used classical Jones.

The tables use medians of three runs per build with alternating order.
Group times are medians of the sums per run. Ratios use unrounded times.
The polynomial harness measured evaluation after projection and protected
simplification, including setup, ordering, all probes and exact assembly.
CLI times also include launch, projection, simplification, naming and output.

## Polynomial evaluation

| Open case | Before s | After s | Speedup |
|---|---:|---:|---:|
| chr1190 rep09 | 3.044 | 2.397 | 1.27× |
| Other seven cases | 1.446 | 0.992 | 1.46× |
| All eight cases | 4.473 | 3.378 | 1.32× |

Baseline chr1190 runs took 2.942, 3.063, 3.044 s.
Updated chr1190 runs took 2.210, 2.397, 2.397 s.

| chr1190 direction | Before ms | After ms | Speedup |
|---|---:|---:|---:|
| 3 | 135.7 | 116.9 | 1.16× |
| 41 | 98.9 | 81.3 | 1.22× |
| 46 | 121.1 | 101.0 | 1.20× |
| 47 | 91.0 | 77.8 | 1.17× |
| 57 | 94.6 | 81.3 | 1.16× |
| 63 | 65.1 | 53.4 | 1.22× |
| 64 | 22.2 | 16.6 | 1.33× |
| 72 | 111.4 | 96.5 | 1.15× |
| 73 | 99.8 | 86.2 | 1.16× |
| 80 | 57.0 | 46.9 | 1.22× |

All 2,400 polynomial evaluations per build matched their saved references.
All 100 chr1190 directions improved by median time. Direction 3 remained
the slowest. Both engines selected the early pass diagram for directions
3 and 73.

Across the 800 open directions, 629 medians improved, 51 tied and 120
increased. The largest increase was 13.2 microseconds. Over 100 directions,
chr2257 took an extra 0.18 ms. Random 6 and Random 20 each took less than
0.02 ms extra.

## End-to-end performance

| Group | Before s | After s | Speedup |
|---|---:|---:|---:|
| chr1190 planar | 6.041 | 5.383 | 1.12× |
| Other planar cases | 7.238 | 6.811 | 1.06× |
| All planar cases | 13.279 | 12.194 | 1.09× |
| Ray closures | 7.847 | 7.803 | 1.01× |
| All 13 cases | 21.106 | 19.997 | 1.06× |

| Planar case | CLI before s | CLI after s | CLI speedup | Polynomial before ms | Polynomial after ms | Polynomial speedup |
|---|---:|---:|---:|---:|---:|---:|
| chr1190 rep09 | 6.041 | 5.383 | 1.12× | 3044.09 | 2396.98 | 1.27× |
| chr0015 rep10 | 1.061 | 0.956 | 1.11× | 168.05 | 114.41 | 1.47× |
| chr0433 rep01 | 1.705 | 1.594 | 1.07× | 338.41 | 221.75 | 1.53× |
| chr2257 rep05 | 0.131 | 0.132 | 0.99× | 2.63 | 2.81 | 0.93× |
| chr2273 rep10 | 3.036 | 2.876 | 1.06× | 822.05 | 573.05 | 1.43× |
| Random 6 | 0.010 | 0.010 | 0.93× | 0.11 | 0.12 | 0.91× |
| Random 20 | 0.040 | 0.040 | 1.00× | 0.50 | 0.50 | 0.99× |
| Random 40 | 1.261 | 1.205 | 1.05× | 110.36 | 75.63 | 1.46× |

| Ray control | Before s | After s | Speedup |
|---|---:|---:|---:|
| chr0015 rep10 | 0.675 | 0.676 | 1.00× |
| chr0433 rep01 | 1.051 | 1.006 | 1.05× |
| chr1190 rep09 | 3.550 | 3.519 | 1.01× |
| chr2257 rep05 | 0.132 | 0.132 | 1.00× |
| chr2273 rep10 | 2.477 | 2.566 | 0.97× |

The ray controls changed little in aggregate. The largest individual CLI
regression was chr2273 with ray closure, up 89 ms over 100 projections.

## Allocation and memory on chr1190

Three additional instrumented runs per engine counted scalar C++ allocation
calls and cumulative requested bytes during polynomial evaluation only.
Peak resident memory covers the whole harness process, measured with
`getrusage`. The table shows medians. All 600 results matched the saved
references. These instrumented runs were excluded from timing results.

| Measure | Before | After | Reduction |
|---|---:|---:|---:|
| Allocation calls across 100 directions | 13,507,232 | 2,406,642 | 82.2% |
| Cumulative allocation across 100 directions (MB) | 3,344.38 | 1,696.71 | 49.3% |
| Peak resident memory (MB) | 75.12 | 63.08 | 16.0% |
| Direction 3 allocation calls | 673,232 | 129,236 | 80.8% |
| Direction 3 cumulative allocation (MB) | 195.34 | 99.01 | 49.3% |

## Invariant and regression checks

- All 3,900 paired CLI results matched on the projection, polynomial,
  catalogue name and Gauss code. All 39 pairs of weighted distributions
  were byte-identical. Both engines finished all cases with zero timeouts
  and zero resource-limit failures.
- The independent catalogue audit matched all 5,016 stored values, covering
  1,137 planar loop arrows, 1,137 DBC polynomials, 156 spherical arrows and
  2,586 over/under closures. It uses the established ten-second audit limit
  and historical inversion of A for closures.
- A separate comparison with the baseline ordering function matched all
  330 orders, return values and work scores. The cases spanned 15 through
  257 crossings, including the 64-bit bucket boundaries, self-loops,
  parallel edges, shuffled incidences, open diagrams and cyclic diagrams.
- The regression tests force key collisions under both representations and
  compare 256- and 257-crossing diagrams with explicit wide sweeps. They
  also exercise forward and reverse priority ties, leftward coefficient
  shifts, exact promotion and cancellation, and expired checkpoint deadlines.

All 905 CTest cases and 25 Python tests passed. The enhanced invariant
and frontier selection suites passed under AddressSanitizer and
UndefinedBehaviorSanitizer. A separate sanitizer run matched 40,000
randomized calculations against dense arbitrary precision and checked
exponent limits, cache bounds and transfers between threads.

## Reproduction

Follow the [R35 replay instructions](R35_LOCAL_SMOOTHING.md#reproduction)
using `b33a389` for the baseline. Use the same complete saved case for each
engine and run the [polynomial harness on all open cases](R35_FRONTIER_STORAGE.md#reproduction).
Use separate build and output directories. No private coordinates or raw
analysis files are included. System load and process launch times can
affect small differences on this fixed development sample.
