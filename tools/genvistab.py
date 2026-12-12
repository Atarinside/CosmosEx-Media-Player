#!/usr/bin/env python3
# Copyright (c) 2026 Atarinside.com - GPL v2 ou ulterieure / GPL v2 or later (voir/see LICENSE)
# Genere src/vistab.inc : sinus Q15 (256 pts), fenetre de Hann (256 pts), 16*log2(x) pour x < 1024
# Usage : python3 tools/genvistab.py   (ecrit src/vistab.inc a cote de ce dossier tools/)
import math, os
HDR="/* Copyright (c) 2026 Atarinside.com - GPL v2 ou ulterieure / GPL v2 or later (voir/see LICENSE) */"
out=[HDR,"/* Tables generees par tools/genvistab.py */","static const short sintab[256] = {"]
v=[int(round(32767*math.sin(2*math.pi*i/256))) for i in range(256)]
for i in range(0,256,16): out.append("    "+", ".join("%6d"%x for x in v[i:i+16])+",")
out.append("};")
h=[int(round(32767*0.5*(1-math.cos(2*math.pi*i/255)))) for i in range(256)]
out.append("static const short hann256[256] = {")
for i in range(0,256,16): out.append("    "+", ".join("%6d"%x for x in h[i:i+16])+",")
out.append("};")
lg=[0]+[int(round(16*math.log2(x))) for x in range(1,1024)]
out.append("static const unsigned char log2x16[1024] = {")
for i in range(0,1024,32): out.append("    "+", ".join("%3d"%x for x in lg[i:i+32])+",")
out.append("};")
open(os.path.join(os.path.dirname(os.path.abspath(__file__)),'..','src','vistab.inc'),'w').write("\n".join(out)+"\n")
