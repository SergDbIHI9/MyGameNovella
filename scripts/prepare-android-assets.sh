#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
WWW_DIR="$ROOT_DIR/EngineAndroid/app/src/main/assets/www"

rm -rf "$WWW_DIR"
mkdir -p "$WWW_DIR/assets" "$WWW_DIR/audio" "$WWW_DIR/icons"

cp "$ROOT_DIR/website/play/index.html" "$WWW_DIR/index.html"
cp "$ROOT_DIR/website/play/player.css" "$WWW_DIR/player.css"
cp "$ROOT_DIR/website/play/player.js" "$WWW_DIR/player.js"
cp "$ROOT_DIR/ShardsOfThePast.novel" "$WWW_DIR/game.novel"

cp "$ROOT_DIR/Assets/"bg_*.png "$WWW_DIR/assets/"
cp "$ROOT_DIR/Assets/"char_*.png "$WWW_DIR/assets/"
cp "$ROOT_DIR/Assets/"cg_*.png "$WWW_DIR/assets/"
cp "$ROOT_DIR/Assets/Audio/"*.wav "$WWW_DIR/audio/"
cp "$ROOT_DIR/website/play/icons/"*.png "$WWW_DIR/icons/"

echo "Prepared offline Android assets in $WWW_DIR:"
du -sh "$WWW_DIR"
