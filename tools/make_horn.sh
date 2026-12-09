#!/usr/bin/env bash
# Convert any audio file into the WAV format the goal light plays.
#   ./tools/make_horn.sh my-goal-horn.mp3          -> horn.wav
#   ./tools/make_horn.sh my-goal-horn.mp3 out.wav 20   (trim to 20 s)
#   ./tools/make_horn.sh clip.mov out.wav 50 16000     (longer clip at 16 kHz)
# Mono, 16-bit PCM. Keep the file under about 1.8 MB: 40 s at the default
# 22.05 kHz (~44 KB per second), or 55 s at 16 kHz (~32 KB per second).
set -euo pipefail
in="${1:?usage: $0 input [output.wav] [max_seconds] [sample_rate]}"
out="${2:-horn.wav}"
secs="${3:-30}"
rate="${4:-22050}"
ffmpeg -y -i "$in" -vn -t "$secs" -ac 1 -ar "$rate" -c:a pcm_s16le \
  -af "loudnorm=I=-12:TP=-1.0" -map_metadata -1 -fflags +bitexact "$out"
ls -lh "$out"
