#!/usr/bin/env python3
"""Compare test summaries of tools/runtests.c. usage: compare.py base-file[,file...] new-file[,file...]   (files: sum*.txt or a log of ramlog-read.py)"""
import re, sys
# Logs until round ten have the first four letters of the program: d3d1 is 11 or 12, so split those logs
NAMES = {'d3d1': 'd3d11', 'dxgi': 'dxgi', 'd3dk': 'd3dkmt', 'open': 'opengl32', 'dwms': 'dwmstack', 'vulk': 'vulkan-1'}
PROGRAMS = {*NAMES.values(), 'd3d12', 'd2d1'}
def read(names):
    r = {}
    for n in names.split(','):
        for l in open(n, 'rb').read().replace(b'\0', b'').decode('latin1').splitlines():
            l = re.sub(r'^\[[0-9.]+\] ', '', l.strip())
            if l.startswith('BAD: '):
                for x in re.findall(r'([\w-]+) (\w+) (-?\d+)', l[5:]): r.setdefault((NAMES.get(x[0], x[0]), x[1]), ('bad' if int(x[2]) > 0 else 'stopped' if x[2] == '-1' else 'crashed', int(x[2]) if int(x[2]) > 0 else 10**9, 'only in the final list'))
                continue
            m = re.match(r'([\w-]+) (\w+): (.*)', l)
            if not m or m[1] not in NAMES and m[1] not in PROGRAMS: continue
            t = m[3]; k = (NAMES.get(m[1], m[1]), m[2])
            if re.match(r'\d+ ok, ', t): r[k] = ('ok', 0, '')
            elif (f := re.match(r'(\d+) of (\d+) FAILED \([^)]*\)\. ?(.*)', t)): r[k] = ('bad', int(f[1]), f[3])
            elif t.startswith(('CRASHED', 'TIME', 'HANG', 'no answer', 'stopped', 'STOPPED')): r[k] = (t.split()[0].lower(), 10**9, t)
    return r
a, b = read(sys.argv[1]), read(sys.argv[2])
print(f'base: {sum(v[0] == "ok" for v in a.values())} of {len(a)} good; new: {sum(v[0] == "ok" for v in b.values())} of {len(b)} good')
w = [(k, a.get(k), v) for k, v in sorted(b.items()) if v[0] != 'ok' and (k not in a or a[k][1] < v[1])]
print(f'worse than the base: {len(w)}')
for k, o, v in w: print(f'  {k[0]} {k[1]}: {o[1] if o else "not run"} -> {v[1] if v[1] < 10**9 else v[0]}  {v[2][:150]}')
s = [k for k, v in sorted(b.items()) if v[0] != 'ok' and k in a and a[k][1] >= v[1]]
print('bad in both:', ', '.join(k[0] + ' ' + k[1] for k in s)); print('only the base fails:', ', '.join(k[0] + ' ' + k[1] for k, v in sorted(a.items()) if v[0] != 'ok' and b.get(k, ('?',))[0] == 'ok')); print('not run in new:', ', '.join(k[0] + ' ' + k[1] for k in sorted(a) if k not in b))
