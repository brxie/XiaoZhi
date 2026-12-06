#!/bin/bash
# Rebuild XiaoZhi v2.6.0 for Waveshare ESP32-S3-Touch-AMOLED-2.16.
set -eo pipefail
task_root=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
export IDF_TOOLS_PATH="$task_root/.idf-tools"
export IDF_COMPONENT_CACHE_PATH="$task_root/.component-cache"
export PATH="$task_root/.build-python/cpython-3.12.15-macos-aarch64-none/bin:$PATH"
source "$task_root/esp-idf/export.sh"
cd "$task_root/xiaozhi-esp32"
python scripts/build.py waveshare/esp32-s3-touch-amoled-2.16 \
  --name esp32-s3-touch-amoled-2.16 \
  --build-options-json '{"aec_mode":"device"}' --zip
