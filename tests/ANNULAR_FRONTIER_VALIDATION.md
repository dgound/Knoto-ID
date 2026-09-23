# Planar loop-arrow and DBC frontier validation

This note records the exact frontier path for the planar loop-arrow
polynomial and the double-branched-cover (DBC) Jones polynomial. It extends
the earlier spherical Jones report in
[`ENGINE_OPTIMIZATION_VALIDATION.md`](ENGINE_OPTIMIZATION_VALIDATION.md).

## Why the frontier state is sufficient

At each step, the evaluator smooths one crossing and retains only the
connectivity of the arcs that meet the processed/unprocessed cut. A closed
component that no longer touches that cut cannot affect later smoothings, so
its contribution can be accumulated immediately. The state also retains two
decorations that the spherical Jones engine does not need:

* A mod-two mark on each frontier arc records intersection with a chosen dual
  path. When a component closes, even parity identifies a contractible circle
  and odd parity identifies an essential circle in the annulus. Contractible
  circles contribute `delta = -A^2 - A^-2`; essential circles are counted and
  later become powers of `v` or the DBC annular variable.
* For arrow polynomials, frontier paths carry the reduced signed cusp word.
  Concatenation applies the same adjacent-equal-cusp cancellation rule as the
  recursive evaluator. The final signed word selects the `L_k`, `m_k`, `w_k`,
  `p_k`, or `q_k` variable using the existing convention.

The planar loop-arrow evaluator marks arcs on a dual path from the exterior
face to the face containing the second knotoid endpoint. The DBC evaluator
marks a path between the explicitly traced outside and inside faces of the
lift. Its writhe normalization remains `(-A^3)^(-w)`. The annular state sum
uses the existing normalization: divide by one `delta` for states with no
essential circles; states with essential circles retain the annular factor
and receive the corresponding power of `v`.

All Laurent coefficients stay in `cpp_int` through the state sum. The final
adapter inserts the exact integer terms into the existing multivariate
`Polynomial` representation, including the other variables' fixed exponents.
The dual-path helper validates that both incidences of a repeated arc label
agree on their adjacent faces, and reports a disconnected dual graph instead
of guessing a path.

## DBC region-graph bug found during validation

The six-crossing input that first produced `double_branched_cover: region
graph disconnected` is valid, but it also fails in the older Python reference
implementation. The cause is shared by both implementations: an arc-label
set does not always identify a unique face when labels overlap. The old
`crossing_regions` selection chose the highest common region ID, which could
leave the actual exterior face disconnected. The corrected C++ lift traces
the face at each crossing sector, constructs the dual graph from those face
IDs, and stores the exact outside/inside region IDs on `DBCLift`.

For the reproducer

```text
Gauss:     1 2 3 -3 -2 -1 -4 -5 -6 4 5 6
Signs:     -+--+-
Outer:     1 5
```

the corrected `default`, `frontier`, and `auto` methods agree on
`-2*A^4*v + A^4*v^3 - A^8*v`, equivalent to
`-A^8*v + A^4*v^3 - 2*A^4*v`. The old Python path raises `NetworkXNoPath` for
this same input; the previous C++ path reported a disconnected region graph.
This distinguishes a shared region-identification bug from a polynomial
disagreement.

## API and resource behavior

The existing polynomial engine accepts:

```cpp
engine.get_polynomial_recursive("frontier");
engine.get_polynomial_recursive("auto");
```

`frontier` requests exact state-sum evaluation and raises if its state or
coefficient budget is exceeded. `auto` falls back to the corresponding
recursive evaluator. The DBC Python overloads accept the same choice:

```python
kn.double_branched_cover_polynomial(gauss, signs, outer, method="frontier")
kn.double_branched_cover_polynomial(diagram, method="auto")
```

The `DBCLift` Python object exposes `outside_region` and `inside_region`, in
addition to the boundary arc lists. DBC currently uses limits of 65,536
decorated states and 4,194,304 coefficient slots. These are state/slot limits,
not memory-byte guarantees. A timeout still raises as a timeout. `auto` may
run the older exponential state sum after the frontier budget is exhausted.

Frontier cost depends on the size of the active cut and on the number of
distinct cusp/winding decorations, not only on crossing count. It can be
slower for inputs whose frontier grows wide. The data below is a bounded
sample of the first 1,000 generated diagrams; it is not a full-file runtime
projection.

## Validation and timing

The C++ enhanced invariant test passes 1,361 comparisons, including planar
loop-arrow cases and the DBC annular exactness identity. The full CTest run
passed 896/896 and the sanitizer run passed 4/4. An earlier full-suite run
encountered one randomized projection failure that reproduced identically on
the original build; the latest full run passed. A manual comparison
of the first 20 rows of `exact6_plane_unique_20260922_110916.txt` produced
identical recursive and frontier loop-arrow polynomials for all 20 rows; each
result included arrow-decorated terms. The isolated Python extension passed
five DBC frontier tests and five Python frontier tests, including
the six-crossing reproducer, raw-Gauss and diagram overloads, trivial input,
boundary-region exposure, exact expected polynomial, and invalid-method
handling.

The DBC audit compared corrected default, frontier, and auto on the first
1,000 source rows plus the 31 rows that failed earlier. All three methods
agree on every audited row, all 31 old failures now resolve, and all 1,000
historical DBC successes remain unchanged. The loop-arrow frontier also
matches the historical results on all 1,031 rows. Together with the 1,361
enhanced C++ comparisons and 10 Python tests, the 1,000+31 row audit passed
without errors.

The reproducible bounded timing script is kept in the ignored audit folder at
`build-speed/dbc_frontier_audit/benchmark_1000.py`. It reads only the first
1,000 rows, selects 300 evenly spaced rows, warms both methods, runs three
alternating rounds, checks every polynomial for equality, and reports both
evaluator and pipeline time. The sample finished after the correctness audit,
with equality on every row in all three rounds. It measured 300 evenly spaced
rows from the first 1,000 source records:

| Invariant | Method | Evaluator time, median | Pipeline time, median |
|---|---|---:|---:|
| Loop-arrow | Default recursive | 11.13 ms | 18.17 ms |
| Loop-arrow | Frontier | 12.25 ms | 19.47 ms |
| DBC Jones | Default state sum | 9.367 s | 9.369 s |
| DBC Jones | Frontier | 28.58 ms | 29.39 ms |

On this six-crossing sample, frontier loop-arrow took about 10% longer inside
the evaluator and 7% longer end to end. DBC frontier was about 328x faster in
the evaluator and 319x faster end to end. The benchmark uses the isolated
Apple arm64 / clang `-O2`, C++17 extension and records all round samples,
selected source rows, and output hashes in
`build-speed/dbc_frontier_audit/benchmark_1000.json`.
