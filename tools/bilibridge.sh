#!/bin/sh
# Bilibili URL(s) -> MWV1 -> UDP bridge.  Host-side yt-dlp/ffmpeg bridge.
set -eu
loop=""
if [ "${1:-}" = "--loop" ]; then loop="--loop"; shift; fi
[ $# -gt 0 ] || { echo "usage: bilibridge.sh [--loop] URL..."; exit 1; }
i=0; files=""
for url in "$@"; do
  out="/tmp/meow-bili-$i.mwv"
  "$(dirname "$0")/bili2mwv.sh" "$url" 10 "$out"
  files="$files $out"
  i=$((i + 1))
done
exec python3 "$(dirname "$0")/netbridge.py" $loop $files
