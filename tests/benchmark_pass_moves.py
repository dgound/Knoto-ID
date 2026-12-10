#!/usr/bin/env python3
"""Compare R-I/II and pass simplification; does not time polynomial evaluation."""
import argparse
import json
import random
import re
import subprocess
import tempfile
import time
from pathlib import Path


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("binary", type=Path, help="Path to convert_diagram")
    parser.add_argument("output", type=Path, help="JSON results")
    args = parser.parse_args()
    random_source = random.Random(910237)
    rows = []
    with tempfile.TemporaryDirectory(prefix="knotoid-pass-") as directory:
        path = Path(directory) / "curve.xyz"
        for size in (32, 60):
            for trial in range(3):
                path.write_text("\n".join(
                    " ".join(format(random_source.uniform(-1, 1), ".17g") for _ in range(3))
                    for _ in range(size)) + "\n")
                for family in ("knot", "sphere", "plane"):
                    row = dict(vertices=size, trial=trial, family=family)
                    for passes in (False, True):
                        command = [str(args.binary.resolve()), "--input-format=xyz",
                                   "--output-format=gauss", "--projection=0.23,0.47,1",
                                   "--nb-moves-III=0", "--seed=1", "--simplify-diagram",
                                   "--closure-method=" + ("direct" if family == "knot" else "open")]
                        if family == "plane":
                            command.append("--planar")
                        if passes:
                            command.append("--pass-moves")
                        command.append(str(path))
                        start = time.perf_counter()
                        result = subprocess.run(command, text=True, capture_output=True,
                                                timeout=60, check=True)
                        elapsed = time.perf_counter() - start
                        counts = [int(n) for n in re.findall(
                            r"diagram has (\d+) crossings", result.stderr)]
                        if len(counts) != 2:
                            raise RuntimeError("Unexpected converter crossing report: " + result.stderr)
                        row["initial"] = counts[0]
                        label = "pass" if passes else "baseline"
                        row[label] = counts[-1]
                        row[label + "_seconds"] = round(elapsed, 6)
                    rows.append(row)
    args.output.write_text(json.dumps(dict(seed=910237, projection=[0.23, 0.47, 1],
                                         random_reidemeister_III=0, reduction_3d=False,
                                         rows=rows), indent=2) + "\n")
    for family in ("knot", "sphere", "plane"):
        subset = [row for row in rows if row["family"] == family]
        print(family, {key: sum(row[key] for row in subset)
                       for key in ("initial", "baseline", "pass")})


if __name__ == "__main__":
    main()
