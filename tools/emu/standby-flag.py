# Sets the "low power S0 idle" flag in the FADT of an emulated PC that is still in its firmware or boot loader, so that LiberNT gets modern standby
# together with QEMU's ACPI power button. usage: standby-flag.py <run directory>   (qemu.sh start ... -gdb unix:<run directory>/gdb,server,nowait)
import mmap, os, socket, subprocess, sys, time
run = sys.argv[1]; dump = run + '/ram.bin'; base = 0x40000000
def monitor(c):
    s = socket.socket(socket.AF_UNIX); s.settimeout(30); s.connect(run + '/monitor')
    def until():
        b = b''
        while not b.endswith(b'(qemu) '): b += s.recv(65536)
        return b.decode(errors='replace')
    until(); s.sendall(c.encode() + b'\n'); return until()
def packet(g, p):
    g.sendall(b'$' + p.encode() + b'#%02x' % (sum(p.encode()) & 255)); b = b''
    while b.count(b'#') < 1 or len(b.split(b'#')[-1]) < 2: b += g.recv(4096)
    g.sendall(b'+'); return b.decode(errors='replace')
size = int(sys.argv[2]) * 1048576 if len(sys.argv) > 2 else 2048 * 1048576
for attempt in range(40):
    monitor('stop'); monitor('pmemsave 0x%x 0x%x "%s"' % (base, size, dump)); found = []
    with open(dump, 'rb') as f, mmap.mmap(f.fileno(), 0, access=mmap.ACCESS_READ) as m:
        i = m.find(b'FACP')
        while i >= 0:
            n = int.from_bytes(m[i+4:i+8], 'little')
            if 116 <= n <= 512 and sum(m[i:i+n]) & 255 == 0: found.append((i, m[i:i+n]))
            i = m.find(b'FACP', i + 4)
    os.unlink(dump)
    if found:
        g = socket.socket(socket.AF_UNIX); g.settimeout(20); g.connect(run + '/gdb')
        print('attached', packet(g, '?')); print('physical', packet(g, 'Qqemu.PhyMemMode:1'))
        for i, t in found:
            f = int.from_bytes(t[112:116], 'little'); n = bytearray(t); n[112:116] = (f | 1 << 21).to_bytes(4, 'little'); n[9] = (n[9] - sum(n)) & 255
            print('FADT at %x flags %x' % (base + i, f), packet(g, 'M%x,%x:%s' % (base + i, len(n), n.hex())))
        packet(g, 'Qqemu.PhyMemMode:0'); g.sendall(b'$D#44'); time.sleep(0.2); g.close(); monitor('cont'); sys.exit(0)
    monitor('cont'); time.sleep(0.7)
print('no FADT found'); sys.exit(1)
