"""Export deidentified direction-level evidence and summarize paired timings."""
import csv
import gzip
import hashlib
import io
import sys
from collections import Counter, defaultdict
from pathlib import Path

from run import rows

MODES = ("planar", "sphere", "dbc", "rays")
ARMS = ("base_on", "base_off", "new_on", "new_off")


def observations(work, panel, unseen=None):
    cases = rows(panel / "panel.tsv") + [dict(group="chr1190", directions="100")]
    assert len(cases) == 121
    if unseen:
        cases.extend(rows(unseen / "panel.tsv"))
        assert len(cases) == 169
    for i, case in enumerate(cases, 1):
        for mode in MODES if i <= 120 else MODES[:-1]:
            n = int(case["directions"]) if mode in MODES[:2] or i == 121 else 2
            for version in ("base", "new"):
                records = rows(work / version / f"{i}-{mode}.tsv")
                assert len(records) == n * 2
                for r in records:
                    value = r.pop("polynomial")
                    del r["gauss"], r["production_path"]
                    assert bool(value) == (r["status"] == "ok")
                    r["arm"] = version + {"P": "_on", "G": "_off"}[r["arm"]]
                    yield dict(
                        curve=i,
                        group=case["group"],
                        mode=mode,
                        **r,
                        polynomial_sha256=hashlib.sha256(value.encode()).hexdigest()
                        if value
                        else "",
                    )


def write(stream, records):
    writer = None
    for row in records:
        if writer is None:
            writer = csv.DictWriter(stream, fieldnames=row.keys(), lineterminator="\n")
            writer.writeheader()
        writer.writerow(
            {k: round(x, 9) if isinstance(x, float) else x for k, x in row.items()}
        )


def summarize(output):
    groups = defaultdict(lambda: defaultdict(dict))
    with gzip.open(output / "paired.csv.gz", "rt") as f:
        for row in csv.DictReader(f):
            i = int(row["curve"])
            group = "panel" if i <= 120 else "chr1190" if i == 121 else "unseen"
            k = (i, int(row["direction"]))
            v = groups[group, row["mode"]][k]
            assert row["arm"] not in v
            v[row["arm"]] = row
    summaries, comparisons, checks = [], [], []
    counts = {"panel": (1248, 240), "chr1190": (100, 100), "unseen": (384, 96)}
    for (group, mode), cases in groups.items():
        open_count, closure_count = counts[group]
        assert len(cases) == (open_count if mode in MODES[:2] else closure_count)
        matched = Counter()
        for case in cases.values():
            assert (
                set(case) == set(ARMS) and len({r["raw"] for r in case.values()}) == 1
            )
            values = [
                r["polynomial_sha256"] for r in case.values() if r["status"] == "ok"
            ]
            assert len(set(values)) <= 1
            matched[len(values)] += 1
        common = dict(group=group, mode=mode, n=len(cases))
        checks.append(
            dict(**common, **{"solved_by_" + str(i): matched[i] for i in range(5)})
        )
        for arm in ARMS:
            records = [v[arm] for v in cases.values()]
            status = Counter(r["status"] for r in records)
            assert set(status) <= set(("ok", "timeout", "limit", "dbc_limit"))

            def total(field):
                return sum(float(r[field]) for r in records)

            summaries.append(
                dict(
                    **common,
                    arm=arm,
                    ok=status["ok"],
                    timeout=status["timeout"],
                    limit=status["limit"] + status["dbc_limit"],
                    projection_s=total("projection_s"),
                    prepare_s=total("simplify_s"),
                    poly_s=total("poly_s"),
                    total_s=sum(
                        total(k) for k in ("projection_s", "simplify_s", "poly_s")
                    ),
                    mean_crossings=total("crossings") / len(records),
                    mean_width=total("width") / len(records),
                )
            )
        for old, new in [(0, 2), (1, 3), (0, 3), (2, 3)]:
            left, right = ARMS[old], ARMS[new]
            ok = lambda a: {k for k, v in cases.items() if v[a]["status"] == "ok"}
            both = ok(left) & ok(right)

            def timed(a):
                return sum(float(cases[k][a]["poly_s"]) for k in sorted(both))

            comparisons.append(
                dict(
                    **common,
                    baseline=left,
                    variant=right,
                    shared=len(both),
                    gained=len(ok(right) - ok(left)),
                    lost=len(ok(left) - ok(right)),
                    shared_base_poly_s=timed(left),
                    shared_variant_poly_s=timed(right),
                )
            )
    assert (len(groups), sum(r["n"] for r in checks)) in ((7, 3276), (10, 4140))
    for name, data in [
        ("summary", summaries),
        ("comparisons", comparisons),
        ("coverage", checks),
    ]:
        with (output / (name + ".csv")).open("w", newline="") as f:
            write(f, data)


if __name__ == "__main__":
    output = Path(sys.argv[1])
    if len(sys.argv) in (4, 5):
        output.mkdir(exist_ok=True, parents=True)
        with gzip.GzipFile(
            str(output / "paired.csv.gz"), "wb", mtime=0
        ) as gz, io.TextIOWrapper(gz, newline="") as f:
            write(f, observations(*map(Path, sys.argv[2:])))
    summarize(output)
