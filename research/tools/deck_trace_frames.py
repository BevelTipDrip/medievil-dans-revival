"""Per-frame timeline of a Deck capture (deck-trace.sh with the APU trace): the frame's GPU job, its hand-over,
the compositor's refresh slots, the GPU clock and power during the job.

    py -3.14 deck_trace_parse.py NAME      (once: NAME.txt.zst -> NAME.pkl)
    py -3.14 deck_trace_frames.py NAME
"""
import pickle, sys, bisect, csv, collections
import numpy as np
def load(base):
    d=pickle.load(open(base+'.pkl','rb'))
    js=sorted((j for j in d['jobs'] if 'run' in j and 'done' in j), key=lambda j:j['run'])
    prev=None
    for j in js:
        j['start']=j['run'] if prev is None else max(j['run'],prev); prev=max(prev or 0,j['done'])
    gc=collections.Counter(j.get('c') for j in js if j.get('by')=='gow3:DrawRec').most_common(1)[0][0]
    big=[j for j in js if j.get('c')==gc and j.get('by')=='gow3:DrawRec' and j['done']-j['start']>2e6 and 'queue' in j]
    apu=list(csv.reader(open(base+'.apu.csv')))
    h=apu[0]; a=np.array([[float(x) for x in r[:13]] for r in apu[1:] if len(r)>=13])
    return d,big,h,a
def pc(v,q): return float(np.percentile(v,q)) if len(v) else float('nan')
def frames(base):
    d,big,h,a=load(base)
    vb=np.array(d['vb'])
    wake=np.array([t for t,w,x in d['marks'] if 'vblank timerfd wakeup' in x])
    paint=np.array([t for t,w,x in d['marks'] if 'paint_all (begin' in x])
    q=np.array([j['queue'] for j in big]); s=np.array([j['start'] for j in big]); dn=np.array([j['done'] for j in big])
    ex=(dn-s)/1e6
    at=a[:,0]
    def avg(col,lo,hi):
        i=np.searchsorted(at,lo); k=np.searchsorted(at,hi)
        if k<=i: i=max(0,min(len(at)-1,i)); return a[i,col]
        return a[i:k,col].mean()
    cols={n:h.index(n) for n in ('gfx_mhz','gfx_busy','socket_mw','cpu_mw','gfx_mw','core0_mhz','core1_mhz','core2_mhz','core3_mhz')}
    mhz=np.array([avg(cols['gfx_mhz'],s[i],dn[i]) for i in range(len(big))])
    sock=np.array([avg(cols['socket_mw'],s[i],dn[i]) for i in range(len(big))])
    cpuw=np.array([avg(cols['cpu_mw'],s[i],dn[i]) for i in range(len(big))])
    gfxw=np.array([avg(cols['gfx_mw'],s[i],dn[i]) for i in range(len(big))])
    core=np.array([np.mean([avg(cols[f'core{c}_mhz'],q[i-1] if i else q[i]-16e6,q[i]) for c in range(4)]) for i in range(len(big))])
    # slot: the first compositor wake-up after the job is done; slack = wake - done
    wi=np.searchsorted(wake,dn); ok=wi<len(wake)
    slack=np.where(ok,(wake[np.minimum(wi,len(wake)-1)]-dn)/1e6,np.nan)
    return dict(d=d,big=big,vb=vb,wake=wake,paint=paint,q=q,s=s,dn=dn,ex=ex,mhz=mhz,sock=sock,cpuw=cpuw,gfxw=gfxw,core=core,wi=wi,slack=slack,a=a,h=h)
if __name__=='__main__':
    for base in sys.argv[1:]:
        f=frames(base); ex=f['ex']; q=f['q']; dn=f['dn']; wake=f['wake']; vb=f['vb']
        sec=(vb[-1]-vb[0])/1e9
        print('######',base,f'{sec:.1f} s')
        print(f' frames {len(ex)/sec:.1f}/s; compositor wake-ups {len(wake)/sec:.1f}/s, paints {len(f["paint"])/sec:.1f}/s; wake-up comes {pc((vb[np.minimum(np.searchsorted(vb,wake),len(vb)-1)]-wake)/1e6,50):.2f} ms before the vblank')
        per=collections.Counter(np.bincount(f['wi'],minlength=len(wake)+1)[:len(wake)].tolist())
        print(f' game frames finished per refresh slot: {sorted(per.items())}')
        print(f' GPU job ms: median {np.median(ex):.2f} p1 {pc(ex,1):.2f} p99 {pc(ex,99):.2f} max {ex.max():.2f} sd {ex.std():.2f}; share over 16.67 ms: {100*(ex>16.667).mean():.1f} %')
        wq=(f['s']-q)/1e6; dq=np.diff(q)/1e6; dd=np.diff(dn)/1e6
        print(f' job waits for the GPU after hand-over: median {np.median(wq):.2f} p10 {pc(wq,10):.2f} p90 {pc(wq,90):.2f} ms; zero-wait (GPU was idle) {100*(wq<0.1).mean():.0f} %')
        print(f' hand-over interval: median {np.median(dq):.2f} sd {dq.std():.2f} p1 {pc(dq,1):.2f} p99 {pc(dq,99):.2f} max {dq.max():.2f}; completion interval: sd {dd.std():.2f} p99 {pc(dd,99):.2f} max {dd.max():.2f}')
        print(f' slack (job done -> next compositor wake-up) ms: median {np.nanmedian(f["slack"]):.2f} p10 {pc(f["slack"][~np.isnan(f["slack"])],10):.2f}')
        m=f['mhz']; work=ex*m/1000
        print(f' GPU clock during the job MHz: median {np.median(m):.0f} p1 {pc(m,1):.0f} p99 {pc(m,99):.0f} sd {m.std():.0f}; corr(job ms, clock) {np.corrcoef(ex,m)[0,1]:+.2f}')
        print(f' job ms x clock (work, GHz-ms): median {np.median(work):.2f} sd {work.std():.2f} ({100*work.std()/work.mean():.1f} %) vs job ms sd {100*ex.std()/ex.mean():.1f} %')
        print(f' power W: socket median {np.median(f["sock"])/1000:.1f} p99 {pc(f["sock"],99)/1000:.1f}; cpu {np.median(f["cpuw"])/1000:.1f}; gpu {np.median(f["gfxw"])/1000:.1f}; CPU core clock median {np.median(f["core"]):.0f} MHz p1 {pc(f["core"],1):.0f} p99 {pc(f["core"],99):.0f}; corr(GPU clock, cpu W) {np.corrcoef(m,f["cpuw"])[0,1]:+.2f}; corr(GPU clock, socket W) {np.corrcoef(m,f["sock"])[0,1]:+.2f}')
        a=f['a']; h=f['h']; print(f' whole capture: GPU busy median {np.median(a[:,h.index("gfx_busy")]):.0f} %, GPU clock min {a[:,h.index("gfx_mhz")].min():.0f} max {a[:,h.index("gfx_mhz")].max():.0f}')
        print(' per 3 s: fps | job ms med / max | clock MHz | socket W cpu W gpu W | core MHz | slots without a frame')
        counts=np.bincount(f['wi'],minlength=len(wake)+1)[:len(wake)]
        for s0 in range(0,int(sec),3):
            mk=((dn-vb[0])/1e9>=s0)&((dn-vb[0])/1e9<s0+3); wk=((wake-vb[0])/1e9>=s0)&((wake-vb[0])/1e9<s0+3)
            if mk.sum()<5: continue
            print(f'  {s0:2d}s {mk.sum()/3:5.1f} | {np.median(ex[mk]):5.2f} / {ex[mk].max():5.2f} | {np.median(m[mk]):5.0f} | {np.median(f["sock"][mk])/1000:5.1f} {np.median(f["cpuw"][mk])/1000:4.1f} {np.median(f["gfxw"][mk])/1000:4.1f} | {np.median(f["core"][mk]):5.0f} | {(counts[wk]==0).sum()}')
