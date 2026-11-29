"""Exercise the actual picker callbacks with in-memory LVGL objects, without a radio."""
import os
from pathlib import Path
import subprocess
import sys

from input_diag_test import APP, function

out = Path(sys.argv[1])
out.mkdir(parents=True, exist_ok=True)
ui = (APP / "main/main.c").read_text()
callbacks = ("wifi_opened", "wifi_closed", "wifi_selected", "refresh_wifi_picker")
(out / "picker.inc").write_text("\n".join(function(ui, name) for name in callbacks))
subprocess.run(["cc", "-std=gnu11", "-Wall", "-Wextra", "-Werror", "-Wno-unused-parameter",
                "-fsanitize=address,undefined", "-I", str(out), "-I", str(APP / "main"),
                "-I", str(APP.parents[1] / "tests/touch_host"), "-I", str(APP / "tests/tls_host"),
                "-I", str(Path(os.environ["IDF_PATH"]) / "components/json/cJSON"),
                str(APP / "tests/wifi_picker_test.c"), "-o", str(out / "picker")], check=True)
subprocess.run([str(out / "picker")], check=True)
