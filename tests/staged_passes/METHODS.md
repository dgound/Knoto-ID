# Staged protected pass benchmark

## Frozen data

The first two samples are the [120-curve panel and chr1190 replay](../protected_passes/METHODS.md). The third is a disjoint holdout created before the first timing run, using [holdout.py](holdout.py) and seed 81735249. There was no projection, crossing or timing screen. The SHA-256 of the private holdout manifest was `263136c57c2d1773f6b1f94b79cc2844396cb6358515a0dab235493635710f8e`.

- 12 independent uniform cube chains, 12 independent Gaussian chains and 12 Gaussian chains with lag-one coefficient 0.65. Each family has three curves of each length 44, 50, 56 and 62.
- 12 distinct Su chromosome 21 copies outside the original panel, one randomly selected contiguous 65-locus window per copy, without interpolation.
- Eight fresh isotropic directions per curve for each open surface. DBC uses the first two of those directions. No holdout ray closures were added.

The run used 4,140 curve, direction and mode combinations. There were 2,976 from the original panel including 240 ray controls, 300 from chr1190 and 864 from the holdout. Use the group column to identify families. In the anonymous file, curves 1–120 are the panel, 121 is chr1190 and 122–169 are the holdout.

## Execution and timing

The baseline was the native Release engine at `9b1cdbc`. The candidate is the staged search revision. Builds used Apple Clang, C++14 and the same production object targets. The [driver](../protected_passes/Compare.cpp) copies each projection, restores the RNG state between arms, and advances the stream using the ordinary randomized trajectory. It checks the domain, validity and exact polynomial strings. Both engines use guarded passes with method `auto`. Randomized RIII on uses 100,000 attempts with the usual stop at 2,000 unsuccessful attempts. Off uses zero randomized attempts. Deterministic protected moves are allowed in both arms. Neither arm enables the experimental tree.

The same [runner](../protected_passes/run.py) shuffles inputs and reverses arm order between builds. One benchmark process ran per build. Development runs and other machine activity overlapped parts of the measurements. Interpret small differences cautiously. These are single-run elapsed measurements, with no claim of statistical significance. The scheduling policy was chosen using the original panel. Holdout timings were not used to select search settings.

- Projection includes 3D simplification. Preparation includes the initial reduction and structural choice. Polynomial time includes lazy diagram searches, candidate probes, separator retries, marked-lift retries and any exhaustive fallback under a single one-second deadline. There is no per-candidate reset. Deadline checks are cooperative.
- All-attempt totals include the measured duration of failures. Shared times in `comparisons.csv` use only successful pairs. Report storage limits separately from timeouts, especially for DBC. More time spent trying additional lifts after a quick storage failure can increase total time.
- Exact equality is checked before hashing successful answers. No agreement is inferred for a direction where every arm failed. The [classification audit](../protected_passes/audit.py) compares the direct and selected pipelines to stored answers with the established closure conversion. The [diagnostic replay](../protected_passes/recheck.py) rechecks cases solved by just one build using the opposite randomized diagram with a longer timeout and more storage. It uses the [existing verifier](../frontier_ablation/verify.cpp) if necessary. See the [diagnostic definitions](../protected_passes/METHODS.md) for retry labels. Those attempts never enter the timings.

## Reproduction

Use the repository root, separate Release build directories and a fresh scratch directory. The private panel, Su data, Bintu tree, classification catalogue and optional ablation checker are required to repeat the full measurement. Python with NumPy is needed to import the original sampling helpers. The summary uses only the standard library.

```sh
python3 tests/staged_passes/holdout.py "$work/unseen" "$panel" "$R35/Su2020_Chromosome_Traces"
for version in base new
do
  source_dir="$baseline_source"
  if [ "$version" = new ]; then source_dir="$PWD"; fi
  cmake -S "$source_dir" -B "$work/build-$version" -G "Unix Makefiles" -DCMAKE_BUILD_TYPE=Release
  cmake --build "$work/build-$version" --target benchmark_r35_holdout classification_pass_audit -j1
  python3 tests/protected_passes/run.py "$work/build-$version" "$panel" "$bintu" "$work" "$version" "$work/unseen"
done
python3 tests/protected_passes/summary.py "$work/results" "$work" "$panel" "$work/unseen"
python3 tests/protected_passes/audit.py "$work/build-new" "$work/audit" "$catalogue"
python3 tests/protected_passes/recheck.py "$work/build-new" "$work" "$work/results" "$panel/V/check"
```

To rebuild the tables from the anonymous evidence alone, use `python3 tests/protected_passes/summary.py tests/staged_passes/results`.

## Additional diagnostics

The two losses in the same-setting comparisons were replayed three times with the same binaries, input, seed, arm order and direction prefix up to the affected direction. Build order was baseline first, candidate first, baseline first. The file [repeat.csv](results/repeat.csv) records only the affected arm and direction. P uses randomized RIII and G disables it. Diagnostic repeats do not change any primary timing or count.

For the three initial `winning_diagram_only` results, [supplement.csv](results/supplement.csv) records further calls to the ablation verifier on the opposite build's diagram. Try P with beam −128, 32, 0 and −32, then G with the same list plus 128, stopping at a match. For the sole remaining case, replay the original projection on the baseline with seeds 1 through 16. Rank the resulting P diagrams by lifted width, crossing count and seed. The first diagram in that order (seed 8) matched with beam −128. This provided a distinct diagram for comparison without changing the original measurements.
