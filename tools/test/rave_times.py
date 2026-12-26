"""rave_times.py LOG FILE.beat DIFFICULTY(0-2): do the notes the scripts made come at the chart's times? LOG of a run with MAD2_MP_AUTO=1000 MAD2_MP_TRACE=2 (hit = made + 1.017 s). The same small delay everywhere (0.05-0.1 s) is the sound's own start."""
import os, re, sys; sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'rave')); import beatmap
m=beatmap.Map.load(sys.argv[2]); m=m.convert() if m.kind=='mad2' else m; d=int(sys.argv[3])
t=open('%s'%sys.argv[1],errors='replace').read()
t0=float(re.search(r'([\d.]+) sound Rave_Music',t)[1]); hit=[float(x)-t0-.017 for x in re.findall(r'mad1play +([\d.]+) Reactor_ALL#\d+ -> scale it up',t)]
want=[(m.time(k)) for k in sorted(m.n) if m.n[k][d]!='-']; e=[a-b for a,b in zip(hit,want)]
print(sys.argv[1],m.title,'wanted',len(want),'hit',len(hit),'hit minus wanted: from %.3f to %.3f s'%(min(e),max(e)), '| end', re.findall(r'mad1play +([\d.]+) (Song0._New_Master#\d+ -> [a-z][a-z ]+)',t)[-1])
