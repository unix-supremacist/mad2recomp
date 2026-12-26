# who.py FILE ACTOR... : script ops that use an actor
import sys,os; sys.argv0=sys.argv; import importlib.util; A=sys.argv[1:]; sys.path.insert(0,os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'content'))
s=importlib.util.spec_from_file_location('d',os.path.join(os.path.dirname(os.path.abspath(__file__)), 'igs_dis.py')); d=importlib.util.module_from_spec(s); s.loader.exec_module(d)
from igs import *
e=Edit(A[0]); u=e.u; T={a for n in A[1:] for a in u.find('ActorInfo',n)+u.find('ValueInfo',n)+u.find('ScriptSet',n)}
for si in u.find('ScriptInfo'):
    try: sc=e.script(u.name(si))
    except (Exception,SystemExit): continue
    for pc,o in enumerate(sc.ops):
        if e.reach(o)&T: d.show(e,sc,pc,pc+1,lambda *a: print(u.name(si).split('/')[-1],' '.join(map(str,a))[:130]))
