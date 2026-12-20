"""Parse a Deck system trace (deck-trace.sh) once into NAME.pkl: run spans, wake-up waits, GPU jobs, vblanks,
the compositor's and Mesa's markers. Python 3.14.
"""
import re, collections, pickle, sys
from compression import zstd
RX=re.compile(r'\s*(.+?)-(\d+)\s+\[(\d+)\]\s+\S+\s+(\d+)\.(\d+):\s+(\w+):\s*(.*)')
SW=re.compile(r'prev_comm=(.*?) prev_pid=(\d+) prev_prio=\d+ prev_state=(\S+) ==> next_comm=(.*?) next_pid=(\d+)')
WK=re.compile(r'comm=(.*?) pid=(\d+) prio=\d+ target_cpu=(\d+)')
F=re.compile(r'fence=(\d+:\d+)'); C=re.compile(r'client_id:(\d+)')
def parse(base):
    game={int(l.split(' ',1)[0]):l.strip().split(' ',1)[1] for l in open(base+'.threads.txt',encoding='utf-8',errors='replace') if l.split(' ',1)[0].isdigit()}
    jobs={}; vb=[]; on={}; spans=[]; marks=[]; woken={}; waits=[]
    for l in zstd.open(base+'.txt.zst','rt',encoding='utf-8',errors='replace'):
        m=RX.match(l)
        if not m: continue
        cpu=int(m.group(3)); t=int(m.group(4))*10**9+int(m.group(5).ljust(9,'0')[:9]); e=m.group(6); r=m.group(7)
        if e=='sched_switch':
            s=SW.search(r)
            if not s: continue
            prev=int(s.group(2)); nxt=int(s.group(5))
            if cpu in on and on[cpu][0]==prev and prev:
                spans.append((on[cpu][1],t,game.get(prev) or ('~'+s.group(1)),cpu,prev))
            on[cpu]=(nxt,t)
            if nxt in woken: waits.append((woken.pop(nxt),t,game.get(nxt) or ('~'+s.group(4)),nxt))
        elif e=='sched_wakeup':
            w=WK.search(r)
            if w: woken.setdefault(int(w.group(2)),t)
        elif e.startswith('drm_sched_job_'):
            f=F.search(r)
            if f:
                j=jobs.setdefault(f.group(1),{}); j.setdefault(e.rsplit('_',1)[1],t)
                c=C.search(r)
                if c: j['c']=c.group(1)
                if e.endswith('queue'): j['by']=m.group(1).strip()
        elif e=='drm_vblank_event': vb.append(t)
        elif e=='print': marks.append((t,m.group(1).strip(),r[:120]))
    return dict(game=game,jobs=list(jobs.values()),vb=vb,spans=spans,marks=marks,waits=waits)
if __name__=='__main__':
    for b in sys.argv[1:]:
        d=parse(b); pickle.dump(d,open(b+'.pkl','wb')); print(b,len(d['spans']),'spans',len(d['jobs']),'jobs',len(d['vb']),'vblanks',len(d['marks']),'marks')
