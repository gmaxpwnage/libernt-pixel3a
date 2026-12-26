import struct,sys
b=open(sys.argv[1],'rb').read(); pats=sys.argv[2:]
h=struct.unpack('>10I',b[:40]); so,st=h[2],h[3]; p=so; path=[]; out={}
def s(o):
    e=b.index(b'\0',o); return b[o:e].decode('latin1')
def fmt(v):
    if v and v[-1]==0 and all(32<=c<127 or c==0 for c in v) and v[0]!=0: return repr(v[:-1].decode().split('\0'))
    if len(v)%4==0: return '<'+' '.join('%x'%x for x in struct.unpack('>%dI'%(len(v)//4),v))+'>'
    return v.hex()
while 1:
    t=struct.unpack('>I',b[p:p+4])[0]; p+=4
    if t==1:
        n=s(p); p+=(len(n)+4)&~3; path.append(n); out['/'.join(path) or '/']=[]
    elif t==2: path.pop()
    elif t==3:
        l,n=struct.unpack('>2I',b[p:p+8]); v=b[p+8:p+8+l]; p+=8+((l+3)&~3); out['/'.join(path) or '/'].append((s(st+n),fmt(v)))
    elif t==9: break
for k,v in out.items():
    if not pats: print(k)
    elif any(q in k for q in pats):
        print(k); [print('   ',n,'=',x[:220]) for n,x in v]
