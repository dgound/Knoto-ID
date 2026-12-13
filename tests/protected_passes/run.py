"""Use Release benchmark_r35_holdout link flags to replay matched directions."""
import csv
import hashlib
import json
import random
import shlex
import subprocess as sp
import sys
from pathlib import Path


def rows(path):
    with path.open() as f:
        return list(csv.DictReader(f, delimiter="\t"))


def build(cmake, out):
    t = cmake / "tests/CMakeFiles/benchmark_r35_holdout.dir"
    args = shlex.split((t / "link.txt").read_text())
    opts = [
        word
        for s in (t / "flags.make").read_text().splitlines()
        if s.startswith(("CXX_FLAGS =", "CXX_DEFINES =", "CXX_INCLUDES ="))
        for word in shlex.split(s.split("=", 1)[1])
    ]
    assert "-O3" in opts and "-DNDEBUG" in opts
    obj = out / "Compare.o"
    sp.run(
        [args[0], *opts, "-c", Path(__file__).with_name("Compare.cpp"), "-o", obj],
        check=True,
    )
    args[
        next(i for i, x in enumerate(args) if x.endswith("/BenchmarkR35Holdout.cpp.o"))
    ] = str(obj)
    args[args.index("-o") + 1] = str(out / "compare")
    sp.run(args, cwd=cmake / "tests", check=True)


def replay(cmake, panel, bintu, out, label, unseen=None):
    assert label in ("base", "new")
    folder = out / label
    folder.mkdir(parents=True, exist_ok=True)
    if not (folder / "compare").exists():
        build(cmake, folder)
    cases = list(enumerate(rows(panel / "panel.tsv"), 1))
    assert len(cases) == 120
    rng = random.Random(3159107)
    rng.shuffle(cases)
    extra = folder / "chr1190"
    extra.mkdir(exist_ok=True)
    (extra / "input.xyz").write_bytes(
        (bintu / "inputs/chr1190/r950_rep09.xyz").read_bytes()
    )
    directions = (
        (bintu / "inputs/projections_100_weighted.txt").read_text().splitlines()
    )
    (extra / "directions.txt").write_text(
        "".join(" ".join(l.split()[:3]) + "\n" for l in directions)
    )
    seed = json.loads(
        (bintu / "raw_results/chr1190/r950_rep09_knotoid.json").read_text()
    )["native_seed"]
    cases.append((121, dict(name="chr1190", group="chr1190", seed=str(seed))))
    if unseen:
        extra_cases = list(enumerate(rows(unseen / "panel.tsv"), 122))
        assert len(extra_cases) == 48
        random.Random(81735249).shuffle(extra_cases)
        cases.extend(extra_cases)
    for index, (i, case) in enumerate(cases):
        source = extra
        if i != 121:
            source = (panel if i <= 120 else unseen) / "panel" / case["name"]
            for file, key in [
                ("input.xyz", "xyz_sha256"),
                ("directions.txt", "directions_sha256"),
            ]:
                assert (
                    hashlib.sha256((source / file).read_bytes()).hexdigest()
                    == case[key]
                )
        modes = (
            ["planar", "sphere", "dbc", "rays"]
            if i <= 120
            else ["planar", "sphere", "dbc"]
        )
        rng.shuffle(modes)
        for mode in modes:
            dirs = source / (
                "directions.txt"
                if mode in ["planar", "sphere"] or i == 121
                else mode + ".txt"
            )
            lines = dirs.read_text().splitlines()
            if dirs.name != "directions.txt":
                assert lines == (source / "directions.txt").read_text().splitlines()[:2]
            n = len(lines)
            assert n == (
                100
                if i == 121
                else (int(case["directions"]) if mode in ("planar", "sphere") else 2)
            )
            order = "".join(rng.choice(("PGGP", "GPPG")) for _ in range(n // 2))
            if label != "base":
                order = order.translate(str.maketrans("GP", "PG"))
            dest = folder / f"{i}-{mode}.tsv"
            if not dest.exists():
                tmp = dest.with_suffix(".partial")
                with tmp.open("w") as f:
                    sp.run(
                        [
                            folder / "compare",
                            source / "input.xyz",
                            dirs,
                            mode,
                            case["seed"],
                            order,
                        ],
                        cwd=folder,
                        check=True,
                        stdout=f,
                        timeout=3 * n + 30,
                    )
                tmp.rename(dest)
            obs = rows(dest)
            assert len(obs) == 2 * n and "".join(r["arm"] for r in obs) == order
            if label != "base":
                ref = rows(out / "base" / dest.name)
                for k in range(0, len(obs), 2):
                    assert (
                        len(
                            {
                                r["polynomial"]
                                for r in obs[k : k + 2] + ref[k : k + 2]
                                if r["status"] == "ok"
                            }
                        )
                        <= 1
                    ), (i, mode, k // 2 + 1)
            print(
                index + 1,
                i,
                case["group"],
                mode,
                *(
                    v
                    + "=%d/%.3f"
                    % (
                        sum(r["status"] != "ok" for r in obs if r["arm"] == v),
                        sum(float(r["poly_s"]) for r in obs if r["arm"] == v),
                    )
                    for v in "PG"
                ),
                flush=True,
            )


if __name__ == "__main__":
    replay(
        *[Path(arg).resolve() for arg in sys.argv[1:5]],
        sys.argv[5],
        Path(sys.argv[6]).resolve() if len(sys.argv) > 6 else None,
    )
