"""Frozen sample for a performance experiment. Coordinates stay in private work."""
import csv
import hashlib
import math
import random
import subprocess
import sys
import zipfile
from pathlib import Path

import numpy as np


def directions(n, rng):
    for _ in range(n):
        z = rng.uniform(-1, 1)
        phi = rng.random() * math.tau
        yield (math.sqrt(1 - z * z) * math.cos(phi), math.sqrt(1 - z * z) * math.sin(phi), z)


def xyz(rows):
    return "".join(" ".join(map(str, row)) + "\n" for row in rows).encode()


def rows(f, sep="\t"):
    with f.open() as source:
        return list(csv.DictReader(source, delimiter=sep))


def sha(b):
    return hashlib.sha256(b).hexdigest()


def make(work, m, previous):
    work = Path(work)
    m = Path(m)
    previous = Path(previous)
    u = m / "Su2020_Chromosome_Traces"
    z = m / "Salmonella_65point_Calibration_2026-12-11/samples"
    j = m / "Bintu_BPJ237_Paired_Jiggles_Through1000nm_2026-12-12/inputs"
    r = m / "Random_Open_Chain_Arsuaga_6to40_2026-12-12/chunks"
    panel = work / "panel"
    panel.mkdir()
    rng = random.Random(47261593)
    seen = set()
    names = []

    def add(group, key, data, n=12):
        name = group + "-" + key
        assert sha(data) not in seen
        seen.add(sha(data))
        d = panel / name
        d.mkdir()
        (d / "input.xyz").write_bytes(data)
        dirs = list(directions(n, rng))
        (d / "directions.txt").write_bytes(xyz(dirs))
        (d / "dbc.txt").write_bytes(xyz(dirs[:2]))
        (d / "rays.txt").write_bytes(xyz(dirs[:2]))
        names.append(
            [
                group,
                name,
                rng.getrandbits(32),
                n,
                len(data.splitlines()),
                sha(data),
                sha(xyz(dirs)),
            ]
        )

    # 24 distinct chromosome copies. Use one randomly positioned intact
    # regular 65-locus run per copy. No interpolation across missing loci.
    ids = [
        int(row["chromosome_copy_id"])
        for row in rows(u / "qc/chr21_trace_qc.tsv")
        if int(row["longest_complete_regular_run_loci"]) >= 65
        and int(row["duplicate_coordinate_triplets"]) == 0
    ]
    chosen = rng.sample(ids, 24)
    positions = {i: [] for i in chosen}
    with (u / "raw/chromosome21.tsv").open() as f:
        next(f)
        for line in f:
            zz, x, y, loc, c, *_ = line.split("\t")
            c = int(c)
            if c in positions:
                positions[c].append(
                    (int(loc.split(":")[1].split("-")[0]), (float(x), float(y), float(zz)))
                )
    for c in chosen:
        points = sorted(positions[c])
        starts = []
        run = 0
        for i, (bp, point) in enumerate(points):
            if i and bp - points[i - 1][0] != 50000:
                run = 0
            run = run + 1 if all(map(math.isfinite, point)) else 0
            if run >= 65:
                starts.append(i - 64)
        k = rng.choice(starts)
        add("su", f"{c}-{k}", xyz(pt for _, pt in points[k : k + 65]))
    for label in ["knotted", "unknotted"]:
        for f in rng.sample(sorted(z.glob(label + "_*.npz")), 12):
            with np.load(f, allow_pickle=False) as archive:
                data = archive["coordinates65"]
            assert data.shape == (65, 3)
            add("sal", f.stem, xyz(data))
    with zipfile.ZipFile(r / "n40_c003.zip") as archive:
        for i in rng.sample(range(75, 100), 24):
            add("arsuaga", str(i), archive.read(f"chain_{i:05}/input.xyz"))
    # New replicate. Exclude source IDs from the two earlier replay panels.
    # Every source in this pool was screened once for crossing count.
    rank = sorted(
        (
            (sum(int(x["crossings"]) for x in rows(p)), p.parent.name)
            for p in previous.glob("*/pilot.tsv")
        ),
        reverse=True,
    )
    assert len(rank) == 183
    used = {x["name"].split("_")[0] for x in rows(previous / "sample.tsv")}
    used.update(k.split("_")[0] for _, k in rank[:24])
    digests = {
        Path(y["input_file"]).parent.name
        + "_"
        + Path(y["input_file"]).stem: y["coordinate_sha256"]
        for y in rows(j / "variants.csv", ",")
    }
    for score, key in rank[24:48]:
        base, _, old = key.split("_")
        assert base not in used
        rep = rng.choice([i for i in range(1, 11) if i != int(old[3:])])
        item = f"r1000_rep{rep:02}"
        data = (j / base / (item + ".xyz")).read_bytes()
        assert sha(data) == digests[base + "_" + item]
        add("bintu", base + "_" + item, data, 8)
    # Independently generated cube chains. Stratify by crossing count only
    # using four disjoint pilot directions. Do not measure polynomials here.
    buckets = [[], []]
    for i in range(180):
        n = [44, 50, 56, 62][i % 4]
        data = xyz([(rng.random(), rng.random(), rng.random()) for _ in range(n)])
        temp = work / "screen"
        temp.mkdir(exist_ok=True)
        (temp / "input.xyz").write_bytes(data)
        (temp / "pilot").write_bytes(xyz(directions(4, rng)))
        out = subprocess.check_output(
            [work / "E/run", "input.xyz", "pilot", "screen", str(rng.getrandbits(32))],
            cwd=temp,
            text=True,
        )
        score = (
            sum(int(x["crossings"]) for x in csv.DictReader(out.splitlines(), delimiter="\t"))
            / 4
        )
        with (work / "screen.tsv").open("a") as f:
            print(i, n, score, file=f)
        for b, (lo, hi) in enumerate([(65, 110), (115, 175)]):
            if lo <= score < hi:
                buckets[b].append((str(i), data))
    print("screen strata", list(map(len, buckets)), flush=True)
    for b, bucket in enumerate(buckets):
        for idx, data in rng.sample(bucket, 12):
            add("cube" + str(b), idx, data, 8)
    with (work / "panel.tsv").open("x") as f:
        print(
            "group",
            "name",
            "seed",
            "directions",
            "vertices",
            "xyz_sha256",
            "directions_sha256",
            sep="\t",
            file=f,
        )
        for line in names:
            print(*line, sep="\t", file=f)
    print(len(names), "curves", flush=True)


if __name__ == "__main__":
    make(*sys.argv[1:])
