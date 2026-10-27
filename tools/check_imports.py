#!/usr/bin/env python3
"""Check source/dynlib_table.inc against the libs' real imports.

usage: tools/check_imports.py [path/to/lib/dir]   (default: /Users/frangar/Fun/dqv/re/bin)

Computes, with `nm -D`, every undefined symbol of the game .so files that is not exported by one of
the other game .so files (that is what our table must cover) and diffs it against the table.
"""
import glob, os, re, subprocess, sys

here = os.path.dirname(os.path.abspath(__file__))
libdir = sys.argv[1] if len(sys.argv) > 1 else '/Users/frangar/Fun/dqv/re/bin'
nm = os.environ.get('NM', '/usr/local/vitasdk/bin/arm-vita-eabi-nm')

def syms(path, flag):
    out = subprocess.run([nm, '-D', flag, path], capture_output=True, text=True).stdout
    return {l.split()[-1].split('@')[0] for l in out.splitlines() if l.strip()}

libs = sorted(glob.glob(os.path.join(libdir, '*.so')))
exports = {os.path.basename(p): syms(p, '--defined-only') for p in libs}
need = set()
for p in libs:
    me = os.path.basename(p)
    for s in syms(p, '--undefined-only'):
        if not any(s in e for n, e in exports.items() if n != me):
            need.add(s)

table = set(re.findall(r'\{\s*"([^"]+)"', open(os.path.join(here, '..', 'source', 'dynlib_table.inc')).read()))
missing = sorted(need - table)
extra = sorted(table - need)
print(f"external imports: {len(need)}  table entries: {len(table)}")
print("MISSING from table:", missing or "none")
print("extra in table (not imported directly; reached via dlsym or ABI glue):", extra or "none")
sys.exit(1 if missing else 0)
