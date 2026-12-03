import sys, struct, capstone
elf = open(r'c:\Users\Ty\MediEvil\medievil_2019_pc_port\out\eboot.elf','rb').read()
phoff, = struct.unpack_from('<Q', elf, 0x20); es, n = struct.unpack_from('<HH', elf, 0x36)
segs=[]
for i in range(n):
    k,_,fo,va,_,fs,_,_ = struct.unpack_from('<IIQQQQQQ', elf, phoff+i*es)
    if k==1: segs.append((va,fo,fs))
def rd(va, size):
    for v,fo,fs in segs:
        if v<=va<v+fs: return elf[fo+va-v: fo+va-v+size]
md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_64)
a = int(sys.argv[1],16); size=int(sys.argv[2],16)
for ins in md.disasm(rd(a,size), a):
    print(f'{ins.address:08x}: {ins.mnemonic} {ins.op_str}')
