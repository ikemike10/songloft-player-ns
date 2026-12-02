#!/usr/bin/env bash
# Downloads single-header dependencies (MIT / CC0) into third_party/ and a CA bundle into resources/.
set -euo pipefail
cd "$(dirname "$0")/.."
mkdir -p third_party/nlohmann resources
curl -fL -o third_party/nlohmann/json.hpp https://github.com/nlohmann/json/releases/download/v3.11.3/json.hpp
curl -fL -o third_party/minimp3.h        https://raw.githubusercontent.com/lieff/minimp3/master/minimp3.h
curl -fL -o resources/cacert.pem         https://curl.se/ca/cacert.pem
# Borealis (UI toolkit)
[ -d library/borealis ] || git submodule add https://github.com/xfangfang/borealis library/borealis || true
git submodule update --init --recursive
echo "deps ready"
