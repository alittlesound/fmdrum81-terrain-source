#!/bin/bash
# Terrain engine tests, without a DAW. Run from anywhere:  tests/run_tests.sh [extra compiler flags]
#   e.g.  tests/run_tests.sh -fsanitize=address,undefined -g
set -euo pipefail
cd "$(dirname "$0")/.."
OUT=${OUT:-build-tests}; mkdir -p "$OUT"
CXX=${CXX:-c++}
FLAGS="-O2 -std=gnu++14 -Wall -Wno-parentheses $*"
# The original module code, its namespaces renamed so it links next to the Mac engine.
REF="-Itests/reference -Itests -Dgrids=grids_ref -Davrlib=avrlib_ref"
for f in grids/pattern_generator grids/clock grids/resources avrlib/random grids_driver; do
  $CXX $FLAGS $REF -c tests/reference/$f.cc -o "$OUT/ref_$(basename $f).o"
done
ENG=""
for f in grids/pattern_generator grids/clock grids/resources terrain_engine; do
  $CXX $FLAGS -Iengine -c engine/$f.cc -o "$OUT/eng_$(basename $f).o"; ENG="$ENG $OUT/eng_$(basename $f).o"
done
$CXX $FLAGS -Iengine -Itests tests/compare_original.cc $OUT/ref_*.o $ENG -o "$OUT/compare_original"
"$OUT/compare_original"
$CXX $FLAGS -Iengine tests/engine_test.cc $ENG -o "$OUT/engine_test"
"$OUT/engine_test"
