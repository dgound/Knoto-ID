# R35 benchmark of frontier storage and exact polynomial assembly

The baseline is the native Release build at `37afe44`. The comparison ran
on macOS ARM64 on December 12, 2026, using isolated copies of the saved R35
inputs. Each of the 13 cases used its original seed and 100 weighted
projections. Both builds used `--pass-moves --polynomial-method=auto
--timeout=1 --names-db=internal`. Each projection had one second for
ordering, candidate probes, completion and any recursive fallback combined.

The eight open cases used planar loop arrow. Five ray closures used classical
Jones. Timings are medians of three runs per engine. The order of the two
engines alternated between pairs. A group time is the median of its three whole-run
totals. Speedups use unrounded times.

## Polynomial evaluation

The polynomial harness starts after projection and protected simplification.
It includes candidate setup, all ordering and probes, the winning sweep and
assembly of the exact polynomial. Each run compared all 100 results with a
complete saved baseline reference. The CLI measurements below also include
process startup, projection, simplification, naming and output.

| Open case | Before s | After s | Speedup |
|---|---:|---:|---:|
| chr1190 rep09 | 5.533 | 3.055 | 1.81× |
| Other seven cases | 2.036 | 1.402 | 1.45× |
| All eight cases | 7.568 | 4.460 | 1.70× |

All 2,400 polynomial-only evaluations per engine matched their saved
references. Of 800 distinct directions, 794 had a lower median polynomial
time. Six directions on Random 6 and Random 20 took up to 0.75 microseconds
longer. All 100 chr1190 directions had a lower median polynomial time. Direction 3
was still the slowest. The same early-pass diagram won before and after.
The three chr1190 totals were 5.285, 5.533 and 5.565 s before, and 3.021,
3.060 and 3.055 s after.

| chr1190 direction | Before ms | After ms | Speedup |
|---|---:|---:|---:|
| 3 | 261.7 | 137.6 | 1.90× |
| 41 | 185.9 | 97.8 | 1.90× |
| 46 | 222.3 | 122.3 | 1.82× |
| 47 | 184.3 | 91.8 | 2.01× |
| 57 | 187.0 | 96.1 | 1.95× |
| 63 | 117.0 | 65.4 | 1.79× |
| 64 | 37.8 | 22.2 | 1.70× |
| 72 | 212.3 | 112.2 | 1.89× |
| 73 | 191.9 | 100.5 | 1.91× |

## End-to-end comparison

Each build completed all 3,900 projections across the three repeats.
There were zero timeouts and zero resource limits. The ordered projections,
polynomials, catalogue names and output Gauss codes matched in all pairs.
All 39 pairs of weighted distribution files were byte-identical.

| Group | Before s | After s | Speedup |
|---|---:|---:|---:|
| chr1190 planar | 8.415 | 6.120 | 1.38× |
| Other planar cases | 7.863 | 7.292 | 1.08× |
| All planar cases | 16.278 | 13.412 | 1.21× |
| Ray closures | 7.923 | 7.955 | 1.00× |
| All 13 cases | 24.201 | 21.278 | 1.14× |

| Planar case | CLI before s | CLI after s | CLI speedup | Polynomial before ms | Polynomial after ms | Polynomial speedup |
|---|---:|---:|---:|---:|---:|---:|
| chr1190 rep09 | 8.415 | 6.120 | 1.38× | 5532.53 | 3054.77 | 1.81× |
| chr0015 rep10 | 1.149 | 1.076 | 1.07× | 236.64 | 164.88 | 1.44× |
| chr0433 rep01 | 1.863 | 1.715 | 1.09× | 487.42 | 330.25 | 1.48× |
| chr2257 rep05 | 0.132 | 0.130 | 1.02× | 3.97 | 2.47 | 1.61× |
| chr2273 rep10 | 3.385 | 3.065 | 1.10× | 1163.78 | 793.27 | 1.47× |
| Random 6 | 0.010 | 0.010 | 0.98× | 0.15 | 0.11 | 1.40× |
| Random 20 | 0.036 | 0.040 | 0.91× | 0.66 | 0.49 | 1.35× |
| Random 40 | 1.283 | 1.254 | 1.02× | 142.97 | 108.43 | 1.32× |

| Ray control | Before s | After s | Speedup |
|---|---:|---:|---:|
| chr0015 rep10 | 0.672 | 0.671 | 1.00× |
| chr0433 rep01 | 1.056 | 1.061 | 1.00× |
| chr1190 rep09 | 3.505 | 3.590 | 0.98× |
| chr2257 rep05 | 0.128 | 0.128 | 1.00× |
| chr2273 rep10 | 2.559 | 2.517 | 1.02× |

The ray controls took 0.4% longer in total. Random 20 took about 4 ms longer
end to end, and Random 6 increased by less than 1 ms. The very short cases
are sensitive to launch costs and system activity.

## chr1190 memory use

Three additional runs per build used an instrumented copy of the polynomial
harness. It counted scalar C++ allocation requests and their requested bytes
during evaluation, including setup, competing diagrams and final assembly.
Process peak resident memory was sampled with getrusage after each direction.
These runs were separate from the timing runs. All 600 results matched.
Allocated bytes are cumulative and can include memory reused many times.
The peak is for the entire process. Units are decimal MB and GB.

| Median per replay | Before | After | Reduction |
|---|---:|---:|---:|
| Allocation calls | 40,618,092 | 13,507,232 | 66.7% |
| Allocated bytes | 6.592 GB | 3.344 GB | 49.3% |
| Peak resident memory | 83.76 MB | 74.84 MB | 10.6% |
| Direction 3 allocation calls | 2,061,510 | 673,232 | 67.3% |
| Direction 3 allocated bytes | 329.52 MB | 195.34 MB | 40.7% |

An earlier trial grew two contiguous arrays for the entire layer and
reached 117.57 MB peak resident memory. Smaller reusable key blocks and
segmented winding storage avoided that increase.

## Implementation and checks

- The lookup hashes both integers of each port together. Bucket collisions
  require a full key comparison, including the marked parity and signed cusp
  word. A single lookup finds or creates the destination for each smoothing.
- Key storage grows in blocks of 16 rows. The two alternating layers reuse
  blocks across crossings. Empty rows return to a free list, and a paused
  sweep releases excess blocks and its temporary lookup table.
- Each group of Laurent coefficients goes directly into the exact map.
  The evaluator resolves variable order once and reuses the fixed exponent
  vector for the group. It checks exponent bounds before updating the map.
  Signed 64-bit coefficient bounds and local promotion to arbitrary precision
  are unchanged.
- The protected move generator, endpoints, planar exterior, marked arcs,
  DBC lift, candidate selection and shared deadline are unchanged.
- The stored catalogue audit passed all 5,016 comparisons. It covered
  1,137 planar loop arrow, 1,137 DBC, 156 spherical arrow and 2,586
  closure invariants. The audit uses its established ten-second limit
  and the historical inversion of A for closures.
- All 905 CTest cases and 25 Python tests passed. The enhanced invariant
  and frontier selection suites also passed with AddressSanitizer and
  UndefinedBehaviorSanitizer. New tests force 200 distinct keys into one
  bucket, remove and reuse rows, test an empty cyclic boundary, and cover
  exact accumulation with reordered variables, cancellation and overflow.

## Reproduction

Use the [R35 replay instructions](R35_LOCAL_SMOOTHING.md#reproduction)
with `37afe44` as the baseline. For the polynomial-only measurements, run
both versions of `benchmark_r35_polynomial` on the same complete baseline
outputs. With `REFERENCE` pointing to that run and `POLY` to one of the
harness binaries, repeat the following for each engine and trial.

```sh
for case_dir in "$REFERENCE"/*_knotoid; do
  seed=$(python3 -c 'import json, sys; print(json.load(open(sys.argv[1]))["seed"])' "$case_dir/time.json")
  "$POLY" "$case_dir" "$seed" --adaptive > "$OUTPUT/$(basename "$case_dir").tsv"
done
```

Use a fresh output directory per trial. Keep private coordinates, raw
projection results and native logs outside the repository. The fixed R35
sample was used during development. System load affects timings, especially
on short cases and the classical controls.
