"""Cross-references in the game image (out/eboot.elf, 01.02; run from the repo root): direct callers of an address,
rip-relative references, relocated pointers, function starts, strings a code range refers to. Used to name code
found by CPU samples (deck-perf.sh): guest offset = the ELF virtual address.

    from eboot_xref import callers, lea_refs, fstart, strings, find_ptr
"""
import struct, numpy as np, capstone
elf=open('out/eboot.elf','rb').read()
SEG=[(0,0x4000,0x4d098c0),(0x5600000,0x5364000,0x1e1f28)]
def rd(va,n):
    for v,o,s in SEG:
        if v<=va<v+s: return elf[o+va-v:o+va-v+n]
    return b''
code=np.frombuffer(elf,dtype=np.uint8,count=0x4d098c0,offset=0x4000)
_e8=np.where((code[:-5]==0xE8)|(code[:-5]==0xE9))[0]
_rel=np.frombuffer(elf,dtype='<i4',count=(0x4d098c0-8)//1*0+0,offset=0) if False else None
def callers(target):
    pos=_e8
    rel=(code[pos+1].astype(np.int64)|(code[pos+2].astype(np.int64)<<8)|(code[pos+3].astype(np.int64)<<16)|(code[pos+4].astype(np.int8).astype(np.int64)<<24))
    return [int(p) for p in pos[(pos+5+rel)==target]]
def lea_refs(target):
    # rip-relative disp32 anywhere: find positions where pos+4+disp == target, preceded by a modrm with rip base (mod=00 rm=101)
    out=[]
    d=np.frombuffer(elf,dtype=np.uint8,count=0x4d098c0,offset=0x4000)
    for lo in range(0,len(d)-8,1<<24):
        hi=min(len(d)-8,lo+(1<<24)); pos=np.arange(lo,hi,dtype=np.int64)
        disp=(d[lo:hi].astype(np.int64)|(d[lo+1:hi+1].astype(np.int64)<<8)|(d[lo+2:hi+2].astype(np.int64)<<16)|(d[lo+3:hi+3].astype(np.int8).astype(np.int64)<<24))
        hit=pos[(pos+4+disp)==target]
        out+=[int(p) for p in hit if p>=2 and (d[p-1]&0xC7)==0x05]
    return out
def fstart(a):
    for s in range(a,a-0x4000,-1):
        if rd(s,4)==b'\x55\x48\x89\xe5' and (s&0xf)==0: return s
def string_at(va):
    b=rd(va,200)
    if not b: return None
    a=b.split(b'\0')[0]
    if len(a)>=5 and all(32<=c<127 for c in a): return a.decode()
    try:
        u=b.decode('utf-16-le').split('\0')[0]
        if len(u)>=4 and all(32<=ord(c)<127 for c in u): return 'L"'+u+'"'
    except Exception: pass
md=capstone.Cs(capstone.CS_ARCH_X86,capstone.CS_MODE_64); md.detail=True
def strings(lo,hi):
    out=[]
    for ins in md.disasm(rd(lo,hi-lo),lo):
        if 'rip' in ins.op_str:
            for op in ins.operands:
                if op.type==capstone.x86.X86_OP_MEM and op.mem.base==capstone.x86.X86_REG_RIP:
                    s=string_at(ins.address+ins.size+op.mem.disp)
                    if s and s not in out: out.append(s)
    return out
def find_ptr(value):
    pat=struct.pack('<Q',value); out=[]; i=0
    for v,o,s in SEG:
        blob=elf[o:o+s]; i=blob.find(pat)
        while i>=0: out.append(v+i); i=blob.find(pat,i+1)
    return out
