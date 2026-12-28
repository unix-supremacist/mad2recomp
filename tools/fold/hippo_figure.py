"""LOCAL test (more players): bring a female hippo's figure from Wooing Gloria into another level, for the doubles of Gloria.

usage: python3 -I hippo_figure.py LEVEL_level.bld WOOING_GLORIA_level.bld OUT.bld

Hippo1_Dummy is a cutscene figure without a script: 449 small objects and 16 pieces of data, nothing of it refers to anything else of its level. HippoAnna has Gloria's own skeleton without some bones of the face.
native_figures.h finds it by the name of its model."""
import os, sys
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path[:0] = [os.path.join(HERE, '..', 'costumes'), os.path.join(HERE, '..', 'mango_uttp')]
from igzappend import Appender, Job  # noqa: E402
from igz import Level  # noqa: E402
NAME = 'Hippo1_Dummy'

def main():
    W, G = Level(sys.argv[1]), Level(sys.argv[2])
    def actors(u): return [a for a in u.objects if u.obj_class(a) == 'ActorInfo' and u.name(a) == NAME]
    src = actors(G)
    if len(src) != 1 or actors(W): raise SystemExit(f'{NAME}: {len(src)} in the source, {len(actors(W))} in the level')
    app = Appender(W); app.new_section_ok = True; app.add(Job(G, src, label=NAME)); app.plan()
    data = app.build(); open(sys.argv[3], 'wb').write(data); print(NAME, '->', sys.argv[3], len(data))

if __name__ == '__main__': main()
