"""Freeze new curves and directions without running a projection or polynomial."""
import csv
import math
import random
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "frontier_ablation"))
from sample import directions, rows, sha, xyz


def sample(out, previous, root, seed=81735249, exclude=()):
    rng = random.Random(seed)
    existing = rows(previous / "panel.tsv")
    seen = {r["xyz_sha256"] for r in existing}
    panel = out / "panel"
    panel.mkdir(parents=True)
    records = []

    def add(group, points):
        name = f"{group}-{len(records)+1}"
        data = xyz(points)
        assert sha(data) not in seen
        seen.add(sha(data))
        d = panel / name
        d.mkdir()
        dirs = list(directions(8, rng))
        (d / "input.xyz").write_bytes(data)
        (d / "directions.txt").write_bytes(xyz(dirs))
        (d / "dbc.txt").write_bytes(xyz(dirs[:2]))
        records.append(
            [
                group,
                name,
                rng.getrandbits(32),
                8,
                len(points),
                sha(data),
                sha(xyz(dirs)),
            ]
        )

    # Independent samples with different spatial distributions. No screening.
    for group in ("cube", "gaussian", "correlated"):
        for i in range(12):
            n = (44, 50, 56, 62)[i % 4]
            points = []
            p = [0.0] * 3
            for _ in range(n):
                if group == "cube":
                    p = [rng.random() for _ in p]
                else:
                    weight = 0.65 if group == "correlated" else 0.0
                    p = [weight * x + rng.gauss(0, 1) for x in p]
                points.append(p)
            add(group, points)

    # Distinct chromosome copies, no overlap with the original Su sample.
    excluded = {int(r["name"].split("-")[1]) for r in existing if r["group"] == "su"}
    ids = [
        int(r["chromosome_copy_id"])
        for r in rows(root / "qc/chr21_trace_qc.tsv")
        if int(r["longest_complete_regular_run_loci"]) >= 65
        and int(r["duplicate_coordinate_triplets"]) == 0
    ]
    copies = {i: [] for i in rng.sample(sorted(set(ids) - excluded - set(exclude)), 12)}
    with (root / "raw/chromosome21.tsv").open() as source:
        next(source)
        for line in source:
            z, x, y, loc, c, *_ = line.split("\t")
            if int(c) in copies:
                copies[int(c)].append(
                    (
                        int(loc.split(":")[1].split("-")[0]),
                        (float(x), float(y), float(z)),
                    )
                )
    for points in copies.values():
        points.sort()
        starts = []
        run = 0
        for k, (bp, p) in enumerate(points):
            if k and bp - points[k - 1][0] != 50000:
                run = 0
            run = run + 1 if all(map(math.isfinite, p)) else 0
            if run >= 65:
                starts.append(k - 64)
        start = rng.choice(starts)
        add("su", [p for _, p in points[start : start + 65]])
    with (out / "panel.tsv").open("x") as f:
        writer = csv.writer(f, delimiter="\t", lineterminator="\n")
        writer.writerow(list(existing[0]))
        writer.writerows(records)
    print(sha((out / "panel.tsv").read_bytes()))
    return set(copies)


if __name__ == "__main__":
    sample(*(Path(p) for p in sys.argv[1:]))
