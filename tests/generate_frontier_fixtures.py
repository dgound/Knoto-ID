#!/usr/bin/env python3
"""Generate reproducible knot diagrams from closed braid words (no dependencies)."""
import argparse
import json
import random
from pathlib import Path


def braid_pd(strands, word, open_curve=False):
    # Geometric crossing ports: NW=0, NE=1, SW=2, SE=3. All strands run down.
    tips = [None] * strands
    first = [None] * strands
    next_input = {}
    for crossing, generator in enumerate(word):
        slot = abs(generator) - 1
        if not 0 <= slot < strands - 1:
            raise ValueError("Invalid braid generator")
        for position, port in [(slot, 0), (slot + 1, 1)]:
            incoming = (crossing, port)
            if tips[position] is None:
                first[position] = incoming
            else:
                next_input[tips[position]] = incoming
        tips[slot], tips[slot + 1] = (crossing, 2), (crossing, 3)
    if None in tips:
        raise ValueError("Unused braid strand")
    for position in range(strands):
        next_input[tips[position]] = first[position]
    previous_output = {incoming: outgoing for outgoing, incoming in next_input.items()}
    labels = {}
    start = current = (0, 0)
    for arc in range(2 * len(word)):
        if current in labels:
            raise ValueError("The braid closure has more than one component")
        labels[current] = arc
        labels[previous_output[current]] = arc
        crossing, port = current
        current = next_input[(crossing, 3 if port == 0 else 2)]
    if current != start:
        raise ValueError("Invalid closure traversal")
    if open_curve:
        labels[previous_output[start]] = 2 * len(word)
    rows = []
    for crossing, generator in enumerate(word):
        # Counterclockwise from the incoming under-strand, matching Knoto-ID.
        ports = (1, 0, 2, 3) if generator > 0 else (0, 2, 3, 1)
        rows.append("X[" + ",".join(str(labels[crossing, port]) for port in ports) + "]")
    return "PD[" + ",".join(rows) + "];"


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    args.output.mkdir(parents=True, exist_ok=True)
    manifest = []
    for repeats in (2, 5, 10, 16, 25, 50):
        word = [1, -2] * repeats
        for opened in (False, True):
            name = f"weaving_{len(word)}_{'open' if opened else 'closed'}.pd"
            (args.output / name).write_text(braid_pd(3, word, opened) + "\n")
            manifest.append({"file": name, "strands": 3, "word": word, "open": opened})
    for summands in (1, 3, 6, 10, 20, 40):
        word = [strand for strand in range(1, summands + 1) for _ in range(3)]
        name = f"trefoil_sum_{summands}.pd"
        (args.output / name).write_text(braid_pd(summands + 1, word) + "\n")
        manifest.append({"file": name, "strands": summands + 1, "word": word, "open": False})
    random_source = random.Random(731)
    diagrams = []
    for strands, crossings in [(3, 10), (4, 11), (5, 14)]:
        accepted = 0
        while accepted < 8:
            word = [random_source.choice((-1, 1)) * random_source.randrange(1, strands)
                    for _ in range(crossings)]
            try:
                diagram = braid_pd(strands, word)
            except ValueError:
                continue
            diagrams.append(diagram)
            manifest.append({"file": "random_braids.pd", "line": len(diagrams),
                             "strands": strands, "word": word, "open": False})
            accepted += 1
    (args.output / "random_braids.pd").write_text("\n".join(diagrams) + "\n")
    (args.output / "manifest.json").write_text(json.dumps(manifest, indent=2) + "\n")


if __name__ == "__main__":
    main()
