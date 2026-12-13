# Frontier ablation methods

The study measures how much the current solver gains from exact storage, ordering, diagram choice, scheduling and recovery. All variants use the protected simplifier from `136b7af9f2e99d0445383fd5cfcf5c0395e656fa`. No variant enables the experimental tree or changes the simplification, endpoint, planar exterior, annular lift, closure or normalization rules. These comparisons do not estimate the effect of enabling pass moves from scratch.

## Variants

| Build | Exact storage | Order and diagram choice | Probe scheduling | Separator recovery |
|---|---|---|---|---|
| A | Full-width keys and dense arbitrary-precision Laurent slots | Structural winner, regular order | None | Off |
| B | Compact | Structural winner, regular order | None | Off |
| G | Compact | Structural winner, endpoint-aware order | None | Off |
| C | Compact | Endpoint-aware, multiple diagrams | Simple | Off |
| D | Compact | Endpoint-aware, multiple diagrams | Full | Off |
| F | Compact | Endpoint-aware, multiple diagrams | Simple | On |
| E | Compact | Endpoint-aware, multiple diagrams | Full | On, unchanged production binary |

- A retains the current hash table, state transitions, winding-term representation, geometric simplification, region marking and scoring. A to B bundles packed keys, compressed parity slots, buffer reuse and checked 64-bit coefficients with promotion to arbitrary precision. The same numeric limit on coefficient slots represents different amounts of mathematical work in the two layouts.
- Structural selection compares the ordinary, early-pass and eligible late-pass trajectories. All builds pay the same preparation costs and capture the same eligible alternatives. A and B ignore the alternatives at evaluation. G uses the adaptive sweep on the structural winner alone. It keeps both terminal records, changes how their cost is counted and also changes seed exploration, refinement and order scoring. B to G measures this whole ordering package plus single-trial setup.
- For eligible open diagrams (16 to 256 residual crossings in each relevant candidate), C through F remove duplicate ordered diagrams including sector labels. The probes resume exact sweeps. C and F make two rounds at 8,192 and 65,536 cumulative transitions, stopping immediately if any trial finishes. They rank unfinished trials by the sum of observed transitions per processed crossing and current states, times remaining crossings and the square root of estimated structural work. They then attempt completion in rank order.
- D and E use the current forecast of remaining cuts and observed state growth, selective probe extensions, deferrals and intervention when a leader surges. D against C and E against F isolate this policy as a group. The simple policy itself has fixed thresholds. This experiment does not assign an effect to each individual constant.
- F and E allow separator reordering after frontier storage exhaustion on eligible 64 to 512 crossing sweeps. The generic retry uses beam 32. The adaptive queue can also try 128 after exhausting the narrower retries. The clock continues throughout. DBC uses the generic path on the lift, so only A, B and E are needed. Ray closures use the classical Jones path and serve as a negative control with A and E.
- Each `auto` evaluation has a single one-second budget including probes, retries and any fallback. State and coefficient caps stay at 65,536 and 4,194,304. A timeout, a frontier limit and a DBC fallback that exceeds machine mask width are separate outcomes. Their actual elapsed times count in total cost. A failed attempt can be very short.

## Panel

Sampling seed 47261593. There are 24 curves per family. Isotropic directions are reused across all arms and both open surfaces. DBC and ray closures use the first two directions of each curve. Each injected random simplification seed is reset per curve and mode. All inputs and direction lists are checked by digest before replay.

| Family | Input selection | Directions per open surface per curve |
|---|---|---:|
| Su | Distinct chromosome 21 copies with no duplicate triplets. One random contiguous 65-locus window at 50 kb spacing, with finite coordinates and no interpolation | 12 |
| Salmonella | 12 stored 65-point simulated samples from each of the two calibration groups, evaluated as open curves for the primary test | 12 |
| Arsuaga | 24 of 25 random 40-vertex chains from archive chunk 003 | 12 |
| Bintu | Different 1,000 nm replicates from source ranks 25–48 of the earlier 183-trace crossing screen. The ranking uses the sum of residual crossings on six pilot directions. These sources were previously screened, so this family is reported separately | 8 |
| Synthetic cubes | 180 independent uniform unit-cube chains of 44, 50, 56 or 62 vertices. Mean residual crossings on four separate directions after ordinary reduction gave 69 eligible in [65, 110) and 35 in [115, 175). Draw 12 per stratum without replacement | 8 |

There are 1,248 paired directions, 2,496 open evaluations per variant, 240 DBC cases and 240 ray controls. The stress sample deliberately oversamples difficult inputs. It does not estimate a biological prevalence or a deployment timeout probability. No test projection was chosen using its measured polynomial time or success. The `fresh` scope excludes Bintu. The `other` scope groups Su, Salmonella and Arsuaga. The `eligible` split uses availability of multiple candidates before deduplication, even for arms that ignore them.

## Execution and interpretation

The host ran one benchmark worker with Apple Clang 21, Apple silicon, C++14, Release, -O3 and NDEBUG. The A–F runs rotated binary order by cohort, reversing order on the other surface. Curve order was shuffled with seed 309621. G was a follow-up run over the same projections, so comparisons involving G are more vulnerable to background load changes. The repeated E and F sample reverses their initial order on one third of each stratum (seed 620413). Every discordant E/F completion is also rerun in both orders. Isolated reruns retain the random simplification sequence through preceding directions. All repeats are excluded from primary estimates.

The existing [replay driver](../BenchmarkR35Holdout.cpp) measures polynomial wall time with a steady clock. This includes polynomial setup, unsuccessful attempts, fallback and assembly. Projection, 3D simplification, RIII (100,000 / 2,000), pass moves, diagram selection and DBC lift preparation are timed separately. Process startup and output formatting are excluded. This is a single-machine measurement under normal background load. No other analyses were stopped.

- `summary.csv` reports per-variant outcomes and timing. `common_s` sums polynomial times on just the cases solved by every arm in that mode. Percentiles use all attempts.
- `pairs.csv` compares each test arm to its base. Positive savings mean less total time, calculated as 100 times one minus the ratio of time sums. `shared_*` uses only cases solved by both arms. The shared subset varies across pairs. `new` and `lost` are directional changes in completion, independent of failure type.
- Percentile intervals use 10,000 paired curve bootstrap resamples, seeded with 662601, stratified by family with the synthetic strata kept separate. Each draw keeps all directions and both surfaces of each selected curve together. These are descriptive 95% intervals for this sample design. They do not account for multiple comparisons, shared machine effects or selection of curve families.
- `paired.csv.gz` is the anonymized primary dataset. It contains per-attempt outcomes, timings, eligibility, selected crossing counts and hashes of the exact polynomial strings. Initial equality checks compare full strings before hashing. Partial or failed results are never counted as agreements. `repeat.csv` contains the scheduler repeat measurements.
- `catalogue.csv` records separate checks of the three distinct static kernels against the saved classification polynomials, including the documented closure variable inversion. Those small diagrams exercise arithmetic and topology, with limited coverage of adaptive scheduling.
- `verification.csv` covers single-arm successes in open and DBC cases, all DBC successes where A failed, and E/F disagreements. A diagnostic process reloads the selected extended Gauss code, checks the open diagram and uses full-width keys, dense arbitrary-precision coefficients and an uncached lift. It tries beam 32, then 128, regular order and reversed 128 only if needed. Each diagnostic attempt has five seconds and three times the storage caps. This is a consistency check using the same mathematical recurrence. It never replaces a one-second measurement.

## Reproduction

The summary tables can be regenerated from the anonymous data alone, with Python and NumPy. Run from the repository root in a new results directory to avoid overwriting the measured files.

```sh
scripts=tests/frontier_ablation
work=$(mktemp -d)
mkdir "$work/summary"
cp "$scripts/results/paired.csv.gz" "$work/summary/"
python3 "$scripts/analyze.py" "$work/summary"
```

For a full replay, use a clean checkout of the revision above plus this scripts directory. Set `R35` to the local project data directory and `CATALOGUE` to the classification site's data directory. Use a fresh temporary directory per experiment. The private coordinates and earlier pilot files are excluded. The earlier crossing screen can be regenerated without timing any polynomials. The original run used Python 3.11.7 with NumPy 1.26.4 for sampling and summaries and Python 3.13.5 for process orchestration.

```sh
scripts=tests/frontier_ablation
work=$(mktemp -d)
cmake -S . -B "$work/build" -G "Unix Makefiles" -DCMAKE_BUILD_TYPE=Release
cmake --build "$work/build" --target benchmark_r35_holdout classification_pass_audit -j1
python3 "$scripts/build.py" "$work" "$work/build"
bin="$work/E/run"
python3 tests/benchmark_r35_holdout.py --work "$work/pilot" --prepare \
  --base "$bin" --storage "$bin" --full "$bin" \
  --bintu "$R35/Bintu_BPJ237_Paired_Jiggles_Through1000nm_2026-12-12" \
  --random "$R35/Random_Open_Chain_Arsuaga_6to40_2026-12-12" --modes
python3 "$scripts/sample.py" "$work" "$R35" "$work/pilot"
python3 "$scripts/replay.py" "$work"
python3 "$scripts/replay.py" "$work" --control
python3 "$scripts/analyze.py" "$work/results" "$work"
python3 "$scripts/repeat.py" "$work" "$work/results"
python3 "$scripts/check.py" "$work" "$work/build" "$CATALOGUE" "$work/results"
```
