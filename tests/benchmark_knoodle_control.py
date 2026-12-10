#!/usr/bin/env python3
"""Matched-PD timing of old/new native passes and actual upstream Knoodle."""
import argparse
import hashlib
import json
import statistics
import subprocess
import tempfile
from pathlib import Path


def run(command, timeout):
    try:
        process = subprocess.run(list(map(str, command)), capture_output=True, text=True, timeout=timeout)
        output, status = process.stdout, "ok" if process.returncode == 0 else "error"
        error = process.stderr[-1000:]
    except subprocess.TimeoutExpired as exc:
        output = exc.stdout or b""
        if isinstance(output, bytes):
            output = output.decode()
        status, error = "wall_timeout", ""
    samples = []
    for line in output.splitlines():
        fields = line.split("\t")
        if len(fields) == 3 and fields[0].isdigit() and fields[1].isdigit():
            samples.append(dict(initial=int(fields[0]), final=int(fields[1]), seconds=float(fields[2])))
    result = dict(status=status, samples=samples, command=list(map(str, command)), wall_limit=timeout)
    if status == "ok" and len(samples) == 4:
        result["median_seconds"] = statistics.median(row["seconds"] for row in samples[1:])
    if error:
        result["stderr"] = error
    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("before", type=Path)
    parser.add_argument("native", type=Path)
    parser.add_argument("fast", type=Path)
    parser.add_argument("upstream", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--refresh-adapter", action="store_true",
                        help="Retime only the optional adapter after an adapter-only change")
    args = parser.parse_args()
    root = Path(__file__).resolve().parent
    if args.refresh_adapter:
        result = json.loads(args.output.read_text())
        result["binaries"]["fast"]["sha256"] = hashlib.sha256(args.fast.read_bytes()).hexdigest()
        for row in result["rows"]:
            if row["family"] == "knot":
                row["fast_adapter"] = run([args.fast, root / row["input"], "knot", "fast", 4, "-"], 15)
                print(row["input"], row["fast_adapter"].get("median_seconds"), flush=True)
        args.output.write_text(json.dumps(result, indent=2) + "\n")
        return
    paths = [root / "knoodle_runtime_inputs" / f"monotone-{n}.xyz" for n in (128, 256, 1024)]
    paths += [root / "pass_runtime_inputs" / "curve-60-0.xyz"]
    result = dict(description="Same projection (.23,.47,1); no 3D reduction or random RIII. "
                              "One warmup then three measured simplifications; cloning, projection and output excluded. "
                              "Monotone inputs are constructed one-bridge unknots when closed, not a representative knot sample.",
                  upstream_commit="88eae5389fcaba0314e87862f1f97c590cf82fda",
                  upstream_simplify_level=5,
                  binaries={name: dict(path=str(getattr(args, name).resolve()),
                                      sha256=hashlib.sha256(getattr(args, name).read_bytes()).hexdigest())
                            for name in ("before", "native", "fast", "upstream")}, rows=[])
    with tempfile.TemporaryDirectory(prefix="knoodle-control-") as directory:
        for path in paths:
            for family in ("knot", "sphere", "plane"):
                pd = Path(directory) / "input.pd"
                export = run([args.native, path, family, "none", 1, pd], 15)
                if export["status"] != "ok":
                    raise RuntimeError(export)
                row = dict(input=str(path.relative_to(root)), family=family,
                           input_sha256=hashlib.sha256(path.read_bytes()).hexdigest(),
                           initial=export["samples"][0]["initial"])
                limit = 12 if row["initial"] > 20000 else 30
                for label, binary in (("before", args.before), ("native", args.native)):
                    out = Path(directory) / (label + ".pd")
                    row[label] = run([binary, path, family, "native", 4, out], limit)
                    if out.exists():
                        row[label]["diagram_sha256"] = hashlib.sha256(out.read_bytes()).hexdigest()
                        out.unlink()
                if family == "knot":
                    row["upstream"] = run([args.upstream, str(pd) + ".tsv", 5, 4, "-"], 15)
                    row["fast_adapter"] = run([args.fast, path, family, "fast", 4, "-"], 15)
                result["rows"].append(row)
                args.output.write_text(json.dumps(result, indent=2) + "\n")
                print(path.name, family, row["initial"],
                      {key: (value["status"], value.get("median_seconds"))
                       for key, value in row.items() if isinstance(value, dict)}, flush=True)


if __name__ == "__main__":
    main()
