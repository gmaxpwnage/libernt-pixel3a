# Memory image for the GMU: 2 MB at 0xb0000000 seen by the GMU at 0x60000000, plus its page tables behind it.
# usage: python3 -I gpu-hfi.py out.bin
import struct,sys
PHYS=0xb0000000; VA=0x60000000; img=bytearray(0x202000)
def put(o,*w): struct.pack_into('<%dI'%len(w),img,o,*w)
H=0x10000                                  # queue table; queues at H+0x1000, +0x2000, +0x3000
put(H,0,(24+3*48)//4,6,12,3,3)
for i,t in enumerate((10<<8|0,10<<8|4,10<<8|5)):
    put(H+24+48*i,1,VA+H+0x1000*(i+1),t,1024,0,0,1,1,1,0,0,0)
lv=lambda level,mx,ix: level<<16|mx<<8|ix
# (vote, kHz): levels from the phone's command database, frequencies from Android's list
gx=[(0,0),(lv(0x30,3,2),180000),(lv(0x40,3,3),267000),(lv(0x80,3,4),355000),(lv(0xc0,3,5),430000)]
cx=[(0,0),(lv(0x30,3,2),200000)]
pad=lambda v,n:[x for p in v for x in p]+[0]*(2*(n-len(v)))
msgs=[(0,[0,VA+0x30000,0x4000,1]),
 (1,[1<<28|1<<19|1<<17]),
 (4,[len(gx),len(cx)]+pad(gx,16)+pad(cx,4)),
 (3,[1,3,3,5,7]+[0x50034,0x5007c,0x5004c,0,0,0]+[0x40000000,0,0x40000000,0,0,0]+[0x60000001,0x20000001,0x60000001,0,0,0]
    +[0x50000,0x5005c,0x5000c]+[0]*5+[0x40000000]*3+[0]*5+[0]*120),
 (5,[])]
pos=0; ends=[]
for s,(i,p) in enumerate(msgs,1):
    put(H+0x1000+4*pos,s<<20|(len(p)+1)<<8|i,*p); pos+=len(p)+1; ends.append('%x'%pos)
def pte(o,v): struct.pack_into('<Q',img,o,v)
pte(0x200000+8*(VA>>30),(PHYS+0x201000)|3)
pte(0x201000+8*((VA>>21)&511),PHYS|1<<10|1<<6|1)      # block: accessed, read/write, memory type 0
open(sys.argv[1],'wb').write(img); print(' '.join(ends))
