"""Offline acoustic regression using macOS say and FFmpeg; no pet or microphone."""
from pathlib import Path
import subprocess
import sys
import math
import random
from array import array
from tempfile import TemporaryDirectory
from contextlib import nullcontext

root = Path(__file__).resolve().parents[1]
def run(*args):
    subprocess.run(args, check=True)
with (nullcontext(sys.argv[1]) if len(sys.argv)>1 else TemporaryDirectory()) as temp:
    d = Path(temp)
    test = d / "wake-test"
    run("cc","-std=c11","-O2","-Wall","-Wextra","-Werror","-I",root/"main",root/"main/wake_phrase.c",
        root/"tests/wake_acoustic_test.c","-lm","-o",test)
    def fixture(name,phrase,rate,voice="Samantha"):
        a = d/(name+".aiff")
        raw = d/(name+".pcm")
        if raw.exists():return raw
        run("say","-v",voice,"-r",str(rate),"-o",a,phrase)
        run("ffmpeg","-v","error","-i",a,"-ar","24000","-ac","1","-f","s16le",raw)
        assert raw.stat().st_size>5000
        return raw
    def suite(tag, phrase, negatives):
        training = [fixture(tag+"-train"+str(i),phrase,i) for i in (145,170,185)]
        held = fixture(tag+"-held",phrase,158)
        pcm=array("h");pcm.frombytes(held.read_bytes());rng=random.Random(42)
        changed=array("h",(int(v*.64)+rng.randint(-50,50) for v in pcm))
        noisy=d/(tag+"-quiet-noise.pcm");noisy.write_bytes(changed.tobytes())
        wrong=[fixture(tag+"-other"+str(i),text,158) for i,text in enumerate(negatives)]
        ambient=d/(tag+"-ambient.pcm")
        background=array("h",(rng.randint(-250,250) for _ in range(60000)))
        background.extend(max(-32768,min(32767,v+rng.randint(-250,250))) for v in pcm)
        background.extend(rng.randint(-250,250) for _ in range(18000))
        ambient.write_bytes(background.tobytes())
        run(test,*training,"+"+str(ambient),"+"+str(held),"+"+str(noisy),*["-"+str(f) for f in wrong],"-"+str(quiet),"-"+str(tone))
    quiet=d/"silence.pcm";quiet.write_bytes(bytes(96000))
    tone=d/"tone.pcm";tone.write_bytes(array("h",(int(2500*math.sin(i*.12)) for i in range(24000))).tobytes())
    suite("pocket","Hello pocket",["Time for dinner","Computer","Please speak","Open the window","Little rocket"])
    suite("comet","Silver comet",["Hello pocket","Tell me a story","Silver spoon","Are you listening"])
