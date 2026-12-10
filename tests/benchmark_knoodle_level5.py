#!/usr/bin/env python3
"""Explicit upstream CLI level-5 control on identical closed-knot PD inputs."""
import argparse
import hashlib
import json
import re
import statistics
import subprocess
import tempfile
import time
from pathlib import Path
from benchmark_knoodle_control import run

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("native", type=Path)
parser.add_argument("adapter", type=Path)
parser.add_argument("control", type=Path)
parser.add_argument("cli", type=Path)
parser.add_argument("output", type=Path)
args = parser.parse_args()
root = Path(__file__).resolve().parent
def normalized_pd(text):
    return re.sub(r"\s+", "", text).rstrip(";")

data = dict(level=5, upstream_commit="88eae5389fcaba0314e87862f1f97c590cf82fda",
            description="Identical PD inputs; no 3D reduction/RIII. One warmup then three measured samples. "
                        "Control uses upstream BuildSimplifyArgs(Config{simplify_level=5}) and checks every field "
                        "against the previous control. Direct CLI runs explicitly use --simplify-level=5. "
                        "Core/adapter repeat in one process; CLI samples are separate processes. "
                        "CLI reported simplification time and whole-command wall time are recorded separately.",
            binaries={key: dict(path=str(getattr(args, key).resolve()),
                                sha256=hashlib.sha256(getattr(args, key).read_bytes()).hexdigest())
                      for key in ("native", "adapter", "control", "cli")}, rows=[])
paths = [root / "knoodle_runtime_inputs" / f"monotone-{n}.xyz" for n in (128, 256, 1024)]
paths += [root / "pass_runtime_inputs" / "curve-60-0.xyz"]
with tempfile.TemporaryDirectory(prefix="knoodle-level5-") as directory:
    for path in paths:
        pd = Path(directory) / "input.pd"
        exported = run([args.native, path, "knot", "none", 1, pd], 15)
        assert exported["status"] == "ok", exported
        control_out, adapter_out = Path(directory) / "control.pd", Path(directory) / "adapter.pd"
        row = dict(input=str(path.relative_to(root)), initial=exported["samples"][0]["initial"],
                   input_sha256=hashlib.sha256(path.read_bytes()).hexdigest(),
                   pd_sha256=hashlib.sha256(Path(str(pd)+".tsv").read_bytes()).hexdigest())
        row["control"] = run([args.control, str(pd)+".tsv", 5, 4, control_out], 15)
        row["adapter"] = run([args.adapter, path, "knot", "fast", 4, adapter_out], 15)
        assert row["control"]["status"] == row["adapter"]["status"] == "ok", row
        assert "previous_control_settings_identical=true" in row["control"]["stderr"]
        assert normalized_pd(control_out.read_text()) == normalized_pd(adapter_out.read_text()), "Adapter PD differs from level 5"
        row["adapter_pd_matches_level5"] = True
        cli_out = Path(directory) / "cli.tsv"
        cli_command = [str(args.cli), "--simplify-level=5", "--seed=1", "--unite",
                       "--input="+str(pd)+".tsv", "--output="+str(cli_out)]
        row["cli"] = dict(command=cli_command, samples=[])
        for repeat in range(4):
            command = cli_command + (["--debug-print-simplify-args"] if repeat == 0 else [])
            start = time.perf_counter()
            result = subprocess.run(command, capture_output=True, text=True, timeout=15, check=True)
            wall = time.perf_counter()-start
            log = result.stdout + result.stderr
            timing = re.search(r"Simplification:\s+([\d.eE+-]+) s", log)
            assert timing, log
            crossings = [list(map(int, line.split())) for line in cli_out.read_text().splitlines()
                         if line.strip() and line.strip()[0].isdigit()]
            assert len(crossings) == row["control"]["samples"][0]["final"]
            cli_pd = "PD[" + ",".join("X["+",".join(map(str, c[:4]))+"]" for c in crossings) + "]"
            assert cli_pd == control_out.read_text().strip(), "Direct CLI PD differs from preset control"
            row["cli"]["samples"].append(dict(simplification_seconds=float(timing[1]), wall_seconds=wall,
                                                final=len(crossings)))
            if repeat == 0:
                row["cli"]["settings_log"] = log
        row["cli"]["median_simplification_seconds"] = statistics.median(s["simplification_seconds"] for s in row["cli"]["samples"][1:])
        row["cli"]["median_wall_seconds"] = statistics.median(s["wall_seconds"] for s in row["cli"]["samples"][1:])
        row["cli_pd_matches_control"] = True
        data["rows"].append(row)
        args.output.write_text(json.dumps(data, indent=2)+"\n")
        print(path.stem, row["initial"], "core", row["control"]["median_seconds"],
              "adapter", row["adapter"]["median_seconds"], "CLI simplify", row["cli"]["median_simplification_seconds"], flush=True)
