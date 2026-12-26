#!/usr/bin/env python3
"""Names the places in a crash report. usage: where.py [-r] text-or-file... ; -r = optimised tree. Reads "module+offset" tokens."""
import re, subprocess, sys, os, bisect
import os; P = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
args = sys.argv[1:]; tree = 'debug'
if args and args[0] == '-r': tree = 'release'; args = args[1:]
O = f'{P}/libernt/output-Clang-arm64-{tree}'; B = f'{P}/toolchain/home/.local/opt/rosbe/llvm/bin'
M = f"{O}/dll/opengl/mesa_gallium/mesa-source/cmake-build/src/gallium/targets"
text = '\n'.join(open(a, errors='replace').read() if os.path.exists(a) else a for a in args)
def image(name):
    for c in (f'{os.environ.get("SYM", "/nonexistent")}/{name}', f'{M}/../../freedreno/vulkan/{name}', f'{M}/d3d10umd/{name}', f'{M}/wgl/{name}', f'{O}/symbols/{name}'):
        if os.path.exists(c): return c
    if name == 'exe': return os.environ.get('EXE')
seen = {}; tables = {}
for name, off in re.findall(r'([A-Za-z0-9_.-]+)\+([0-9a-f]+)', text):
    if (name, off) in seen: continue
    seen[name, off] = None; f = image(name)
    if not f: continue
    base = subprocess.run([f'{B}/llvm-readobj', '--file-headers', f], capture_output=True, text=True).stdout
    base = int(re.search(r'ImageBase: (0x[0-9A-Fa-f]+)', base)[1], 16); a = int(off, 16)
    out = subprocess.run([f'{B}/llvm-symbolizer', '-e', f, '--functions=short', '--inlines', '--basenames', hex(base + a - (4 if len(seen) > 1 else 0))], capture_output=True, text=True).stdout.split('\n')
    seen[name, off] = ' <- '.join(f'{out[i]} ({out[i+1]})' for i in range(0, len(out) - 2, 2) if out[i])
    if seen[name, off].startswith('??'):
        if f not in tables:
            t = [l.split(None, 2) for l in subprocess.run([f'{B}/llvm-nm', '-C', '-n', f], capture_output=True, text=True).stdout.splitlines()]
            tables[f] = [(int(x[0], 16), x[2]) for x in t if len(x) == 3 and x[1] in 'tT']
        i = bisect.bisect_right(tables[f], (base + a, chr(0x10ffff))) - 1
        seen[name, off] = f'{tables[f][i][1]}+{base + a - tables[f][i][0]:x}' if i >= 0 else '??'
for (n, o), w in seen.items(): print(f'{n}+{o}: {w or "?"}')
