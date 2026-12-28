"""More players (native_figures.h): put the bodies for players 2 to 4 into global.bld, which stays loaded, so every level has them.

usage: python3 -I figures_global.py GLOBAL_level.bld RETAIL_DIR OUT.bld      RETAIL_DIR: the untouched Waterhole, RitesOfPassage and Wooing_Gloria .level.bld

All are cutscene figures without a script; nothing of them refers to anything else of its level. They go to the end: other levels refer to global's list by position.
native_figures.h finds them by the name of their model."""
import os, sys
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path[:0] = [os.path.join(HERE, '..', 'costumes'), os.path.join(HERE, '..', 'mango_uttp')]
from igzappend import Appender, Job  # noqa: E402
from igz import Level  # noqa: E402
FIGURES = {'Waterhole': ['Cutscene_lion', 'Cutscene_Giraffe_Dummy'], 'RitesOfPassage': ['Cutscene_Zuba_RoP', 'Cutscene_Makunga_RoP'], 'Wooing_Gloria': ['Hippo1_Dummy', 'Hippo2_Dummy', 'Moto_Dummy']}

def main():
    out = sys.argv[3]; app = Appender(Level(sys.argv[1])); app.new_section_ok = True
    for lv, names in FIGURES.items():
        G = Level(os.path.join(sys.argv[2], lv + '.level.bld'))
        src = [a for n in names for a in G.objects if G.obj_class(a) == 'ActorInfo' and G.name(a) == n]
        if len(src) != len(names): raise SystemExit(f'{lv}: {len(src)} of {names}')
        app.add(Job(G, src, label=lv))
    app.plan(); data = app.build(); open(out, 'wb').write(data); print(out, len(data))

if __name__ == '__main__': main()
