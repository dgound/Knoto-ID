#!/usr/bin/env python3
"""Render the matched control and polynomial measurements without censoring failures."""
import json
from pathlib import Path

root = Path(__file__).resolve().parent
control = json.loads((root / "knoodle_runtime_control.json").read_text())
poly = json.loads((root / "knoodle_runtime_polynomial.json").read_text())
large = json.loads((root / "knoodle_runtime_large_polynomial.json").read_text())
assert len(control["rows"]) == 12 and len(poly["results"]) == 12 and len(large["rows"]) == 4


def timed(item):
    if "median_seconds" in item:
        return f'{1000 * item["median_seconds"]:.3f} ms → {item["samples"][-1]["final"]}'
    return f'{item["status"]} ({len(item["samples"])}/4 completed)'


def stage(item, key):
    if item["status"] == "ok":
        return f'{item["median"][key] * 1000:.3f}'
    return item["status"]


lines = ["# Actual Knoodle control and Knoto-ID performance", "",
         "Measured 2026-12-09 on the same macOS arm64 machine, Release builds. "
         "The optional adapter now calls actual upstream Knoodle for closed spherical knots. "
         "The native reducer also avoids per-candidate dual-graph construction and checks disk support locally. "
         "These results do **not** establish Knoodle-scale knotoid/DBC performance.", "",
         "## What the code actually does", "",
         "Upstream commit `88eae5389fcaba0314e87862f1f97c590cf82fda`:", "",
         "- [Shortest-path search](https://github.com/HenrikSchumacher/Knoodle/blob/88eae5389fcaba0314e87862f1f97c590cf82fda/src/PlanarDiagramComplex/PassSimplifier/FindShortestPath.hpp) traverses the implicit dual using directed arcs and expands the smaller search wave.",
         "- [Rerouting](https://github.com/HenrikSchumacher/Knoodle/blob/88eae5389fcaba0314e87862f1f97c590cf82fda/src/PlanarDiagramComplex/PassSimplifier/Reroute.hpp) reuses crossings/arcs in place; shortest-path invariants make that surgery possible.",
         "- [The simplification driver](https://github.com/HenrikSchumacher/Knoodle/blob/88eae5389fcaba0314e87862f1f97c590cf82fda/src/PlanarDiagramComplex/Simplify.hpp) reuses workspace, disconnects and splits diagrams, and can re-embed/reproject when configured.", "",
         "The control and adapter use settings equivalent to **Knoodle simplify level 5**: rerouting, "
         "disconnect/summand detection, splitting, and `embedding_trials=0` (no ReAPR reprojection). "
         "The historical control's `0` command argument specified ReAPR trials, not simplification level. "
         "[The explicit level-5 rerun](KNOODLE_LEVEL5.md) uses upstream's actual preset builder, checks all "
         "20 settings fields for equivalence, and verifies the direct `knoodlesimplify --simplify-level=5` CLI. "
         "Connected-sum factors are reconnected before Knoto-ID evaluates its polynomial. "
         "No ordinary closed-knot simplifier is applied to a knotoid or annular DBC lift.", "",
         "## Simplification only", "",
         "One warmup plus three measured repetitions, identical projected PD inputs, no 3D reduction or random RIII. "
         "The table gives median simplification time and resulting crossings. Projection, cloning, polynomial evaluation "
         "and output are excluded. Adapter time includes Knoto-ID/Knoodle conversion; upstream time excludes import/export. "
         "The old native binary was preserved before these changes; all binary/input hashes are in the raw JSON. "
         "Final timing runs were sequential, after builds and tests finished.", "",
         "`monotone-*` are deliberately constructed one-bridge unknots when closed: increasing vertex heights "
         "and one straight closing edge. They are a large-diagram positive control, **not** a representative knot dataset "
         "or a replication of the paper. The open versions are knotoids and need not simplify to an empty arc. "
         "`curve-60-0` is the earlier random-chain fixture.", "",
         "| Input | Crossings | Old native | New native | Upstream core | Integrated adapter |",
         "|---|---:|---:|---:|---:|---:|"]
for row in control["rows"]:
    if row["family"] == "knot":
        lines.append(f'| {Path(row["input"]).stem} | {row["initial"]} | ' +
                     " | ".join(timed(row[k]) for k in ("before", "native", "upstream", "fast_adapter")) + " |")
lines += ["", "| Open input | Geometry | Crossings | Old native | New native |",
          "|---|---|---:|---:|---:|"]
identical = 0
for row in control["rows"]:
    if row["family"] == "knot":
        continue
    before, after = row["before"], row["native"]
    if "diagram_sha256" in before and "diagram_sha256" in after:
        assert before["diagram_sha256"] == after["diagram_sha256"]
        identical += 1
    lines.append(f'| {Path(row["input"]).stem} | {row["family"]} | {row["initial"]} | {timed(before)} | {timed(after)} |')
lines += ["", f"{identical} open cases with saved results produced byte-identical before/after diagrams. "
          "Native knotoid searches retain the old ascending-arc shortest-route tie-break: switching routes "
          "even at equal path length worsened one DBC frontier, so that change was not retained.", "",
          "A batch timeout is **not** a per-diagram timing or a completed speedup. Its limit covers projection "
          "and four simplifications (30 s for smaller inputs, 12 s above 20,000 crossings); completed partial samples "
          "remain in the raw data. The largest native knotoid cases still fail this budget.", "",
          "## Polynomial runtime with and without --pass-moves", "",
          "Actual frontier evaluation in the optional-backend build, default preprocessing, fixed projection and seed. "
          "Warmup plus three measured batches. Polynomial time includes engine construction and, for DBC, the lift. "
          "Pipeline time additionally includes loading, projection and simplification. All times below are milliseconds.", "",
          "| Input | Family | Polynomial off | Polynomial on | Pipeline off | Pipeline on |",
          "|---|---|---:|---:|---:|---:|"]
matched = 0
for row in poly["results"]:
    off, on = row["variants"]["baseline"], row["variants"]["passes"]
    if row["polynomial_match"] is not None:
        assert row["polynomial_match"]
        matched += 1
    lines.append(f'| {row["case"]} | {row["family"]} | {stage(off,"polynomial_seconds")} | '
                 f'{stage(on,"polynomial_seconds")} | {stage(off,"pipeline_seconds")} | {stage(on,"pipeline_seconds")} |')
lines += ["", f"All {matched} pairs with two completed evaluations returned identical polynomials. "
          "Resource limits and timeouts are reported as failures, never as fast evaluations. "
          "Native search optimization primarily saves preprocessing; equal selected diagrams still have the same polynomial problem.", "",
          "## Full pipeline on large constructed unknots", "",
          "No 3D reduction or RIII here, so the projected crossings actually reach the simplifier. "
          "When upstream reaches zero crossings, frontier width zero is already globally optimal; "
          "the flag skips baseline simplification/scoring and leaves the RNG untouched. Otherwise the ordinary "
          "frontier comparison remains in force. The resulting Jones polynomial is `1` for all these independently certified unknots.", "",
          "| Vertices | Initial crossings | Baseline status | Pass simplification ms | Pass polynomial ms | Pass pipeline ms |",
          "|---:|---:|---|---:|---:|---:|"]
for row in large["rows"]:
    off, on = row["variants"]["baseline"], row["variants"]["passes"]
    lines.append(f'| {row["vertices"]} | {on["warmup"].get("initial","—")} | {off["status"]} | '
                 f'{stage(on,"simplification_seconds")} | {stage(on,"polynomial_seconds")} | {stage(on,"pipeline_seconds")} |')
lines += ["", "The external per-worker wall limit is 10 s, including preprocessing; the polynomial engine has "
          "a separate 5 s limit. A wall timeout before a `prepared` record cannot be attributed to polynomial evaluation. "
          "These inputs have up to 1,024 vertices, not millions of vertices. High vertex-count projection throughput is not tested.", "",
          "## Validation and remaining work", "",
          "- 901/901 standard CTest tests passed after the final native changes.",
          "- 30,000 contracted-path searches matched an independent explicit-graph BFS oracle.",
          "- Native pass invariance and search tests passed AddressSanitizer/UndefinedBehaviorSanitizer.",
          "- 284 upstream adapter round trips matched Knoto-ID's Jones polynomial; 56 results remained nontrivial. Optional-backend CLI and frontier-selection tests also passed.", "",
          "The native reducer still reconstructs the diagram and runs legacy RI/II simplification after each accepted move. "
          "Its endpoint/exterior-safe moves are more conservative than upstream's closed-knot moves. "
          "A persistent crossing/arc representation with local surgery is still needed to approach upstream throughput for knotoids. "
          "ReAPR with preserved endpoint/exterior or annular data, and pass simplification inside polynomial recursion, remain unimplemented. "
          "Nothing here guarantees a fast polynomial for an arbitrary irreducible high-crossing knot.", "",
          "Build instructions: [README](../README.md#optional-upstream-knoodle-backend). "
          "Working optional build: `build-speed-knoodle`. The default and standalone Python builds use the native reducer.", "",
          "Raw data: [simplification](knoodle_runtime_control.json), [polynomial comparisons](knoodle_runtime_polynomial.json), "
          "[large unknot pipeline](knoodle_runtime_large_polynomial.json). "
          "Drivers: `benchmark_knoodle_control.py`, `benchmark_pass_runtime.py`, `benchmark_knoodle_large_polynomial.py`. "
          "This report is regenerated by `report_knoodle_performance.py`.", ""]
(root / "KNOODLE_PERFORMANCE.md").write_text("\n".join(lines))
