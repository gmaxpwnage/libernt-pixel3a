#!/usr/bin/env python3
"""Writes an image to a slot B partition of the phone through the RAM U-Boot and compares checksums of the whole partition.
usage: part-write.py boot_b|system_b|vendor_b image   (nothing else is accepted: the other partitions are Android's or the phone's)"""
import subprocess, sys, zlib, tempfile, os, re, time
PARTS = {'boot_b': (162600, 131072), 'system_b': (7832576, 6381568), 'vendor_b': (15787008, 1572864)}
P = os.path.dirname(os.path.dirname(os.path.abspath(__file__))); MB = 1 << 20; STEP = 64 * MB; CHECK = 512 * MB
name, image = sys.argv[1:]; first, count = PARTS[name]; size = os.path.getsize(image)
if size > count * 512 or size % 512: sys.exit(f'{image}: wrong size')
def ub(*c):
    if any(len(x) > 60 for x in c): sys.exit('command too long')
    return subprocess.run([P + '/tools/ubrun.sh', *c], capture_output=True, text=True, timeout=120).stdout
def need(out, ok):
    if not re.search(ok, out): sys.exit('failed:\n' + out)
    return out
# The table on the phone has to agree with the numbers above
need(ub('mmc dev 0', f'part start mmc 0 {name} s; part size mmc 0 {name} z', 'echo at=$s,$z'), rf'at=0?x?{first:x},0?x?{count:x}\b')
t = time.time(); need(ub(f'mmc erase {first:x} {count:x}'), r'erased: *OK')
f = open(image, 'rb'); sent = 0
with tempfile.NamedTemporaryFile(dir=os.path.dirname(os.path.abspath(image))) as tmp:
    for at in range(0, size, STEP):
        f.seek(at); d = f.read(STEP)
        if not d.strip(b'\0'): continue
        tmp.seek(0); tmp.truncate(); tmp.write(d); tmp.flush()
        subprocess.run(['fastboot', 'stage', tmp.name], check=True, capture_output=True, timeout=60)
        need(ub(f'mmc write $fastboot_addr_r {first + at // 512:x} {len(d) // 512:x}'), r'written: *OK|^OK'); sent += len(d)
print(f'{name}: {sent // MB} MB written in {time.time() - t:.0f} s', flush=True); t = time.time()
for at in range(0, size, CHECK):
    f.seek(at); n = min(CHECK, size - at); c = 0
    for o in range(0, n, 16 * MB): c = zlib.crc32(f.read(min(16 * MB, n - o)), c)
    out = ub('mw.l $fastboot_addr_r deadbeef 100', f'mmc read $fastboot_addr_r {first + at // 512:x} {n // 512:x}', f'crc32 $fastboot_addr_r {n:x}')
    if f'==> {c:08x}' not in out.replace('\n', '') : sys.exit(f'{name}: differs in the {CHECK // MB} MB at {at // MB} MB\n{out}')
print(f'{name}: all {size // MB} MB read back and equal, {time.time() - t:.0f} s')
