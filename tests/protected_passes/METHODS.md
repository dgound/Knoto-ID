# Protected reductions and randomized RIII

Compare the parent engine at `e878d65` with the modified native pass engine on the [frontier ablation panel](../frontier_ablation/METHODS.md). The measurements are single runs on Apple silicon with Apple Clang, C++14 Release and the default native backend. The two builds ran sequentially with one benchmark worker. Other machine activity continued. Small timing changes and cases close to one second can vary across repeats.

## Design

- Both builds use guarded `--pass-moves --polynomial-method=auto`. The suffix `on` uses 100,000 randomized RIII attempts and the ordinary stop after 2,000 unsuccessful attempts. The suffix `off` sets `--nb-moves-III=0`. The new engine's deterministic triangle flip followed by a proven cancellation is available in both settings. No arm enables the experimental tree.
- One projection per build and direction is copied to both arms. The arms restore the same RNG state. The ordinary randomized pipeline determines the next direction's state, as in the selector. The shuffle seed is 3159107. The order alternates within each pair of directions and is inverted across builds.
- Each open surface uses 1,248 matched directions on 120 curves. Planar uses loop arrow, spherical uses arrow. DBC and ray closures each use the first two directions per curve. Each open or DBC run on chr1190 uses all 100 original directions and the original seed for 950 nm replicate 09. No input is re-embedded. DBC simplifies the protected planar diagram before constructing the lift.
- The clock charges each arm for 3D simplification and projection, then measures preparation and polynomial evaluation separately. Preparation includes diagram reduction, structural selection and applicable lift scoring. Polynomial time includes adaptive probes and retries under the existing shared one-second deadline. It excludes serialization, result checking and subsequent verification. All-attempt sums include failures at actual elapsed time. Resource limits and timeouts are counted separately. An earlier resource limit can lower a time sum without improving completion.
- `comparisons.csv` pairs successful polynomial evaluations on the same curve, mode and direction. Gained and lost counts compare the two arms directly. `coverage.csv` counts how many of the four runs returned an answer. `paired.csv.gz` contains deidentified timings, counts, widths and polynomial hashes. Equalities are checked on the full polynomial strings before export.
- `audit.py` uses the classification audit and a private copy with randomized RIII disabled. It checks direct and selected answers against saved references using the existing closure conversion. `recheck.py` separately retries directions solved by only one build on the other build's saved randomized diagram, with no further simplification. These diagnostics allow five seconds and doubled frontier storage. For open and DBC cases still unresolved, the optional [ablation verifier](../frontier_ablation/verify.cpp) retries the opposite diagram with full-width keys, dense coefficients, tripled caps and separator beam 128. If that also fails, it checks the successful diagram with beam 128, regular order, beam 32 and reversed beam 128, stopping at the first success. A `winning_diagram_only` result confirms the polynomial on that diagram alone. A `match` or `alternate_match` confirms the opposite diagram. No diagnostic replaces a timed observation.

## Reproduction

From the repository root, use a fresh scratch folder and independent CMake build directories for the two versions. The benchmark links each build's production objects using the Unix Makefiles target flags. Use the same host and dependencies for both versions. The input panel and Bintu source tree remain private. The panel reader checks the original curve and direction hashes. The last command uses the existing V diagnostic binary from the [ablation workflow](../frontier_ablation/METHODS.md). Omit that final argument for the doubled-storage check alone.

```sh
for version in base new
do
  source_dir="$baseline_source"
  if [ "$version" = new ]; then source_dir="$PWD"; fi
  cmake -S "$source_dir" -B "$work/build-$version" -G "Unix Makefiles" -DCMAKE_BUILD_TYPE=Release
  cmake --build "$work/build-$version" --target benchmark_r35_holdout classification_pass_audit -j1
  python3 tests/protected_passes/run.py "$work/build-$version" "$panel" "$bintu" "$work" "$version"
done
python3 tests/protected_passes/summary.py "$work/results" "$work" "$panel"
python3 tests/protected_passes/audit.py "$work/build-new" "$work/audit" "$catalogue"
python3 tests/protected_passes/recheck.py "$work/build-new" "$work" "$work/results" "$panel/V/check"
```

Use the saved results alone to regenerate the numerical tables with `python3 tests/protected_passes/summary.py tests/protected_passes/results`. The Python scripts require only the standard library. Use a fresh folder when changing the engine. The driver resumes completed cases in an existing folder.
