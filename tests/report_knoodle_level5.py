#!/usr/bin/env python3
"""Render the explicit simplify-level-5 control, preserving historical results."""
import json
from pathlib import Path

root = Path(__file__).resolve().parent
data = json.loads((root / "knoodle_level5_comparison.json").read_text())
assert data["level"] == 5 and len(data["rows"]) == 4
lines = ["# Explicit Knoodle simplify-level-5 comparison", "",
         "The reference is **`knoodlesimplify --simplify-level=5`**, at upstream commit "
         "`88eae5389fcaba0314e87862f1f97c590cf82fda`. Level 5 enables rerouting and "
         "disconnect/summand detection with internal splitting; it disables ReAPR re-embedding. "
         "Its separate local optimization level is zero because local reductions occur in the pass traversal.", "",
         "The earlier control used default `Simplify_Args_T` with `embedding_trials=0`. "
         "Its `0` positional argument meant zero ReAPR trials, **not simplify level 0**. "
         "The revised control obtains its settings from upstream `BuildSimplifyArgs` with `simplify_level=5`. "
         "It checks all 20 settings fields against the earlier control and fails on any difference. "
         "They are identical at the pinned commit; the production adapter therefore needs no algorithm change.", "",
         "## Measured comparison", "",
         "Identical projected closed-knot PD inputs; no 3D reduction or random RIII. "
         "One warmup and three measured samples, sequentially after compilation. Times below are median milliseconds.", "",
         "| Input | Initial → final crossings | Level-5 core | Knoto-ID adapter | CLI level-5 simplification | CLI whole command |",
         "|---|---:|---:|---:|---:|---:|"]
for row in data["rows"]:
    assert row["adapter_pd_matches_level5"] and row["cli_pd_matches_control"]
    assert "previous_control_settings_identical=true" in row["control"]["stderr"]
    final = row["control"]["samples"][0]["final"]
    lines.append(f'| {Path(row["input"]).stem} | {row["initial"]} → {final} | '
                 f'{1000*row["control"]["median_seconds"]:.3f} | '
                 f'{1000*row["adapter"]["median_seconds"]:.3f} | '
                 f'{1000*row["cli"]["median_simplification_seconds"]:.3f} | '
                 f'{1000*row["cli"]["median_wall_seconds"]:.3f} |')
lines += ["", "The core column times the library's level-5 simplification only; import/export are excluded. "
          "The adapter includes conversion into and out of Knoodle. Both repeat within one process. "
          "Each CLI sample is a fresh process; its simplification time is the CLI's own stage timer, "
          "while whole-command time also includes startup, parsing and output. These timing scopes are distinct. "
          "The CLI was built with `-O3 -march=native` and Boost unordered containers; the two library drivers "
          "use the CMake Release builds without those additional CLI flags.", "",
          "Direct CLI invocation:", "", "```sh",
          "knoodlesimplify --simplify-level=5 --seed=1 --unite --input=input.pd.tsv --output=result.tsv",
          "```", "",
          "`--unite` reconnects factors for comparison with Knoto-ID's single-diagram output. "
          "It does not change the internal level-5 settings or disable internal splitting. "
          "The warmup additionally uses `--debug-print-simplify-args`; its settings log is saved in the JSON.", "",
          "All four level-5 control outputs, integrated adapter outputs and direct CLI outputs matched "
          "exactly after removing formatting differences. The 394-crossing random-chain example remains "
          "a nontrivial 70-crossing diagram; the monotone-height examples are constructed one-bridge unknots, "
          "not a representative hard-knot dataset.", "",
          "## Knotoid and DBC scope", "",
          "Unmodified level 5 is the closed-knot performance reference. Open planar/spherical knotoids and "
          "annular DBC lifts are not passed to it: their endpoint, exterior and annular data require "
          "constrained moves. The earlier native and polynomial results remain in "
          "[the full report](KNOODLE_PERFORMANCE.md); this rerun changes the explicit reference and verifies "
          "the configuration, not those algorithms.", "",
          "[Raw samples, commands, settings logs and binary/input hashes](knoodle_level5_comparison.json). "
          "Reproduce with `benchmark_knoodle_level5.py`; regenerate this report with `report_knoodle_level5.py`.", ""]
(root / "KNOODLE_LEVEL5.md").write_text("\n".join(lines))
