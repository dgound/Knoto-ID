"""Repeat C/D disagreements and baseline losses without time spent evaluating prefixes."""
import csv
import io
import json
import shlex
import subprocess as sp
import sys
from pathlib import Path

from summary import rows


def replay(work, panel, bintu, cmake, results, c, d):
    target = cmake / "tests/CMakeFiles/benchmark_r35_holdout.dir"
    flags = [
        x
        for line in (target / "flags.make").read_text().splitlines()
        if line.startswith(("CXX_FLAGS =", "CXX_DEFINES =", "CXX_INCLUDES ="))
        for x in shlex.split(line.split("=", 1)[1])
    ]
    source = Path("tests/protected_passes/Compare.cpp").read_text()
    source = source.replace("if(argc!=6)", "if(argc!=8)").replace(
        "      const auto prepared=Clock::now();",
        """      if (count!=std::stoi(argv[6]) || arm!=argv[7][0]) {
        if(arm=='P') next_rng=random_generator;
        continue;
      }
      const auto prepared=Clock::now();""",
    )
    cpp = work / "Replay.cpp"
    cpp.write_text(source)
    for stage, path in [("C", c), ("D", d)]:
        link = shlex.split((target / "link.txt").read_text())
        obj = work / "Replay.o"
        if stage == "C":
            sp.run([link[0], *flags, "-c", cpp, "-o", obj], check=True)
        for name, replacement in [
            ("BenchmarkR35Holdout", obj),
            ("DoubleBranchedCover", path / "DoubleBranchedCover.o"),
        ]:
            link[
                next(i for i, x in enumerate(link) if x.endswith("/" + name + ".cpp.o"))
            ] = str(replacement)
        link[link.index("-o") + 1] = str(work / ("repeat" + stage))
        sp.run(link, cwd=cmake / "tests", check=True)
    cases = rows(panel / "panel.tsv") + [None] + rows(work / "fresh/panel.tsv")
    with (results / "repeat.csv").open("w") as f:
        writer = csv.writer(f, lineterminator="\n")
        writer.writerow(
            ["curve", "direction", "arm", "repeat", "stage", "status", "poly_s"]
        )
        for i, case in enumerate(cases, 1):
            data = {s: rows(work / s / f"{i}-dbc.tsv") for s in ("base", "C", "D")}
            for j, r in enumerate(data["D"]):
                ok = lambda s: data[s][j]["status"] == "ok"
                if ok("C") == ok("D") and (ok("D") or not ok("base")):
                    continue
                ref = next(
                    v[j]["polynomial"] for v in data.values() if v[j]["status"] == "ok"
                )
                if case:
                    src = (
                        (panel if i <= 120 else work / "fresh") / "panel" / case["name"]
                    )
                    xyz, dirs, seed = src / "input.xyz", src / "dbc.txt", case["seed"]
                else:
                    xyz = bintu / "inputs/chr1190/r950_rep09.xyz"
                    dirs = work / "base/directions.txt"
                    seed = str(
                        json.loads(
                            (
                                bintu / "raw_results/chr1190/r950_rep09_knotoid.json"
                            ).read_text()
                        )["native_seed"]
                    )
                prefix = work / "prefix.txt"
                prefix.write_text(
                    "\n".join(dirs.read_text().splitlines()[: int(r["direction"])])
                    + "\n"
                )
                order = "".join(
                    row["arm"] for row in data["D"][: 2 * int(r["direction"])]
                )
                for k in range(3):
                    for s in "DC" if k % 2 else "CD":
                        reply = sp.check_output(
                            [
                                work / ("repeat" + s),
                                xyz,
                                prefix,
                                "dbc",
                                seed,
                                order,
                                r["direction"],
                                r["arm"],
                            ],
                            text=True,
                            cwd=work,
                            timeout=30,
                        )
                        (t,) = csv.DictReader(io.StringIO(reply), delimiter="\t")
                        assert t["raw"] == r["raw"] and (
                            t["status"] != "ok" or t["polynomial"] == ref
                        )
                        writer.writerow(
                            [
                                i,
                                r["direction"],
                                r["arm"],
                                k + 1,
                                s,
                                t["status"],
                                t["poly_s"],
                            ]
                        )
                        f.flush()


if __name__ == "__main__":
    replay(*(Path(p).resolve() for p in sys.argv[1:]))
