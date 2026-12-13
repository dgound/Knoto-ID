#!/bin/bash
set -euo pipefail
sourcepath=$(cd "$1" && pwd)
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
exe="$PWD/../src/polynomial_invariant"
cd "$work"

# This projection exceeds the ordinary storage limit on its unreduced lift.
# The reduced ordinary diagram supplies an independent reference.
head -n 52 "$sourcepath/pass_runtime_inputs/curve-60-0.xyz" > "$work/curve.xyz"
opts=(--planar --double-branched-cover --seed=1 --timeout=30 --debug)
xyz=(--projection=0.23,0.47,1 "$work/curve.xyz")
"$exe" "${opts[@]}" --polynomial-method=frontier "${xyz[@]}" >"$work/reference" 2>"$work/log"
grep -q '^Polynomial: .*v' "$work/reference"
"$exe" "${opts[@]}" --polynomial-method=frontier --no-diagram-simplification \
  "${xyz[@]}" >"$work/plain" 2>"$work/log"
grep -q '^Polynomial: TIMEOUT' "$work/plain"
if grep -q 'Experimental tree:' "$work/log"; then exit 1; fi

"$exe" "${opts[@]}" --experimental-tree --no-diagram-simplification \
  --output-diagram-format=gauss --output-diagram="$work/input.gauss" \
  "${xyz[@]}" >"$work/tree" 2>"$work/log"
grep -Eq 'Experimental tree: [1-9][0-9]* joins' "$work/log"
cmp "$work/reference" "$work/tree"

"$exe" "${opts[@]}" --input-format=gauss --polynomial-method=frontier \
  --experimental-tree --no-diagram-simplification "$work/input.gauss" >"$work/tree" 2>"$work/log"
cmp "$work/reference" "$work/tree"

# Easy lifts still finish in the ordinary sweep. Explicit method conflicts
# are rejected in both argument orders.
echo '-1 1 - 1' >"$work/easy.gauss"
"$exe" "${opts[@]}" --input-format=gauss --experimental-tree --pass-moves \
  --polynomial-method=auto "$work/easy.gauss" >"$work/easy" 2>"$work/log"
grep -q '^Polynomial: .*v' "$work/easy"
if grep -q 'Experimental tree:' "$work/log"; then exit 1; fi
for options in '--experimental-tree --polynomial-method=simple' '--polynomial-method=recursive --experimental-tree'; do
  if "$exe" --input-format=gauss $options "$work/easy.gauss" >"$work/out" 2>"$work/log"; then exit 1; fi
  grep -q 'ERROR: --experimental-tree requires' "$work/log"
done
