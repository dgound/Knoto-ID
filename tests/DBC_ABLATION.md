# Double branched cover ablation

**Production uses stage C.** With randomized RIII enabled it returned 424 of 436 exact DBC polynomials, including all 96 on the new holdout. The previous engine returned 417. The experimental stage D returned 422. Its failure-aware ranking is retained only as a benchmark patch on the optimization branch.

## Cumulative changes

Each row adds one change to the row above. All times are polynomial seconds summed over 436 attempts, including failures. Each failure column gives timeouts followed by storage or exhaustive-mask limits. The two settings are independent paired evaluations.

| Stage | RIII on, solved | Failures | Seconds | RIII off, solved | Failures | Seconds |
|---|---:|---:|---:|---:|---:|---:|
| Previous engine, c76c031 | 417 | 10 / 9 | 33.33 | 411 | 0 / 25 | 35.57 |
| A · Resumable competing lifts | 417 | 17 / 2 | 35.70 | 411 | 7 / 18 | 41.02 |
| B · Additional crossing orders | 423 | 13 / 0 | 33.02 | 413 | 22 / 1 | 46.73 |
| C · Compact annular keys | **424** | 12 / 0 | **32.61** | **414** | 21 / 1 | 45.71 |
| D · Failure-aware scheduling | 422 | 14 / 0 | 33.42 | 413 | 22 / 1 | 47.00 |

The larger separator search, reversed order and paired-sheet order together accounted for six additional answers with randomized RIII on. Their individual effects were not isolated. The compact keys halve the number of boundary entries per port. The rest of each state's storage, including exact coefficients, is unchanged. The measured timing differences between B and C are small enough that repeated timing would be needed to establish a speedup.

With randomized RIII off, more work was spent on difficult lifts that had previously failed quickly. Across cases solved by every stage in that setting, the baseline took 21.54 seconds and D took 22.46 seconds. All attempts together took 35.57 and 47.00 seconds. No stage met the proposed 25-second or three-timeout target with randomization enabled.

## Coverage by cohort

Each cell shows completed cases and total polynomial seconds. The original panel has 240 projections. The chr1190 replay has 100 and the 48 fresh curves contribute 96.

| Sample | Randomized RIII | Previous | C | D |
|---|---|---:|---:|---:|
| 120 curves | On | 230 / 16.11 | 233 / 15.15 | 232 / 15.90 |
| chr1190 | On | 93 / 13.94 | 95 / 14.58 | 95 / 14.77 |
| Fresh curves | On | 94 / 3.27 | 96 / 2.87 | 95 / 2.76 |
| 120 curves | Off | 227 / 16.13 | 228 / 22.04 | 228 / 22.36 |
| chr1190 | Off | 91 / 15.95 | 93 / 18.75 | 92 / 19.65 |
| Fresh curves | Off | 93 / 3.50 | 93 / 4.91 | 93 / 5.00 |

D gained five answers and lost none against the baseline with randomized RIII on. With it off D gained three and lost one. The latter loss was chr1190 direction 52 and started at B. Its baseline call took 0.30 seconds. Both C and D timed out in all three follow-up runs. Directions and curve identities play no role in the native scheduler.

## Failure feedback and repeats

An initial failure-aware scheduler sometimes displaced a viable ordinary order. The measured D revision preserved the leading alternative's ordinary order in the initial probe group. It ranked untried and parked sweeps using the remaining fraction at earlier failures, estimated cut work, width and lift identity. Such similarity can penalize a viable order. The policy changes priority and leaves the original exact limits in place.

On two randomized cases where C succeeded and D timed out, C succeeded in all six [repeat calls](dbc_ablation/results/repeat.csv) and D timed out in all six. One was in the 120-curve panel and the other in the fresh holdout. With randomization off, chr1190 direction 15 succeeded in three of three C repeats and two of three D repeats. These observations support keeping the more aggressive feedback out of a release pending further evaluation.

## Mathematical checks

Only the protected planar knotoid is simplified. Every lift is validated against its two ordered boundary walks. The schedules permute crossing evaluation only, preserve every crossing and rebuild the marked dual path per lift. The compact representation rejects open diagrams and arrow sweeps. It retains pairing, marked parity, essential-loop count, exact coefficients and writhe normalization. The original polynomial deadline covers all probes, order searches, retries and fallback. The longest successful D evaluation took 0.885 seconds. Cooperative checks allowed the slowest timeout to return at 1.006 seconds.

- Across 4,360 attempts, 4,165 returned a polynomial. All comparable polynomial strings matched exactly. Twelve projections failed in all stages and both settings. The timing experiment provides no invariant result for those projections.
- The [separate dense verifier](dbc_ablation/results/verify.csv) matched all 12 direction and setting combinations with varying completion status. Some checks used the successful lift itself, so they independently check the arithmetic on that diagram only.
- Both direct and guarded paths matched [5,016 stored catalogue answers](dbc_ablation/results/catalogue.csv) in each setting, including all 1,137 DBC references. Additional native checks exercise the 21 reference fixtures, both annular markers, exact checkpoint resumption, permutation competition, storage exhaustion and the shared deadline.

[Protocol and reproduction](dbc_ablation/METHODS.md) · [All cohort results](dbc_ablation/results/summary.csv) · [Anonymous paired measurements](dbc_ablation/results/paired.csv.gz)

## Stage C release check

After removing the experimental scheduler, a [separate replay](dbc_ablation/results/release_check.csv.gz) returned 423/436 answers in 32.54 polynomial seconds with randomized RIII on and 413/436 in 46.28 seconds with it off. All available exact comparisons agreed. Two original stage C successes timed out in this run, one in each setting. The [paired diagnostic repeats](dbc_ablation/results/release_repeats.csv) compare the original and release stage C binaries. Both solved both cases in all three repeats. Both also reproduced the earlier timeout on chr1190 direction 52 with randomized RIII off. The diagnostic calls are excluded from the reported totals.

The release code passed 907 native tests, 27 Python tests and five targeted sanitizer suites. Both the master and optimization branch builds passed 128 focused DBC comparisons and matched the full catalogue in both RIII settings.
