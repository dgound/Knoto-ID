"""Secondary dense arithmetic verification of all discordant completions."""
from pathlib import Path
import sys
import csv
from summary import STAGES
from run import rows
from recheck import alternative


def verify(work, checker, dest):
    with dest.open("w") as f:
        w = csv.writer(f, lineterminator="\n")
        w.writerow(["curve", "direction", "arm", "source", "beam", "result"])
        for i in range(1, 170):
            data = {s: rows(work / s / f"{i}-dbc.tsv") for s in STAGES}
            for j, base in enumerate(data["base"]):
                obs = [data[s][j] for s in STAGES]
                assert all(
                    r["arm"] == base["arm"] and r["direction"] == base["direction"]
                    for r in obs
                )
                values = {r["polynomial"] for r in obs}
                if len(values) == 1:
                    continue
                values.remove("")
                assert len(values) == 1
                ref = values.pop()
                checked = set()
                success = False
                for s in ("base", "D", "C", "B", "A"):
                    r = data[s][j]
                    if r["gauss"] in checked:
                        continue
                    checked.add(r["gauss"])
                    for beam in (-128, 128, 32, 0, -32):
                        result = alternative(checker, "dbc", r["gauss"], ref, beam)
                        w.writerow([i, base["direction"], base["arm"], s, beam, result])
                        f.flush()
                        if result == "match":
                            success = True
                            break
                    if success:
                        break
                if not success:
                    print("Unresolved", i, base["direction"], base["arm"], flush=True)


if __name__ == "__main__":
    verify(*(Path(p).resolve() for p in sys.argv[1:]))
