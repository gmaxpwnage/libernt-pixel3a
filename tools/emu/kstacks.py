# Runs inside gdb: kernel stacks of all threads of the programs whose name contains NAME, read from a running emulator.
# Start it through kstacks.sh. Environment: NAME, TREE (release), PORT
import gdb, os, re
import os; P = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))); O = f"{P}/libernt/output-Clang-arm64-{os.environ.get('TREE', 'release')}/symbols"
gdb.execute('set pagination off'); gdb.execute('set confirm off'); gdb.execute('set architecture aarch64')
gdb.execute(f"target remote 127.0.0.1:{os.environ.get('PORT', '3341')}", to_string=True)
inf = gdb.selected_inferior(); M = (1 << 64) - 1
def rd(a, n):
    try: return bytes(inf.read_memory(a & M, n))
    except gdb.error: return None
def q(a): b = rd(a, 8); return int.from_bytes(b, 'little') if b else 0
def d(a): b = rd(a, 4); return int.from_bytes(b, 'little') if b else 0
def size(f): h = open(f, 'rb').read(4096); e = int.from_bytes(h[60:64], 'little'); return int.from_bytes(h[e+80:e+84], 'little'), int.from_bytes(h[e+48:e+56], 'little')
SIZE, BASE = size(f'{O}/ntoskrnl.exe')
import subprocess
nm = subprocess.run([f'{P}/toolchain/home/.local/opt/rosbe/llvm/bin/llvm-nm', f'{O}/ntoskrnl.exe'], capture_output=True, text=True).stdout
kernel = (int(gdb.parse_and_eval('$VBAR_EL1')) & M) - (int(re.search(r'([0-9a-f]+) T KiArm64VectorTable', nm)[1], 16) - BASE)
if rd(kernel, 2) != b'MZ': print(f'no image header at {kernel:x}, going on')
if not kernel: print('kernel not found'); gdb.execute('detach'); gdb.execute('quit')
gdb.execute(f'symbol-file -o {(kernel - BASE) & M:#x} {O}/ntoskrnl.exe', to_string=True)
def sym(n): return int(gdb.parse_and_eval(f'(unsigned long long)&{n}')) & M
def off(t, f): return int(gdb.parse_and_eval(f'(unsigned long long)&((struct {t}*)0)->{f}'))
mods = []; h = sym('PsLoadedModuleList'); p = q(h)
LB, LS, LN = off('_LDR_DATA_TABLE_ENTRY', 'DllBase'), off('_LDR_DATA_TABLE_ENTRY', 'SizeOfImage'), off('_LDR_DATA_TABLE_ENTRY', 'BaseDllName')
while p and p != h and len(mods) < 400:
    n = d(p + LN) & 0xffff; mods.append((q(p + LB), d(p + LS), (rd(q(p + LN + 8), n) or b'').decode('utf-16le', 'replace'))); p = q(p)
def place(a):
    for b, s, n in mods:
        if b <= a < b + s: return f'{n}+{a - b:x}'
    return None
EA, EN, ET = off('_EPROCESS', 'ActiveProcessLinks'), off('_EPROCESS', 'ImageFileName'), off('_EPROCESS', 'ThreadListHead')
TL, TC = off('_ETHREAD', 'ThreadListEntry'), off('_ETHREAD', 'Cid')
K = {n: off('_KTHREAD', n) for n in ('KernelStack', 'State', 'WaitReason', 'WaitIrql', 'StackBase', 'KernelApcDisable', 'SpecialApcDisable')}
h = sym('PsActiveProcessHead'); p = q(h); count = 0; want = os.environ.get('NAME', '').lower()
while p and p != h and count < 500:
    count += 1; e = p - EA; name = (rd(e + EN, 15) or b'').split(b'\0')[0].decode('latin1'); p = q(p)
    if want not in name.lower(): 
        if os.environ.get('LIST'): print(f'process {e:x} {name}')
        continue
    print(f'PROCESS {e:x} {name}'); th = e + ET; t = q(th); n = 0
    while t and t != th and n < 64:
        n += 1; k = t - TL; t = q(t); st = rd(k + K['State'], 1)[0]; ks = q(k + K['KernelStack']); top = q(k + K['StackBase'])
        kd = int.from_bytes(rd(k + K['KernelApcDisable'], 2), 'little', signed=True); sd = int.from_bytes(rd(k + K['SpecialApcDisable'], 2), 'little', signed=True)
        print(f" THREAD {k:x} id {q(k + TC + 8):x} state {st} reason {rd(k + K['WaitReason'], 1)[0]} wait irql {rd(k + K['WaitIrql'], 1)[0]} apc disable {kd}/{sd}")
        if st == 2 or not (ks < top <= ks + 0x40000): continue
        chain = [q(ks + 0x20 + 0xc0)]; fp = q(ks + 0x20 + 0xb0)
        for i in range(40):
            if not (ks <= fp < top) or fp & 7: break
            chain.append(q(fp + 8)); fp = q(fp)
        print('  STACK ' + ' '.join(place(a) or f'{a:x}' for a in chain if a))
        b = rd(ks, min(top - ks, 0x3000)) or b''; raw = []
        for i in range(0, len(b) - 7, 8):
            a = int.from_bytes(b[i:i+8], 'little')
            if a >> 48 == 0xffff and not a & 3 and place(a):
                op = d(a - 4)
                if (op & 0xfc000000) == 0x94000000 or (op & 0xfffffc1f) == 0xd63f0000: raw.append(place(a))
        print('  RAW ' + ' '.join(raw[:60]))
gdb.execute('detach')
