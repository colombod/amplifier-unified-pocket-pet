"""Run the real wake owner and recognizer with synthetic codec/NVS/RTOS boundaries."""
import subprocess
import sys
import tempfile
from pathlib import Path

app=Path(__file__).resolve().parents[1]
fixtures=Path(sys.argv[1]).resolve()
with tempfile.TemporaryDirectory() as tmp:
    d=Path(tmp)
    # Compile unchanged production bodies. The SDK includes alone are replaced
    # with pthread and file fixtures; both DSP and admission run in C.
    source=(app/"main/wake_listener.c").read_text()
    for header in ("audio_test.h","device_activity.h","freertos/FreeRTOS.h","freertos/task.h",
                   "freertos/semphr.h","nvs.h","esp_heap_caps.h","esp_timer.h"):
        source=source.replace('#include "'+header+'"','')
    (d/"worker.inc").write_text(source)
    cc=["cc","-std=c11","-Wall","-Wextra","-Werror","-Wno-unused-parameter","-fsanitize=address,undefined",
        "-I",str(app/"main"),"-I",str(d),str(app/"tests/wake_worker_test.c"),str(app/"main/wake_phrase.c"),
        "-pthread","-lm","-o",str(d/"worker")]
    subprocess.run(cc,check=True)
    subprocess.run([str(d/"worker"),str(fixtures/"pocket-train145.pcm"),str(fixtures/"pocket-train170.pcm"),
                    str(fixtures/"pocket-train185.pcm"),str(fixtures/"pocket-quiet-noise.pcm")],check=True)
