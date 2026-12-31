#!/usr/bin/env python3
"""Checks that the files of a LiberNT image hold no firmware and no data of a phone.
usage: check-free.py files.lst          the list that install-image.sh or the build makes (Windows/path=/abs/file)
Finds: files whose names the drivers load as firmware, files equal to one in device-dump, and files with the
certificate or build marks that Qualcomm's and Google's firmware carries. Exit code 1 if there is any."""
import concurrent.futures, hashlib, os, re, sys

P = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
NAMES = re.compile(r'(\.(mbn|mdt|b\d\d|tlv|elf|jsn)$)|drivers/(qcom|qca)/|(^|/)(a6\d\d_\w+\.(fw|bin)|crnv\w*\.bin|bdwlan[^/]*|modem_fs\w+|sns_reg\w*)$', re.I)
MARKS = [b'QC_IMAGE_VERSION_STRING', b'OEM_IMAGE_VERSION_STRING', b'QUALCOMM Attestation']

def digest(path):
    with open(path, 'rb') as f:
        return hashlib.file_digest(f, 'sha256').hexdigest()

def look(entry):
    name, path = entry
    data = open(path, 'rb').read()
    why = []
    if NAMES.search(name):
        why.append('name')
    if data and hashlib.sha256(data).hexdigest() in KNOWN:
        why.append('equals ' + KNOWN[hashlib.sha256(data).hexdigest()])
    why += ['has "%s"' % m.decode() for m in MARKS if m in data]
    return name, why

KNOWN = {}
def main():
    for sub in ('gpu/firmware', 'modem-fw', 'sensors', 'fingerprint', 'bt', 'wifi', 'cell/efs'):
        for d, _, files in os.walk(os.path.join(P, 'device-dump', sub)):
            for f in files:
                p = os.path.join(d, f)
                # Texts and tools of this project are there too; tiny settings files are equal to others by chance
                if 64 <= os.path.getsize(p) <= 256 << 20 and not f.endswith(('.md', '.txt', '.py', '.sh', '.c', '.h')):
                    KNOWN[digest(p)] = os.path.relpath(p, P)
    entries = [l.rstrip('\n').split('=', 1) for l in open(sys.argv[1]) if '=' in l]
    entries = [(n, p) for n, p in entries if os.path.isfile(p)]
    with concurrent.futures.ThreadPoolExecutor(8) as pool:
        bad = [r for r in pool.map(look, entries) if r[1]]
    for name, why in bad:
        print(name + ': ' + ', '.join(why))
    print('%d files checked against %d known ones, %d must not be distributed' % (len(entries), len(KNOWN), len(bad)))
    return 1 if bad else 0

sys.exit(main())
