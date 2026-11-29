#!/bin/sh
# Pinned SDK runtime, real shared production plus hardware-only host seams.
set -eu
cd "$(dirname "$0")/.."
out=${1:?output required}
mkdir -p "$out"
for mode in root app; do
  store=
  if [ "$mode" = app ]; then store='-DPET_TOUCH_STORE_NAMESPACE="unified_pet" -DTEST_APP_STORE'; fi
  cc -Wall -Wextra -Werror -Wno-unused-parameter -Wno-unused-variable \
    -g -fsanitize=address,undefined -fno-omit-frame-pointer \
    -I tests/touch_host -I tests/tls_host -I components/pet_touch_calibration/include \
    $store tests/touch_calibration_test.c -lm -o "$out/touch-$mode"
  "$out/touch-$mode"
done
for name in touch_alignment; do
  cc -Wall -Wextra -Werror -g -fsanitize=address,undefined \
    -I components/pet_touch_calibration/include \
    "tests/${name}_test.c" -lm -o "$out/$name"
  "$out/$name"
done
