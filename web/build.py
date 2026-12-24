#!/usr/bin/env python3
"""Builds the web version: a single index.html that holds the engine and the game data.
Needs the Zig C compiler: pip install ziglang"""
import base64
import json
import os
import shutil
import subprocess
import sys
import tempfile

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
os.chdir(ROOT)
SOURCES = ["conf.c", "dictionary.c", "game.c", "getopt.c", "graphics.c", "iniparser.c", "low-level.c", "main.c", "md5.c",
           "soundplayer.c", "port/embed.c", "port/softgl.c", "port/audio_mixer.c", "web/files.c"]
EXPORTS = ["ce_error", "ce_advance", "ce_frame", "ce_set_stick", "ce_set_button", "ce_release_all", "ce_tap", "ce_new_game",
           "ce_can_continue", "ce_continue", "ce_autosave", "ce_scale_mode", "ce_audio_render"]
SKIP = {"LOADTUNE.MUS", "SKR_COLD", "STARTSCREEN2-PSP", "README.html", "RASTERCOLS.BIN", "RECS.BIN", "TUNNELS.BODGE"}

with tempfile.TemporaryDirectory() as tmp:
    wasm = os.path.join(tmp, "colditz.wasm")
    subprocess.run([sys.executable, "-m", "ziglang", "cc", "-target", "wasm32-wasi", "-mexec-model=reactor", "-O2", "-s", "-std=gnu11",
                    "-fno-sanitize=undefined", "-w", "-DCOLDITZ_EMBEDDED", "-Iport", *SOURCES, "-o", wasm,
                    *["-Wl,--export=" + e for e in EXPORTS]], check=True)
    engine = base64.b64encode(open(wasm, "rb").read()).decode()

data = {}
for name in sorted(os.listdir("Colditz Escape")):
    path = os.path.join("Colditz Escape", name)
    if os.path.isfile(path) and name not in SKIP:
        data[name] = base64.b64encode(open(path, "rb").read()).decode()

page = open("web/page.html", encoding="utf-8").read()
page = page.replace("/*ENGINE*/", engine).replace("/*DATA*/", json.dumps(data))
out = os.path.join("web", "dist")
os.makedirs(out, exist_ok=True)
with open(os.path.join(out, "index.html"), "w", encoding="utf-8") as f:
    f.write(page)
for name in ("manifest.webmanifest", "sw.js", "icon-192.png", "icon-512.png", "apple-touch-icon.png"):
    shutil.copy(os.path.join("web", "static", name), out)
print("web/dist/index.html: %.1f MB" % (len(page) / 1e6))

# GitHub Pages serves the top folder of the main branch
for name in os.listdir(out):
    shutil.copy(os.path.join(out, name), ROOT)
