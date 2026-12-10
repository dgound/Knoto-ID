#!/usr/bin/env python3
"""Full pipeline timings on constructed high-crossing unknots, with/without passes."""
import argparse
import hashlib
import json
import statistics
from pathlib import Path
from benchmark_pass_runtime import run_job

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("binary", type=Path)
parser.add_argument("output", type=Path)
args = parser.parse_args()
root = Path(__file__).resolve().parent
data = dict(binary=str(args.binary.resolve()), binary_sha256=hashlib.sha256(args.binary.read_bytes()).hexdigest(),
            description="Closed one-bridge unknots; no 3D reduction or RIII. Warmup + three measured runs. "
                        "Polynomial timeout 5s; external per-worker wall limit 10s also bounds preprocessing. "
                        "Pipeline includes input, projection, simplification and polynomial, excludes startup.", rows=[])
for vertices in (128, 256, 512, 1024):
    path = root / "knoodle_runtime_inputs" / f"monotone-{vertices}.xyz"
    row = dict(vertices=vertices, input=str(path), input_sha256=hashlib.sha256(path.read_bytes()).hexdigest(), variants={})
    case = dict(path=str(path))
    for passes in (False, True):
        label = "passes" if passes else "baseline"
        warmup = run_job(args.binary.resolve(), case, "knot", passes, "isolated", "frontier", 5, 1)
        variant = dict(warmup=warmup, samples=[], status=warmup["status"])
        if warmup["status"] == "ok":
            variant["samples"] = [run_job(args.binary.resolve(), case, "knot", passes, "isolated", "frontier", 5, 1)
                                  for _ in range(3)]
            if all(s["status"] == "ok" for s in variant["samples"]):
                variant["median"] = {key: statistics.median(s[key] for s in variant["samples"])
                                     for key in ("projection_seconds", "simplification_seconds", "polynomial_seconds", "pipeline_seconds")}
            else:
                variant["status"] = "unstable"
        row["variants"][label] = variant
    polynomials = {sample["polynomial"] for variant in row["variants"].values()
                   for sample in [variant["warmup"]] + variant["samples"] if sample.get("status") == "ok"}
    # These closed monotone-height polygons have one maximum and one minimum:
    # an independent geometric unknot certificate, not merely output agreement.
    if polynomials != {" + 1"}:
        raise RuntimeError(f"Unexpected unknot polynomial: {polynomials}")
    data["rows"].append(row)
    args.output.write_text(json.dumps(data, indent=2) + "\n")
    print(vertices, {k: (v["status"], v.get("median")) for k, v in row["variants"].items()}, flush=True)
