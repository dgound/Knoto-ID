#!/usr/bin/env python3
"""Compare a preserved original benchmark executable with the current one."""
import argparse
import hashlib
import json
import statistics
import subprocess
from pathlib import Path


def measure(executable, fixture, planar, arrow, method, repeats):
    result = subprocess.run(
        [str(executable), str(fixture), str(planar), str(arrow), method, str(repeats)],
        capture_output=True, text=True, check=True, timeout=30,
    )
    rows = [line.split("\t", 2) for line in result.stdout.splitlines()]
    return sum(float(row[1]) for row in rows) / repeats, [row[2] for row in rows]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("original", type=Path)
    parser.add_argument("current", type=Path)
    parser.add_argument("generated_fixtures", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    source = Path(__file__).resolve().parent / "input"
    generated = args.generated_fixtures.resolve()
    # Repeats are chosen to keep each timed batch substantial even for the much
    # faster frontier method; each iteration constructs a fresh invariant engine.
    cases = [
        (source / "input_diagram_closed_0.txt", 0, 0, (4000, 4000, 4000)),
        (source / "input_diagram_open_sphere_0.txt", 0, 0, (2000, 2000, 2000)),
        (source / "input_diagram_open_sphere_0.txt", 0, 1, (2000, 2000, 0)),
        (source / "input_diagram_open_plane_0.txt", 1, 0, (4000, 4000, 0)),
        (source / "input_diagram_open_plane_0.txt", 1, 1, (2000, 2000, 0)),
        (generated / "weaving_10_closed.pd", 0, 0, (200, 500, 3000)),
        (generated / "weaving_20_closed.pd", 0, 0, (3, 8, 2000)),
        (generated / "weaving_20_open.pd", 0, 0, (3, 8, 2000)),
        (generated / "trefoil_sum_6.pd", 0, 0, (20, 60, 3000)),
        (generated / "trefoil_sum_10.pd", 0, 0, (1, 4, 2000)),
    ]
    results = []
    for fixture, planar, arrow, repeats in cases:
        versions = [("original", args.original.resolve(), "default", repeats[0]),
                    ("cached", args.current.resolve(), "default", repeats[1])]
        if repeats[2]:
            versions.append(("frontier", args.current.resolve(), "frontier", repeats[2]))
        samples = {version[0]: [] for version in versions}
        reference = None
        for iteration in range(9):
            # Alternate ordering; iteration zero warms both executables.
            order = versions if iteration % 2 == 0 else list(reversed(versions))
            for label, executable, method, count in order:
                seconds, output = measure(executable, fixture, planar, arrow, method, count)
                if reference is None:
                    reference = output
                if output != reference:
                    raise RuntimeError(f"Polynomial mismatch in {fixture.name}, {label}")
                if iteration:
                    samples[label].append(seconds)
        medians = {label: statistics.median(values) for label, values in samples.items()}
        row = {
            "fixture": fixture.name, "planar": planar, "arrow": arrow,
            "diagrams": len(reference), "repetitions_per_diagram": dict(zip(
                [version[0] for version in versions], [version[3] for version in versions])),
            "samples_seconds": samples, "median_seconds": medians,
            "speedup": {label: medians["original"] / median for label, median in medians.items()},
            "polynomial_sha256": hashlib.sha256("\n".join(reference).encode()).hexdigest(),
        }
        results.append(row)
        print(json.dumps({key: row[key] for key in ("fixture", "arrow", "median_seconds", "speedup")}), flush=True)
    args.output.write_text(json.dumps({
        "baseline_commit": "7582c6971c42f7486270f61c6d3e1ab526d3ad71",
        "compiler": "Apple clang 21.0.0, C++14, -O3 -DNDEBUG", "platform": "macOS arm64",
        "warmup_rounds": 1, "measured_rounds": 8,
        "timing": "engine construction and evaluation; excludes parsing, process startup, and printing",
        "results": results,
    }, indent=2) + "\n")


if __name__ == "__main__":
    main()
