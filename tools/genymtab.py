#!/usr/bin/env python3
# Copyright (c) 2026 Atarinside.com - GPL v2 ou ulterieure / GPL v2 or later (voir/see LICENSE)
# Genere la table PCM 8 bits signe -> 3 volumes YM2149 (canaux A,B,C)
# a partir des niveaux mesures sur un vrai ST par Paulo Simoes (table reprise de Hatari).
# Sortie : 256 entrees de 4 mots  dc.w $08aa,$09bb,$0Acc,0  (format du player tIn/newline)
# Usage : python3 tools/genymtab.py ym2149_fixed_vol.h src/ymtab.inc
#   ym2149_fixed_vol.h : https://github.com/miniupnp/AtariST/blob/master/ym_digit/ym2149_fixed_vol.h
import re, sys
if len(sys.argv) != 3:
    sys.exit("usage: python3 tools/genymtab.py ym2149_fixed_vol.h src/ymtab.inc")
src = open(sys.argv[1]).read()
nums = [int(x) for x in re.findall(r'\b\d+\b', src.split('{',1)[1])]
assert len(nums) == 4096, len(nums)
vt = lambda c, b, a: nums[c*256 + b*16 + a]
combos = []
for a in range(16):
    for b in range(a+1):
        for c in range(b+1):
            combos.append((vt(c, b, a), a, b, c))
combos.sort()
vmin, vmax = combos[0][0], vt(15, 15, 15)
out = []
for level in range(256):
    target = vmin + (vmax - vmin) * level / 255.0
    best = min(combos, key=lambda t: abs(t[0] - target))
    out.append(best[1:])
with open(sys.argv[2], 'w') as f:
    f.write("| Copyright (c) 2026 Atarinside.com - GPL v2 ou ulterieure / GPL v2 or later (voir/see LICENSE)\n")
    f.write("| Table generee par tools/genymtab.py - index = echantillon signe vu comme non signe\n")
    for idx in range(256):
        level = idx ^ 0x80           # pcm_s8 : 0x80 = minimum, 0x7f = maximum
        a, b, c = out[level]
        f.write("\t.word 0x08%02x,0x09%02x,0x0a%02x,0\n" % (a, b, c))
print("ok", vmin, vmax)
