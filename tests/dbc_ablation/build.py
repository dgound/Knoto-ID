"""Build the four cumulative variants in scratch using production Release flags."""
import shlex
import subprocess as sp
import sys
from pathlib import Path


def build(cmake, dest, level):
    assert level in range(1, 5)
    dest.mkdir(parents=True, exist_ok=True)
    target = cmake / "tests/CMakeFiles/benchmark_r35_holdout.dir"
    flags = [
        x
        for line in (target / "flags.make").read_text().splitlines()
        if line.startswith(("CXX_FLAGS =", "CXX_DEFINES =", "CXX_INCLUDES ="))
        for x in shlex.split(line.split("=", 1)[1])
    ]
    link = shlex.split((target / "link.txt").read_text())
    assert "-O3" in flags and "-DNDEBUG" in flags
    header = Path("src/AnnularFrontier.hh").read_text()
    for stage, name in enumerate(("more_orders", "compact"), 2):
        if level < stage:
            header = header.replace(
                f"constexpr bool {name}=true;", f"constexpr bool {name}=false;"
            )
    (dest / "AnnularFrontier.hh").write_text(header)
    if level == 4:
        # The rejected policy is kept solely for reproducing the ablation.
        patch = Path(__file__).with_name("stage_d.patch").resolve()
        sp.run(["patch", "-s", "-i", patch, "AnnularFrontier.hh"], cwd=dest, check=True)
    source = dest / "DoubleBranchedCover.cpp"
    source.write_bytes(Path("src/DoubleBranchedCover.cpp").read_bytes())
    for src, old in [
        (source, "DoubleBranchedCover"),
        (Path("tests/protected_passes/Compare.cpp"), "BenchmarkR35Holdout"),
    ]:
        obj = dest / (old + ".o")
        sp.run([link[0], *flags, "-c", src, "-o", obj], check=True)
        link[
            next(i for i, x in enumerate(link) if x.endswith("/" + old + ".cpp.o"))
        ] = str(obj)
    link[link.index("-o") + 1] = str(dest / "compare")
    sp.run(link, cwd=cmake / "tests", check=True)


if __name__ == "__main__":
    build(Path(sys.argv[1]).resolve(), Path(sys.argv[2]).resolve(), int(sys.argv[3]))
