#!/usr/bin/env python3
"""A copy of a LiberNT test program whose named tests also run the parts they leave out on real hardware.
usage: full-tests.py d3d11 out.exe test...   (each test's IsSoftwareDevice() answers TRUE)"""
import glob, os, re, subprocess, sys
import os; P = os.path.dirname(os.path.dirname(os.path.abspath(__file__))); O = f'{P}/libernt/output-Clang-arm64-tests'
group, out, tests = sys.argv[1], os.path.abspath(sys.argv[2]), sys.argv[3:]
D = f'modules/rostests/apitests/{group}'; exe = f'{D}/{group}_apitest.exe'; W = f'{P}/toolchain/full-tests/{group}'; os.makedirs(W, exist_ok=True)
env = dict(os.environ, HOME=f'{P}/toolchain/home', PATH=f'{P}/toolchain/cmake/bin:{P}/toolchain/ninja:/usr/bin:/bin', CCACHE_DISABLE='1')
cmds = subprocess.run(['ninja', '-C', O, '-t', 'commands', exe], capture_output=True, text=True, env=env).stdout.splitlines()
link = [c for c in cmds if f'-o {exe}' in c][-1]
for t in tests:
    src = [f for f in glob.glob(f'{P}/libernt/{D}/*.c*') if re.search(rf'START_TEST\({t}\)', open(f, errors='replace').read())][0]
    text = open(src).read(); new, n = re.subn(r'(?<!BOOL )IsSoftware(Device|Adapter)\([^()]*\)', 'TRUE', text); assert n, f'{t} does not ask for the software adapter'
    copy = f'{W}/{os.path.basename(src)}'; open(copy, 'w').write(f'#line 1 "{src}"\n' + new)
    obj = f'{D}/CMakeFiles/{group}_apitest.dir/{os.path.basename(src)}.obj'; cmd = [c for c in cmds if f'-o {obj}' in c][-1]
    mine = f'{W}/{os.path.basename(src)}.obj'
    cmd = cmd.replace(f'-o {obj}', f'-o {mine} -Wno-unused-function -I{P}/libernt/{D}').replace(f'-c {src}', f'-c {copy}').replace(obj + '.d', mine + '.d').replace(f'-MT {obj}', f'-MT {mine}')
    assert copy in cmd; subprocess.run(cmd, shell=True, cwd=O, env=env, check=True); assert obj in link or '@' in link; link = link.replace(obj, mine)
    print(f'{t}: {n} places')
rsp = re.search(r'@(\S+\.rsp)', link); assert not rsp, 'linked through a response file'
subprocess.run(link.replace(f'-o {exe}', f'-o {out}').replace(exe, out).replace(f'{O}/{out}', out), shell=True, cwd=O, env=env, check=True); print(out, os.path.getsize(out))
