import sys,os; sys.path.insert(0,os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'content'))
import importlib.util; s=importlib.util.spec_from_file_location('d',os.path.join(os.path.dirname(os.path.abspath(__file__)), 'igs_dis.py')); d=importlib.util.module_from_spec(s); s.loader.exec_module(d)
from igs import *; from igzappend import top_list
G=Level(os.path.join(os.environ['WORK'], 'retail/global.level.bld')); K={glob_key(i):str(G.name(a)) for i,a in enumerate(top_list(G)) if a in G.objects and 'filename' in str(G.name(a))}
e=Edit(sys.argv[1]); u=e.u
for si in u.find('ScriptInfo'):
    try: k=e.script(u.name(si))
    except (Exception,SystemExit): continue
    for pc,o in enumerate(k.ops):
        h=[K[u.ext_keys[i]] for i in ext_words(e,o) if u.ext_keys[i] in K]
        if h: print(u.name(si).split('/')[-1],pc,u.obj_class(o),h); d.show(e,k,pc-2,pc+5,lambda *a: print('   ',' '.join(map(str,a))[:130]))
