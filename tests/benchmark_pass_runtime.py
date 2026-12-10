#!/usr/bin/env python3
"""Matched, sequential polynomial and pipeline timings with/without pass moves."""
import argparse
import hashlib
import json
import math
import platform
import random
import statistics
import subprocess
import time
from pathlib import Path


def generate_inputs(directory):
    directory.mkdir(parents=True, exist_ok=True)
    cases = []
    # Preserve the exact six curves from benchmark_pass_moves.py.
    for sizes, seed in [((32, 60), 910237), ((24,), 20261209)]:
        rng = random.Random(seed)
        for size in sizes:
            for trial in range(3):
                path = directory / f"curve-{size}-{trial}.xyz"
                path.write_text("\n".join(" ".join(format(rng.uniform(-1, 1), ".17g")
                                                    for _ in range(3)) for _ in range(size)) + "\n")
                cases.append(dict(name=path.stem, vertices=size, trial=trial, seed=seed,
                                  path=str(path.resolve()),
                                  sha256=hashlib.sha256(path.read_bytes()).hexdigest()))
    return cases


def run_job(binary, case, family, passes, profile, method, timeout, repeats):
    command = [str(binary), case["path"], family, str(int(passes)), profile,
               method, str(timeout), str(repeats)]
    start = time.perf_counter()
    killed = False
    try:
        job = subprocess.run(command, text=True, capture_output=True, timeout=max(10, timeout + 3))
        stdout, stderr, returncode = job.stdout, job.stderr, job.returncode
    except subprocess.TimeoutExpired as error:
        stdout, stderr, returncode, killed = error.stdout or b"", error.stderr or b"", None, True
        if isinstance(stdout, bytes):
            stdout = stdout.decode(errors="replace")
        if isinstance(stderr, bytes):
            stderr = stderr.decode(errors="replace")
    wall = time.perf_counter() - start
    prepared, results = {}, []
    selection = None
    for line in stdout.splitlines():
        columns = line.split("\t", 5)
        if columns[0] == "selection_certificate":
            selection = dict(kept_candidate=True, baseline_evaluated=False,
                             certificate=columns[1], candidate_width=0)
        elif columns[0] == "selection":
            selection = dict(kept_candidate=bool(int(columns[1])),
                             baseline_width=int(columns[2]), candidate_width=int(columns[3]),
                             baseline_log_work=float(columns[4]) if math.isfinite(float(columns[4])) else None,
                             candidate_log_work=float(columns[5]) if math.isfinite(float(columns[5])) else None)
        elif columns[0] == "prepared":
            prepared[int(columns[1])] = dict(initial=int(columns[2]), final=int(columns[3]),
                                             projection_seconds=float(columns[4]),
                                             simplification_seconds=float(columns[5]))
        elif columns[0] == "result":
            result = dict(prepared[int(columns[1])], status=columns[2],
                          polynomial_seconds=float(columns[3]), pipeline_seconds=float(columns[4]))
            if result["status"] == "ok":
                result["polynomial"] = columns[5]
            else:
                result["detail"] = columns[5]
            results.append(result)
    if killed or returncode or not results or len(results) != repeats and results[-1]["status"] == "ok":
        result = dict(prepared[max(prepared)] if prepared else {},
                      status="wall_timeout" if killed else "process_error",
                      detail=stderr[-3000:], worker_wall_seconds=wall)
        results.append(result)
    statuses = {row["status"] for row in results}
    summary = dict(status=next(iter(statuses)) if len(statuses) == 1 else "mixed",
                   repetitions=len(results), worker_wall_seconds=wall)
    if selection is not None:
        summary["selection"] = selection
    for key in ("initial", "final"):
        values = {row[key] for row in results if key in row}
        if len(values) == 1:
            summary[key] = next(iter(values))
    for key in ("projection_seconds", "simplification_seconds", "polynomial_seconds", "pipeline_seconds"):
        values = [row[key] for row in results if key in row]
        if values:
            summary[key] = statistics.mean(values)
    polynomials = {row["polynomial"] for row in results if row["status"] == "ok"}
    if len(polynomials) > 1:
        raise RuntimeError("Repeated evaluations returned different polynomials")
    if polynomials:
        summary["polynomial"] = next(iter(polynomials))
        summary["polynomial_sha256"] = hashlib.sha256(summary["polynomial"].encode()).hexdigest()
    if summary["status"] != "ok":
        summary["detail"] = [row.get("detail", "") for row in results if row["status"] != "ok"]
    return summary


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("binary", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--inputs", type=Path, default=Path(__file__).parent / "pass_runtime_inputs")
    parser.add_argument("--timeout", type=int, default=5)
    parser.add_argument("--rounds", type=int, default=3)
    parser.add_argument("--profiles", nargs="+", choices=["isolated", "default"], default=["isolated"])
    parser.add_argument("--method", choices=["frontier", "default"], default="frontier")
    parser.add_argument("--cases", nargs="+")
    parser.add_argument("--families", nargs="+", choices=["knot", "sphere", "plane", "dbc"],
                        default=["knot", "sphere", "plane", "dbc"])
    args = parser.parse_args()
    if args.timeout<1 or args.rounds<1:
        parser.error("--timeout and --rounds must be positive")
    cases = generate_inputs(args.inputs)
    if args.cases:
        cases = [case for case in cases if case["name"] in args.cases]
        if len(cases)!=len(set(args.cases)):
            parser.error("Unknown case name")
    data = dict(platform=platform.platform(), machine=platform.machine(),
                binary=str(args.binary.resolve()), binary_sha256=hashlib.sha256(args.binary.read_bytes()).hexdigest(),
                projection=[0.23, 0.47, 1], seed=1, method=args.method, timeout_seconds=args.timeout,
                rounds=args.rounds, warmup_rounds=1, batch_target_seconds=0.1,
                pass_move_policy="require strictly lower peak frontier width and weighted profile work; DBC scores lift",
                frontier_state_budget=65536, frontier_coefficient_budget=4194304,
                profiles={"isolated": dict(reduction_3d=False, random_RIII=0),
                          "default": dict(reduction_3d=True, random_RIII=100000, unsuccessful_RIII=2000)},
                timing="C++ steady_clock; polynomial includes engine construction (DBC includes lift); "
                       "pipeline includes input/projection and simplification, excludes process startup and serialization",
                cases=cases, results=[])

    def save():
        args.output.write_text(json.dumps(data, indent=2) + "\n")

    def verify(row):
        hashes = {sample["polynomial_sha256"] for variant in row["variants"].values()
                  for sample in [variant["warmup"]] + variant["samples"] if "polynomial_sha256" in sample}
        if len(hashes) > 1:
            row["polynomial_match"] = False
            save()
            raise RuntimeError(f"Polynomial mismatch: {row['case']} {row['family']} {row['profile']}")
        compared = all(any("polynomial_sha256" in s for s in [v["warmup"]]+v["samples"])
                       for v in row["variants"].values())
        row["polynomial_match"] = True if compared else None

    for profile in args.profiles:
        for case in cases:
            for family in args.families:
                row = dict(case=case["name"], family=family, profile=profile, variants={})
                data["results"].append(row)
                order = [False, True] if len(data["results"]) % 2 else [True, False]
                for passes in order:
                    name = "passes" if passes else "baseline"
                    pilot = run_job(args.binary.resolve(), case, family, passes, profile, args.method, args.timeout, 1)
                    row["variants"][name] = dict(warmup=pilot, samples=[])
                    save()
                    print(case["name"], family, profile, name, pilot["status"],
                          pilot.get("initial"), pilot.get("final"),
                          round(pilot.get("polynomial_seconds", pilot["worker_wall_seconds"]), 6), flush=True)
                    if pilot["status"] in ("error", "process_error", "mixed"):
                        raise RuntimeError(pilot)
                verify(row)
                for round_index in range(args.rounds):
                    for passes in order if round_index % 2 == 0 else order[::-1]:
                        name = "passes" if passes else "baseline"
                        variant = row["variants"][name]
                        pilot = variant["warmup"]
                        if pilot["status"] != "ok" or any(s["status"] != "ok" for s in variant["samples"]):
                            continue  # failed pilot is reported, never a successful timing
                        repeats = max(1, min(200, math.ceil(0.1 / max(pilot["pipeline_seconds"], 1e-9))))
                        variant["samples"].append(run_job(args.binary.resolve(), case, family, passes,
                                                          profile, args.method, args.timeout, repeats))
                        verify(row)
                        save()
                for variant in row["variants"].values():
                    samples = variant["samples"]
                    variant["status"] = ("ok" if samples and all(s["status"] == "ok" for s in samples)
                                         else variant["warmup"]["status"] if not samples else "unstable")
                    if variant["status"] == "ok":
                        variant["median"] = {key: statistics.median(sample[key] for sample in samples)
                                             for key in ("projection_seconds", "simplification_seconds",
                                                         "polynomial_seconds", "pipeline_seconds")}
                baseline, passes = row["variants"]["baseline"], row["variants"]["passes"]
                if baseline["status"] == passes["status"] == "ok":
                    row["speedup"] = {key: baseline["median"][key] / passes["median"][key]
                                      for key in ("polynomial_seconds", "pipeline_seconds")}
                elif baseline["status"] == "timeout" and passes["status"] == "ok":
                    row["polynomial_speedup_lower_bound"] = baseline["warmup"]["polynomial_seconds"] / passes["median"]["polynomial_seconds"]
                save()
                print("PAIR", case["name"], family, profile, baseline["status"], passes["status"],
                      row.get("speedup", {}), flush=True)


if __name__ == "__main__":
    main()
