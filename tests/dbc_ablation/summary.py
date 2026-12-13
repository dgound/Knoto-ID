"""Export anonymous paired timings. Check exact answers before hashing."""
import csv
import gzip
import hashlib
import io
import sys
from collections import Counter, defaultdict
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "protected_passes"))
from run import rows

STAGES = ("base", "A", "B", "C", "D")


def export(work, output):
    output.mkdir(exist_ok=True, parents=True)
    with gzip.GzipFile(
        str(output / "paired.csv.gz"), "wb", mtime=0
    ) as gz, io.TextIOWrapper(gz, newline="") as f:
        writer = None
        for i in range(1, 170):
            sample = "panel" if i <= 120 else "chr1190" if i == 121 else "fresh"
            records = {s: rows(work / s / f"{i}-dbc.tsv") for s in STAGES}
            assert all(len(r) == (200 if i == 121 else 4) for r in records.values())
            for j in range(0, len(records["base"]), 2):
                obs = [r for stage in STAGES for r in records[stage][j : j + 2]]
                assert len({r["raw"] for r in obs}) == 1
                assert len({r["polynomial"] for r in obs if r["status"] == "ok"}) <= 1
                for stage in STAGES:
                    for r in records[stage][j : j + 2]:
                        value = r.pop("polynomial")
                        del r["gauss"], r["adaptive"], r["production_path"]
                        assert bool(value) == (r["status"] == "ok")
                        assert int(r["direction"]) == j // 2 + 1
                        row = dict(
                            sample=sample,
                            curve=i,
                            stage=stage,
                            **r,
                            sha256=hashlib.sha256(value.encode()).hexdigest()
                            if value
                            else "",
                        )
                        if writer is None:
                            writer = csv.DictWriter(f, list(row), lineterminator="\n")
                            writer.writeheader()
                        writer.writerow(row)


def summarize(output):
    cases = defaultdict(dict)
    with gzip.open(output / "paired.csv.gz", "rt") as f:
        for r in csv.DictReader(f):
            v = cases[r["sample"], r["curve"], r["direction"]]
            key = r["stage"], r["arm"]
            assert key not in v
            v[key] = r
    assert len(cases) == 436
    for v in cases.values():
        assert (
            len(v) == 10
            and len({r["sha256"] for r in v.values() if r["status"] == "ok"}) <= 1
        )
    with (output / "summary.csv").open("w") as f:
        writer = csv.writer(f, lineterminator="\n")
        writer.writerow(
            "sample arm stage n ok timeout limit gain loss poly_s shared_s common_s total_s".split()
        )
        for sample in ("panel", "chr1190", "fresh", "all"):
            for arm in "PG":
                panel = [v for key, v in cases.items() if sample in (key[0], "all")]
                ok = lambda s: {
                    i for i, v in enumerate(panel) if v[s, arm]["status"] == "ok"
                }
                common = set.intersection(*(ok(s) for s in STAGES))
                for stage in STAGES:
                    data = [v[stage, arm] for v in panel]
                    c = Counter(r["status"] for r in data)
                    assert set(c) <= {"ok", "timeout", "dbc_limit", "limit"}

                    def seconds(which, fields=("poly_s",)):
                        return round(
                            sum(
                                float(data[i][k]) for i in sorted(which) for k in fields
                            ),
                            9,
                        )

                    idx = range(len(data))
                    writer.writerow(
                        [
                            sample,
                            arm,
                            stage,
                            len(data),
                            c["ok"],
                            c["timeout"],
                            c["dbc_limit"] + c["limit"],
                            len(ok(stage) - ok("base")),
                            len(ok("base") - ok(stage)),
                            seconds(idx),
                            seconds(ok(stage) & ok("base")),
                            seconds(common),
                            seconds(idx, ("projection_s", "simplify_s", "poly_s")),
                        ]
                    )
    print(Counter(sum(r["status"] == "ok" for r in v.values()) for v in cases.values()))


if __name__ == "__main__":
    dest = Path(sys.argv[1])
    if len(sys.argv) == 3:
        export(Path(sys.argv[2]), dest)
    summarize(dest)
