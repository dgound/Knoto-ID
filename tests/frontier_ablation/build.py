"""Create disposable release ablations of Knoto-ID 136b7af, outside the checkout."""
import shutil
import subprocess as sp
import sys
from pathlib import Path


def replace(f, old, new):
    s = f.read_text()
    if s.count(old) != 1:
        raise ValueError(str(f) + " missing unique " + old[:80])
    f.write_text(s.replace(old, new))


def variant(src, v):
    cpp = src / "PolynomialInvariant.cpp"
    front = src / "DecoratedFrontier.hh"
    if v == "A":
        # Hold smoothing, hashing, winding groups and ordering fixed. Use int keys
        # and dense arbitrary-precision coefficient slots including parity holes.
        f = src / "DecoratedLaurent.hh"
        f.write_text(
            """#pragma once
#include "IntegerLaurent.hh"
namespace decorated_frontier_detail {
struct Laurent: IntegerLaurent {
  Laurent()=default;
  explicit Laurent(int c):IntegerLaurent(c) {}
  std::size_t size() const { return coefficients.size(); }
  const IntegerLaurent& dense() const { return *this; }
  void multiply_delta() { IntegerLaurent::multiply_delta(1); }
};
}
"""
        )
        replace(
            front,
            """  if(crossings.size()<=packed_crossing_limit+(cyclic ? 0 : 2))
    return run(PackedSweep(crossings,cyclic,deadline));""",
            "",
        )
    if v in "AB":
        # Preserve the exact preparation pipeline and the harness eligibility
        # indicator. Evaluate just the structural incumbent, without probes.
        replace(
            cpp,
            "  if(!pending())\n    {\n      PolynomialInvariant engine(",
            """  // Always use structural selection.
  {
      PolynomialInvariant engine(""",
        )
    if v == "G":
        # Preserve effective endpoint ordering for the structural winner only.
        replace(
            cpp,
            "  vector<Trial> trials;",
            "  alternatives.assign(1,diagram);\n  vector<Trial> trials;",
        )
        s = cpp.read_text()
        i = s.index("  rank();\n  for(auto* t:queue)", s.index("  auto rank=[&]()"))
        j = s.index("  for(auto* t:queue)\n    if(t->sweep && advance(*t,unlimited))", i)
        cpp.write_text(s[:i] + s[j:])
    if v in "ABCDG":
        # No generic or adaptive retries.
        s = front.read_text()
        i = s.index("    try\n", s.index("  auto run=[&](auto&& sweep)"))
        j = s.index("    return sweep.finish(cyclic);", i)
        front.write_text(
            s[:i]
            + """    sweep.advance(crossings,arrow,marked_arcs,max_states,max_coefficients,deadline,
                  statistics,unlimited);
"""
            + s[j:]
        )
        s = cpp.read_text()
        i = s.index("  // At this point every candidate exceeded")
        j = s.index("  // Retry only after the entire adaptive", i)
        cpp.write_text(s[:i] + s[j:])
    if v in "CF":
        # Two fixed probe rounds, as in bce94e4. Same live checkpoints and
        # total memory limits as the full scheduler, no trend or intervention.
        replace(
            cpp,
            "        t.priority=s.estimate(e.crossings,stats.transitions);",
            """        const double left=s.remaining.size();
        t.priority=(stats.transitions/(s.steps-left)+s.current_states)*left*std::sqrt(s.work);""",
        )
        s = cpp.read_text()
        i = s.index("  rank();\n  for(auto* t:queue)", s.index("  auto rank=[&]()"))
        j = s.index("  for(auto* t:queue)\n    if(t->sweep && advance(*t,unlimited))", i)
        cpp.write_text(
            s[:i]
            + """  for(size_t stop:{short_probe,long_probe})
    {
      rank();
      for(auto* t:queue)
        if(advance(*t,stop)) return result;
    }
  rank();
"""
            + s[j:]
        )


def build(work, cmake):
    # All builds share identical geometry, polynomial output and RNG objects.
    if not (cmake / "CMakeCache.txt").is_file():
        raise ValueError("Expected a CMake Release build using Unix Makefiles")
    objs = cmake / "src/CMakeFiles"
    exe = cmake / "tests/benchmark_r35_holdout"
    if not exe.exists():
        raise ValueError("Build benchmark_r35_holdout in Release first")
    link = (cmake / "tests/CMakeFiles/benchmark_r35_holdout.dir/link.txt").read_text()
    import shlex

    flags = shlex.split(link)
    cmds = {
        o: shlex.split(
            (objs / (o + "_objects.dir/flags.make"))
            .read_text()
            .split("CXX_FLAGS = ")[1]
            .splitlines()[0]
        )
        for o in ["polynomialinvariant", "doublebranchedcover"]
    }
    cache = (cmake / "CMakeCache.txt").read_text()
    if "CMAKE_BUILD_TYPE:STRING=Release" not in cache:
        raise ValueError("All arms require a Release build")
    boost = next(
        x.split("=", 1)[1] for x in cache.splitlines() if x.startswith("Boost_INCLUDE_DIR:")
    )
    for v in "EBCDFAG":
        root = work / v
        root.mkdir(parents=True, exist_ok=True)
        if (root / "run").exists():
            continue
        src = root / "src"
        shutil.copytree("src", src, dirs_exist_ok=True)
        variant(src, v)
        if v == "E":
            shutil.copy2(exe, root / "run")
            continue
        args = flags[:]
        for name, unit in [
            ("polynomialinvariant", "PolynomialInvariant"),
            ("doublebranchedcover", "DoubleBranchedCover"),
        ]:
            out = root / (unit + ".o")
            if unit == "DoubleBranchedCover" and v in "CDG":
                out = work / "B" / out.name
            if unit == "DoubleBranchedCover" and v == "F":
                continue
            if not out.exists():
                sp.run(
                    [
                        flags[0],
                        *cmds[name],
                        "-Isrc",
                        "-I" + str(cmake),
                        "-isystem",
                        boost,
                        "-c",
                        "src/" + unit + ".cpp",
                        "-o",
                        str(out),
                    ],
                    cwd=root,
                    check=True,
                )
            pos = next(i for i, f in enumerate(args) if f.endswith("/" + unit + ".cpp.o"))
            args[pos] = str(out)
        args[args.index("-o") + 1] = str(root / "run")
        sp.run(args, cwd=cmake / "tests", check=True)
        print("built", v, flush=True)


if __name__ == "__main__":
    build(*[Path(x).resolve() for x in sys.argv[1:]])
