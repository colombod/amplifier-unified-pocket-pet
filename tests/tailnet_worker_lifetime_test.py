"""Compile the production worker/stop functions with a deterministic task scheduler."""
from pathlib import Path
import argparse
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1] / "components/tailtiny"
HEADER = ROOT / "include/tailtiny_internal.h"
OWNER = ROOT / "src/tailtiny.c"


def function(source, signature):
    text = source.read_text()
    start = text.index(signature)
    end = text.index("\n}", start) + 2
    return text[start:end]


parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("--table", action="store_true", help="emit production stop decisions for the Lean oracle")
args = parser.parse_args()

with tempfile.TemporaryDirectory() as tmp:
    build = Path(tmp)
    (build / "production.inc").write_text("\n".join([
        function(HEADER, "static inline bool ml_wait_workers"),
        function(HEADER, "static inline void ml_task_finished"),
        function(OWNER, "esp_err_t tailtiny_stop("),
    ]))
    exe = build / "lifetime"
    subprocess.run(["cc", "-std=c11", "-Wall", "-Wextra", "-Werror",
                    "-g", "-fsanitize=address,undefined", "-I", tmp,
                    str(Path(__file__).with_suffix(".c")), "-o", str(exe)], check=True)
    subprocess.run([str(exe)] + (["--table"] if args.table else []), check=True)
