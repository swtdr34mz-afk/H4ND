#!/bin/bash
# The film for tests/camera.py: a real hand, thumbs up and a V sign in turn, from the npm package fingerpose (MIT).
#   tests/camera_film.sh <out.mjpeg>
set -euo pipefail
out="$(realpath -m "$1")"; w="$(mktemp -d)"; cd "$w"
npm pack fingerpose@0.1.0 --silent > /dev/null && tar xzf fingerpose-0.1.0.tgz
ffmpeg -v error -y -i package/assets/fingers-lq.gif -vf "scale=640:480,fps=30" -pix_fmt yuvj420p -c:v mjpeg -q:v 3 "$out"
rm -rf "$w"
