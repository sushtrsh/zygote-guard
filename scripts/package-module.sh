#!/usr/bin/env bash
# Package module
set -euo pipefail

NATIVE_DIR="${1:?folder hasil build native}"
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
VERSION="$(grep '^version=' "$ROOT/module/module.prop" | cut -d= -f2)"
OUT="$ROOT/build/module"
ZIP="$ROOT/build/zygoteguard.zip"

rm -rf "$OUT" "$ZIP"
mkdir -p "$OUT/zygisk"
cp -r "$ROOT/module/." "$OUT/"

for abi in arm64-v8a armeabi-v7a x86_64 x86; do
  src="$NATIVE_DIR/$abi/libzygoteguard.so"
  [ -f "$src" ] || { echo "library $abi tidak ada: $src" >&2; exit 1; }
  cp "$src" "$OUT/zygisk/$abi.so"
done

chmod 0755 "$OUT/META-INF/com/google/android/update-binary"
(cd "$OUT" && zip -r9 -q "$ZIP" .)
echo "$ZIP"
