# Exponent-shift optimization

Historical report for the isolated first-stage change. The subsequent combined
implementation and measurements are described in
[ENGINE_OPTIMIZATION_VALIDATION.md](ENGINE_OPTIMIZATION_VALIDATION.md).

The change replaces only the two general multiplications by `A` and `A^-1`
when combining recursive branches in `PolynomialInvariant::jones_recursive`.
The graph representation, crossing selection, smoothing, Reidemeister rules,
loop/arrow factors, writhe normalization, and coefficient type remain unchanged.
The brute-force evaluator and general polynomial multiplier are retained.

## Algebraic justification

Write a multivariate Laurent polynomial as `P = sum_e c_e x^e`. Multiplication
by `x_j^s` sends each exponent vector `e` to `e + s*u_j`, where `u_j` is the
unit vector in coordinate `j`, and preserves its coefficient. This translation
is injective: no distinct terms collide. It also preserves lexicographic
order, which permits insertion at the end of the replacement ordered map.

The helper resolves the coordinate through the existing variable table. It
retains the multiplier's existing `abs(coefficient) < ZERO` cleanup, including
for explicit zero terms left by parsing. It checks signed exponent overflow
before addition and swaps the replacement map into place only after success.
An unknown variable or exponent overflow therefore leaves the input unchanged.

Consequently each changed branch still contributes exactly `A*P0` or `A^-1*P1`
within the existing arithmetic model. The subsequent sum, local corrections,
and final normalization are unchanged. Induction up the recursive evaluation
tree establishes equivalence wherever the original exponent arithmetic is
defined. This argument does not depend on whether coefficients accompany
Jones, planar, arrow, or loop-arrow variables.

This does not make the existing `double` coefficient representation exact for
arbitrarily large integers. Changing coefficient representation is outside this
patch. The tests use bounded integer coefficients (and exactly representable
binary fractions), so rounding does not weaken their comparisons.

## Validation

- Preserved a release executable from commit
  `7582c6971c42f7486270f61c6d3e1ab526d3ad71`; all 892 original CTest cases passed
  before editing the implementation.
- The final release build passed all 894 CTest cases, including the two new
  arithmetic tests. The exponent-shift test also passed with AddressSanitizer
  and UndefinedBehaviorSanitizer enabled, including the signed-limit cases.
- Compared full polynomial strings from the old and new engines on all PD
  fixtures, all four recursive crossing-order methods, and the five applicable
  invariant families: 80 comparisons, all identical. These used unsimplified
  fixture diagrams, including empty and crossing-free cases.
- Compared recursive results against the unchanged brute-force evaluator for
  knots, spherical knotoids, and planar knotoids: 48 comparisons, all identical.
  `invariant_recursive_vs_brute_force` makes these checks repeatable. The
  brute-force engine does not support arrow variants; those are covered by the
  preserved-engine comparisons and original expected-output regression tests.
- `polynomial_shift_arithmetic` checks explicit multivariate expected results,
  general-multiplication equivalence, inverse shifts, zero/cancelled terms,
  constant terms, negative exponents, variable ordering, fractional coefficients,
  1,000 deterministically generated polynomials, unknown variables, and both
  signed exponent limits with exception atomicity.

The equality checks compare all coefficients and exponents, rather than
evaluating polynomials at a few numerical points. They support the algebraic
argument; they do not constitute a new proof of the unchanged topology engine.

## Profiling and performance

Temporary instrumented source copies measured general multiplication and
monomial multiplication separately, alongside invariant evaluation, projection,
and simplification. No profiling timers enter the production sources.
On the `_0.txt` PD fixtures, monomial multiplication consumed approximately
5–12% of recursive evaluation time. This includes more multiplication sites
than the two changed here, so the attainable overall improvement is smaller.
The simple XYZ examples also showed that geometry can dominate easy diagrams.

An uninstrumented repeated-evaluation driver measured the following medians
on macOS arm64, Apple clang 21.0.0, `-O3 -DNDEBUG`. Each sample evaluated each
of two fixture diagrams 10,000 times, including invariant-engine construction
but excluding parsing and process startup. There were eight measured pairs
after a warm-up pair, alternating which executable ran first. No regression
suite ran concurrently with these measurements.

| Fixture family | Arrow | Reference seconds | Optimized seconds | Time reduction |
| --- | --- | ---: | ---: | ---: |
| Closed | No | 0.2767963 | 0.2737133 | 1.11% |
| Open sphere | No | 0.7924540 | 0.7848600 | 0.96% |
| Open sphere | Yes | 1.0797535 | 1.0693480 | 0.96% |
| Open plane | No | 0.2965555 | 0.2909315 | 1.90% |
| Open plane | Yes | 0.8520195 | 0.8486845 | 0.39% |

Raw measurements are in `exponent_shift_benchmark.json`. These small changes
overlap timing variability in some samples; they are not evidence of a broad
or substantial speedup. The fixtures have only 5–11 crossings. Larger,
representative user workloads are needed before extrapolating these results.

## Running the checks

From the repository root:

```sh
cmake -S . -B build-speed -DCMAKE_BUILD_TYPE=Release -DBoost_NO_BOOST_CMAKE=ON
cmake --build build-speed -j 4
ctest --test-dir build-speed --output-on-failure -j 4 --timeout 30
cmake --build build-speed --target invariant_benchmark -j 4
build-speed/tests/invariant_benchmark tests/input/input_diagram_open_plane_0.txt 1 0 default 10000
```

The optional benchmark requires C++11 and CMake 3.1 or later. Its arguments
are PD file, planar flag, arrow flag, method, and repetitions. It reports
crossings, seconds, and the complete polynomial for each diagram. For a fair
before/after measurement, compile the same driver against each revision with
identical release flags, alternate execution order, and compare polynomial
outputs as well as timings.
