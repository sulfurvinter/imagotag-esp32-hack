#!/bin/sh
# 2027-01-01 15:16 - Claude: moved to imagotag/esp32_sender; uses the Zephyr workspace in esp32_s3_tx
# build, flash and show the log of the sender. Usage: ./run.sh [port]
HERE=$(cd "$(dirname "$0")" && pwd)
WS=${ZSDR_WS:-/home/vinter/claude1/esp32_s3_tx}
PORT=${1:-/dev/ttyACM0}
cd "$WS" && . .venv/bin/activate && export ZEPHYR_SDK_INSTALL_DIR="$WS/zephyr-sdk-1.0.1"
west build -p auto -b esp32s3_devkitc/esp32s3/procpu -d "$WS/build" "$HERE/app" > "$WS/build.log" 2>&1 || { grep -E ' error|overflow|CMake Error' "$WS/build.log"; exit 1; }
west flash -d "$WS/build" --esp-device "$PORT" > "$WS/flash.log" 2>&1 || { tail "$WS/flash.log"; exit 1; }
timeout 50 python "$HERE/readlog.py" "$PORT" reset | grep -E 'tag_sender|round|  x|rror|ASSERT|FATAL' | head -14
