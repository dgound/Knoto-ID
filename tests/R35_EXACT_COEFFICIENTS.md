# R35 benchmark of exact decorated frontier arithmetic and late switching

Measured on December 12, 2026, with native macOS ARM64 Release builds.
The baseline was `4fd77cd`. Both builds ran on copies of the same R35
inputs with the original seeds, 100 weighted projections per case and
`--pass-moves --polynomial-method=auto --timeout=1 --names-db=internal`.
Ordering, probes, resumptions and any recursive fallback shared one
second per projection. Projection and simplification precede that timer.

## chr1190 polynomial time

The adaptive polynomial harness measures evaluation after simplification,
including candidate setup, ordering, probes and final assembly. It compares
each polynomial with a complete saved 100-direction reference. Median
time for all 100 projections fell from **9.645 s to 5.525 s (1.75×)**.
Individual run totals were 9.566, 10.021 and 9.645 s before and 5.558,
5.525 and 5.416 s after. All 100 direction medians improved.

| Direction | Before ms | After ms | Speedup |
|---|---:|---:|---:|
| 3 | 552.5 | 270.5 | 2.04× |
| 41 | 294.8 | 179.5 | 1.64× |
| 46 | 414.4 | 221.0 | 1.88× |
| 47 | 375.2 | 179.3 | 2.09× |
| 57 | 338.5 | 193.7 | 1.75× |
| 63 | 224.9 | 120.4 | 1.87× |
| 64 | 65.4 | 37.9 | 1.72× |
| 72 | 408.4 | 212.0 | 1.93× |
| 73 | 549.9 | 188.4 | 2.92× |

Direction 3 remained the slowest by median time. It retained the early-pass
diagram. Its large layer preceded a predicted contraction. Direction 73
was the only changed output diagram in the 13 cases, consistently across
all three pairs. The original and late-pass candidates had identical Gauss
codes there. The updated evaluator resumed the early-pass candidate.

In a diagnostic replay of direction 73, the original candidate went from
2,840 states and 38,314 stored slots at 265,720 transitions to 16,912 states
and 274,297 slots at 405,798 transitions. It still had 25 crossings left.
The old rule had stopped monitoring by this point. The new rule checks
every 131,072 transitions while less than half the deadline has elapsed.
A late switch requires rapid state and slot growth, no predicted cut
contraction, a better competing order and checkpoint score, and a lower
product of slots and remaining crossings. There is at most one such switch.

## End-to-end time

These are medians of three wall-clock measurements per build, including
launch, projection, simplification, polynomial evaluation, naming and output.
Group medians use whole-run sums. Paired runs alternated which engine ran
first. The eight open cases used planar loop arrow. The five ray closures
used classical Jones. Each engine completed all 3,900 projections, with
zero timeouts and zero resource failures.

| Group | Before s | After s | Speedup |
|---|---:|---:|---:|
| chr1190 rep09 planar | 12.635 | 8.716 | 1.45× |
| Other planar cases | 8.595 | 7.958 | 1.08× |
| All planar cases | 21.230 | 16.668 | 1.27× |
| Ray closures | 7.932 | 8.026 | 0.99× |
| All 13 cases | 29.162 | 24.750 | 1.18× |

| Case | Before s | After s | Speedup |
|---|---:|---:|---:|
| chr0015 rep10 planar | 1.173 | 1.167 | 1.01× |
| chr0433 rep01 planar | 1.925 | 1.874 | 1.03× |
| chr1190 rep09 planar | 12.635 | 8.716 | 1.45× |
| chr2257 rep05 planar | 0.130 | 0.132 | 0.98× |
| chr2273 rep10 planar | 4.001 | 3.418 | 1.17× |
| Random 6 | 0.010 | 0.010 | 1.00× |
| Random 20 | 0.040 | 0.040 | 1.01× |
| Random 40 | 1.331 | 1.318 | 1.01× |
| chr0015 rep10 rays | 0.675 | 0.720 | 0.94× |
| chr0433 rep01 rays | 1.057 | 1.060 | 1.00× |
| chr1190 rep09 rays | 3.548 | 3.603 | 0.98× |
| chr2257 rep05 rays | 0.131 | 0.128 | 1.02× |
| chr2273 rep10 rays | 2.482 | 2.568 | 0.97× |

Ratios use unrounded times. The ray controls took 1.2% longer in aggregate.
Classical Jones uses a separate arithmetic path. The chr2257 planar case
took about 2 ms longer. Concurrent system activity can affect these
measurements. This fixed development sample cannot establish performance
on every curve.

## Correctness

- All 3,900 paired results matched by projection, polynomial and catalogue
  name. All 39 weighted distribution files matched byte for byte. All
  ray-closure diagrams were identical.
- A separate check reloaded both direction 73 Gauss codes. The standard
  standalone frontier order hit its state limit on both builds for both
  codes. Using the endpoint-aware order with the baseline arbitrary-precision
  sweep reproduced the saved polynomial for each code within one second.
- All 5,016 stored classification comparisons passed, including 1,137 planar
  loop arrow, 1,137 DBC, 156 spherical arrow and 2,586 over/under closures.
  The closure checks applied the historical inversion of A. This separate
  catalogue audit used its existing ten-second limit.
- The decorated sweep tracks an absolute bound for 64-bit arithmetic,
  tightens the bound when necessary and promotes an individual Laurent
  polynomial before possible overflow. After the usual exponent parity
  reduction, each term uses stride two until merging requires stride one.
  The move generator, endpoint exclusions, planar exterior protection,
  marked arcs and DBC lift are unchanged.
- All 905 native tests and 25 Python tests passed. The enhanced invariant
  and pass selection suites also passed under AddressSanitizer and
  UndefinedBehaviorSanitizer. Arithmetic tests cover stride changes,
  negative shifts, exact cancellation, loop multiplication, large signed
  coefficients and copies across promotion. A separate randomized check
  under both sanitizers matched 40,000 operations against dense
  arbitrary-precision arithmetic.

## Reproduction

Use the [R35 replay instructions](R35_LOCAL_SMOOTHING.md#reproduction)
with `4fd77cd` as the baseline. Use a complete baseline reference for all
six paired polynomial harness runs. Call `tests/audit_classification_passes.py`
with the catalogue data directory, the built `classification_pass_audit`
target and a fresh output directory. Keep the coordinates and raw run files
outside the repository.
