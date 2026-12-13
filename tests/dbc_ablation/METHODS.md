# DBC ablation protocol

## Frozen inputs and timing

The baseline is the staged protected-pass evaluator at `c76c031` (code at `be44ea0`). The [120-curve sample](../frontier_ablation/METHODS.md) supplies two original directions each. Curve 121 is chr1190 with the original seed and all 100 weighted directions for 950 nm replicate 09. The 48 fresh curves supply two new isotropic directions each. This gives 436 matched DBC cases. DBC is computed from a planar knotoid. No spherical DBC is defined here.

[freeze.py](freeze.py) rebuilt the [earlier holdout](../staged_passes/METHODS.md) to identify the chromosome copies to exclude. It reproduced the earlier manifest hash. The fresh sample uses seed 50943127 and excludes the Su copies used in both preceding samples. It includes 12 new 65-locus chromosome 21 windows and 12 curves from each of three synthetic families (uniform cube, independent Gaussian, correlated Gaussian). The synthetic lengths are 44, 50, 56 and 62. The new private manifest SHA-256 is `13af06a9803084ed3ef393dd2db358592f8c4e480cd446dcd2df22e0405ac05a`. All coordinates were frozen before projection or timing. The fresh timings were held out of policy selection.

[run.py](run.py) runs the same [paired projection driver](../protected_passes/Compare.cpp) in every stage. P uses 100,000 randomized RIII attempts with the usual stop after 2,000 unsuccessful attempts. G disables randomized RIII. Both retain deterministic protected moves, exact arithmetic and the auto frontier method. Neither uses the experimental tree. The two arms share each projection and begin from identical RNG state. The randomized arm advances the stream. Build order follows the cumulative stages below. Curve order is shuffled and identical across builds.

The one-second polynomial clock includes lazy proposal generation, marking, order selection, probes, resumed work and fallback. Checks are cooperative. Projection and initial preparation are timed separately. A timeout and a frontier storage failure followed by exhaustive-mask overflow are separate failure categories. The latter is recorded as `dbc_limit`. No retry replaces an observation. Runs used native Apple Clang C++14 Release with one benchmark worker per variant. Some variants, development builds, tests and other machine activity overlapped. Differences near a cutoff or small timing changes warrant caution. These are single runs.

## Cumulative stages

| Stage | Change from preceding stage |
|---|---|
| base | Previous sequential retry pipeline |
| A | Probe up to three sweeps, pause after complete layers and resume by state and coefficient growth. Share the storage caps and clock. |
| B | Add wider forward and reversed separator orders and a two-sheet permutation. Rank distinct orders using their estimated cut work. |
| C | Remove the identically zero cusp word in closed non-arrow boundary keys. Keep partner, parity, winding multiplicity and exact Laurent coefficients. |
| D | Use failed cut profiles and remaining depth to defer similar sweeps. Preserve an ordinary order for the leading alternative in the initial group. |

This is a cumulative ablation. Each row estimates an incremental effect conditional on earlier changes. It does not isolate every interaction. Stage C uses the production code. The [build script](build.py) creates stages A and B by switching off features in scratch copies. To reproduce stage D it applies a [benchmark-only patch](stage_d.patch) to a scratch copy of the header. No runtime configuration or curve-specific rules are needed. The primary lift retains its normal fast path. The additional orders enter only after a storage failure. The old separator order and the new wider order use the existing beam widths 32 and 128. Pairing opposite visits changes traversal order only. Both copies of every crossing are evaluated.

## Reproduction

Start from the repository root with a new scratch directory, the private panel, the Su and Bintu roots, the catalogue directory and source at the previous revision. Use the historical full-width dense verifier from the [frontier ablation](../frontier_ablation/METHODS.md) for additional checks. No private coordinate files are distributed.

```sh
python3 -B tests/dbc_ablation/freeze.py "$work" "$panel" "$su"
cmake -S "$baseline_source" -B "$work/old" -G "Unix Makefiles" -DCMAKE_BUILD_TYPE=Release
cmake --build "$work/old" --target benchmark_r35_holdout -j1
cmake -S . -B "$work/build" -G "Unix Makefiles" -DCMAKE_BUILD_TYPE=Release
cmake --build "$work/build" --target benchmark_r35_holdout classification_pass_audit -j1
mkdir -p "$work/bin0"
PYTHONPATH=tests/protected_passes python3 -B -c 'import sys,run,pathlib; run.build(*(pathlib.Path(x).resolve() for x in sys.argv[1:]))' "$work/old" "$work/bin0"
python3 -B tests/dbc_ablation/run.py "$work" "$panel" "$bintu" base "$work/bin0/compare"
level=0
for label in A B C D
do
  level=$((level+1))
  python3 -B tests/dbc_ablation/build.py "$work/build" "$work/bin$level" "$level"
  python3 -B tests/dbc_ablation/run.py "$work" "$panel" "$bintu" "$label" "$work/bin$level/compare"
done
python3 -B tests/dbc_ablation/summary.py "$work/results" "$work"
python3 -B tests/dbc_ablation/verify.py "$work" "$panel/V/check" "$work/results/verify.csv"
python3 -B tests/protected_passes/audit.py "$work/build" "$work/audit" "$catalogue"
```

The summary checks all available exact polynomial strings within a case before hashing. Run `python3 -B tests/dbc_ablation/summary.py tests/dbc_ablation/results` to rebuild the aggregate table from the anonymous paired data. The shared time column restricts to successes in both that stage and the baseline. The common time column uses cases solved by all stages in the same RIII setting.

[verify.py](verify.py) separately checks each arm whose completion status varied by stage. It reloads the baseline diagram first and tries distinct alternative diagrams as needed, using dense full-width arithmetic, tripled storage caps and a separate five-second diagnostic budget. Negative beam values reverse a separator order. No diagnostic contributes to benchmark time or coverage. The catalogue audit checks stored invariants in both settings and retains the existing closure convention.

[repeat.py](repeat.py) repeats every C/D completion difference and every D loss against the baseline three times. It runs the original projection prefix and prepares both arms, skipping polynomial calls outside the selected direction and arm. The ordinary randomized preparation determines the next RNG state. Each successful repeat is compared with the original exact answer. C and D run in CD, DC and CD order. These deliberately selected boundary cases do not estimate the overall success rate.

```sh
python3 -B tests/dbc_ablation/repeat.py "$work" "$panel" "$bintu" "$work/build" "$work/results" "$work/bin3" "$work/bin4"
```
