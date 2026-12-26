# GPU step G2b data. usage: python3 -I gpu-core.py ring out.bin | regs | names NAME...
import re,struct,sys
import os; P=os.path.dirname(os.path.dirname(os.path.abspath(__file__)))+'/libernt/submodules/mesa/src/freedreno/registers/adreno/a6xx.xml'
R={}
for l in open(P):
    m=re.search(r'<(?:reg32|reg64) offset="(0x[0-9a-fA-F]+)" name="(\w+)"',l)
    if m and ('variants' not in l or 'A6XX' in l): R.setdefault(m[2],int(m[1],16))
adr=lambda n,k=0:'%x'%(0x5000000+4*(R[n]+k))
odd=lambda v:(bin(v).count('1')&1)^1
pkt7=lambda op,*p:[0x70000000|len(p)|odd(len(p))<<15|op<<16|odd(op)<<23,*p]
if sys.argv[1]=='ring':
    a=pkt7(0x48,0x2f,3,0x20000000,0,0,0,0,0); b=pkt7(0x66,0); c=pkt7(0x3d,0x60060000,0,0xcafe0615)
    w=a+b+c; open(sys.argv[2],'wb').write(struct.pack('<%dI'%len(w),*w)); print('%x %x %x'%(len(a),len(a+b),len(w)))
elif sys.argv[1]=='names':
    print(' '.join(adr(n) for n in sys.argv[2:]))
else:
    T=0x1fffffffff000
    w=[('GBIF_HALT',0),('RBBM_GBIF_HALT',0),('RBBM_SECVID_TSB_CNTL',0),('RBBM_SECVID_TSB_TRUSTED_BASE',0,1),('RBBM_SECVID_TSB_TRUSTED_SIZE',0)]
    w+=[(n+'_ADDR_MODE_CNTL',1) for n in 'CP VSC GRAS RB PC HLSQ VFD VPC UCHE SP TPL1 RBBM_SECVID_TSB'.split()]
    w+=[('RBBM_VBIF_CLIENT_QOS_CNTL',3),('RBBM_PERFCTR_GPU_BUSY_MASKED',0xffffffff),('UCHE_WRITE_RANGE_MAX',T+0xfc0,1),('UCHE_TRAP_BASE',T,1),
        ('UCHE_WRITE_THRU_BASE',T,1),('UCHE_GMEM_RANGE_MIN',0x100000,1),('UCHE_GMEM_RANGE_MAX',0x17ffff,1),('UCHE_FILTER_CNTL',0x804),
        ('UCHE_CACHE_WAYS',4),('CP_ROQ_THRESHOLDS_2',0x010000c0),('CP_ROQ_THRESHOLDS_1',0x8040362c),('CP_MEM_POOL_SIZE',128),('PC_DBG_ECO_CNTL',0x18000),
        ('CP_AHB_CNTL',1),('RBBM_PERFCTR_CNTL',1),('RBBM_INTERFACE_HANG_INT_CNTL',0x401fffff),('UCHE_CLIENT_PF',0x81),
        ('CP_SQE_INSTR_BASE',0x60050000,1),('CP_RB_BASE',0x60040000,1),('CP_RB_CNTL',0x0800020c)]
    miss=[x[0] for x in w if x[0] not in R]
    if miss: sys.exit('not in the register list: '+' '.join(miss))
    for x in w:
        print(adr(x[0])+':%x'%(x[1]&0xffffffff))
        if len(x)>2: print(adr(x[0],1)+':%x'%(x[1]>>32))
