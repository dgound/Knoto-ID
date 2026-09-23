# Invariant engine optimizations

**Historical scope note:** This report records the first frontier release for
classical knots and spherical Jones knotoids. Its statements below that
exclude planar, arrow, or DBC methods are superseded by
[`ANNULAR_FRONTIER_VALIDATION.md`](ANNULAR_FRONTIER_VALIDATION.md).

These changes implement frontier dynamic programming, incremental graph
bookkeeping, and dense exact Laurent arithmetic.
The earlier [exponent-shift report](EXPONENT_SHIFT_VALIDATION.md) describes only
the preliminary, much smaller optimization.

## Selecting an engine

The existing default (`recursive`) now uses cached graph bookkeeping. To enable
frontier evaluation for knots and spherical Jones knotoids:

```sh
build-speed/src/polynomial_invariant --input-format=pd --polynomial-method=auto tests/input/frontier_weaving_20.pd
```

`auto` uses frontier evaluation where supported and cached recursion for open
planar/arrow invariants or an exhausted frontier state/coefficient budget.
`frontier` instead reports unsupported variants or exhausted budgets as errors.
Both CLI programs accept these methods, as does Python's high-level
`jones_method` argument. On a Python `PolynomialInvariant` instance, use
`get_polynomial_recursive("auto")`, `set_frontier_limits(states, coefficients)`,
and `get_frontier_statistics()` (peak states, maximum boundary, transitions).

`recursive-legacy` retains reference graph recomputation; `recursive-verify`
checks cached components, temporary boundaries, and region statistics against
fresh graph computations after every reduction. Their C++/Python method strings
are `legacy` and `verify`. The unmodified baseline used for timing was built
separately from commit `7582c6971c42f7486270f61c6d3e1ab526d3ad71`.

## Why the mathematical operations agree

For the spherical bracket, each partial smoothing consists of paths connecting
boundary ports and circles already separated from that boundary. Its boundary
pairing, including two permanent terminals for an open curve, determines how
every future smoothing connects those paths. Histories with the same pairing
can therefore be combined by adding their Laurent weights. Each crossing still
contributes its two original smoothings with weights `A` and `A^-1`; a completed
circle contributes `-A^2-A^-2`. For a closed knot, one final circle factor is
omitted to give the normalized bracket. The existing writhe correction
`(-A^3)^(-writhe)` is then applied. No smoothing contributions are approximated
or discarded (except exactly zero sums).

That boundary key does not encode planar nesting or arrow cusps. Those open
invariants continue through the recursive engine with their existing reduction
rules. Cached recursion maintains the same zero-edge connected components with
rollback union-find. Crossing incidence contributions are subtracted before
smoothing, and component statistics are combined when components merge.
Each recursion scope restores its connectivity on return or exception. The
verification mode independently checks these substitutions inside the recursion,
in addition to comparing final polynomials.

Frontier weights use dense offset-indexed `cpp_int` coefficients, so accumulation
and cancellation are exact. The public polynomial adapter retains these values
as exact rational coefficients, prints full integers, and parses large integer
coefficients without rounding. The old recursive/multivariate engine retains
its `double` coefficient representation: **automatic fallback is not an
arbitrary-precision guarantee**. Choose `frontier` when that guarantee matters.

## Controlled timings

Apple clang 21.0.0, macOS arm64, C++14, `-O3 -DNDEBUG`; original and current
benchmark drivers use the same compiler settings. Timings include construction
of a fresh invariant engine and evaluation, but exclude input parsing, process
startup, and printing. Each result is the median of eight batches after one
warm-up; execution order alternates. Faster engines use more repetitions per
batch, and timings are divided by their repetition count. Every batch's complete
polynomial strings were compared with the original output. Values for fixture
files containing several diagrams are totals per pass through the file.

| Input | Original (ms) | Cached recursion (ms) | Exact frontier (ms) | Frontier speedup |
|---|---:|---:|---:|---:|
| Small closed fixture | 0.0280 | 0.0173 | 0.0351 | 0.80× |
| Small spherical knotoid fixture | 0.0816 | 0.0417 | 0.0454 | 1.80× |
| 10-crossing weaving knot | 0.753 | 0.375 | 0.0389 | 19.3× |
| 20-crossing weaving knot | 143.7 | 53.6 | 0.1055 | 1,362× |
| 20-crossing open weaving diagram | 123.9 | 51.4 | 0.1148 | 1,078× |
| Connected sum of 6 trefoils (18 crossings) | 8.07 | 2.82 | 0.0456 | 177× |
| Connected sum of 10 trefoils (30 crossings) | 955 | 261 | 0.0941 | 10,144× |

On the small spherical-arrow, planar-Jones, and planar-arrow fixtures, cached
recursion improved by 1.57×, 1.31×, and 1.10× respectively. Across all timed
fixtures it improved by 1.10–3.66×. Frontier evaluation can lose on tiny diagrams.
The large improvements above are specific to diagrams with small frontier
width: the 20-crossing closed weaving example had only five simultaneous states
and a maximum boundary of six. They do not imply polynomial complexity in the
number of crossings for general diagrams. Frontier state counts can still grow
exponentially with boundary width; dense arithmetic also costs more for broad
degree ranges and large coefficients. The frontier and cached recursive paths
are alternatives, so their speedups must not be multiplied together. Dense
arithmetic was measured as part of the frontier engine, not in isolation.

Raw measurements and polynomial hashes: [engine_benchmark.json](engine_benchmark.json).
Reproduce with `generate_frontier_fixtures.py` followed by
`benchmark_engines.py ORIGINAL_BENCH CURRENT_BENCH FIXTURE_DIR OUTPUT_JSON`.
Build the optional driver with
`cmake --build build-speed --target invariant_benchmark`.
Use the same compiler settings for both builds.

## Validation

- Full rebuilt CTest regression suite: 895/895 passed (32.61 seconds).
- Enhanced engine test: 1,140 polynomial comparisons, including original PD
  fixtures and all five invariant families; 32 deterministic spatial open curves;
  24 connected random braid closures of widths 3–5; alternative crossing orders;
  repeated use of an engine; and comparisons with exhaustive smoothing for small
  non-arrow diagrams.
- Reidemeister I/II simplification checks and mirror substitution `A -> A^-1`.
- A 120-crossing connected sum of 40 trefoils agrees with an independently
  multiplied exact `(A^4+A^12-A^16)^40`, including coefficients beyond `2^53`
  and an integer serialization round trip.
- Forced state/coefficient budget failure, automatic fallback, reuse after
  failure, expired deadline, rollback, and exact mixed arithmetic checks.
- AddressSanitizer and UndefinedBehaviorSanitizer: all three arithmetic/engine
  test executables pass (including the enhanced suite).
- Python extension build and smoke checks for frontier/verify equality,
  statistics, resource limits, and automatic fallback.

These checks support the equivalence argument; they are not an exhaustive proof
for every input. Defaults are 65,536 frontier states and 4,194,304 coefficient
slots across the current and next layers. Slot limits are not hard byte limits:
big-integer storage and temporary allocations also consume memory. Budget
checks occur after a transition's polynomial allocation. Time limits are checked
between layers and periodically during transitions; they are not hard real-time
deadlines. A fallback can still require exponential recursive work.

Sanitizers exposed a preexisting empty-set dereference in `PlanarDiagram::clean`.
A guard now handles empty diagrams without reading a nonexistent maximum arc.
One stochastic `knotted_core_58` regression failed in an earlier run; at seed
1788896916, the separately built original, cached, and verification engines
produced identical outputs and the same projection failure. A subsequent full
run passed. A separate random closed spatial projection was also rejected by
both original and modified builds before invariant evaluation. That projection
issue remains outside this change; valid random braid closures provide closed
diagram coverage instead.
