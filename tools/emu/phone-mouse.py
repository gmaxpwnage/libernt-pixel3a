import socket,json,sys,time
# phone-mouse.py qmp-socket x,y [x,y ...]: clicks at points of an 800x600 screen; "hold:x,y" presses for 0.9 s; "drag:x,y,x,y"; "right:x,y"; "move:x,y"
s=socket.socket(socket.AF_UNIX); s.connect(sys.argv[1]); f=s.makefile('rw')
def cmd(n,**a):
    f.write(json.dumps({'execute':n,'arguments':a})+'\n'); f.flush()
    while True:
        r=json.loads(f.readline())
        if 'return' in r or 'error' in r: return r
f.readline(); cmd('qmp_capabilities')
def move(x,y): cmd('input-send-event',events=[{'type':'abs','data':{'axis':a,'value':int(v*32767/m)}} for a,v,m in (('x',x,800),('y',y,600))]); time.sleep(.12)
def btn(b,d): cmd('input-send-event',events=[{'type':'btn','data':{'button':b,'down':d}}]); time.sleep(.12)
for a in sys.argv[2:]:
    k,_,p=a.rpartition(':'); v=[int(c) for c in p.split(',')]
    move(*v[:2])
    if k=='move': continue
    b='right' if k=='right' else 'left'; btn(b,True)
    if k=='hold': time.sleep(.9)
    if k=='drag':
        for i in range(1,9): move(v[0]+(v[2]-v[0])*i/8,v[1]+(v[3]-v[1])*i/8)
    btn(b,False); time.sleep(.25)
s.close()
