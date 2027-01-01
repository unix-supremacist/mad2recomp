"""build_monkey_global.py BASE_DIR OUT_DIR: copy the reusable MonkeyPickup assets into global.bld.

The monkey pickup (script, chimp model + animations, HUD sprites/strings, sounds, particle
and helmet actor) is appended to global.bld so a romhack level without a native monkey
collectible can still spawn one from the global actor template.  Existing global top-level
positions stay unchanged; the new entries are strictly appended.

Waterhole's MonkeyPickup.ai points directly at a few per-level objects.  Melman's
ActorInfo is replaced with an existing global ActorInfo (a never-matching player check),
while the two camera objects and PlayerDying are cloned as named global objects.  The
script and all its remaining dependencies are cloned from the finished Waterhole
level (after its monkey cheat/rate edits, before the romhack script patch runs).
"""
import bisect, json, os, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from igs import Edit, glob_key
from igzappend import Level, Job, top_list
from pak import Pak
from texts import LANGS

B, O = sys.argv[1:3]

src_wh = f'{O}/Waterhole.level.bld'
W = Level(src_wh if os.path.exists(src_wh) else f'{B}/Waterhole.level.bld')
u = Level(f'{O}/global.level.bld')

root = W.find('ActorInfo', 'MonkeyPickup')
if len(root) != 1:
    raise SystemExit(f'Waterhole ActorInfo MonkeyPickup: {len(root)} objects')
root = root[0]
p = f'{O}/global_index.json'
ix = json.load(open(p))
if 'monkey' in ix or [a for a in u.objects if u.obj_class(a) == 'ActorInfo' and u.name(a) == 'MonkeyPickup']:
    raise SystemExit('global already has monkey entries (build_monkey_global.py run twice?)')

def one(cls, name):
    h = W.find(cls, name)
    if len(h) != 1:
        raise SystemExit(f'Waterhole {cls} {name}: {len(h)} objects')
    return h[0]

melman = one('ActorInfo', 'Melman')
cam_lazy = one('CameraInfo', 'Third Person Lazy Camera')
cam_swim = one('CameraInfo', 'Gloria Swim Cam')
player_dying = one('ValueInfo', 'PlayerDying')
# A global ActorInfo that is never a player and has no gameplay side effects on its own.
safe_actor = [a for a in u.objects if u.obj_class(a) == 'ActorInfo' and u.name(a) == 'PauseController']
if len(safe_actor) != 1:
    raise SystemExit(f'global ActorInfo PauseController: {len(safe_actor)} objects')
safe_actor = safe_actor[0]

old_top = top_list(u)
old_n = len(old_top)
def shape(lv, a):
    return (lv.obj_class(a), lv.name(a)) if a in lv.objects else None
old_shape = [shape(u, a) for a in old_top]

e = Edit(f'{O}/global.level.bld')
e.app.new_section_ok = True
holder = {}
def boundary(a):
    if a == melman:
        return ('u', safe_actor)
    if a in (cam_lazy, cam_swim, player_dying):
        return ('job', holder['job'], a)
    return None

job = e.app.add(Job(W, [root, cam_lazy, cam_swim, player_dying], boundary=boundary,
                    renames={cam_lazy: 'Monkey_Global_ThirdPersonLazyCamera',
                             cam_swim: 'Monkey_Global_GloriaSwimCam',
                             player_dying: 'Monkey_Global_PlayerDying'},
                    label='monkey'))
holder['job'] = job

def fix_glob_rext(app):
    # A clone from a level keeps external keys that name the global entries other levels
    # bound by key (glob_key(i)); while loading global.bld itself those keys do not
    # resolve.  Point the slots straight at the existing global top-level objects.
    w = holder['job'].src
    gmap = {glob_key(i): a - u.sec1 for i, a in enumerate(top_list(u)) if a in u.objects}
    n = 0
    for a in holder['job'].order:
        sz = w.osize(a); no = app.off(holder['job'], a)
        j = bisect.bisect_left(w.rext_locs, a)
        while j < len(w.rext_locs) and w.rext_locs[j] < a + sz:
            loc = w.rext_locs[j]; j += 1
            key = w.ext_keys[w.word(loc) & 0x7fffffff]
            if key in gmap:
                o = no + (loc - a)
                struct.pack_into('<I', app.sec, o, gmap[key])
                app.drop_rext.add(o); app.extra_rofs.append(o); n += 1
    for a, (arr, cnt, es) in holder['job'].arrays.items():
        if es != 4:
            continue
        no = holder['job'].arr_off[a]
        for k in range(cnt):
            src = arr + k * 4
            if src in w.fix[7]:
                key = w.ext_keys[w.word(src) & 0x7fffffff]
                if key in gmap:
                    o = no + k * 4
                    struct.pack_into('<I', app.sec, o, gmap[key])
                    app.drop_rext.add(o); app.extra_rofs.append(o); n += 1
    print('fixed glob rext', n)

e.app.post(fix_glob_rext)
e.save(f'{O}/global.level.bld')

g = Level(f'{O}/global.level.bld')
nt = top_list(g)
assert len(nt) > old_n
for i, sh in enumerate(old_shape):
    if shape(g, nt[i]) != sh:
        raise SystemExit(f'global list moved at {i}: {sh} -> {shape(g, nt[i])}')

def place(cls, name):
    h = [i for i in range(old_n, len(nt)) if nt[i] in g.objects and g.obj_class(nt[i]) == cls and g.name(nt[i]) == name]
    if len(h) != 1:
        raise SystemExit(f'new global {cls} {name}: {h}')
    return h[0]

wanted = {
    'MonkeyPickup': ('ActorInfo', 'MonkeyPickup'),
    'Scuba_hat': ('ActorInfo', 'Scuba_hat'),
    'Monkey_Global_ThirdPersonLazyCamera': ('CameraInfo', 'Monkey_Global_ThirdPersonLazyCamera'),
    'Monkey_Global_GloriaSwimCam': ('CameraInfo', 'Monkey_Global_GloriaSwimCam'),
    'Monkey_Global_PlayerDying': ('ValueInfo', 'Monkey_Global_PlayerDying'),
    'Monkey_MonkeysCollected': ('SpriteInfo', 'Monkeys Collected (Number)'),
    'Monkey_Name': ('SpriteInfo', 'Monkey Name'),
    'Monkey_Bar': ('SpriteInfo', 'Monkey Bar'),
    'Monkey_ModelSprite': ('SpriteInfo', 'Monkey (Model)'),
    'Monkey_WordSprite': ('SpriteInfo', 'Monkey (Word)'),
    'Monkey_CollectedSprite': ('SpriteInfo', 'Collected (Word)'),
    'Monkey_Sound_Hit': ('SoundInfo', 'MonkeyPickup_Hit01'),
    'Monkey_Sound_Success': ('SoundInfo', 'MonkeyPickup_SuccessStab'),
    'Monkey_Sound_Crazy': ('SoundInfo', 'MonkeyPickup_CrazyMusic'),
    'Monkey_Sound_Dong': ('SoundInfo', 'MonkeyPickup_CounterDong'),
    'Monkey_Sound_Bar': ('SoundInfo', 'MonkeyPickup_SlideBar'),
    'Monkey_Sound_Loop': ('SoundInfo', 'MonkeyPickup_MonkeySounds'),
    'Monkey_Particle': ('ParticleInfo', 'Water_SwimUnder_Bubbles'),
    'Monkey_String': ('StringInfo', 'Monkey'),
    'Monkey_String_Collected': ('StringInfo', 'Collected'),
    'Monkey_String_Number': ('StringInfo', 'Monkey Number'),
}
monkey = {k: place(*v) for k, v in wanted.items()}

# The three cloned StringInfos are at the end of global's file order and need
# their texts appended to every language pack (fitting the count of non-^
# StringInfos).  Waterhole has the first seven languages; the three extra
# languages come from the separate releases and have no Waterhole pack, so
# their global HUD falls back to English.
w_names = [W.name(a) for a in W.find('StringInfo') if not (W.name(a) or '').startswith('^')]
g_names = [g.name(a) for a in g.find('StringInfo') if not (g.name(a) or '').startswith('^')]
assert g_names[-3:] == ['Monkey', 'Collected', 'Monkey Number'], g_names[-3:]
wp0 = Pak(f'{B}/Waterhole.ENGLISH.pak')
extra_texts = {}
for l in LANGS:
    src = f'{B}/Waterhole.{l}.pak'
    if os.path.exists(src):
        wp = Pak(src)
        texts = [wp.texts[w_names.index(n)] for n in g_names[-3:]]
    else:
        texts = [wp0.texts[w_names.index(n)] for n in g_names[-3:]]
    gp = Pak(f'{O}/global.{l}.pak')
    assert len(gp.texts) == len(g_names) - 3, (l, len(gp.texts), len(g_names))
    extra_texts[l] = texts
ix['monkey'] = monkey
json.dump(ix, open(p, 'w'))
for l in LANGS:
    gp = Pak(f'{O}/global.{l}.pak')
    gp.texts = gp.texts + extra_texts[l]
    gp.save(f'{O}/global.{l}.pak')
print('global monkey:', monkey, 'top', old_n, '->', len(nt), 'pak texts +3 x', len(LANGS))
