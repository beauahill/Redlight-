#!/usr/bin/env bash
# Runs the firmware's PC tests: goal tracking, buttons, web page, light
# patterns, HTTP reader and horn decoder. Needs g++ and ffmpeg, and ArduinoJson,
# which any PlatformIO build downloads:
#   pio run -e xiao_c6 && tools/run_tests.sh
set -euo pipefail
cd "$(dirname "$0")/.."
json="${ARDUINOJSON:-.pio/libdeps/xiao_c6/ArduinoJson/src}"
if [ ! -f "$json/ArduinoJson.h" ]; then
  echo "ArduinoJson not found in $json: build the firmware once, or set ARDUINOJSON=/path/to/ArduinoJson/src" >&2
  exit 2
fi
out="$(mktemp -d)"
trap 'rm -rf "$out"' EXIT

cc() { g++ -std=c++17 -Wall -g -Isrc -I"$json" "$@"; }
stubs=(-Itools/stubs -DCONFIG_IDF_TARGET_ESP32C6)
memory=(-fsanitize=address,undefined -fno-sanitize-recover=undefined)

# Built side by side, then run one after another.
pids=()
cc "${stubs[@]}" "${memory[@]}" -o "$out/buttons" tools/test_buttons.cpp src/buttons.cpp & pids+=($!)
cc "${stubs[@]}" "${memory[@]}" -o "$out/web" tools/test_web.cpp src/web.cpp & pids+=($!)
cc "${stubs[@]}" "${memory[@]}" -o "$out/tower" tools/test_tower.cpp & pids+=($!)
cc "${stubs[@]}" -DARDUINOJSON_ENABLE_ARDUINO_STRING=0 -include Arduino.h -fsanitize=thread \
  -o "$out/nhl" tools/test_nhl.cpp src/nhl.cpp -pthread & pids+=($!)
cc "${memory[@]}" -o "$out/httpget" tools/test_httpget.cpp & pids+=($!)
cc "${memory[@]}" -o "$out/adpcm" tools/test_adpcm.cpp & pids+=($!)
for p in "${pids[@]}"; do wait "$p"; done

for t in buttons web tower nhl httpget; do
  echo "== $t"
  "$out/$t"
done

echo "== adpcm"
for ch in 1 2; do
  ffmpeg -v error -f lavfi -i "sine=440:duration=3,volume=0.6" -ac $ch -ar 22050 -c:a adpcm_ima_wav "$out/$ch.wav"
  ffmpeg -v error -i "$out/$ch.wav" -f s16le "$out/$ch.raw"
done
"$out/adpcm" "$out/1.wav" "$out/1.raw" "$out/2.wav" "$out/2.raw"
echo
echo "every test passed"
