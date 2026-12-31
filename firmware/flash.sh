#!/usr/bin/env bash
set -euo pipefail

# Usage: ./flash.sh [port] [sketch]
# Default sketch: tof_test (wheelie/ground transitions, sampled every 100 ms).
# Examples: ./flash.sh /dev/ttyACM0
#           ./flash.sh /dev/ttyACM0 usb_test
#           ./flash.sh /dev/ttyACM0 tof_test
# Recovery: FLASH_NO_STUB=1 ./flash.sh /dev/ttyACM0 tof_test
port="${1:-/dev/ttyACM0}"
sketch="${2:-tof_test}"
board="esp32:esp32:esp32c3:CDCOnBoot=cdc"

# Find the firmware even when this script is run from another folder.
project_dir="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)"
sketch_dir="$project_dir/firmware/$sketch"

arduino_cli="${ARDUINO_CLI:-arduino-cli}"
if ! command -v "$arduino_cli" >/dev/null 2>&1 &&
   [ -x arduino-cli ]; then
    arduino_cli=arduino-cli
fi
if ! command -v "$arduino_cli" >/dev/null 2>&1; then
    echo "arduino-cli is not available in PATH." >&2
    exit 1
fi

echo "Close any other serial monitor before continuing."
echo "Compiling $sketch..."
"$arduino_cli" compile --fqbn "$board" "$sketch_dir"

echo
echo "Enter download mode:"
echo "  1. Hold SW3 (BOOT)."
echo "  2. Press and release SW2 (reset)."
echo "  3. Release BOOT."
read -r -p "Press Enter to upload to $port... "

if [ ! -e "$port" ]; then
    echo "Serial port $port is missing. BOOT/reset may have changed its name." >&2
    echo "Run '$arduino_cli board list', then rerun with the current port." >&2
    exit 1
fi
if command -v fuser >/dev/null 2>&1 && fuser -s "$port"; then
    echo "Another process has $port open. Close that serial monitor first:" >&2
    fuser -v "$port" >&2 || true
    exit 1
fi

upload_options=()
if [ "${FLASH_NO_STUB:-0}" = 1 ]; then
    echo "Recovery upload: use the ROM loader instead of the RAM stub."
    upload_options+=(--upload-property upload.flags=--no-stub
                     --upload-property upload.speed=115200)
fi
"$arduino_cli" upload --port "$port" --fqbn "$board" \
    "${upload_options[@]}" "$sketch_dir"

echo
echo "Leave BOOT released, then press and release SW2 (reset)."
read -r -p "Press Enter to open the serial monitor... "

if [ "$sketch" = tof_test ]; then
    echo "Samples every 100 ms: >600 mm starts a wheelie."
    echo "Ground requires <=600 mm for more than 500 ms."
    echo "Prints state changes and the finished wheelie time, minus 500 ms."
else
    echo "Send p for status. For display_test, send t once to test the display."
fi
echo "Press Ctrl+C to close the monitor."
"$arduino_cli" monitor --port "$port" --config baudrate=115200,dtr=on,rts=off
