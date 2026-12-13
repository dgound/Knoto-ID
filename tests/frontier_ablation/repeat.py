"""Confirm scheduler comparisons with reversed order and repeat status changes."""
import csv
import io
import random
import subprocess as sp
import sys
from collections import defaultdict
from pathlib import Path

from replay import rows, schedule


def repeat(work, output):
    panel = rows(work / "panel.tsv")
    indexes = {r["name"]: i for i, r in enumerate(panel, 1)}
    bygroup = defaultdict(list)
    for i, case in enumerate(panel, 1):
        bygroup[case["group"]].append(i)
    rng = random.Random(620413)
    sample = set(i for g in bygroup.values() for i in rng.sample(g, len(g) // 3))
    order = schedule(work)
    rng.shuffle(order)
    with (output / "repeat.csv").open("w") as f:
        w = csv.writer(f, lineterminator="\n")
        w.writerow(
            "curve group mode direction repeat variant original_status status original_s poly_s".split()
        )
        for case, series in order:
            folder = work / "panel" / case["name"]
            i = indexes[case["name"]]
            for mode, variants in series[:2]:
                obs = {v: rows(folder / f"{mode}-{v}.tsv") for v in "EF"}
                changed = [
                    int(x["direction"])
                    for x, y in zip(obs["E"], obs["F"])
                    if x["status"] != y["status"]
                ]
                runs = ([("sample", None)] if i in sample else []) + [
                    (label, k) for k in changed for label in ("flip", "same")
                ]
                for label, k in runs:
                    for v in variants if label == "same" else variants[::-1]:
                        if v not in "EF":
                            continue
                        args = [
                            work / v / "run",
                            "input.xyz",
                            "directions.txt",
                            mode,
                            case["seed"],
                        ]
                        if k:
                            args.append(str(k))
                        text = sp.check_output(args, cwd=folder, text=True, timeout=120)
                        replay = list(csv.DictReader(io.StringIO(text), delimiter="\t"))
                        assert len(replay) == (1 if k else len(obs[v]))
                        for r in replay:
                            j = int(r["direction"]) - 1
                            if k:
                                assert j + 1 == k
                            ref = obs[v][j]
                            if r["status"] == "ok":
                                for arm in "ABGCDFE":
                                    other = rows(folder / f"{mode}-{arm}.tsv")[j]
                                    if other["status"] == "ok":
                                        assert other["polynomial"] == r["polynomial"]
                            w.writerow(
                                [
                                    i,
                                    case["group"],
                                    mode,
                                    j + 1,
                                    label,
                                    v,
                                    ref["status"],
                                    r["status"],
                                    ref["poly_s"],
                                    r["poly_s"],
                                ]
                            )
                        f.flush()


if __name__ == "__main__":
    repeat(Path(sys.argv[1]).resolve(), Path(sys.argv[2]).resolve())
