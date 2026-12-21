#!/usr/bin/env bash
# Convert any audio file into a WAV the goal light plays.
#   ./tools/make_horn.sh my-goal-horn.mp3                -> horn.wav (first 30 s)
#   ./tools/make_horn.sh my-goal-horn.mp3 out.wav 45     (keep 45 s)
#   ./tools/make_horn.sh clip.mov out.wav 12 22050 pcm   (uncompressed)
# Mono IMA ADPCM by default: about 11 KB per second at 22.05 kHz, so the
# light's 600 KB of horn space holds about 50 s. "pcm" writes uncompressed
# 16-bit audio, which is four times the size (about 13 s fits).
set -euo pipefail
in="${1:?usage: $0 input [output.wav] [max_seconds] [sample_rate] [adpcm|pcm]}"
out="${2:-horn.wav}"
secs="${3:-30}"
rate="${4:-22050}"
case "${5:-adpcm}" in
  adpcm) codec=adpcm_ima_wav ;;
  pcm) codec=pcm_s16le ;;
  *) echo "format must be adpcm or pcm" >&2; exit 2 ;;
esac
ffmpeg -y -i "$in" -vn -t "$secs" -ac 1 -ar "$rate" -c:a "$codec" \
  -af "loudnorm=I=-12:TP=-1.0" -map_metadata -1 -fflags +bitexact "$out"
ls -lh "$out"
