#!/usr/bin/env python3
"""Compares the checksums in a phone log with device-dump/venus/play/expected.txt. usage: compare.py log"""
import os, re, sys
exp = {l.split()[0]: (l.split()[1], ' '.join(l.split()[2:])) for l in open(os.path.join(os.path.dirname(os.path.abspath(__file__)), '../../device-dump/venus/play/expected.txt'))}
cur = None; got = {}; err = {}; t = {}
for l in open(sys.argv[1], errors='replace'):
    m = re.search(r'FILE (\S+)', l)
    if m: cur = m[1]; got.setdefault(cur, None); err[cur] = []; continue
    if not cur: continue
    m = re.search(r'MD5=([0-9a-f]{32})', l)
    if m: got[cur] = 'MD5=' + m[1]
    elif '|' in l or 'rror' in l or 'qcomvenus' in l or 'ABORT' in l or 'killed' in l: err[cur].append(re.sub(r'^\[[^]]*\]\s*', '', l.strip())[:170])
for k in ('264', '265', 'mp4', 'webm'):
    a = [n for n in got if n.endswith(k)]; g = [n for n in a if got[n] == exp.get(n, [0])[0]]; print(k, 'same', len(g), 'of', len(a))
for n in got:
    if got[n] != exp.get(n, [0])[0]: print(n, exp.get(n, ('', '?'))[1], 'DIFFERENT' if got[n] else 'NOTHING', ' # '.join(dict.fromkeys(err[n]))[:330] if not n.endswith('mp4') else '')
print('not run:', len([n for n in exp if n not in got]))
