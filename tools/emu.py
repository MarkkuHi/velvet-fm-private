#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Makes docs/emu, the emulator as a page for GitHub Pages: web/ without the ways to Install and Rescue.

python3 tools/emu.py      run it again after every change to the firmware
"""

import json
import re
import shutil

import build

OUT = build.ROOT / "docs" / "emu"


def main():
  cfg = build.config()
  build.build_wasm(cfg)
  shutil.rmtree(OUT, ignore_errors=True)
  OUT.mkdir(parents=True)
  for f in (build.ROOT / "web").iterdir():
    shutil.copyfile(f, OUT / f.name)
  shutil.copyfile(build.SITE / "firmware.wasm", OUT / "firmware.wasm")
  page = (OUT / "index.html").read_text()
  page, n = re.subn(r"\n      <nav>.*?</nav>", "", page, flags=re.DOTALL)
  page, m = re.subn(r'href="https://github.com/konsumer/foma" target', 'href="https://github.com/MarkkuHi/velvet-fm-private" target', page)
  if (n, m) != (1, 1):
    raise SystemExit("emu.py: web/index.html has changed, look at the replacements")
  page = page.replace("<title>FM-1 firmware</title>", f"<title>{cfg['name']}</title>")
  (OUT / "index.html").write_text(page)
  info = {"id": "0", "ok": True, "wasm": True, "fwsc": False, "log": "", "name": cfg["name"], "version": cfg["version"], "identity": cfg["product"]}
  (OUT / "build.json").write_text(json.dumps(info))
  (build.ROOT / "docs" / ".nojekyll").touch()
  print(f"{OUT.relative_to(build.ROOT)}: {cfg['name']} {cfg['version']}, {cfg['product']}")


if __name__ == "__main__":
  main()
