#!/usr/bin/env python3
"""Audit pass-move evaluations against stored, read-only catalogue polynomials."""
import argparse
import collections
import csv
import hashlib
import json
import re
import subprocess
import time
from pathlib import Path

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("catalogue_dir", type=Path)
parser.add_argument("binary", type=Path)
parser.add_argument("output_dir", type=Path)
parser.add_argument("--prepare-only", action="store_true")
args = parser.parse_args()
args.output_dir.mkdir(parents=True, exist_ok=True)
manifest = dict(reference="Stored catalogue polynomials; non-pass polynomials are not recomputed.",
                seed=1, random_RIII=100000, unsuccessful_RIII=2000, polynomial_method="frontier",
                polynomial_timeout_seconds=10, sources=[], binary=str(args.binary.resolve()),
                binary_sha256=hashlib.sha256(args.binary.read_bytes()).hexdigest())
manifest["reference_conventions"] = dict(primary="identity", supplemental_closures="A -> A^(-1)",
    diagnostic="Stored spherical 3_1 arrow is A^4+A^12-A^16; stored closures use its A-inverse. "
               "A one-off no-pass closed 3_1 evaluation confirmed Knoto-ID agrees with the arrow convention. "
               "Stored closure source: knotoid_classification_code/tools/unresolved_obstructions/signed_height.py, normalized_bracket.")
rows, pilot = [], []
for filename, keys in (("planar-through-5.json", ("loop_arrow", "dbc", "over_closure", "under_closure")),
                       ("spherical-through-6.json", ("arrow", "over_closure", "under_closure"))):
    path = args.catalogue_dir / filename
    payload = path.read_bytes()
    records = json.loads(payload)["records"]
    manifest["sources"].append(dict(path=str(path.resolve()), sha256=hashlib.sha256(payload).hexdigest(), records=len(records)))
    for index, record in enumerate(records):
        gauss = record["gauss"]
        code = " ".join(map(str, gauss["visits"])) + " " + gauss["signs"]
        for key in keys:
            expected = record["invariants"][key]["value"]
            if not isinstance(expected, str) or not expected.strip():
                raise ValueError(f"Missing stored reference for {filename} {record['id']} {key}")
            closure = key in ("over_closure", "under_closure")
            engine_expected = re.sub(r"A(?:\^\(?(-?\d+)\)?)?",
                                     lambda m: f"A^({-int(m[1] or 1)})", expected) if closure else expected
            row = (record["space"], record["id"], key,
                   code + (" " + " ".join(map(str, gauss["exterior"])) if key in ("loop_arrow", "dbc") else ""),
                   expected, engine_expected, "invert_A" if closure else "identity")
            if any("\t" in field or "\n" in field for field in row):
                raise ValueError("Unexpected multiline catalogue field")
            rows.append(row)
            if index < 2:
                pilot.append(row)
for filename, entries in (("inputs.tsv", rows), ("pilot.tsv", pilot)):
    with (args.output_dir / filename).open("w") as stream:
        stream.write("space\tid\tinvariant\tgauss\texpected\texpected_engine\treference_convention\n")
        for row in entries:
            stream.write("\t".join(row)+"\n")
manifest["invariant_rows"] = len(rows)
manifest["input_sha256"] = hashlib.sha256((args.output_dir / "inputs.tsv").read_bytes()).hexdigest()
(args.output_dir / "manifest.json").write_text(json.dumps(manifest, indent=2)+"\n")
if args.prepare_only:
    print(f"Prepared {len(rows)} stored-reference comparisons; {len(pilot)} pilot rows")
    raise SystemExit(0)
started = time.monotonic()
with (args.output_dir / "run.log").open("w") as log:
    process = subprocess.run([str(args.binary.resolve()), str(args.output_dir / "inputs.tsv"),
                              str(args.output_dir / "results.tsv")], stdout=log, stderr=log)
manifest["elapsed_seconds"] = time.monotonic()-started
manifest["returncode"] = process.returncode
for source in manifest["sources"]:
    source["unchanged"] = hashlib.sha256(Path(source["path"]).read_bytes()).hexdigest() == source["sha256"]
    assert source["unchanged"], "Source catalogue changed during audit"
results = list(csv.DictReader((args.output_dir / "results.tsv").open(), delimiter="\t"))
summary = collections.defaultdict(collections.Counter)
failures = []
for row in results:
    counts = summary[(row["space"], row["invariant"])]
    counts["rows"] += 1
    for variant in ("selected", "raw"):
        counts[variant+"_"+row[variant+"_status"]] += 1
        counts[variant+"_diagram_changed"] += int(row[variant+"_changed"])
        counts[variant+"_crossings_reduced"] += int(row[variant+"_crossings"]) < int(row["initial"])
        counts[variant+"_literal_"+row[variant+"_literal_status"]] += 1
    counts["kept_candidate"] += int(row["selected_candidate"])
    if row["selected_status"] != "match" or row["raw_status"] != "match":
        failures.append(row)
manifest["completed_rows"] = len(results)
manifest["summary"] = [dict(space=key[0], invariant=key[1], **value) for key, value in summary.items()]
manifest["failures"] = failures
(args.output_dir / "manifest.json").write_text(json.dumps(manifest, indent=2)+"\n")
print(json.dumps(manifest["summary"], indent=2))
print(f"Completed {len(results)}/{len(rows)}; failures {len(failures)}; {manifest['elapsed_seconds']:.2f}s")
raise SystemExit(0 if len(results) == len(rows) and not failures and process.returncode == 0 else 1)
