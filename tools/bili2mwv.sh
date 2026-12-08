#!/bin/sh
# B站/任意视频 -> MWV2（视频 + 8-bit mono 11.025kHz PCM）。宿主机需要 yt-dlp + ffmpeg + python3。
set -eu
url="${1:?usage: bili2mwv.sh URL [seconds] [out]}"
sec="${2:-5}"
out="${3:-/tmp/meow.mwv}"
raw="$(mktemp /tmp/meow-raw.XXXXXX)"
aud="$(mktemp /tmp/meow-aud.XXXXXX)"
mp4="$(mktemp /tmp/meow-src.XXXXXX).mp4"
trap 'rm -f "$raw" "$aud" "$mp4"' EXIT
yt-dlp -f 'bv*[height<=360]+ba/b[height<=360]' -o "$mp4" "$url"
ffmpeg -y -i "$mp4" -t "$sec" -vf scale=320:180 -r 30 -pix_fmt rgb8 -f rawvideo "$raw"
ffmpeg -y -i "$mp4" -t "$sec" -vn -ac 1 -ar 11025 -f u8 "$aud"
python3 "$(dirname "$0")/mwvpack.py" "$raw" "$out" 320 180 30 "$aud" 11025
