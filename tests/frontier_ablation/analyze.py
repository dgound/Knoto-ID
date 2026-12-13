"""Export anonymous paired results. Rebuild summaries from the export alone."""
import collections
import csv
import gzip
import hashlib
import io
import os
import sys
from pathlib import Path

os.environ["OPENBLAS_NUM_THREADS"] = "1"
os.environ["OMP_NUM_THREADS"] = "1"
os.environ["VECLIB_MAXIMUM_THREADS"] = "1"
import numpy as np
from replay import rows

OPEN = ["planar", "sphere"]
ARMS = {"planar": "ABGCDFE", "sphere": "ABGCDFE", "dbc": "ABE", "rays": "AE"}
# Vary one component at a time and also compare to the two structural baselines.
PAIRS = ["AB", "BG", "GC", "BC", "CD", "DE", "CF", "FE", "BE", "AE", "GE"]


def export(work, output, partial=False):
    records = []
    panel = rows(work / "panel.tsv")
    assert len({c["xyz_sha256"] for c in panel}) == len(panel)
    assert len({c["directions_sha256"] for c in panel}) == len(panel)
    for i, case in enumerate(panel, 1):
        base = work / "panel" / case["name"]
        for mode, variants in ARMS.items():
            if partial:
                variants = variants.replace("G", "")
            files = {v: base / f"{mode}-{v}.tsv" for v in variants}
            if partial and not all(f.exists() for f in files.values()):
                continue
            table = {v: rows(f) for v, f in files.items()}
            n = int(case["directions"]) if mode in OPEN else 2
            assert all(len(t) == n for t in table.values())
            for k in range(n):
                values = {v: table[v][k] for v in variants}
                polynomials = {r["polynomial"] for r in values.values() if r["status"] == "ok"}
                assert len(polynomials) <= 1, (i, mode, k + 1)
                assert len({r["adaptive"] for r in values.values()}) == 1
                # Structural selection should leave exactly the same diagram.
                fixed = "ABG" if mode in OPEN else variants
                assert len({r["gauss"] for v, r in values.items() if v in fixed}) == 1
                for v, r in values.items():
                    assert int(r["direction"]) == k + 1
                    assert bool(r["polynomial"].strip()) == (r["status"] == "ok")
                    assert r["status"] in ["ok", "timeout", "dbc_limit", "limit"]
                    digest = (
                        hashlib.sha256(r["polynomial"].encode()).hexdigest()
                        if r["status"] == "ok"
                        else ""
                    )
                    records.append(
                        [
                            i,
                            case["group"],
                            case["vertices"],
                            mode,
                            k + 1,
                            r["adaptive"],
                            v,
                            r["crossings"],
                            r["status"],
                            r["prepare_s"],
                            r["poly_s"],
                            digest,
                        ]
                    )
    if not partial:
        assert len(records) == 18672, len(records)
    with gzip.GzipFile(str(output / "paired.csv.gz"), "wb", mtime=0) as z, io.TextIOWrapper(
        z, newline=""
    ) as f:
        w = csv.writer(f)
        w.writerow(
            "curve group vertices mode direction eligible variant crossings status prepare_s poly_s polynomial_sha256".split()
        )
        w.writerows(records)


def data(output):
    table = collections.defaultdict(dict)
    with gzip.open(output / "paired.csv.gz", "rt") as src:
        for row in csv.DictReader(src):
            key = (
                row["group"],
                int(row["curve"]),
                row["mode"],
                int(row["direction"]),
                int(row["eligible"]),
            )
            assert row["variant"] not in table[key]
            table[key][row["variant"]] = row
    for key, vals in table.items():
        assert len({x["polynomial_sha256"] for x in vals.values() if x["status"] == "ok"}) <= 1
    return table


def write(output, name, items):
    with (output / (name + ".csv")).open("w", newline="") as f:
        w = csv.DictWriter(f, fieldnames=items[0].keys(), lineterminator="\n")
        w.writeheader()
        for row in items:
            w.writerow(
                {
                    k: round(float(x), 8) if isinstance(x, (float, np.floating)) else x
                    for k, x in row.items()
                }
            )


def summarize(output, partial=False):
    table = data(output)
    summary = []
    pairs = []
    rng = np.random.default_rng(662601)
    scopes = {
        "open": lambda g, e: g != "",
        "fresh": lambda g, e: g != "bintu",
        "eligible": lambda g, e: e,
        "ineligible": lambda g, e: not e,
        "cubes": lambda g, e: g.startswith("cube"),
        "other": lambda g, e: g in ("su", "sal", "arsuaga"),
    }
    for group in sorted({k[0] for k in table}):
        scopes[group] = lambda g, e, b=group: g == b
    for scope, keep in scopes.items():
        for mode in ["both", "planar", "sphere", "dbc", "rays"]:
            if mode in ["dbc", "rays"] and scope in ["eligible", "ineligible"]:
                continue
            obs = [
                (k, v)
                for k, v in table.items()
                if keep(k[0], k[4]) and (k[2] in OPEN if mode == "both" else k[2] == mode)
            ]
            if not obs:
                continue
            labels = list(obs[0][1])
            if scope == "open" and mode in ["both", "dbc", "rays"]:
                counts = collections.Counter(
                    sum(x["status"] == "ok" for x in v.values()) for k, v in obs
                )
                print(mode, "numbers of matching completions", sorted(counts.items()))
            curves = sorted({(k[0], k[1]) for k, v in obs})
            cmap = {c: i for i, c in enumerate(curves)}
            ix = np.array([cmap[k[:2]] for k, v in obs])
            # Retain an entire curve including both surfaces. Keep family
            # sizes and the two independent synthetic strata fixed.
            sizes = collections.Counter(g for g, i in curves)
            weights = np.hstack(
                [
                    rng.multinomial(n, [1 / n] * n, size=500 if partial else 10000)
                    for n in sizes.values()
                ]
            ).astype(float)
            ok = {v: np.array([r[v]["status"] == "ok" for k, r in obs]) for v in labels}
            all_ok = np.logical_and.reduce(list(ok.values()))
            t = {v: np.array([float(r[v]["poly_s"]) for k, r in obs]) for v in labels}
            for v in labels:
                status = collections.Counter(r[v]["status"] for k, r in obs)
                summary.append(
                    dict(
                        scope="all" if scope == "open" else scope,
                        mode=mode,
                        variant=v,
                        curves=len(curves),
                        n=len(obs),
                        eligible=sum(k[4] for k, r in obs),
                        ok=status["ok"],
                        timeouts=status["timeout"],
                        limits=status["limit"],
                        dbc_limits=status["dbc_limit"],
                        prepare_s=sum(float(r[v]["prepare_s"]) for k, r in obs),
                        poly_s=t[v].sum(),
                        median_ms=np.median(t[v]) * 1000,
                        p95_ms=np.percentile(t[v], 95) * 1000,
                        p99_ms=np.percentile(t[v], 99) * 1000,
                        common_n=all_ok.sum(),
                        common_s=t[v][all_ok].sum(),
                    )
                )

            def totals(x):
                return np.bincount(ix, x, minlength=len(curves))

            for a, b in PAIRS:
                if a not in labels or b not in labels:
                    continue
                shared = ok[a] & ok[b]
                x, y = totals(t[a]), totals(t[b])
                sx, sy = totals(t[a] * shared), totals(t[b] * shared)
                gain = totals(ok[b].astype(float) - ok[a])

                def ratio(x, y):
                    return 100 * (1 - y / x) if x else float("nan")

                def ci(x, y):
                    lhs = weights @ x
                    if not np.any(lhs):
                        return [float("nan")] * 2
                    return np.percentile(
                        100 * (1 - (weights @ y)[lhs > 0] / lhs[lhs > 0]), [2.5, 97.5]
                    )

                lo, hi = ci(x, y)
                slo, shi = ci(sx, sy)
                nlo, nhi = np.percentile(weights @ gain, [2.5, 97.5])
                pairs.append(
                    dict(
                        scope="all" if scope == "open" else scope,
                        mode=mode,
                        base=a,
                        test=b,
                        curves=len(curves),
                        n=len(obs),
                        new=(~ok[a] & ok[b]).sum(),
                        lost=(ok[a] & ~ok[b]).sum(),
                        net=gain.sum(),
                        net_lo=nlo,
                        net_hi=nhi,
                        base_s=x.sum(),
                        test_s=y.sum(),
                        saving_pct=ratio(x.sum(), y.sum()),
                        lo=lo,
                        hi=hi,
                        shared_n=shared.sum(),
                        shared_base_s=sx.sum(),
                        shared_test_s=sy.sum(),
                        shared_saving_pct=ratio(sx.sum(), sy.sum()),
                        shared_lo=slo,
                        shared_hi=shi,
                        faster_curves=(y < x).sum(),
                        shared_faster_curves=(sy < sx).sum(),
                    )
                )
    write(output, "summary", summary)
    write(output, "pairs", pairs)
    for row in pairs:
        if row["scope"] == "all" and row["mode"] in ("both", "rays", "dbc"):
            print(
                "{mode} {base}->{test} {base_s:.3f} {test_s:.3f} +{new} -{lost} {saving_pct:.1f}% [{lo:.1f},{hi:.1f}] shared {shared_saving_pct:.1f}% [{shared_lo:.1f},{shared_hi:.1f}]".format(
                    **row
                )
            )


if __name__ == "__main__":
    output = Path(sys.argv[1])
    output.mkdir(exist_ok=True)
    partial = "--partial" in sys.argv
    if len(sys.argv) > 2:
        export(Path(sys.argv[2]), output, partial)
    summarize(output, partial)
