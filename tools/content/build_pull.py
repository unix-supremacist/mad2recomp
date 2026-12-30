"""build_pull.py BASE_DIR OUT_DIR RETAIL_DIR: the cheats Monkey Magnet (Cheat_MonkeyMagnet, which also catches cubs) and Fruit Magnet (Cheat_FruitMagnet): what is within 50 feet comes to the player.

Cubs (Rites of Passage, "get the cubs", RoP_Cub.ai): a cub is caught by touching it and runs away from Alex at up to 45 feet a second. Only the one whose turn it is, once its close-up is over ($cutscene state 3).
  It changes to the behaviour of the close-up, which does nothing at 5, and slides to him through whatever is in between; once it is on its way it always arrives.
Peppers (Pepper.ai, seven levels, for Gloria): the lines in front of the insertion are "she is the player", "it is there" and "nothing else is going on". Its own hovering, which sets the height again every frame,
  has to stop meanwhile. A pepper goes back to its place when it is eaten, grows again there after five seconds and comes to her again two seconds later. By then her charge (up to five seconds) is over, so she can be
  steered for a moment before the next one. (Until rc8 it stayed there until she had been more than 60 feet away: that looked as if the cheat worked only once.)
Carrots and grass (Marty_GrassPickup.ai, two levels): they fly to him by themselves from 8 feet; with the cheat from 50. One that was on its way when his meter became full goes back to its place.
Not touched: durians (build_durian.py), mangoes, the green peppers in the caves (they follow her anyway).
The distance is made shorter, by 1 foot * the frame time in 1/60 s: 60 feet a second as seen from the player, however fast he is."""
import os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from igs import Edit      # noqa: E402
from lines import Lines      # noqa: E402
B, O, R = sys.argv[1:4]
Lines.globals_from(f'{R}/global.level.bld', f'{O}/global_index.json')
P = '[ActorInfo.players SetVariant.first]'
AWAY = f'[SELF PositionMeasurement.distance] from {P}'
NEARER = f'{AWAY} = ({AWAY} - [System.Frame Rate Scale])'


def level(name):
    p = f'{O}/{name}.level.bld'; e = Edit(p if os.path.exists(p) else f'{B}/{name}.level.bld'); return e, p


def script(e, n): u = e.u; return e.script(next(u.name(a) for a in u.find('ScriptInfo') if (u.name(a) or '').endswith('/' + n)))


def kinds(e, sc): return [e.u.obj_class(o)[2:] for o in sc.ops]


def cubs(e):
    sc = script(e, 'RoP_Cub.ai'); L = Lines(e, sc); k = kinds(e, sc)
    assert k[71:73] == ['CheckValue', 'CheckValue'] and sc.br(71) == sc.br(72) == 88 and k[89:91] == ['UserBehavior', 'CheckValue'] and k[158:160] == ['CheckValue', 'FlowBehavior'], k[70:92]
    L.insert(72, f'''
        IF [G:Monkey_Magnet] >= 2 else on
        IF [$cutscene state] == 3 else on
        IF {AWAY} <= 50 else on
        [$cutscene state] = 5
        [SELF ActorInfo.collision volume CollisionInfo.interacts with level mesh] = 0
        [SELF ActorInfo.movement ActorPhysics.gravity max speed] = 0
        [SELF ActorInfo.velocity VectorMeasurement.length] = 0
        BEHAVIOR 89
        on:
        IF [$cutscene state] == 5 else out
        IF {AWAY} > 2 else out
        {NEARER}
        out:''')


def peppers(e):
    sc = script(e, 'Pepper.ai'); L = Lines(e, sc); k = kinds(e, sc)
    assert len(k) == 219 and k[51:53] == ['CheckValue', 'FindVariable'] and k[56:62] == ['CheckValue'] + ['SetValue'] * 4 + ['SetBehavior'] and k[121] == 'SetValue' and k[138] == k[142] == k[212] == 'UserBehavior' and k[213:218] == ['CheckValue', 'SetBehavior'] + ['SetValue'] * 3, k
    L.insert(51, f'''
        IF [G:Fruit_Magnet] >= 2 else out
        IF [$reset time] > 0 else pull
        IF [System.Script Timer] >= [$reset time] else out
        [$reset time] = 0
        pull:
        IF {AWAY} <= 50 else out
        IF {AWAY} > 1 else out
        {NEARER}
        out:''')
    L.insert(60, '''
        IF [G:Fruit_Magnet] >= 2 else out
        COPY 121
        out:''')      # (back to its place)
    for at in (139, 143):      # the hovering, under water and above
        L.insert(at, f'''
        IF [G:Fruit_Magnet] >= 2 else on
        IFREF {P} == [Actor:Gloria] else on
        IF [SELF Placement.tint ColorMeasurement.alpha] == 255 else on
        IF [$reset time] <= 0 else on
        IF {AWAY} <= 50 else on
        END
        on:''')
    L.insert(217, '[$reset time] = ([System.Script Timer] + 2)')      # (it has grown again: inside the condition)


def carrots(e):
    sc = script(e, 'Marty_GrassPickup.ai'); L = Lines(e, sc); k = kinds(e, sc)
    assert k[24:28] == ['CheckValue', 'SetValue', 'Flow', 'CheckValue'] and k[61:65] == ['CheckValue', 'CheckValue', 'SetValue', 'SetValue'] and sc.br(61) == 70, k[20:72]
    L.insert(26, '''
        IF [G:Fruit_Magnet] >= 2 else out
        IF [$moving] == 0 else out
        [$moving] = 1
        [SELF PositionMeasurement.distance] from [SELF AbstractPlacement.origin] = 0
        out:''')
    L.insert(61, f'''
        IF [G:Fruit_Magnet] >= 2 else out
        IF {AWAY} <= 50 else out
        GOTO @62
        out:''')


DO = {'RitesOfPassage': (cubs, peppers), 'MartyRace': (carrots,), 'IslandFever': (peppers, carrots)}
for l in ('BraveNewWild', 'Prepare2Launch_Plane', 'Watercaves', 'Waterhole', 'Wooing_Gloria'): DO[l] = (peppers,)
if __name__ == '__main__':
    for l in sys.argv[4:] or DO:
        e, p = level(l)
        if any(e.u.ext_keys.count(Lines.known[k]) for k in ('Monkey_Magnet', 'Fruit_Magnet')): print(l, 'pulled already'); continue
        for f in DO[l]: f(e)
        e.save(p); print('magnets:', l, ', '.join(f.__name__ for f in DO[l]))
