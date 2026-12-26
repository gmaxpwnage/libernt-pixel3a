# Decode a dump of the phone's RPMh command database (0x20000 bytes from 0x85fe0000). usage: python3 -I cmd-db.py dump [filter]
import struct,sys
d=open(sys.argv[1],'rb').read(); flt=sys.argv[2:] 
print('magic', d[4:8].hex() if len(d)>8 else 'short')
base=8
for i in range(8):
    sid,ho,do,cnt,ver,_=struct.unpack_from('<HHHHHH',d,base+i*16)
    if not sid: continue
    hdrs=base+8*16+8
    for e in range(cnt):
        o=hdrs+ho+e*24
        name,p1,p2,addr,ln,off=struct.unpack_from('<8sIIIHH',d,o)
        n=name.split(b'\0')[0].decode('latin1')
        if flt and not any(f in n for f in flt): continue
        aux=d[hdrs+do+off:hdrs+do+off+ln]
        print(f'{sid} {n:9s} addr {addr:#x} aux {aux.hex(" ",2)}')
