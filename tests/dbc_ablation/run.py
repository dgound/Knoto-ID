"""Replay DBC only. Alternate randomized and deterministic evaluations."""
import sys
import random
import json
import hashlib
import subprocess
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "protected_passes"))
from run import rows


def run(work, panel, bintu, label, binary):
    folder = work / label
    folder.mkdir(exist_ok=True)
    cases = rows(panel / "panel.tsv") + [None] + rows(work / "fresh/panel.tsv")
    assert len(cases) == 169
    order = list(enumerate(cases, 1))
    random.Random(50943127).shuffle(order)
    for index, (i, case) in enumerate(order, 1):
        if case:
            src = (panel if i <= 120 else work / "fresh") / "panel" / case["name"]
            xyz, dirs = src / "input.xyz", src / "dbc.txt"
            assert hashlib.sha256(xyz.read_bytes()).hexdigest() == case["xyz_sha256"]
            assert (
                dirs.read_text().splitlines()
                == (src / "directions.txt").read_text().splitlines()[:2]
            )
            seed = case["seed"]
        else:
            xyz = bintu / "inputs/chr1190/r950_rep09.xyz"
            dirs = folder / "directions.txt"
            directions = (
                (bintu / "inputs/projections_100_weighted.txt").read_text().splitlines()
            )
            dirs.write_text(
                "".join(" ".join(line.split()[:3]) + "\n" for line in directions)
            )
            seed = str(
                json.loads(
                    (bintu / "raw_results/chr1190/r950_rep09_knotoid.json").read_text()
                )["native_seed"]
            )
        count = 100 if i == 121 else 2
        arms = ("PGGP" if index % 2 else "GPPG") * (count // 2)
        path = folder / f"{i}-dbc.tsv"
        if not path.exists():
            data = subprocess.check_output(
                [binary, xyz, dirs, "dbc", seed, arms],
                cwd=folder,
                timeout=count * 3 + 30,
            )
            path.write_bytes(data)
        obs = rows(path)
        assert "".join(r["arm"] for r in obs) == arms
        print(index, i, sum(r["status"] == "ok" for r in obs), flush=True)


if __name__ == "__main__":
    run(
        *[Path(p).resolve() for p in sys.argv[1:4]],
        sys.argv[4],
        Path(sys.argv[5]).resolve(),
    )
