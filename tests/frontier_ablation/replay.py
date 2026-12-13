"""One worker. Randomize curve order, balance order by cohort and reverse the paired surface order."""
import csv
import hashlib
import random
import subprocess as sp
import sys
from collections import defaultdict
from pathlib import Path


def rows(p):
    with p.open() as src:
        return list(csv.DictReader(src, delimiter="\t"))


def schedule(work):
    rng = random.Random(309621)
    runs = []
    cases = defaultdict(list)
    for row in rows(work / "panel.tsv"):
        cases[row["group"]].append(row)
    for cohort, group in cases.items():
        rng.shuffle(group)
        for i, case in enumerate(group):
            if i % 6 == 0:
                labels = rng.sample("ABCDEF", 6)
                dbc = rng.sample("ABE", 3)
            order = "".join(labels[(x + i) % 6] for x in [0, 1, 5, 2, 4, 3])
            dorder = "".join(dbc[(x + i) % 3] for x in range(3))
            if (i // 3) % 2:
                dorder = dorder[::-1]
            surface = ["planar", "sphere"] if i % 2 else ["sphere", "planar"]
            runs.append(
                (
                    case,
                    [
                        (surface[0], order),
                        (surface[1], order[::-1]),
                        ("dbc", dorder),
                        ("rays", "AE" if i % 2 else "EA"),
                    ],
                )
            )
    rng.shuffle(runs)
    return runs


def measure(work, control=False):
    runs = schedule(work)
    for i, (case, series) in enumerate(runs):
        folder = work / "panel" / case["name"]
        if control:
            assert all(
                (folder / (mode + "-" + v + ".tsv")).exists()
                for mode in ["planar", "sphere"]
                for v in "ABCDEF"
            )
            series = [(mode, "ABGCDEF") for mode, _ in series if mode in ("planar", "sphere")]
        for f, dig in [("input.xyz", "xyz_sha256"), ("directions.txt", "directions_sha256")]:
            assert hashlib.sha256((folder / f).read_bytes()).hexdigest() == case[dig]
        for mode, order in series:
            path = "directions.txt" if mode in ["planar", "sphere"] else mode + ".txt"
            directions = (folder / path).read_text().splitlines()
            if mode in ("dbc", "rays"):
                assert directions == (folder / "directions.txt").read_text().splitlines()[:2]
            n = len(directions)
            polys = [None] * n
            flags = None
            for v in order:
                dst = folder / (mode + "-" + v + ".tsv")
                if not dst.exists():
                    tmp = dst.with_suffix(".partial")
                    with tmp.open("w") as out:
                        proc = sp.run(
                            [work / v / "run", "input.xyz", path, mode, case["seed"]],
                            cwd=folder,
                            stdout=out,
                            stderr=sp.PIPE,
                            text=True,
                            timeout=120,
                        )
                    if proc.returncode:
                        raise RuntimeError(
                            (case["name"], mode, v, proc.returncode, proc.stderr[-500:])
                        )
                    tmp.rename(dst)
                obs = rows(dst)
                assert len(obs) == n
                if flags is None:
                    flags = [r["adaptive"] for r in obs]
                assert flags == [r["adaptive"] for r in obs]
                for k, r in enumerate(obs):
                    assert r["direction"] == str(k + 1) and r["status"] in [
                        "ok",
                        "timeout",
                        "dbc_limit",
                        "limit",
                    ]
                    assert bool(r["polynomial"].strip()) == (r["status"] == "ok")
                    if r["status"] == "ok":
                        if polys[k] is not None and polys[k] != r["polynomial"]:
                            raise ValueError((case["name"], mode, v, r["direction"]))
                        polys[k] = r["polynomial"]
                print(
                    i + 1,
                    case["name"],
                    mode,
                    v,
                    n,
                    sum(r["status"] != "ok" for r in obs),
                    round(sum(float(r["poly_s"]) for r in obs), 5),
                    flush=True,
                )


if __name__ == "__main__":
    measure(Path(sys.argv[1]).resolve(), "--control" in sys.argv)
