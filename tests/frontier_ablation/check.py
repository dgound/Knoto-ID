"""Cross-check the catalogue and projections with only one successful solver."""
import csv
import json
import os
import shlex
import shutil
import subprocess as sp
import sys
from pathlib import Path

from build import replace, variant
from replay import rows


def binaries(work, cmake):
    base = cmake / "tests"
    flags = shlex.split(
        (base / "CMakeFiles/classification_pass_audit.dir/link.txt").read_text()
    )
    compiler = flags[0]
    settings = (cmake / "src/CMakeFiles/polynomialinvariant_objects.dir/flags.make").read_text()
    options = shlex.split(settings.split("CXX_FLAGS = ")[1].splitlines()[0])
    boost = next(
        x.split("=", 1)[1]
        for x in (cmake / "CMakeCache.txt").read_text().splitlines()
        if x.startswith("Boost_INCLUDE_DIR:")
    )
    for v in "ABEV":
        root = work / v
        out = root / ("check" if v == "V" else "audit")
        if out.exists():
            continue
        if v == "E":
            shutil.copy2(base / "classification_pass_audit", out)
            continue
        link = flags[:]

        def unit(name, path):
            i = next(i for i, x in enumerate(link) if x.endswith("/" + name + ".cpp.o"))
            link[i] = str(path)

        if v == "V":
            root.mkdir(exist_ok=True)
            src = root / "src"
            shutil.copytree("src", src, dirs_exist_ok=True)
            variant(src, "A")
            replace(
                src / "DecoratedFrontier.hh",
                "    sweep.advance(crossings,arrow,marked_arcs,max_states,max_coefficients,deadline,",
                """    const int beam=std::getenv("VERIFY_BEAM") ? std::atoi(std::getenv("VERIFY_BEAM")) : 32;
    if(beam) sweep.use_separator_order(crossings,deadline,std::abs(beam));
    if(beam<0) { std::reverse(sweep.remaining.begin(),sweep.remaining.end()); sweep.ordered=true; }
    sweep.advance(crossings,arrow,marked_arcs,3*max_states,3*max_coefficients,deadline,""",
            )
            for name in [
                "PolynomialInvariant",
                "DoubleBranchedCover",
                "ClassificationPassAudit",
            ]:
                source = (
                    src / (name + ".cpp")
                    if name != "ClassificationPassAudit"
                    else Path(__file__).resolve().with_name("verify.cpp")
                )
                obj = root / (name + ".o")
                sp.run(
                    [
                        compiler,
                        *options,
                        "-Isrc",
                        "-I" + str(cmake),
                        "-isystem",
                        boost,
                        "-c",
                        str(source),
                        "-o",
                        str(obj),
                    ],
                    cwd=root,
                    check=True,
                )
                unit(name, obj)
        else:
            for name in ["PolynomialInvariant", "DoubleBranchedCover"]:
                unit(name, root / (name + ".o"))
        link[link.index("-o") + 1] = str(out)
        sp.run(link, cwd=base, check=True)


def catalogue(work, data, output):
    with (output / "catalogue.csv").open("w") as f:
        w = csv.writer(f, lineterminator="\n")
        w.writerow(
            [
                "variant",
                "space",
                "invariant",
                "rows",
                "selected_match",
                "raw_match",
                "input_sha256",
            ]
        )
        for v in "ABE":
            folder = work / v / "catalogue"
            sp.run(
                [
                    sys.executable,
                    "tests/audit_classification_passes.py",
                    data,
                    work / v / "audit",
                    folder,
                ],
                check=True,
            )
            info = json.loads((folder / "manifest.json").read_text())
            for row in info["summary"]:
                w.writerow(
                    [
                        v,
                        row["space"],
                        row["invariant"],
                        row["rows"],
                        row["selected_match"],
                        row["raw_match"],
                        info["input_sha256"],
                    ]
                )


def verify(work, output):
    with (output / "verification.csv").open("w") as f:
        w = csv.writer(f, lineterminator="\n")
        w.writerow("curve mode direction successes source beam status".split())
        for i, case in enumerate(rows(work / "panel.tsv"), 1):
            folder = work / "panel" / case["name"]
            for mode, variants in [
                ("dbc", "EBA"),
                ("planar", "EFDCGBA"),
                ("sphere", "EFDCGBA"),
            ]:
                table = {v: rows(folder / f"{mode}-{v}.tsv") for v in variants}
                for k in range(len(table["E"])):
                    ok = [v for v in variants if table[v][k]["status"] == "ok"]
                    if not ok:
                        continue
                    if (
                        len(ok) > 1
                        and not (mode == "dbc" and "A" not in ok)
                        and not (mode != "dbc" and ("E" in ok) != ("F" in ok))
                    ):
                        continue
                    ref = table[ok[0]][k]
                    for beam in [32, 128, 0, -128]:
                        line = mode + "\t" + ref["gauss"] + "\n"
                        result = sp.run(
                            [work / "V/check"],
                            env=dict(os.environ, VERIFY_BEAM=str(beam)),
                            input=line,
                            capture_output=True,
                            text=True,
                            timeout=15,
                            check=True,
                        )
                        status, poly = result.stdout.rstrip("\n").split("\t")
                        if status == "ok":
                            assert poly == ref["polynomial"], (i, k + 1, mode, beam)
                            break
                        assert status in ("limit", "timeout")
                    w.writerow([i, mode, k + 1, len(ok), ok[0], beam, status])
                    f.flush()


if __name__ == "__main__":
    work, cmake, data, output = map(lambda x: Path(x).resolve(), sys.argv[1:])
    output.mkdir(exist_ok=True)
    binaries(work, cmake)
    catalogue(work, data, output)
    verify(work, output)
