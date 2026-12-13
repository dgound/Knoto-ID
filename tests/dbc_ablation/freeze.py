"""Disjoint Su copies and independent synthetic draws, before any projection."""
from pathlib import Path
import sys

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "staged_passes"))
from holdout import sample, rows


def freeze(work, panel, su):
    excluded = sample(work / "prior", panel, su)
    sample(work / "fresh", panel, su, seed=50943127, exclude=excluded)
    hashes = lambda d: {r["xyz_sha256"] for r in rows(d / "panel.tsv")}
    assert hashes(work / "fresh").isdisjoint(hashes(work / "prior") | hashes(panel))


if __name__ == "__main__":
    freeze(*(Path(p) for p in sys.argv[1:]))
