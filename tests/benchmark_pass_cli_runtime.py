#!/usr/bin/env python3
"""Cross-check stage benchmarks against actual polynomial_invariant commands."""
import argparse
import json
import statistics
import subprocess
import time
from pathlib import Path


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("binary", type=Path)
    parser.add_argument("reference", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--cases", nargs="+", default=["curve-32-1", "curve-32-2", "curve-60-0"])
    args = parser.parse_args()
    reference = json.loads(args.reference.read_text())
    cases = {case["name"]: case for case in reference["cases"]}
    data = dict(timing="Whole command wall time, including startup and output", rounds=3, warmup_rounds=1,
                reference=str(args.reference.resolve()), results=[])

    def run(case, family, profile, passes):
        command = [str(args.binary.resolve()), "--input-format=xyz", "--projection=0.23,0.47,1",
                   "--seed=1", "--timeout=5", "--polynomial-method=frontier",
                   "--closure-method=" + ("direct" if family == "knot" else "open")]
        if profile == "isolated":
            command += ["--no-3D-reduction", "--nb-moves-III=0"]
        if family in ("plane", "dbc"):
            command += ["--planar"]
        if family == "dbc":
            command += ["--double-branched-cover"]
        if passes:
            command += ["--pass-moves"]
        command += [cases[case]["path"]]
        start = time.perf_counter()
        try:
            result = subprocess.run(command, text=True, capture_output=True, timeout=10)
        except subprocess.TimeoutExpired:
            return dict(command=command, status="wall_timeout", seconds=time.perf_counter()-start)
        row = dict(command=command, seconds=time.perf_counter()-start)
        if result.returncode:
            row.update(status="error", detail=result.stderr[-3000:])
        elif "Polynomial: TIMEOUT" in result.stdout:
            row.update(status="resource_limit" if "budget exceeded" in result.stderr else "timeout",
                       detail=result.stderr[-3000:])
        elif "Polynomial:" in result.stdout:
            row.update(status="ok", polynomial=result.stdout.split("Polynomial:", 1)[1].strip())
        else:
            raise RuntimeError((command, result.stdout, result.stderr))
        return row

    for original in reference["results"]:
        if original["case"] not in args.cases:
            continue
        row = {key: original[key] for key in ("case", "family", "profile")}
        row["variants"] = {}
        data["results"].append(row)
        for passes in (False, True):
            label = "passes" if passes else "baseline"
            row["variants"][label] = dict(warmup=run(**{k: row[k] for k in ("case", "family", "profile")}, passes=passes), samples=[])
        for round_index in range(3):
            for passes in ([False, True] if round_index % 2 == 0 else [True, False]):
                variant = row["variants"]["passes" if passes else "baseline"]
                if variant["warmup"]["status"] != "ok":
                    continue
                variant["samples"].append(run(**{k: row[k] for k in ("case", "family", "profile")}, passes=passes))
        polynomials = {sample["polynomial"] for variant in row["variants"].values()
                       for sample in [variant["warmup"]] + variant["samples"] if sample["status"] == "ok"}
        polynomials.update(v["warmup"]["polynomial"].strip() for v in original["variants"].values()
                           if "polynomial" in v["warmup"])
        if len(polynomials) > 1:
            raise RuntimeError(f"CLI polynomial mismatch: {row['case']} {row['family']}")
        for variant in row["variants"].values():
            if variant["samples"] and all(s["status"] == "ok" for s in variant["samples"]):
                variant["median_seconds"] = statistics.median(s["seconds"] for s in variant["samples"])
        if all("median_seconds" in v for v in row["variants"].values()):
            row["speedup"] = row["variants"]["baseline"]["median_seconds"] / row["variants"]["passes"]["median_seconds"]
        args.output.write_text(json.dumps(data, indent=2) + "\n")
        print(row["case"], row["family"], row.get("speedup", "not both completed"), flush=True)


if __name__ == "__main__":
    main()
