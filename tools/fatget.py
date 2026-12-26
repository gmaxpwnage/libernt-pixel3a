#!/usr/bin/env python3
# Copies every .txt/.bin file with its folders out of a FAT32 log disk. usage: fatget.py log.img outdir [byte offset of the partition, default 1 MB]
import os, struct, sys
img = open(sys.argv[1], 'rb').read(); out = sys.argv[2]; base = int(sys.argv[3]) if len(sys.argv) > 3 else 1 << 20
b = img[base:base + 512]
bps, spc, rsv, nfat = struct.unpack_from('<HBHB', b, 11); spf, = struct.unpack_from('<I', b, 36); root, = struct.unpack_from('<I', b, 44)
fat = base + rsv * bps; data = fat + nfat * spf * bps; size = bps * spc
def chain(c):
    d = b''
    while 2 <= c < 0x0ffffff8:
        d += img[data + (c - 2) * size:data + (c - 1) * size]; c = struct.unpack_from('<I', img, fat + 4 * c)[0] & 0x0fffffff
    return d
def walk(c, where):
    d = chain(c); long = {}
    for i in range(0, len(d), 32):
        e = d[i:i + 32]
        if e[0] == 0: break
        if e[0] == 0xe5: long = {}; continue
        if e[11] == 0x0f: long[e[0] & 0x3f] = e[1:11] + e[14:26] + e[28:32]; continue
        name = b''.join(long[k] for k in sorted(long)).decode('utf-16-le').split('\0')[0] if long else ''; long = {}
        name = name or (e[0:8].decode('latin1').rstrip() + ('.' + e[8:11].decode('latin1').rstrip() if e[8:11].strip() else '')).lower()
        if e[11] & 8 or name in ('.', '..'): continue
        name = name.replace('/', '_'); first = struct.unpack_from('<H', e, 20)[0] << 16 | struct.unpack_from('<H', e, 26)[0]; n, = struct.unpack_from('<I', e, 28)
        if e[11] & 0x10: walk(first, os.path.join(where, name)); continue
        if not name.lower().endswith(('.txt', '.bin')): continue
        os.makedirs(where, exist_ok=True); open(os.path.join(where, name), 'wb').write(chain(first)[:n])
walk(root, out)
