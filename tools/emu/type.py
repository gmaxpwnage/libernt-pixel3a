import socket,sys,time
# type.py monitor-socket "text" ...: types text on the keyboard of the emulator; {ret} {tab} {esc} {win-l} are keys
K={' ':'spc','.':'dot','/':'slash','\\':'backslash','-':'minus','=':'equal',',':'comma',';':'semicolon',"'":'apostrophe',':':'shift-semicolon','_':'shift-minus','"':'shift-apostrophe','>':'shift-dot','%':'shift-5','*':'shift-8','&':'shift-7','|':'shift-backslash'}
s=socket.socket(socket.AF_UNIX); s.connect(sys.argv[1]); s.settimeout(10)
def until():
    b=b''
    while not b.endswith(b'(qemu) '): b+=s.recv(65536)
def key(k): s.sendall(f'sendkey {k} 30\n'.encode()); until(); time.sleep(.07)
until()
for a in sys.argv[2:]:
    i=0
    while i<len(a):
        if a[i]=='{': j=a.index('}',i); key({'win':'meta_l'}.get(a[i+1:j],a[i+1:j]).replace('win-','meta_l-')); i=j+1; continue
        c=a[i]; key(K.get(c) or ('shift-'+c.lower() if c.isupper() else c)); i+=1
