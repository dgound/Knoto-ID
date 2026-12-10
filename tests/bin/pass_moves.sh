#!/bin/bash
set -euo pipefail
sourcepath="$1"
pass_tmp=$(mktemp -d)
trap 'rm -rf "$pass_tmp"' EXIT

cat > "$pass_tmp/sphere.gauss" <<'EOF'
-1 -2 -3 4 2 -5 6 1 5 3 -4 -6 ++----
EOF
cat > "$pass_tmp/plane.gauss" <<'EOF'
-1 2 3 -4 -5 -6 7 5 8 1 -3 4 -8 6 -7 -2 -+---++- 0 3 9 10 12
EOF

# Converter implies simplification; its default remains a pure conversion.
../src/convert_diagram --input-format=gauss --output-format=gauss --seed=1 \
  --nb-moves-III=0 "$pass_tmp/sphere.gauss" > "$pass_tmp/original" 2> "$pass_tmp/log"
../src/convert_diagram --input-format=gauss --output-format=gauss --seed=1 \
  --nb-moves-III=0 --pass-moves "$pass_tmp/sphere.gauss" > "$pass_tmp/reduced" 2> "$pass_tmp/log"
# The raw move removes a crossing but leaves peak width unchanged: keep baseline.
grep -q 'diagram has 6 crossings' "$pass_tmp/log"
diff "$pass_tmp/original" "$pass_tmp/reduced"

# The crossing record order matters to the exhaustive evaluator.
for method in simple frontier recursive recursive-simplify; do
  ../src/polynomial_invariant --input-format=gauss --seed=1 --nb-moves-III=0 \
    --polynomial-method="$method" "$pass_tmp/sphere.gauss" > "$pass_tmp/before" 2> "$pass_tmp/log"
  ../src/polynomial_invariant --input-format=gauss --seed=1 --nb-moves-III=0 \
    --polynomial-method="$method" --pass-moves "$pass_tmp/sphere.gauss" > "$pass_tmp/after" 2> "$pass_tmp/log"
  diff "$pass_tmp/before" "$pass_tmp/after"
done

# --no-diagram-simplification wins in either argument order.
for ordering in '--pass-moves --no-diagram-simplification' '--no-diagram-simplification --pass-moves'; do
  # Intentional word splitting: these are two fixed, valueless options.
  ../src/polynomial_invariant --input-format=gauss --seed=1 --nb-moves-III=0 \
    --polynomial-method=frontier --output-diagram-format=gauss \
    --output-diagram="$pass_tmp/disabled" $ordering "$pass_tmp/sphere.gauss" > "$pass_tmp/poly" 2> "$pass_tmp/log"
  diff "$pass_tmp/original" "$pass_tmp/disabled"
done

# A reducible planar knotoid becomes the crossing-free arc. Its DBC is v.
../src/convert_diagram --input-format=gauss --output-format=gauss --planar \
  --seed=1 --nb-moves-III=0 --simplify-diagram "$pass_tmp/plane.gauss" > "$pass_tmp/baseline" 2> "$pass_tmp/log"
grep -q 'diagram has 8 crossings' "$pass_tmp/log"
../src/convert_diagram --input-format=gauss --output-format=gauss --planar \
  --seed=1 --nb-moves-III=0 --pass-moves "$pass_tmp/plane.gauss" > "$pass_tmp/reduced" 2> "$pass_tmp/log"
grep -q 'diagram has 0 crossings' "$pass_tmp/log"
for method in simple frontier auto recursive-simplify; do
  ../src/polynomial_invariant --input-format=gauss --planar --double-branched-cover \
    --seed=1 --nb-moves-III=0 --polynomial-method="$method" --pass-moves \
    "$pass_tmp/plane.gauss" > "$pass_tmp/poly" 2> "$pass_tmp/log"
  grep -q '^Polynomial:  + v$' "$pass_tmp/poly"
done

# Exercise projection and knotted-core entry points with a fixed projection.
head -n 12 "$sourcepath/input/input0.xyz" > "$pass_tmp/curve.xyz"
echo '0.23 0.47 1' > "$pass_tmp/projections"
../src/polynomial_invariant --input-format=xyz --planar --pass-moves --seed=1 \
  --nb-moves-III=0 --polynomial-method=frontier --projections-list="$pass_tmp/projections" \
  "$pass_tmp/curve.xyz" > "$pass_tmp/poly" 2> "$pass_tmp/log"
../src/knotted_core --planar --pass-moves --seed=1 --nb-moves-III=0 \
  --polynomial-method=frontier --projections-list="$pass_tmp/projections" \
  --output="$pass_tmp/core" --output-search="$pass_tmp/search" \
  "$pass_tmp/curve.xyz" > "$pass_tmp/stdout" 2> "$pass_tmp/log"
test -s "$pass_tmp/core"
