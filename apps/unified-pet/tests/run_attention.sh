#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
out=${1:?output required}
mkdir -p "$out"
python3 - "$out/attention-production.inc" <<'PY'
from pathlib import Path
import sys
def function(source, prefix):
    text = Path(source).read_text()
    start = text.index(prefix)
    return text[start:text.index("\n}",start)+2]
s=Path("main/attention.c").read_text()
Path(sys.argv[1]).write_text(function("main/setup_tailscale.h","static inline cJSON *setup_parse_json(")+"\n"+
    s[s.index("static bool receipt_ok("):s.index("static void worker(")])
PY
cc -Wall -Wextra -Werror -Wno-unused-parameter -fsanitize=address,undefined -I main -I "$out" \
  -I "$IDF_PATH/components/json/cJSON" tests/attention_client_test.c "$IDF_PATH/components/json/cJSON/cJSON.c" -o "$out/client"
"$out/client"
