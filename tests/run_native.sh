#!/bin/sh
# Run inside the pinned ESP-IDF SDK container, never a host SDK installation.
set -eu
cd "$(dirname "$0")/.."
out=${1:-/tmp/pet-native}
mkdir -p "$out"
for name in setup_address live_protocol touch_alignment network_retry; do
  cc -Wall -Wextra -Werror -g -fsanitize=address,undefined -fno-omit-frame-pointer \
    -I main -I components/pet_touch_calibration/include "tests/${name}_test.c" -lm -o "$out/$name"
  "$out/$name"
done
sh tests/run_audio_lifecycle.sh "$out/audio-lifecycle"
