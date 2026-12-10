#!/usr/bin/env python3
"""Summarize stored-reference comparisons, keeping closure conventions explicit."""
import json
from pathlib import Path

root = Path(__file__).resolve().parent
manifest = json.loads((root / "classification_pass_audit/manifest.json").read_text())
primary = [s for s in manifest["summary"] if s["invariant"] in ("loop_arrow", "dbc", "arrow")]
closures = [s for s in manifest["summary"] if s["invariant"] in ("over_closure", "under_closure")]
lines = ["# Pass-move audit against stored classification invariants", "",
         "Reference values are the **already-computed, stored catalogue polynomials**. "
         "The audit does not regenerate non-pass polynomials as its reference. "
         "It evaluates the `--pass-moves` result and the unguarded pass candidate against those stored values, "
         "so retaining the ordinary baseline cannot conceal a bad candidate.", "",
         "## Primary catalogue values", "",
         "| Catalogue | Stored invariant | Rows | Selected matches | Unguarded matches | Selected/raw crossing reductions |",
         "|---|---|---:|---:|---:|---:|"]
for s in primary:
    lines.append(f'| {s["space"]} | {s["invariant"]} | {s["rows"]} | {s.get("selected_match",0)} | '
                 f'{s.get("raw_match",0)} | {s["selected_crossings_reduced"]}/{s["raw_crossings_reduced"]} |')
lines += ["", "These comparisons use the stored values directly, **without any variable conversion**. "
          "They cover all 1,137 named planar entries through five crossings and all 156 named spherical "
          "entries through six crossings, in their listed orientations. Classification labels and symmetry "
          "orbits are not altered or inferred from matching polynomials.", "",
          "The listed knotoids did not lose crossings, and the frontier guard retained the baseline in every "
          "primary case. Random RIII changed the serialized diagram for 35 planar and 13 spherical entries; "
          "their invariants still matched. Thus these minimal-diagram catalogues establish compatibility with "
          "the stored tables, but do not alone exercise crossing-reducing pass moves on open knotoids. "
          "The earlier random-diagram pass-invariance tests cover such reductions separately.", "",
          "## Supplemental closed-knot checks", "",
          "The catalogues also store ordered overpass/underpass closure Jones polynomials. "
          "These closures exercise the optional Knoodle level-5 backend for closed spherical knots. "
          "Their historical stored values use the opposite **A exponent convention** from Knoto-ID. "
          "For example, spherical `3_1` stores arrow value `A^4+A^12-A^16` but closure values "
          "`-A^-16+A^-12+A^-4`. A one-off no-pass closed `3_1` diagnostic returned the former, "
          "confirming that this discrepancy predates pass moves. The stored closure evaluator is "
          "`knotoid_classification_code/tools/unresolved_obstructions/signed_height.py::normalized_bracket`; "
          "its smoothing/normalization convention differs from Knoto-ID's.", "",
          "For this supplemental comparison only, the audit explicitly substitutes `A -> A^(-1)` in the "
          "stored closure value. It preserves both the original and converted expected values and the "
          "literal comparison statuses in `results.tsv`. No source catalogue is edited.", "",
          "| Source catalogue | Closure | Rows | Selected matches after conversion | Unguarded matches after conversion | Unguarded crossing reductions | Literal convention differences |",
          "|---|---|---:|---:|---:|---:|---:|"]
for s in closures:
    lines.append(f'| {s["space"]} | {s["invariant"]} | {s["rows"]} | {s.get("selected_match",0)} | '
                 f'{s.get("raw_match",0)} | {s["raw_crossings_reduced"]} | {s.get("selected_literal_mismatch",0)} |')
lines += ["", "The audit also exposed an optional-adapter edge case for a one-crossing closed curl. "
          "The adapter now removes that RI curl with Knoto-ID's local simplifier before entering upstream "
          "Knoodle. Regression tests cover both crossing signs and both orientations. The existing "
          "284 random upstream round trips and the pass-move CLI checks pass after the fix.", "",
          "## Execution and provenance", "",
          f'- Completed stored-reference rows: **{manifest["completed_rows"]}/{manifest["invariant_rows"]}**.',
          f'- Failures after the explicit closure-convention conversion: **{len(manifest["failures"])}**.',
          "- Exact frontier coefficients; seed 1; default RIII budgets 100,000/2,000; ten-second polynomial timeout.",
          "- Planar loop-arrow and DBC retain their planar exterior and endpoints. DBC simplification is before the lift, never ordinary knot simplification of the annular lift.",
          "- Identical selected/raw diagrams reuse the same computed polynomial within a row; these are two variant checks, not two independent computations.", "",
          "Read-only source catalogues:", ""]
for source in manifest["sources"]:
    lines.append(f'- `{source["path"]}` — {source["records"]} entries; SHA-256 `{source["sha256"]}`; '
                 f'unchanged after run: `{source["unchanged"]}`.')
lines += ["", "[Manifest, source/binary hashes, settings and summary](classification_pass_audit/manifest.json) · "
          "[Per-value results](classification_pass_audit/results.tsv) · "
          "[Original pilot exposing the closure issues](classification_pass_audit/pilot_unadjusted_results.tsv)", "",
          "Reproduction:", "", "```sh",
          "cmake --build build-speed-knoodle --target classification_pass_audit knoodle_backend_test -j4",
          "python3 tests/audit_classification_passes.py /path/to/knotoid_tabulation/site/data \\",
          "  build-speed-knoodle/tests/classification_pass_audit tests/classification_pass_audit",
          "python3 tests/report_classification_passes.py", "```", ""]
(root / "CLASSIFICATION_PASS_MOVES.md").write_text("\n".join(lines))
