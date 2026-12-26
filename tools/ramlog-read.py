#!/usr/bin/env python3
"""Text of a saved log zone (raw memory with header, or what Android's pstore gives), pictures of the screen as PNG. usage: ramlog-read.py zone out.txt [picture-prefix]"""
import sys, struct, base64, re, zlib
b = open(sys.argv[1], 'rb').read()
if b[:4] == b'DBGC':
    start, size = struct.unpack('<II', b[4:12]); d = b[12:]; d = d[start:size] + d[:start] if size >= len(d) else d[:size]
else: d = b
t = d.decode('latin1'); lines = t.split('\n'); out = []; pic = None; n = 0
def png(name, w, h, rgb):
    def c(k, v): return struct.pack('>I', len(v)) + k + v + struct.pack('>I', zlib.crc32(k + v))
    raw = b''.join(b'\0' + rgb[y * w * 3:(y + 1) * w * 3] for y in range(h))
    open(name, 'wb').write(b'\x89PNG\r\n\x1a\n' + c(b'IHDR', struct.pack('>IIBBBBB', w, h, 8, 2, 0, 0, 0)) + c(b'IDAT', zlib.compress(raw)) + c(b'IEND', b''))
def finish():
    global pic, n
    w, h, size, text = pic; o = base64.b64decode(text)[:size]; rgb = bytearray()
    for i in range(0, len(o) - 2, 3):
        v = o[i + 1] | o[i + 2] << 8; rgb += bytes(((v >> 11) * 255 // 31, (v >> 5 & 63) * 255 // 63, (v & 31) * 255 // 31)) * o[i]
    rgb = rgb[:w * h * 3].ljust(w * h * 3, b'\0'); n += 1; name = f'{sys.argv[3] if len(sys.argv) > 3 else "screen"}{n}.png'; png(name, w, h, bytes(rgb)); out.append(f'(picture {n}: {name})'); pic = None
for l in lines:
    m = re.match(r'(\[[0-9.]+\] )?(.*)', l); x = m[2]
    s = re.match(r'SCREEN (\d+)x(\d+) (\d+)$', x)
    if s: pic = [int(s[1]), int(s[2]), int(s[3]), '']; continue
    # The log driver writes a repeated line only once, then how often it came again
    again = pic and re.fullmatch(r'\((\d+)x\)', x)
    if pic and (again or re.fullmatch(r'[A-Za-z0-9+/]+', x) and len(x) <= 96):
        if not again: last = x
        pic[3] += last * (int(again[1]) if again else 1)
        if len(pic[3]) * 3 // 4 >= pic[2]: finish()
        continue
    out.append(l)
open(sys.argv[2], 'w').write('\n'.join(out)); print(f'{len(out)} lines, {n} pictures')
