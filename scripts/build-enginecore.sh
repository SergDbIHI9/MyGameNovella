#!/usr/bin/env bash
# Кроссплатформенный скрипт сборки нативного ядра libEngineCore.so (C++17 / SFML 3.1) на Linux x64.
set -euo pipefail

CONFIG="${1:-Release}"
OUT_DIR="${2:-}"
if [[ -z "$OUT_DIR" ]]; then
  echo "Usage: $0 <Debug|Release> <OutputDirectory>" >&2
  exit 1
fi

PORTABLE="${ENGINECORE_PORTABLE_LINUX:-ON}"

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
REPO_ROOT="$(cd "$SCRIPT_DIR/.." && pwd)"
ENGINE_CORE="$REPO_ROOT/EngineCore"
BUILD_DIR="$ENGINE_CORE/build/linux-$CONFIG"

mkdir -p "$BUILD_DIR" "$OUT_DIR"

GENERATOR_ARGS=()
if command -v ninja >/dev/null 2>&1; then
  GENERATOR_ARGS=(-G Ninja)
fi

cmake -S "$ENGINE_CORE" -B "$BUILD_DIR" \
  "${GENERATOR_ARGS[@]}" \
  -DCMAKE_BUILD_TYPE="$CONFIG" \
  -DENGINECORE_PORTABLE_LINUX="$PORTABLE"

cmake --build "$BUILD_DIR" --config "$CONFIG" -j"$(nproc)"

# Копируем собранную libEngineCore.so
if [[ -f "$BUILD_DIR/libEngineCore.so" ]]; then
  cp -f "$BUILD_DIR/libEngineCore.so" "$OUT_DIR/"
else
  echo "Error: libEngineCore.so not found in $BUILD_DIR" >&2
  exit 1
fi

# Если SFML собиралась динамически (не portable), копируем libsfml-*.so* с сохранением симлинков.
if [[ -d "$BUILD_DIR/_deps/sfml-build/lib" ]] && compgen -G "$BUILD_DIR/_deps/sfml-build/lib/libsfml-*.so*" >/dev/null; then
  cp -a "$BUILD_DIR/_deps/sfml-build/lib/"libsfml-*.so* "$OUT_DIR/" || true
fi

# Копируем кириллический шрифт DejaVuSans.ttf для гарантированного отображения русского текста на любом дистрибутиве.
for FONT_CANDIDATE in \
  /usr/share/fonts/truetype/dejavu/DejaVuSans.ttf \
  /usr/share/fonts/TTF/DejaVuSans.ttf \
  /usr/share/fonts/truetype/liberation/LiberationSans-Regular.ttf; do
  if [[ -f "$FONT_CANDIDATE" ]]; then
    cp -f "$FONT_CANDIDATE" "$OUT_DIR/DejaVuSans.ttf"
    break
  fi
done

echo "EngineCore ($CONFIG, Linux, portable=$PORTABLE) copied to $OUT_DIR"
