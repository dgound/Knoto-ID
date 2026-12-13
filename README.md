Knoto-ID
========

> **Note:** The original repository at
> [sib-swiss/Knoto-ID](https://github.com/sib-swiss/Knoto-ID) is no longer
> maintained. Knoto-ID is now maintained and actively developed by
> Dimos Goundaroulis in this repository,
> <https://github.com/dgound/Knoto-ID>.

The backbone of most proteins forms an open curve.  To study their
entanglement, a common strategy consists in searching for the presence
of knots in their backbones using topological invariants.  However,
this approach requires to close the curve into a loop, which alters
its geometry.  Knoto-ID allows evaluating the entanglement of
open curves without the need to close them, using the recent concept
of knotoids which is a generalization of classical knot theory to open
curves.  Knoto-ID can analyse the global topology of the full chain as
well as the local topology by exhaustively studying all subchains or
only determining the knotted core.  The use of Knoto-ID is not limited
to proteins, it can be used to analyse any open curve in 3D space such
as chromosomes, synthetic polymers, random walks, etc.

If you use this software for a publication, please cite:

J. Dorier, D. Goundaroulis, F. Benedetti and A. Stasiak, "Knoto-ID: a
tool to study the entanglement of open protein chains using the
concept of knotoids", Bioinformatics 34, 3402-3404 (2018).

If you use the knotoid classification from the internal database
(using `--names-db=internal`) or from files
`examples/knotoid_names_sphere.txt`, `examples/knotoid_names_planar.txt`,
`examples/knotoid_names_sphere_arrow.txt`,
`examples/knotoid_names_planar_arrow.txt`, please cite:

D. Goundaroulis, J. Dorier and A. Stasiak, "A systematic
classification of knotoids on the plane and on the sphere",
arXiv:1902.07277 [math.GT].


Precompiled binary distributions of versions up to 1.3.0, with a user
guide and examples, are available for Linux, Mac OS X and Windows at
<https://github.com/sib-swiss/Knoto-ID/releases>. Starting with
version 1.4.0, releases are published in this repository at
<https://github.com/dgound/Knoto-ID/releases>.

## Performance compared with version 1.4.0

With a one-second deadline per polynomial, the optimized build returned
**1,294 of 1,308 answers (98.9%)**. Version 1.4.0 returned **326 (24.9%)**.
Total pipeline time fell from 693.86 s to 48.80 s, a **14.2× speedup**
across all attempts.

The benchmark compared [version 1.4.0](https://github.com/dgound/Knoto-ID/commit/7582c69)
using its original evaluators with the [optimized build](https://github.com/dgound/Knoto-ID/commit/ed205ad)
using `--pass-moves --polynomial-method=auto`. Both builds used randomized
Reidemeister III moves. Each evaluated three invariants on the same 436
projections, with two directions per curve for the 120-curve panel and
48 additional curves, plus 100 directions for `chr1190`.

### All attempts

| Invariant | Answers in 1.4.0 | Answers in optimized build | Pipeline in 1.4.0 (s) | Optimized pipeline (s) |
|---|---:|---:|---:|---:|
| Planar loop arrow | 137 / 436 | 435 / 436 | 312.73 | 8.29 |
| Spherical arrow | 145 / 436 | 435 / 436 | 304.33 | 6.02 |
| Double branched cover (DBC) | 44 / 436 | 424 / 436 | 76.79 | 34.49 |
| **Total** | **326 / 1,308** | **1,294 / 1,308** | **693.86** | **48.80** |

Pipeline time includes 3D reduction, projection, diagram preparation and
polynomial evaluation. Each timeout counts as one second of polynomial time.
The benchmark assigned zero polynomial time to 296 DBC cases beyond the
state-count capacity of version 1.4.0 and 28 other DBC failures in that version.

### Cases completed by both builds

All 326 polynomials returned by version 1.4.0 matched the optimized results.
On those cases, total polynomial time fell from 21.75 s to 35.25 ms and total
pipeline time fell from 22.06 s to 242.82 ms.

| Invariant | Matched cases | Polynomial speedup | Pipeline speedup | Median polynomial speedup | Median pipeline speedup |
|---|---:|---:|---:|---:|---:|
| Planar loop arrow | 137 | 578.31× | 84.96× | 4.45× | 1.48× |
| Spherical arrow | 145 | 508.87× | 79.14× | 3.35× | 1.43× |
| DBC | 44 | 1,563.92× | 173.91× | 27.73× | 3.89× |
| **Combined** | **326** | **617.04×** | **90.85×** | **5.93×** | **1.61×** |

The first two speedup columns compare summed times, so expensive cases
have more influence. The medians give each case equal weight. Polynomial
timing starts after diagram selection, which can include constructing DBC
lifts in the optimized build. These single-run measurements on Apple silicon
reflect the combined changes since 1.4.0. Results vary with the input.

## What's new in version 2.1.1

* Fixed a planar `--pass-moves` crash reporting `In-place pass: lost exterior
  marker`. When a local Reidemeister II reduction removes the entire old
  exterior boundary, its marker now transfers to the correct surviving face.
  The fix applies to the CLI and Python bindings, including planar knotoid
  preprocessing for DBC. Endpoint and planar protections and frontier
  selection are unchanged.

## What's new in version 2.1.0

* Faster protected pass-move simplification through persistent diagram
  storage, local scheduling, and cached searches. Endpoint and planar
  exterior protections and the frontier selection policy are retained.
* Faster decorated frontier evaluation for spherical arrow, planar loop
  bracket and loop arrow, and double branched cover invariants, using
  reusable transition buffers with the same exact arithmetic and resource
  limits. These improvements are shared by the CLI and Python bindings.
* Added references to the ReAPR paper and the Knoodle repository for the
  pass-rerouting algorithm and implementation optimizations; see
  [Optional pass-move simplification](#optional-pass-move-simplification).

Selected **polynomial-evaluation speedups from enabling `--pass-moves`**
with the native 2.1.0 engine and `--polynomial-method=frontier`:

| Invariant | Benchmark input | Without pass moves (ms) | With pass moves (ms) | Speedup |
|---|---|---:|---:|---:|
| Spherical knotoid Jones | `curve-60-0` | 590.98 | 72.88 | 8.11× |
| Planar knotoid loop bracket | `curve-60-0` | 580.42 | 71.96 | 8.07× |
| Spherical knotoid arrow | `curve-60-0` | 635.94 | 77.27 | 8.23× |
| Planar knotoid loop arrow | `curve-60-0` | 694.87 | 78.67 | 8.83× |
| Double branched cover (DBC) | `curve-32-2` | 313.47 | 29.44 | 10.65× |
| Closed-knot Jones (compatibility control) | `curve-60-0` | 395.63 | 17.02 | 23.24× |

Times are means of three runs on macOS ARM64 with a Release build, using
the same evaluator and default 3D reduction and random Reidemeister III
simplification in both columns. Polynomial timing includes evaluator
construction and the DBC lift, but excludes projection, simplification,
and frontier selection; full-pipeline speedups therefore differ. All
paired results have identical polynomial invariants. Gains depend on the
input: some diagrams show no benefit, and resource-limited runs are not
included in this table. See the
[full benchmark results and methodology](https://github.com/dgound/Knoto-ID/blob/bb09172/tests/PASS_SEARCH_FRONTIER.md#polynomial-and-pipeline-timings).

The **121,618-crossing closed-unknot control** (`monotone-1024`, 1,024
vertices) also completes with native pass moves. In this separate run,
3D reduction and random Reidemeister III moves are disabled so that all
projected crossings reach the simplifier.

| Metric | Without pass moves | With pass moves |
|---|---:|---:|
| Crossings after simplification | 118,946 | 0 |
| Polynomial evaluation | Frontier state limit exceeded | 0.017 ms |
| Full pipeline, including projection and simplification | Did not complete | 452.90 ms |
| Jones polynomial | Not computed | `1` |

Measured on December 12, 2026 with the same native Release build; pass-move
times are means of three completed runs. The no-pass attempt stopped at
the state limit, so no numerical speedup or paired polynomial comparison
is claimed. This is a constructed one-bridge unknot used as a closure
compatibility control, not a representative hard knot. Its expected
Jones polynomial is `1`.

## What's new in version 2.0.0

* New exact frontier evaluation of the polynomial invariants, selected
  with `--polynomial-method=frontier` in `polynomial_invariant` and
  `knotted_core`. It uses arbitrary-precision integer coefficients and
  supports the Jones polynomial, the Turaev loop bracket, the arrow and
  loop arrow polynomials, and the double branched cover invariant.
  `--polynomial-method=auto` tries the frontier evaluation first and
  falls back to the recursive evaluation. Both Python overloads of
  `double_branched_cover_polynomial` accept `method="frontier"` or
  `method="auto"`.
* New `--polynomial-method=recursive-simplify` (experimental): recursive
  evaluation with exact coefficients and Reidemeister moves I/II at
  every branch. See
  [Experimental simplifying recursion](#experimental-simplifying-recursion).
* New option `--pass-moves` in `polynomial_invariant`, `knotted_core`
  and `convert_diagram`, with an optional Knoodle backend for closed
  knots on the sphere. See
  [Optional pass-move simplification](#optional-pass-move-simplification).
* The default `--polynomial-method=recursive` now tracks merged regions
  incrementally. The previous implementation remains available as
  `recursive-legacy`.
* Double branched cover invariant: fixed the identification of the
  region adjacent to each crossing corner, which could select the wrong
  region. Results can differ from version 1.4.0 for the affected
  diagrams. A knotoid diagram without crossings now gives `v` instead
  of `1`.
* A C++14 compiler is now required.

## What's new in version 1.4.0

* New double branched cover invariant for planar knotoids: the Jones
  polynomial (in variables A and v) of the double branched cover, a
  knot in a solid torus. It is available in `polynomial_invariant` via
  `--double-branched-cover` (requires `--planar` and an open, non-cyclic
  curve/diagram), and from the Python bindings as
  `double_branched_cover_polynomial`.
* New Python bindings (the `KnotoID` package in `python/`), built with
  [pybind11](https://github.com/pybind/pybind11). They expose the
  `Polygon`, `PlanarDiagram`, `PolynomialInvariant`, `Polynomial` and
  `KnottedCore` classes, add PD code input (`load_from_pd_code`) and
  export (`to_pd_code`), a Knoodle interoperability bridge
  (`KnotoID.knoodle_bridge`), and a plotnine-based `plot_knotted_core`
  reproducing the fingerprint and disk matrices of the R scripts. See
  the [Python module](#python-module) section below for installation
  instructions.
* Fixed a crash when searching all subchains of a cyclic input curve
  from the Python bindings.
* C++ console output is now routed through Python's stdout/stderr so
  it can be silenced by the Python bindings unless debug is enabled.

See `RELEASE_NOTES.txt` for the full release history.

## Features

Knoto-ID is a collection of command line tools to study knot and
knotoid diagrams on the sphere and on the plane. Its main features
are:

* Accept protein structures in Protein Data Bank (PDB) format,
  3D curves in xyz format, knot and knotoid diagrams in extended Gauss
  code format or PD code format.
* Draw knot(oid) diagrams.
* Evaluate the following polynomial invariant: classical Jones
  polynomial for knots (closed curves), the Jones polynomial for
  knotoids (open curves projected on a sphere), the Turaev loop
  bracket for knotoids (open curves projected on a plane), the arrow
  polynomial (open curves projected on a sphere) and the loop arrow
  polynomial (open curves projected on a plane).
* Evaluate polynomial invariant for multiple projection direction and
  produce projection maps on the plane of spherical coordinates or
  directly on a 3D globe (in interactive webGL format).
  with the 3D curve used as input.
* Find knotted cores of 3D curves. 
* Output a 3D curve (in interactive webGL format) and highlight its
  knotted core.
* Generate fingerprint matrices (for open curves) and disk matrices
  (for closed curves) to summarize entanglement of all subchains of a
  3D curve.

Please read the user guide distributed with Knoto-ID for more information.

## Optional pass-move simplification

Use `--pass-moves` in `polynomial_invariant`, `knotted_core`, or
`convert_diagram` to shorten strands that run entirely over or entirely under
the rest of the diagram. The simplifier searches for a shorter route through
the diagram's regions, then repeats Reidemeister I/II simplification. It runs
before, and again after, the existing random Reidemeister III stage. Every
accepted pass move strictly decreases the crossing count; the default behavior
without this flag is unchanged.

The ordinary pipeline and the early pass-move pipeline start from the same
random-generator state. When random Reidemeister III moves are enabled and
the ordinary result has at most 256 crossings, the selector can also try a
late pass-only cleanup of that result. Subsequent projections always use the
ordinary pipeline's final random-generator state.

The random Reidemeister III stage checks for a triangular face by following
the local arcs. It reuses the minimum and maximum arc labels until a
reduction changes them. Parallel edges use the same tie order as the
original search, and the planar exterior remains protected.

For **spherical arrow, planar loop bracket and planar loop arrow** with
`auto` or `frontier`, the CLI and Python can compare the actual polynomial
calculations when all candidates have 16–256 crossings. The evaluator orders
crossings using a cost estimate that accounts for fixed endpoint connections.
It tries the lowest estimated cost first. For larger calculations it
compares recent growth in states and coefficients with the frontier widths
expected over the next four crossings. When several candidates still have
more than half their crossings left, an intermediate checkpoint compares
their growth and the estimated cost of the remaining cuts. The evaluator
can defer a trailing candidate and retain its exact sums for reuse.
The evaluator favors the earlier leader in a close comparison, with a
wider margin if it has a similar or smaller number of live states. If
memory use grows rapidly, it can pause at a completed crossing and
resume another candidate. In the final
third of the sweep, switching also requires a competing candidate with
lower estimated work and fewer projected coefficient operations. Both
endpoints and the planar exterior remain protected. The output diagram
is the one that produced the result.

The decorated frontier stores every other coefficient when the exponents
allow it and expands the representation if both parities occur. It uses
64-bit integers while a bound guarantees exact arithmetic. Before an
operation could overflow, the affected Laurent polynomial switches to
arbitrary precision without restarting the sweep.

The evaluator updates only the affected cuts when refining the crossing
order. For diagrams with up to 1,024 crossings it can store each boundary
port in four bytes. Larger diagrams retain full-width entries. Both paths
check the full pairing, marked-arc parity and signed cusp words before
combining states. When two arcs enter and two leave a crossing, the new
arcs reuse the vacated boundary slots. A smoothing skips the hash lookup
when its outgoing connections uniquely determine its source or its full
boundary matches the other smoothing's live row. Each row stores a single
winding count inline and allocates a sorted list only if other counts occur.
Paused candidates retain their exact sums and share temporary storage in turn.
Each thread can reuse up to 4 MiB of idle coefficient
buffers. The evaluator adds each group of Laurent coefficients directly
to the exact result, avoiding repeated copies of the growing polynomial.

If the decorated frontier exhausts its state or coefficient budget on
every candidate, it can retry with a different crossing order. For diagrams
with 64–512 crossings, the search keeps up to 32 ways to divide processed
and unprocessed crossings, favoring cuts with fewer connecting arcs.
If all of these retries also run out of storage, the adaptive open
knotoid evaluator tries up to 128 choices at each step and skips any
order it already attempted. Only the evaluation order changes.
The diagram, endpoints, planar exterior and exact arithmetic stay the
same. For DBC the size bound applies to the lifted diagram. The 32-way
retry can recover a polynomial where DBC would have stopped early, at
the cost of a longer attempt.

With pass moves enabled, DBC reuses a lift computed during diagram
selection when the full oriented Gauss code, signs and exterior arcs
match. This preserves both marked faces of the annulus. Reuse is limited
to one projection.

The polynomial timeout covers ordering, all probes, resumed work and any
recursive fallback together. Projection and simplification precede this
timer. For example, `--timeout=1` gives each projection one second of
polynomial evaluation across all candidates.

Diagram-only simplification, other polynomial methods and diagrams outside
this range use the structural comparison. A candidate must improve both
maximum frontier width and estimated work to replace the incumbent. The
estimate uses a greedy width profile weighted for Laurent coefficient growth.
DBC scores the actual lifted diagrams. Use `--debug` to inspect the structural
choice and candidate progress.

```sh
polynomial_invariant --pass-moves --polynomial-method=frontier chain.xyz
polynomial_invariant --planar --pass-moves --double-branched-cover \
  --polynomial-method=frontier chain.xyz
convert_diagram --input-format=gauss --output-format=gauss \
  --planar --pass-moves diagram.gauss
```

For knots, the replacement is an over/under rerouting on the sphere. For
knotoids, it must have a disk support disjoint from both endpoints. In planar
mode, that disk must also avoid the exterior region. These checks are
conservative: a move touching an endpoint-containing face or the planar
exterior can be skipped even when a more detailed isotopy could justify it.
This preserves the distinction between planar and spherical knotoids.

The option implies `--simplify-diagram` in `convert_diagram`.
`--no-diagram-simplification` disables it in the other two programs,
regardless of argument order. The Python `PlanarDiagram` binding exposes
`diagram.simplify_with_pass_moves()`, returning the number of accepted pass
moves (not the number of removed crossings). This low-level Python/C++ method
always runs the crossing reducer directly. Use `pass_moves=True` in
`analyze_curve` or `knotted_core` for the same selection policy as the CLI.

For DBC, simplification acts on the **planar knotoid before the lift**. The
lifted knot is evaluated with its solid-torus boundary data intact; it is not
passed to an ordinary knot simplifier. A crossing-free knotoid has DBC
polynomial `v`, representing the solid-torus core.

The pass-rerouting algorithm and its implementation optimizations are informed
by Henrik Schumacher and Jason Cantarella's
[Knoodle repository](https://github.com/HenrikSchumacher/Knoodle), particularly
its [PassSimplifier](https://github.com/HenrikSchumacher/Knoodle/tree/88eae5389fcaba0314e87862f1f97c590cf82fda/src/PlanarDiagramComplex/PassSimplifier).
For ReAPR (Re-embedding And Pass Rerouting), see Jason Cantarella,
Henrik Schumacher, and Clayton Shonkwiler, *Hard unknots are often easy
from a different perspective* (2026),
[arXiv:2607.28772v2](https://arxiv.org/abs/2607.28772v2),
[doi:10.48550/arXiv.2607.28772](https://doi.org/10.48550/arXiv.2607.28772).

The default build uses a native implementation with no Knoodle dependency.
Its search reuses face incidence and contracts only the moving pass instead
of rebuilding the dual graph for every candidate. All modes use a single
bidirectional search with deterministic local arc ordering. This can choose a
different shortest route from earlier versions and change polynomial frontier
complexity; the frontier selection guard still compares with the no-pass baseline.
The native reducer does not include ReAPR's geometric re-embedding or Knoodle's connected-summand machinery, and cannot
guarantee a minimal diagram or fast polynomial evaluation for every input.

The native reducer maintains a persistent oriented ribbon graph: crossing and
arc identities survive pass moves and local RI/II reductions. Only affected
face boundaries are retraced; a compact diagram is exported once at completion.
Failed searches are cached with face dependencies and invalidated by mutations,
with a linear storage cap. A local queue revisits affected passes and neighboring
run starts; a fallback sweep handles failures whose dependencies exceed that cap.
Uniform over/under loops collapse directly without a path search. Protected
loop collapses require the same supporting-disk certificate as pass rerouting.
Endpoint-face exclusions, the planar exterior, and the supporting-disk
certificate are retained. Debug mode independently reconstructs the face
partition after each mutation and checks searches and disk certificates against
reference implementations. Frontier selection retains the same acceptance rule,
including scoring the actual DBC lift. This is an independent native engine;
it does not implement every simplification used by Knoodle level 5.

See [in-place benchmarks and invariant checks](https://github.com/dgound/Knoto-ID/blob/1f4603e/tests/IN_PLACE_PASS_MOVES.md)
for the comparison against the preceding rebuilding implementation.
See [local scheduling and loop-collapse benchmarks](https://github.com/dgound/Knoto-ID/blob/1f4603e/tests/LOCAL_PASS_MOVES.md)
for the latest comparison against the preceding in-place engine and Knoodle 5.

### Optional upstream Knoodle backend

To use Knoodle's actual in-place pass reducer for closed spherical knots, build
with a separate recursive checkout of Knoodle and a C++20-capable compiler:

```sh
cmake -S . -B build-knoodle -DCMAKE_BUILD_TYPE=Release \
  -DKNOTOID_USE_KNOODLE=ON -DKNOODLE_SOURCE_DIR=/path/to/Knoodle
cmake --build build-knoodle -j4
```

The adapter was tested against Knoodle commit
`88eae5389fcaba0314e87862f1f97c590cf82fda`, including its pinned submodules.
`--pass-moves` then uses upstream simplify-level-5 settings: rerouting, disconnect and connected-sum
decomposition, reconnecting factors before polynomial evaluation. ReAPR
re-embedding remains disabled. This optional backend is not used for planar
knots, knotoids, or DBC lifts; those retain the native topology constraints.
The standalone Python build also retains the native backend.

A crossing-free upstream result certifies optimal frontier complexity, so the
flag accepts it immediately without running the ordinary baseline or its
frontier-order calculation. Debug output explicitly reports the skipped
comparison. This case leaves the random generator untouched; other comparisons
retain the baseline-generator policy above. Omitting `--pass-moves` preserves
the ordinary pipeline in both builds.
  

## Experimental simplifying recursion

`--polynomial-method=recursive-simplify` evaluates with exact coefficients and
Reidemeister I/II reductions at every recursive smoothing branch. It works for
knots, spherical/planar knotoids, and `--planar --double-branched-cover`.
Knoto-ID's existing ordinary recursive evaluator already performs these local
reductions; the new mode makes its arithmetic exact and extends the machinery
to the annular DBC calculation. The older method names keep their behavior.

```sh
polynomial_invariant --planar --polynomial-method=recursive-simplify chain.xyz
polynomial_invariant --planar --double-branched-cover \
  --polynomial-method=recursive-simplify chain.xyz
```

For DBC, reductions protect both marked annular regions. At each completed
state, circles separating these regions contribute `v`; the remaining circles
contribute `-A^2-A^-2`, with the reduced normalization when there are no essential
circles. This preserves the annular data after smoothing, including states
with multiple link components. Planar knotoids still protect the exterior and
endpoint regions; spherical knotoids protect their endpoint regions.

This experiment covers **RI/II simplification during recursion**. Pass moves
remain an optional preprocessing step (`--pass-moves`); it does not add branch
pass rerouting, ReAPR, or connected-sum factorization. The pass-selection score
continues to target frontier and is not tuned to this recursive evaluator.
The Python `get_polynomial_recursive("recursive-simplify")` and DBC `method`
argument select the same mode. `get_recursive_statistics()` reports node/leaf
counts and root/interior reduction totals for ordinary diagrams.

## Installation

Dependencies:
* c++ compiler (e.g. g++)
* cmake
* boost (boost-graph, boost-random and boost-regex)
* bash (for `make test`)
* For the documentation:
  * latex with pdflatex, bibtex and packages adjustbox, tikz.

To compile:
```
mkdir build
cd build/
cmake -DCMAKE_INSTALL_PREFIX=install_path/   -DCMAKE_BUILD_TYPE=Release .. 
make
make doc
make test
make install
```

## Installation was tested with the following configurations:
* Mac OS X 10.12.6: Apple LLVM 9.0.0 compiler, cmake 3.9.4 from
  [Homebrew](https://brew.sh/), boost 1.65.1 from
  [Homebrew](https://brew.sh/).
* Mac OS X 10.13.3: Apple LLVM 9.0.0 compiler, cmake 3.10.2 from
  [MacPorts](https://www.macports.org/), boost 1.66.0 from
  [MacPorts](https://www.macports.org/).
* CentOS 6: g++ 4.4.7 compiler, cmake 2.8.12, boost 1.41.
* Ubuntu 16.04.3 LTS: g++ 5.4.0 compiler, cmake 3.5.1, boost 1.58.
* Fedora 25: g++ 6.4.1, cmake 3.9.1 boost 1.60.
* Fedora 25: MinGW Windows cross-compiler 6.4.0, cmake 3.9.1, boost 1.60.

### Python module

The `python/` directory contains an optional Python package built with
[pybind11](https://github.com/pybind/pybind11). It provides a high-level
`KnotoID` class for analysing 3D curves (random projections, knotted core /
all-subchains analysis, and a plotnine-based `plot_knotted_core` reproducing
the fingerprint and disk plots of the R scripts), and a compiled module
`knotoID_cpp` exposing the low-level `Polygon`, `PlanarDiagram`,
`PolynomialInvariant` and `Polynomial` classes together with PD-code
input/export, the double branched cover invariant, and an optional Knoodle
interoperability bridge.

`KnotoID` defaults to an open curve. With `cyclic=True`, the default is
direct closure. Use `closure_method="rays"` for ray closure. Explicitly
combining `cyclic=True` with `closure_method="open"` raises `ValueError`.
DBC requires an open planar knotoid, including for a crossing-free arc.

Dependencies:
* a c++17 compiler and boost (same as above)
* Python 3 with `pip`
* Python packages: `pybind11` (build), and `numpy`, `pandas`, `matplotlib`,
  `plotnine` (runtime). `plot_knotted_core` requires `matplotlib` and
  `plotnine`; the Knoodle bridge additionally requires `pyknoodle`.

To build and install (boost is located automatically; set `BOOST_ROOT` if it
is installed in a non-standard location):
```
cd python
pip install .
```

The high-level methods expose the new simplification and evaluation options:

```python
result = kid.analyze_curve(curve, pass_moves=True, jones_method="frontier")
core, chains, path = kid.knotted_core(
    curve, pass_moves=True, jones_method="recursive-simplify")
```

`pass_moves` defaults to `False`. When `simplify_diagram=True` (the default),
it uses the same frontier-cost comparison as the CLI and retains the ordinary
diagram unless the pass-move candidate improves both cost estimates. Planar
and spherical knotoids retain their respective endpoint and exterior constraints.

For low-level diagrams, `diagram.simplify_with_frontier_selection()` applies
this guard in place and returns `baseline`, `candidate`, `kept_candidate`, and
`baseline_evaluated`. Each cost exposes `max_boundary` and `log_work`.
Pass `double_branched_cover=True` to score the actual DBC lifts. This method
accepts `max_nb_random_moves_III` and `max_nb_unsuccessfull_random_moves_III`
(defaults 100000 and 2000). The existing `simplify_with_pass_moves()` remains
the raw native reducer without the cost guard.

Both DBC overloads also accept `pass_moves=True`, with `method="frontier"`
or `method="recursive-simplify"` (as well as the existing methods):

```python
poly = kn.double_branched_cover_polynomial(
    diagram, method="frontier", pass_moves=True)
```

This convenience option simplifies a copy of the planar knotoid, compares
lifted frontier costs, and performs no random RIII moves. For RIII preprocessing,
call `simplify_with_frontier_selection(double_branched_cover=True)` first.
The polynomial timeout excludes preprocessing, as in the CLI.

To include Knoodle's level-5-equivalent backend in the Python extension, use
a recursive Knoodle checkout and a C++20 compiler (macOS 13.3 or later on Macs):

```sh
KNOTOID_USE_KNOODLE=ON KNOODLE_SOURCE_DIR=/path/to/Knoodle pip install .
```

`knotoID_cpp.has_knoodle_backend` reports whether it was compiled in. Guarded
pass moves automatically use it for closed spherical knots; open knotoids,
planar diagrams, and DBC keep the topology-safe native reducer. This backend
does not require the separate `pyknoodle` interoperability package.

Quick check. This uses the low-level `knotoID_cpp` module directly (not the
high-level `KnotoID` class) to load the 3_1 planar knotoid from a PD code and
compute two of its invariants:
```python
import knotoID_cpp as kn

# the four crossings, then the arc labels touching the outer region
# (the "r[...]" arcs of the PD code)
diagram = kn.PlanarDiagram(True)   # flag_planar = True
diagram.load_from_pd_code([[0, 5, 1, 6], [4, 1, 5, 2], [7, 2, 8, 3], [3, 6, 4, 7]],
                          [1, 6, 4])

print(kn.PolynomialInvariant(diagram, True).get_polynomial_simple())
print(kn.double_branched_cover_polynomial(diagram))
```

For exact frontier evaluation of Jones, loop-arrow, or DBC polynomials:

```python
diagram = kn.PlanarDiagram(False)
diagram.load_from_pd_code([[0, 3, 1, 4], [2, 5, 3, 0], [4, 1, 5, 2]])
engine = kn.PolynomialInvariant(diagram, False)
polynomial = engine.get_polynomial_recursive("frontier")
print(polynomial.to_string())
stats = engine.get_frontier_statistics()
print(stats.peak_states, stats.max_boundary, stats.transitions)
```

The high-level API accepts `analyzer.analyze_curve(points, jones_method="frontier")`
and `analyzer.knotted_core(points, jones_method="frontier")` on a configured
`KnotoID` instance. The default remains `"recursive"`. Frontier evaluation
supports knots, spherical Jones knotoids, planar Turaev loop brackets, arrow
polynomials, loop-arrow polynomials, and the DBC Jones polynomial. A requested
frontier budget exhaustion raises an error; `"auto"` allows the compatible
recursive or exhaustive state-sum fallback. `analyze_curve` retains its usual
timeout histogram entries for actual evaluation timeouts.

For a raw planar-knotoid Gauss code, the DBC method can be selected directly:

```python
polynomial = kn.double_branched_cover_polynomial(
    gauss, signs, outer_arcs, method="frontier")
```

`double_branched_cover_lift(...)` also exposes `outside_region` and
`inside_region`, the traced face IDs used to distinguish the two boundaries
of the annulus.

Use `"auto"` to allow fallback to cached recursion, which retains double-based
coefficients. On the low-level engine, `set_frontier_limits(states, coefficients)`
sets state and coefficient-slot budgets (defaults: 65,536 and 4,194,304; these
are not byte limits). Rebuild the extension after updating the source.

## Usage

Detailed usage instructions can be found in the user guide
`install_path/doc/user_guide.pdf` generated during compilation.

Knoto-ID includes five scripts to convert pdb to xyz format, plot a 3D
curve in [webGL](https://www.khronos.org/webgl/) format, generate
plots of projection maps, fingerprint matrices and disk matrices, and
plot knot(oid) diagrams. To use these scripts, [R](https://www.R-project.org)
(version>=3.1) must be installed along with the following packages:

* [optparse](https://CRAN.R-project.org/package=optparse).
* [ggplot2](http://ggplot2.org) (version>=2.2.0).
* [RColorBrewer](https://CRAN.R-project.org/package=RColorBrewer).
* [reshape2](https://CRAN.R-project.org/package=reshape2).
* [geometry](https://CRAN.R-project.org/package=geometry).
* [geosphere](https://CRAN.R-project.org/package=geosphere).
* [rgl](https://CRAN.R-project.org/package=rgl).
* [rmarkdown](https://CRAN.R-project.org/package=rmarkdown).
* [Rpdb](https://CRAN.R-project.org/package=Rpdb).

These package can installed by entering the following command in R:
```
install.packages(c("optparse","ggplot2","RColorBrewer","reshape2","geometry","geosphere","rgl","rmarkdown","Rpdb"))
```

To output in [webGL](https://www.khronos.org/webgl/) format,
[pandoc](http://pandoc.org/) must also be installed.

#### Tested with:
* Mac OS X 10.12.6: R 3.3.2, optparse 1.4.4, ggplot2 2.2.1,
  RColorBrewer 1.1-2, reshape2 1.4.2, geometry 0.3-6, geosphere 1.5-7,
  rgl 0.98.1, rmarkdown 1.9, Rpdb 2.3, pandoc 2.1.1.
* Mac OS X 10.13.3: R 3.4.3, optparse 1.4.4, ggplot2 2.2.1,
  RColorBrewer 1.1-2, reshape2 1.4.3, geometry 0.3-6, geosphere 1.5-7,
  rgl 0.99.9, rmarkdown 1.8, Rpdb 2.3, pandoc 1.12.4.2.
* Ubuntu 16.04.3 LTS: R 3.2.3, optparse 1.4.4, ggplot2 2.2.1,
  RColorBrewer 1.1-2, reshape2 1.4.3, geometry 0.3-6, geosphere 1.5-7,
  rgl 0.99.9, rmarkdown 1.9, Rpdb 2.3, pandoc 1.16.0.2.
* Fedora 25: R 3.4.2, optparse 1.4.4, ggplot2 2.2.1, RColorBrewer 1.1-2,
  reshape2 1.4.3, geometry 0.3-6, geosphere 1.5-7, rgl 0.99.9,
  rmarkdown 1.8, Rpdb 2.3, pandoc 1.17.0.3.
* Windows 10: R 3.4.3, optparse 1.4.4, ggplot2 2.2.1, RColorBrewer 1.1-2,
  reshape2 1.4.3, geometry 0.3-6, geosphere 1.5-8, rgl 0.99.9,
  rmarkdown 1.9, Rpdb 2.3, pandoc 2.1.2.



## Credits

### Maintainer

* Dimos Goundaroulis

### Contributors

* Julien Dorier
* Dimos Goundaroulis

### Institutions

* Vital-IT, [SIB Swiss Institute of Bioinformatics](http://www.sib.swiss)
* Center for Integrative Genomics, [University of Lausanne](https://www.unil.ch)

### Circle packing

The implementation of the circle packing algorithm used to generate
xyz coordinates for a knot(oid) diagram is based on the python version
by David Eppstein: [CirclePack.py](http://www.ics.uci.edu/~eppstein/PADS/CirclePack.py),
licensed under the MIT License (<http://opensource.org/licenses/MIT>).

## Copyright

Copyright (C) 2017 by SIB Swiss Institute of Bioinformatics, Julien
Dorier and Dimos Goundaroulis.


## Licensing

This program is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 2 of the License, or
(at your option) any later version.

This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with this program.  If not, see <http://www.gnu.org/licenses/>.
