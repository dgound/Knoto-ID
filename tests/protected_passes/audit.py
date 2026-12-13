"""Check the saved classification polynomials in both randomized RIII settings."""
import csv
import json
import shlex
import subprocess as sp
import sys
from pathlib import Path


def build_aux(build, work, target, orig, source, name):
    folder = build / "tests/CMakeFiles" / (target + ".dir")
    link = shlex.split((folder / "link.txt").read_text())
    flags = (folder / "flags.make").read_text()
    args = [
        x
        for line in flags.splitlines()
        if line.startswith(("CXX_FLAGS =", "CXX_DEFINES =", "CXX_INCLUDES ="))
        for x in shlex.split(line.split("=", 1)[1])
    ]
    obj = work / (name + ".o")
    sp.run([link[0], *args, "-c", source, "-o", obj], check=True)
    link[
        next(i for i, x in enumerate(link) if x.endswith("/" + orig + ".cpp.o"))
    ] = str(obj)
    link[link.index("-o") + 1] = str(work / name)
    sp.run(link, cwd=build / "tests", check=True)


def audit(build, work, catalogue, output):
    original = Path("tests/ClassificationPassAudit.cpp").read_text()
    assert original.count("100000,2000") == 3
    source = work / "NoRIII.cpp"
    source.write_text(original.replace("100000,2000", "0,2000"))
    build_aux(
        build,
        work,
        "classification_pass_audit",
        "ClassificationPassAudit",
        source,
        "audit_zero",
    )
    with (output / "catalogue.csv").open("w") as f:
        w = csv.writer(f, lineterminator="\n")
        w.writerow(
            "moves space invariant rows guarded_match direct_match input_sha256".split()
        )
        for moves, exe in [
            (100000, build / "tests/classification_pass_audit"),
            (0, work / "audit_zero"),
        ]:
            dest = work / f"audit_{moves}_results"
            sp.run(
                [
                    sys.executable,
                    "tests/audit_classification_passes.py",
                    catalogue,
                    exe,
                    dest,
                ],
                check=True,
            )
            result = json.loads((dest / "manifest.json").read_text())
            assert result["completed_rows"] == 5016 and not result["failures"]
            for r in result["summary"]:
                w.writerow(
                    [
                        moves,
                        r["space"],
                        r["invariant"],
                        r["rows"],
                        r["selected_match"],
                        r["raw_match"],
                        result["input_sha256"],
                    ]
                )


if __name__ == "__main__":
    build, work, catalogue = (Path(p).resolve() for p in sys.argv[1:])
    work.mkdir(exist_ok=True, parents=True)
    audit(build, work, catalogue, work)
