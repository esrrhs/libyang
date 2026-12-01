#!/bin/bash
set -euo pipefail
ROOT="$(cd "$(dirname "$0")" && pwd)"
cd "$ROOT"

GEN_DIR="$ROOT/testdata/generated"
mkdir -p "$GEN_DIR"
go run . testdata/cpp_schema.xml "$GEN_DIR/cpp_schema.h"

CXX="${CXX:-c++}"
FLAGS=(-std=c++11 -O1 -g -Wall -Wextra -Werror -I"$ROOT" -I"$GEN_DIR")
SAN=(-fsanitize=address,undefined -fno-omit-frame-pointer)
OUT="$GEN_DIR/yang_test"
SRC="$ROOT/testdata/yang_test.cpp"

if "$CXX" "${FLAGS[@]}" "${SAN[@]}" -o "$OUT" "$SRC"; then
  echo "built C++ tests with ASan/UBSan"
else
  echo "sanitizers unavailable, building without them"
  "$CXX" "${FLAGS[@]}" -o "$OUT" "$SRC"
fi

"$OUT"
echo "C++ tests passed"
