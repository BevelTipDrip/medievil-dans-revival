import sys, zlib
sys.path.insert(0, r'c:\Users\Ty\MediEvil\medievil_2019_pc_port\research\tools')
import uasset_props as U
from ue4_override import paks_dir, read_index
game = r'E:\MediEvil\CUSA11227-0102'
paks = sorted(paks_dir(game).glob('pakchunk*-ps4*.pak'), key=lambda p: int(p.stem.split('-')[0][8:]), reverse=True)
seen=set(); hits=[]
for pak in paks:
    idx = read_index(pak)
    for n,(o,s,c,b) in idx.items():
        if not n.endswith('.umap') or n in seen: continue
        seen.add(n)
        with open(pak,'rb') as f:
            if c: continue
            f.seek(o+53); h=f.read(s)
        if b'ConfigBoomExtensionRate' in h: hits.append(n)
for n in hits:
    try: p = U.read(game, n)
    except Exception as e: print(n, 'ERR', e); continue
    for i,(c,on,o,s) in enumerate(p.exports):
        if 'CameraArea' in str(c):
            try: pr = dict(p.export_props(i))
            except Exception: continue
            if 'ConfigBoomExtensionRate' in pr:
                print(n.split('/')[-1], c, on, 'rate', pr['ConfigBoomExtensionRate'], 'boom', pr.get('BoomLength'), 'probe', pr.get('ProbeSizeEffective'))
print("umaps", len(seen), "hits", hits)
