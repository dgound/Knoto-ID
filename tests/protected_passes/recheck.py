"""Check directions solved by only one version on the opposite version's diagram."""
import csv
import os
import subprocess
import sys
from pathlib import Path

from audit import build_aux
from run import rows


def alternative(checker, mode, code, ref, beam=128):
    # Independent diagnostic path from the frontier ablation. Reload the
    # marked diagram, bypass lift caches and use dense, full-width states.
    response = subprocess.check_output(
        [checker],
        env=dict(os.environ, VERIFY_BEAM=str(beam)),
        input=mode + "\t" + code + "\n",
        text=True,
        timeout=15,
    )
    status, value = response.rstrip("\n").split("\t")
    if status == "ok":
        assert value == ref
        return "match"
    assert status in ("timeout", "limit")
    return status


def recheck(build, work, output, checker=None, inputs=None):
    build_aux(
        build,
        work,
        "benchmark_r35_holdout",
        "BenchmarkR35Holdout",
        Path(__file__).resolve().with_name("Recheck.cpp"),
        "recheck",
    )
    with (output / "recheck.csv").open("w") as f:
        w = csv.writer(f, lineterminator="\n")
        w.writerow(["curve", "mode", "direction", "retry_engine", "result"])
        if inputs is None:
            inputs = sorted((work / "base").glob("*.tsv"))
            assert len(inputs) in (483, 627)
        for path in inputs:
            i, mode = path.stem.split("-")
            v = {k: rows(work / k / path.name) for k in ("base", "new")}
            for j in range(0, len(v["base"]), 2):
                observed = {
                    k: [r["polynomial"] for r in t[j : j + 2] if r["status"] == "ok"]
                    for k, t in v.items()
                }
                if bool(observed["base"]) == bool(observed["new"]):
                    continue
                missing = "base" if not observed["base"] else "new"
                ref = (observed["new"] or observed["base"])[0]
                retry = next(r for r in v[missing][j : j + 2] if r["arm"] == "P")
                result = subprocess.check_output(
                    [work / "recheck", mode],
                    input=retry["gauss"] + "\n",
                    text=True,
                    cwd=work,
                    timeout=30,
                ).strip()
                if result not in ("timeout", "limit"):
                    assert result == ref.strip(), (i, mode, j // 2 + 1)
                    result = "match"
                elif checker and mode != "rays":
                    result = alternative(checker, mode, retry["gauss"], ref)
                    if result == "match":
                        result = "alternate_match"
                    else:
                        winner = next(
                            r for k in v for r in v[k][j : j + 2] if r["status"] == "ok"
                        )
                        for beam in (128, 0, 32, -128):
                            result = alternative(
                                checker, mode, winner["gauss"], ref, beam
                            )
                            if result == "match":
                                result = "winning_diagram_only"
                                break
                w.writerow([i, mode, j // 2 + 1, missing, result])
                f.flush()


if __name__ == "__main__":
    recheck(*(Path(x).resolve() for x in sys.argv[1:]))
