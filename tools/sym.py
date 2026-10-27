#!/usr/bin/env python3
# usage: tools/sym.py 0x81025E2F ...   map eboot addresses (Vita3K, base 0x81000000) to symbols of build/dqv
import bisect, subprocess, sys
out = subprocess.run(['/usr/local/vitasdk/bin/arm-vita-eabi-nm', '-n', 'build/dqv'], capture_output=True, text=True).stdout
syms = []
for l in out.splitlines():
    p = l.split()
    if len(p) >= 3 and p[1] in 'tTwW': syms.append((int(p[0], 16), p[2]))
addrs = [s[0] for s in syms]
for a in sys.argv[1:]:
    pc = int(a, 16)
    i = bisect.bisect_right(addrs, pc & ~1) - 1
    print(hex(pc), syms[i][1], hex(pc - syms[i][0]))
