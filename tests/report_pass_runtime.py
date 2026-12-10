#!/usr/bin/env python3
"""Build the runtime report and figure from saved measurements (no reruns)."""
import json
from pathlib import Path

ROOT = Path(__file__).resolve().parent
NAMES = {"knot": "Knot", "sphere": "Spherical knotoid", "plane": "Planar knotoid", "dbc": "DBC"}


def main():
    studies = [json.loads((ROOT / name).read_text()) for name in
               ("pass_runtime_frontier.json", "pass_runtime_default_preprocessing.json")]
    cli = json.loads((ROOT / "pass_runtime_cli.json").read_text())
    cli_rows = {(r["case"], r["family"], r["profile"]): r for r in cli["results"]}
    all_rows = [r for study in studies for r in study["results"]]
    references = {}
    for row in all_rows:
        for variant in row["variants"].values():
            for sample in [variant["warmup"]] + variant["samples"]:
                if "polynomial_sha256" not in sample:
                    continue
                key = row["case"], row["family"]
                assert references.get(key, sample["polynomial_sha256"]) == sample["polynomial_sha256"], key
                references[key] = sample["polynomial_sha256"]

    lines = ["# Pass-move polynomial runtime benchmark", "",
             "Measured 2026-12-09 on macOS arm64, Release C++14 build (`-O3 -DNDEBUG`).", "",
             "**There is no uniform runtime improvement.** Pass moves can substantially accelerate "
             "the polynomial stage, but preprocessing reduces the full-command benefit. Some inputs "
             "become slower, and some that previously completed hit a resource limit after rerouting. "
             "Keep the option opt-in for the current frontier evaluator.", "",
             "## Normal preprocessing: representative complete commands", "",
             "These use the normal 3D reduction and random Reidemeister III settings, fixed "
             "projection `(0.23, 0.47, 1)`, seed 1, and `--polynomial-method=frontier`. "
             "Times below are milliseconds. Every row uses the same input on both sides.", "",
             "| Chain | Mode | Final crossings | Polynomial off → on | Polynomial speedup | Pipeline off → on | CLI wall off → on | CLI speedup |",
             "| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: |"]
    for row in studies[1]["results"]:
        if row["case"] not in ("curve-32-1", "curve-32-2", "curve-60-0"):
            continue
        if "speedup" not in row:
            continue
        b, p = (row["variants"][v] for v in ("baseline", "passes"))
        command = cli_rows[(row["case"], row["family"], row["profile"])]
        cb, cp = (command["variants"][v]["median_seconds"] * 1000 for v in ("baseline", "passes"))
        pair = lambda key: f'{b["median"][key]*1000:.3f} → {p["median"][key]*1000:.3f}'
        lines.append(f'| {row["case"]} | {NAMES[row["family"]]} | {b["warmup"]["final"]} → {p["warmup"]["final"]} '
                     f'| {pair("polynomial_seconds")} | {row["speedup"]["polynomial_seconds"]:.2f}× '
                     f'| {pair("pipeline_seconds")} | {cb:.3f} → {cp:.3f} | {command["speedup"]:.2f}× |')
    lines += ["", "A speedup below 1 means a slowdown. `curve-32-1` has 107 crossings as an open "
              "projected chain before 3D reduction (93 after it); `curve-32-2` has 170 (160 after it). "
              "The normal-preprocessing pipeline can take different random RIII trajectories after "
              "passes, so its final diagram need not have fewer crossings than the flag-off pipeline.", "",
              "![Polynomial runtime for the six high-crossing inputs](pass_runtime_default.png)", "",
              "In the figure, A/B/C correspond to trial indices 0/1/2 in the saved chain names.", "",
              "## Completion rates and failures", "",
              "Nine fixed chains were evaluated in each mode: the same six 32-/60-vertex curves "
              "from the crossing-count benchmark, plus three 24-vertex controls chosen by a separate "
              "fixed seed. The high-crossing open projections have 85–454 crossings. Counts are "
              "successful measured variants out of nine; failed runs are not treated as fast evaluations.", "",
              "| Preprocessing | Mode | Off completes | On completes | Both complete | Off succeeds / on fails |",
              "| --- | --- | ---: | ---: | ---: | ---: |"]
    for study in studies:
        for family in NAMES:
            rows = [r for r in study["results"] if r["family"] == family]
            ok = lambda r, v: r["variants"][v]["status"] == "ok"
            lines.append(f'| {rows[0]["profile"]} | {NAMES[family]} | {sum(ok(r,"baseline") for r in rows)}/9 '
                         f'| {sum(ok(r,"passes") for r in rows)}/9 | {sum("speedup" in r for r in rows)}/9 '
                         f'| {sum(ok(r,"baseline") and not ok(r,"passes") for r in rows)} |')
    lines += ["", "Important regressions:", "",
              "- With normal preprocessing, `curve-60-0` (382 raw open crossings) finishes spherical "
              "and planar evaluations without passes but fails the coefficient budget with passes. "
              "The diagram drops from 128 to 102 crossings. Separate diagnostic runs show spherical "
              "peak states increasing from 16,620 to 62,156 and planar peak states from 16,606 to "
              "62,156; maximum boundary size stays 22. Thus this measured regression is state/coefficient "
              "growth, not an increase in maximum boundary size. The actual CLI reproduces both failures.",
              "- In the isolated-pass experiment, DBC on `curve-32-1` falls from 87 to 73 pre-lift "
              "crossings but evaluation increases from 325 ms to 1,150 ms: **3.53× slower**. "
              "This is a different preprocessing configuration from the normal-pipeline table.",
              "- All three 60-vertex open chains fail in both variants in the isolated experiment. "
              "Normal preprocessing rescues two baseline evaluations on one of them; adding passes "
              "loses those completions. DBC still fails on all three in both normal-pipeline variants.", "",
              "## Method and interpretation", "",
              "- **Evaluator:** exact frontier in every timing. `auto` fallback is disabled, so both "
              "variants use the same evaluator. State limit: 65,536; coefficient limit: 4,194,304. "
              "These conclusions are specific to this evaluator, not a benchmark of the default recursive method.",
              "- **Two preprocessing profiles:** `isolated` disables 3D reduction and random RIII, "
              "retaining R-I/II in both variants. `default` uses 3D reduction, up to 100,000 RIII "
              "attempts, and a 2,000-unsuccessful-attempt cutoff. Only pass moves differ within a pair.",
              "- **Sampling:** one warmup per variant, followed by three measured batches for successful "
              "variants. Each batch repeats a fresh pipeline enough times to target 100 ms, capped at "
              "200 repetitions. The report uses the median of the three per-evaluation batch means. "
              "RNG seed is reset for each evaluation. Variants alternate order; jobs run sequentially.",
              "- **Polynomial time:** C++ steady-clock time including engine construction. For DBC, "
              "it includes lift construction and solid-torus polynomial evaluation. It excludes "
              "knotoid simplification. DBC pass moves act before the lift only.",
              "- **Pipeline time:** input reading, optional 3D reduction, projection, diagram simplification, "
              "and evaluation. It excludes executable startup and polynomial serialization. "
              "**CLI time** independently measures actual flag-off/flag-on commands including startup "
              "and output: one warmup and three single-command measurements.",
              "- **Limits:** nominal five-second evaluation timeout, plus a ten-second external worker "
              "cap. The existing internal timeout uses whole-second clocks and can fire between "
              "roughly four and five elapsed seconds. Resource-limit and timeout outcomes are recorded "
              "separately. Failed pilots are not repeatedly timed, and their elapsed times never enter speedups.",
              f'- **Correctness:** all {sum(r.get("polynomial_match") is True for r in all_rows)} completed '
              f'stage-timing pairs match. Successful values also agree across profiles for all {len(references)} '
              'available chain/mode combinations, and the CLI checks match their C++ references.',
              "- **Scope:** generated synthetic spatial chains, one projection and one simplification "
              "seed per chain. No claim of representative protein/polymer performance, universal speedup, "
              "or equality of unfinished polynomials. Microsecond timings of trivial diagrams should "
              "be interpreted through pipeline or command time rather than huge polynomial-only ratios.", "",
              "## Related paper", "",
              "[Cantarella, Schumacher and Shonkwiler, *Hard unknots are often easy from a different "
              "perspective*, v2](https://arxiv.org/pdf/2607.28772v2) identifies Knoodle in reference 20. "
              "Sections 2–3 distinguish pass reduction from re-embedding/reprojection. Section 2 and "
              "Appendix A describe implicit bidirectional search and memory-layout optimizations. "
              "The present implementation materializes a dual graph and uses one-sided BFS; it "
              "implements a conservative pass-rerouting subset, not full ReAPR. The paper's knot/link "
              "benchmarks do not establish knotoid or annular-lift correctness or polynomial speedups.", "",
              "## Complete stage results", "",
              "All evaluation and pipeline times below are milliseconds. `resource_limit` and "
              "`timeout` mean no completed result; no speedup is assigned to those pairs."]
    for study in studies:
        lines += ["", f'### {study["results"][0]["profile"]} preprocessing', "",
                  "| Chain | Mode | Crossings off → on | Polynomial off → on (ms) | Speedup | Pipeline off → on (ms) |",
                  "| --- | --- | ---: | ---: | ---: | ---: |"]
        for row in study["results"]:
            b, p = (row["variants"][v] for v in ("baseline", "passes"))
            def timing(v, key):
                return f'{v["median"][key]*1000:.4f}' if v["status"] == "ok" else v["status"]
            speed = f'{row["speedup"]["polynomial_seconds"]:.3f}×' if "speedup" in row else "—"
            lines.append(f'| {row["case"]} | {NAMES[row["family"]]} | {b["warmup"].get("final","?")} → {p["warmup"].get("final","?")} '
                         f'| {timing(b,"polynomial_seconds")} → {timing(p,"polynomial_seconds")} | {speed} '
                         f'| {timing(b,"pipeline_seconds")} → {timing(p,"pipeline_seconds")} |')
    lines += ["", "## Reproduction and artifacts", "", "```sh",
              "cmake -S . -B build-speed",
              "cmake --build build-speed --target pass_runtime_benchmark -j 4",
              "python3 tests/benchmark_pass_runtime.py build-speed/tests/pass_runtime_benchmark /tmp/pass-isolated.json --profiles isolated",
              "python3 tests/benchmark_pass_runtime.py build-speed/tests/pass_runtime_benchmark /tmp/pass-normal.json --profiles default",
              "python3 tests/benchmark_pass_cli_runtime.py build-speed/src/polynomial_invariant /tmp/pass-normal.json /tmp/pass-cli.json",
              "```", "",
              "Saved inputs: `pass_runtime_inputs/`. Raw timings and polynomial hashes: "
              "`pass_runtime_frontier.json`, `pass_runtime_default_preprocessing.json`. "
              "Actual CLI commands/samples: `pass_runtime_cli.json`. Separate state diagnostics: "
              "`pass_runtime_diagnostics.json`. Each timing dataset records the measured executable hash.", ""]
    (ROOT / "PASS_MOVES_RUNTIME.md").write_text("\n".join(lines))

    import matplotlib
    matplotlib.use("Agg")
    import matplotlib.pyplot as plt
    from matplotlib.lines import Line2D
    fig = plt.figure(figsize=(12, 10), facecolor="white")
    grid = fig.add_gridspec(3, 2, width_ratios=[5, 1.6], hspace=0.48, wspace=0.06)
    colors = {"baseline": "#235789", "passes": "#d06428"}
    selected = ["curve-32-0", "curve-32-1", "curve-32-2", "curve-60-0", "curve-60-1", "curve-60-2"]
    for panel, family in enumerate(("sphere", "plane", "dbc")):
        ax, status_ax = fig.add_subplot(grid[panel, 0]), fig.add_subplot(grid[panel, 1])
        rows = {r["case"]: r for r in studies[1]["results"] if r["family"] == family}
        for i, case in enumerate(selected):
            row = rows[case]
            points = []
            failed = []
            for label, offset in (("baseline", -0.10), ("passes", 0.10)):
                variant = row["variants"][label]
                if variant["status"] == "ok":
                    x = variant["median"]["polynomial_seconds"] * 1000
                    points.append((x, i+offset))
                    ax.scatter(x, i+offset, s=42, color=colors[label], zorder=3)
                else:
                    failed.append("Off" if label == "baseline" else "On")
            if len(points) == 2:
                ax.plot([p[0] for p in points], [p[1] for p in points], color="#c4cbd2", linewidth=1.4)
            if failed:
                status_ax.text(0.02, i, " + ".join(failed) + ": resource limit", va="center", fontsize=9, color="#743e33")
        ax.set_xscale("log")
        ax.set_xlim(0.05, 3000)
        ax.set_xticks([0.1, 1, 10, 100, 1000], labels=["0.1", "1", "10", "100", "1,000"])
        ax.set_yticks(range(6), labels=["32 vertices · A", "32 vertices · B", "32 vertices · C",
                                      "60 vertices · A", "60 vertices · B", "60 vertices · C"])
        ax.set_ylim(5.55, -0.55)
        status_ax.set_ylim(5.55, -0.55)
        status_ax.set_xlim(0, 1)
        status_ax.axis("off")
        ax.set_title(NAMES[family], loc="left", fontsize=13, weight="bold", pad=10)
        ax.set_xlabel("Polynomial evaluation (milliseconds, logarithmic scale)", fontsize=10)
        ax.grid(axis="x", which="major", color="#e7ebef")
        ax.spines[["top", "right", "left"]].set_visible(False)
        ax.tick_params(axis="y", length=0)
    fig.suptitle("Pass moves can help—or make frontier evaluation harder", fontsize=17, x=0.08, ha="left", y=0.98)
    fig.text(0.08, 0.943, "Normal 3D + Reidemeister preprocessing · fixed inputs, projection and seed · exact frontier evaluator", fontsize=10, color="#49515b")
    fig.legend([Line2D([], [], color=colors[k], marker="o", linestyle="") for k in colors],
               ["Without --pass-moves", "With --pass-moves"], loc="upper left", bbox_to_anchor=(0.075, 0.928), frameon=False, ncol=2)
    fig.subplots_adjust(top=0.86, bottom=0.08, left=0.16, right=0.98)
    fig.text(0.08, 0.025, "Medians of three batches. Failure labels are not elapsed-time measurements. DBC time includes constructing the lift.", fontsize=9, color="#49515b")
    fig.savefig(ROOT / "pass_runtime_default.png", dpi=170)
    fig.savefig(ROOT / "pass_runtime_default.svg")
    plt.close(fig)
    print("Wrote PASS_MOVES_RUNTIME.md and pass_runtime_default.png/.svg")


if __name__ == "__main__":
    main()
