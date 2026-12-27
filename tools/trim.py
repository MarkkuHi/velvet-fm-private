#!/usr/bin/env python3
"""0.3: takes the sets that are no longer shown out of src/art_data.h. Everything it keeps stays as it was, byte for byte."""
import re
import sys

KEEP = lambda n: n == "WALK0" or n.startswith("PLACE")  # noqa: E731
src, out = sys.argv[1:3]
s = open(src).read()


def arr(name):
  m = re.search(r"static const \w+ " + name + r"\[\d+\] = \{(.*?)\};\n", s, re.S)
  return m, [int(v) for v in m[1].replace("\n", "").split(",") if v]


names = [n.strip()[2:] for n in re.search(r"enum \{(.*?)\};", s)[1].split(",")][:-1]
ms = re.search(r"static const set_t SETS\[\] = \{\n(.*?)\};\n", s, re.S)
sets = [[int(v) for v in r.split(",")] for r in re.findall(r"\{([^{}]*)\}", ms[1])]
mp, pal = arr("PALETTE")
ma, at = arr("FRAME_AT")
mu, up = arr("FRAME_UP")
mb, art = arr("ART")
P, A, U, B, S, N = [], [], [], [], [], []
for n, (w, h, x, y, k, nf, f0, p0) in zip(names, sets):
  if not KEEP(n):
    continue
  S.append((w, h, x, y, k, nf, len(A), len(P) // 3))
  N.append(n)
  P += pal[p0 * 3 : (p0 + k) * 3]
  for f in range(f0, f0 + nf):
    A.append(len(B))
    U.append(up[f])
    B += art[at[f] : at[f + 1] if f + 1 < len(at) else len(art)]


def put(t, n, v, per=40):
  return f"static const {t} {n}[{len(v)}] = {{\n" + "".join(",".join(map(str, v[i : i + per])) + ",\n" for i in range(0, len(v), per)) + "};\n"


for m, t in ((mb, put("uint8_t", "ART", B, 64)), (mu, put("int8_t", "FRAME_UP", U)), (ma, put("uint32_t", "FRAME_AT", A)), (mp, put("uint8_t", "PALETTE", P)),
             (ms, "static const set_t SETS[] = {\n" + ",\n".join("{%s}" % ",".join(map(str, r)) for r in S) + "};\n")):  # fmt: skip
  s = s.replace(m[0], t)
s = re.sub(r"enum \{S_.*?\};", "enum {" + ",".join("S_" + n for n in N) + ",S_COUNT};", s)
open(out, "w").write(s)
print("pictures", len(art) // 1024, "->", len(B) // 1024, "KiB")
