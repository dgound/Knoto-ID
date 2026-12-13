# Which frontier optimizations earn their cost?

**Keep endpoint-aware ordering, compact exact storage and separator retries. Keep the existing scheduler for now and stop tuning its thresholds on individual curves.** With retries available, moving from the simple to the full scheduler saved 2.27 seconds across 2,496 open evaluations and recovered one extra projection. That accounts for about 1% of the 227.83 seconds saved on the path from the dense structural baseline to production. This attribution depends on the panel and the order of the ablations. Even the simple scheduler and endpoint-aware ordering use fixed thresholds. The experiment isolates the extra scheduling rules as a group.

The comparison uses the protected pass pipeline in every build. It measures the evaluator changes on top of that pipeline. The dense baseline uses current mathematical fixes and current frontier transitions. These results cannot be read as a comparison against a historical release or against disabling pass moves.

## One second per polynomial

The 120 curves provide 1,248 directions on each surface. Polynomial time includes the cost of failed attempts. A timeout generally costs close to a second. Median and p95 are across all attempts. The [methods](frontier_ablation/METHODS.md) specify each build, the sampling plan and timing boundaries.

| Build | Planar timeouts | Spherical timeouts | Solved | Total seconds | Median ms | p95 ms |
|---|---:|---:|---:|---:|---:|---:|
| A · Dense, structural choice | 130 | 115 | 2,251 | 286.89 | 0.811 | 1,001.5 |
| B · Compact, structural choice | 130 | 115 | 2,251 | 256.38 | 0.395 | 1,001.5 |
| G · Compact, endpoint-aware order on one diagram | 47 | 39 | 2,410 | 97.53 | 0.299 | 68.8 |
| C · Simple probes, no retries | 30 | 29 | 2,437 | 75.87 | 0.574 | 60.7 |
| D · Full scheduler, no retries | 30 | 26 | 2,440 | 72.09 | 0.573 | 55.6 |
| F · Simple probes with retries | 19 | 19 | 2,458 | 61.33 | 0.579 | 61.1 |
| E · Production with retries | 19 | 18 | 2,459 | 59.06 | 0.576 | 56.7 |

Production reduced the open timeout rate from 9.82% to 1.48%. Planar loop-arrow time fell from 150.83 to 30.41 seconds. Spherical arrow time fell from 136.06 to 28.65 seconds. On the 2,251 projections A and E both solved, polynomial time fell from 41.47 to 4.83 seconds, an 8.58× speedup. Total measured projection and preparation time was 3.84 seconds for A and 3.82 for E, separate from the table.

## Removing one component at a time

Positive percentages indicate less elapsed polynomial time. The intervals resample whole curves within strata, retaining paired directions and surfaces. Each row has its own intersection of successful results.

| Change | Newly solved | Lost | Total time saved (95% interval) | Time saved on shared solves |
|---|---:|---:|---:|---:|
| A → B · Compact storage | 0 | 0 | 10.6% (7.7 to 14.3) | 73.5% |
| B → G · Endpoint-aware ordering on one diagram | 160 | 1 | 62.0% (51.9 to 72.2) | 62.2% |
| G → C · Simple probes on multiple diagrams | 31 | 4 | 22.2% (9.4 to 36.2) | −18.6% |
| C → D · Full scheduling without retries | 3 | 0 | 5.0% (1.9 to 9.7) | 8.7% |
| D → E · Add retries to full scheduling | 19 | 0 | 18.1% (8.4 to 27.9) | −0.3% |
| C → F · Add retries to simple scheduling | 21 | 0 | 19.2% (10.6 to 27.8) | <0.1% slower |
| F → E · Full scheduling with retries | 1 | 0 | 3.7% (0.9 to 8.6) | 6.2% |
| G → E · All multi-diagram and retry changes | 49 | 0 | 39.4% (28.8 to 52.2) | −8.5% |

Compact storage reduces work on the cases that finish. With the original ordering, 245 timeouts account for most elapsed time and hide much of that gain. The lower medians for B and G also show the cost of probing alternatives on easy cases.

**The largest step is the endpoint-aware ordering package.** On the same structural winner it recovered 160 open projections and lost one. It changes seed selection, refinement and scoring together. G ran separately after A–F, so small timing differences involving G deserve caution.

G had the lowest median. On the 2,410 cases G and E both solved, G used 11.34 seconds and E used 12.31 seconds. The estimated 8.5% increase has a wide interval ranging from a 5.3% saving to a 23.0% increase. E recovered 49 more answers, including the projection lost by G relative to B. Choosing a single diagram everywhere would undo those recoveries.

Separator recovery has a clearer effect on completion than scheduler complexity. The full scheduler rescued three cases without retries. Two of those were also solved by simple scheduling with retries. The production scheduler was faster than the simple one on 87 of 120 curves with retries, but the median saving was only 0.067 ms per curve, summed over both surfaces. It saved more than 1 ms on 49 curves and cost more than 1 ms on four.

## Where the scheduler matters

| Family | Open evaluations | Simple with retries, s | Production, s | Timeouts, simple → production |
|---|---:|---:|---:|---:|
| Su chromosome 21 windows | 576 | 0.068 | 0.068 | 0 → 0 |
| Salmonella simulations | 576 | 0.972 | 0.902 | 0 → 0 |
| Arsuaga random chains | 576 | 0.589 | 0.546 | 0 → 0 |
| Different Bintu replicates | 384 | 14.736 | 14.669 | 10 → 10 |
| Synthetic cubes, lower crossing stratum | 192 | 2.782 | 1.864 | 1 → 0 |
| Synthetic cubes, higher crossing stratum | 192 | 42.182 | 41.011 | 27 → 27 |

With retries held constant, the full scheduler saved 1.9% on planar projections and 5.5% on spherical projections. On the 96 non-Bintu curves it saved 4.7% (95% interval 1.1 to 10.4%). On Bintu the estimate was 0.45% (−1.1 to 9.6%), with identical completion.

The synthetic strata supplied 2.09 of 2.27 seconds of the scheduler saving (92%). The Bintu sources had been screened for crossing counts before this experiment. The new replicates are separate from the other four families. The remaining 37 open timeouts are all on Bintu and the higher synthetic stratum. This panel is enriched for hard cases.

On the 40-curve repeat with reversed binary order, both builds solved 813 of 832 open cases, with no changes in status from the original sample. Production consumed 25.946 seconds versus 26.896 for the simple scheduler, a 3.54% saving. The initial measurements on these same curves were 25.896 and 26.846 seconds.

The only difference in completion between E and F on the full panel was synthetic curve 97, spherical direction 6. With 121 residual crossings, E finished in 192 ms, and in 194 and 192 ms in two extra runs with opposing binary order. F timed out all three times. G solved it in 188 ms. This is evidence that the full scheduler can avoid a poor candidate choice. One extra success is weak evidence for a general reduction in timeout rate. The paired 95% bootstrap interval is zero to three net extra completions.

## DBC and closure controls

DBC uses a single selected lift. Its evaluator bypasses multi-diagram scheduling. All 240 DBC calls returned either a polynomial or a storage failure followed by a mask-width limit in exhaustive fallback. None reached the time deadline.

| DBC build | Solved | Resource failures | All attempts, s | Common 187 solves, s |
|---|---:|---:|---:|---:|
| A · Dense | 187 | 53 | 12.919 | 4.378 |
| B · Compact | 190 | 50 | 3.817 | 0.835 |
| E · Compact with retries | 218 | 22 | 9.218 | 0.835 |

Retaining separator retries cost 5.40 seconds across the DBC panel and produced 28 extra answers, about 193 ms of net extra time per recovery. On the 190 cases B and E both solved the timing difference was below 1%. The ray closure control used the same Jones path in both builds. Each solved 230 of 240, with 10 timeouts, in 15.86 and 15.84 seconds respectively.

## Verification

There were **zero unequal polynomial strings** across successful builds on the same projection. At least two builds returned a result on all 2,459 solved open cases, 190 of 218 solved DBC cases and all 230 solved ray controls. No build answered 37 open, 22 DBC and 10 ray cases. Those were left unverified.

The diagnostic dense replay confirmed all 31 DBC answers missing from A, including all 28 single-build answers. It also confirmed the disputed spherical result with the reversed 128-beam order. These 32 reruns used higher limits after timing. They check arithmetic, representation and ordering while sharing the frontier recurrence.

Each of A, B and E matched all 5,016 stored classification entries for both the selected and raw pass diagrams. The checks cover planar loop-arrow, spherical arrow, DBC, and both closure directions. The comparison applies the existing `A → A^(-1)` convention to stored closure references only. Catalogue examples are small, so the paired panel is the main test of scheduling.

The scripts regenerated byte-identical summary and comparison CSVs from the anonymous measurements. The experiment made no change to production code.

The [paired observations](frontier_ablation/results/paired.csv.gz), [summary by family and mode](frontier_ablation/results/summary.csv), [paired effects and intervals](frontier_ablation/results/pairs.csv), [repeats](frontier_ablation/results/repeat.csv), [catalogue audit](frontier_ablation/results/catalogue.csv) and [diagnostic checks](frontier_ablation/results/verification.csv) accompany the [reproduction instructions](frontier_ablation/METHODS.md).
