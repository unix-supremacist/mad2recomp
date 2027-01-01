"""build_global.py BASE_DIR OUT_DIR: new global variables (always at the end of the master list: levels refer to globals by place)."""
import json, os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from igs import Edit, glob_key, is_const
from pak import Pak
from igzappend import top_list
from texts import HATS, MOVES
from lines import Lines
B, O = sys.argv[1:3]


e = Edit(f'{B}/global.level.bld'); u = e.u
mirror = e.one('ValueInfo', 'Cheat_MirrorMode'); u7 = e.one('ValueInfo', 'Cheat_Debug_Upwarp')
new = {'Character_Switch': 'Cheat_Switcher', 'Coin_Magnet': 'Cheat_CoinMagnet', 'Song4': 'DF_Minigames_Volcano_Rave_Song_4', 'Pietro': 'Monkey_Pietro'}
refs = {k: e.value(n, 0, src=u7) for k, n in new.items()}
plus1 = e.value('Monkey_Pietro_Counts', 1, src=u7)
def more(k, var): new[k] = var; refs[k] = e.value(var, 0, src=u7)
more('Moves_Alex', 'Cheat_Mad1Moves_Alex')      # (native_mad1moves.h; one cheat per character, the others at the end of the list)
new['PAL_Mort'] = 'Cheat_PalMort'; refs['PAL_Mort'] = e.value('Cheat_PalMort', 0, src=u7)
# what Mort's level reads (build_framerate.py); native_cheatvars.h sets the other values while the cheat is on
for k, v in (('Mort_Push', 1.0), ('Mort_Brake', .1), ('Mort_Brake2', .2), ('Mort_Platform', 2)):
    new[k] = k; e.value(k, v, src=e.one('ValueInfo', 'Aspect Ratio') if isinstance(v, float) else u7)
for n in MOVES:
    if n != 'Alex': more('Moves_' + n, 'Cheat_Mad1Moves_' + n)
for n in HATS: more('Hat_' + n, 'Cheat_Hat_' + n)      # (build_hats.py; internal costume flags, no longer cheats/codes; native_cheatvars.h saves them)
more('Photo_Request', 'Photo_Request')      # 1 = take a picture, 2 = show the album (pause menu)
more('Photo_Kept', 'Photo_Kept'); more('Photo_Stored', 'Photo_Stored')      # pictures as files, see native_photos.h
more('Switcher_Here', 'Switcher_Here')      # a character switcher is running (build_switcher.py): counts down, see below
# always add new variables at the END: levels and patches name them by their number
more('Stop_72', 'Cheat_Golf72Stop')      # the golf ball stop as the original does it at 72 fps (Golf_Stop, build_framerate.py, native_cheatvars.h)
new['Golf_Stop'] = 'Golf_Stop'; e.value('Golf_Stop', .05, src=e.one('ValueInfo', 'Aspect Ratio'))
more('Mad1_Mode', 'Mad1_Mode')      # what a minigame level is opened as: 0 the game's own, 1 holes of the first game, 2 its shuffleboard, 3 its Lemur Rave (title; native_mad1golf.h, native_mad1level.h)
more('Mad1_Golf_Here', 'Mad1_Golf_Here'); more('Mad1_Shuffle_Here', 'Mad1_Shuffle_Here'); more('Mad1_Rave_Here', 'Mad1_Rave_Here')      # set by native_cheatvars.h: they were made from the player's copy
more('Stop_Now', 'Cheat_GolfStopNow'); more('First_Golf', 'Cheat_Mad1Golf')      # golf ball stops at once; the first game's holes are there (>= 1: bought or by its code)
for k, v in (('Golf_Div72', 1.0), ('Golf_DivNow', 1000.0)):      # what Ball Speed and Ball Stop divide the ball's speed by every frame, / 1.05 (build_framerate.py; Golf_Div72: native_timestep.h)
    new[k] = k; e.value(k, v, src=e.one('ValueInfo', 'Aspect Ratio'))
more('Monkey_Magnet', 'Cheat_MonkeyMagnet')      # (build_magnet.py)
more('Give_Coins', 'Cheat_GiveCoins')      # costs 100 coins and gives 1 back (build_shop.py, pausepage.py)
more('Convoy_Mode', 'Convoy_Mode')      # how Convoy Chase was started, so that Restart does the same again (build_convoy.py): 0 the story decides, 1 / 3 monkey hunt, 2 / 4 chase (3, 4: from the free roam), 20 free roam
for k in range(1, 15): more('Map_Open_%d' % k, 'Map_Open_%d' % k)      # place k of the map was entered once: open, whatever the story says (build_map.py; set and saved by native_cheatvars.h)
more('Durian_Magnet', 'Cheat_DurianMagnet'); more('Marty_Kick', 'Cheat_MartyKick')      # (build_durian.py, build_kick.py)
more('Skip_Monkeys', 'Cheat_SkipMonkeys'); more('Mort_Mangoes', 'Cheat_MortMangoes')      # (build_magnet.py, build_mort.py)
half = e.value('Launch_Half', 0, src=u7); new['Launch_Half'] = 'Launch_Half'      # these five: see "Launch_Half" and "The story's place" below
STORY = {'Story_Island': 'Save Point Island Fever', 'Story_Launch': 'Save_Point_P2L', 'Story_Climb': 'Alex_Platforming_Pt'}
story_own = {k: e.value(k, 0, src=e.one('ValueInfo', n)) for k, n in STORY.items()}; new.update({k: k for k in STORY}); story_here = e.value('Story_Here', 0, src=u7); new['Story_Here'] = 'Story_Here'
more('Cub_Magnet', 'Cheat_CubMagnet'); more('Fruit_Magnet', 'Cheat_FruitMagnet')      # (build_pull.py)
REPULSERS = ['Coin', 'Monkey', 'Durian', 'Cub', 'Fruit']
for k in REPULSERS: more(k + '_Repulser', f'Cheat_{k}Repulser')      # (native_objects.h)
more('Free_Cam', 'Cheat_FreeCam')      # the debug camera without the rest of Debug Mode (build_freecam.py)
more('Alex_Claws', 'Cheat_AlexClaws')      # (native_claws.h)
more('Invuln_Mort', 'DF_Invincible_Mort'); more('Invuln_Melman', 'DF_Invincible_Melman')      # (build_invincible.py) new invulnerability cheats
LEVEL_TEXTS = ['Pause_Level_Free', 'Pause_Level_Hunt', 'Pause_Level_Chase']      # texts for levels (in global, so every language has them), behind all older new variables
for n in LEVEL_TEXTS: e.clone(e.one('StringInfo', 'Menu_On'), name=n, top=True); e.strings.append(n)
more('Unlimited_Mangoes', 'Cheat_UnlimitedMangoes')      # last: after the level texts, so every older place stays
more('AnimalChess_Technoblade', 'DF_Minigames_Animal_Chess_Technoblade')      # (build_chess.py) after everything else: buyable Animal Chess AI
# Romhack integration: shared effective shop price tiers (updated by native_romhack.h when the policy is on),
# extra collectible totals for HUD/wallet, and effective monkey-gate thresholds (defaults = vanilla).
# Appended after every existing variable/level text so old positions stay unchanged.
RH_LATE = []
for k, v in (('RH_Price_5', 5), ('RH_Price_10', 10), ('RH_Price_25', 25), ('RH_Price_50', 50),
             ('RH_Gate_FixThePlane_30', 30), ('RH_Gate_FixThePlane_40', 40), ('RH_Gate_FixThePlane_60', 60)):
    new[k] = k; refs[k] = e.value(k, v, src=u7); RH_LATE.append(k)
for k in ('RH_Extra_Monkeys_Collected', 'RH_Extra_Monkeys_Total', 'RH_Extra_CoinValue_Collected', 'RH_Extra_CoinValue_Total', 'RH_Level_Extra_CoinValue'):
    new[k] = k; refs[k] = e.value(k, 0, src=u7); RH_LATE.append(k)
# Per-world progress/map groups (the game's own progress rows combine some level files).
RH_GROUPS = ('BraveNewWild', 'DamBusters', 'FixThePlane', 'IslandFever', 'JeepChase', 'MortsAdventures',
             'PenguinSafari', 'PrepareToLaunch', 'RitesOfPassage', 'VolcanoRave', 'WaterCaves', 'Waterhole', 'WooingGloria')
for g in RH_GROUPS:
    for suffix in ('Monkeys_Collected', 'Monkeys_Total', 'CoinValue_Collected', 'CoinValue_Total'):
        k = 'RH_%s_%s' % (g, suffix); new[k] = k; refs[k] = e.value(k, 0, src=u7); RH_LATE.append(k)
# Additional audited monkey-count thresholds (appended after the existing entries so their places stay unchanged).
for k, v in (('RH_Gate_Waterhole_10', 10), ('RH_Gate_FixThePlane_20', 20), ('RH_Gate_FixThePlane_100', 100)):
    new[k] = k; refs[k] = e.value(k, v, src=u7); RH_LATE.append(k)
album = e.one('ValueInfo', 'DF_Photo_Album')
for o in (0x24, 0x28): e.poke(mirror + o, 0)          # Mirror Mode starts locked like the others (it now has its code and a shop item)
for si in u.find('ScriptInfo'):                       # membership of the "Cheats" list, done at start-up
    try: sc = e.script(u.name(si))
    except (Exception, SystemExit): continue
    pc = e.pcs(sc, 'OpChangeMembership', mirror)
    if pc: e.insert(sc, pc[0] + 1, [e.op(sc.ops[pc[0]], {mirror: refs[k]}) for k in ['Character_Switch', 'Coin_Magnet', 'PAL_Mort', 'Stop_72', 'Stop_Now', 'First_Golf', 'Monkey_Magnet', 'Give_Coins', 'Durian_Magnet', 'Marty_Kick', 'Skip_Monkeys', 'Mort_Mangoes', 'Cub_Magnet', 'Fruit_Magnet'] + [n + '_Repulser' for n in REPULSERS] + ['Free_Cam', 'Alex_Claws'] + ['Moves_' + n for n in MOVES] + ['Unlimited_Mangoes', 'Invuln_Mort', 'Invuln_Melman']] + [e.op(sc.ops[pc[0]], {mirror: album})]); print('Cheats list in', u.name(si).split('/')[-1], pc)
# pause menu: the Character Switch item only while its cheat is on and the level has a switcher running: IF Cheat_Switcher > 1 and Switcher_Here > 0 { items += Character Switch }
item = e.one('StringInfo', 'DEBUG_SGEd_ToggleCompletes'); mode = e.one('ValueInfo', 'Minigame Launch Mode')
one = None; done = 0
for si in u.find('ScriptInfo'):
    try: sc = e.script(u.name(si))
    except (Exception, SystemExit): continue
    add = e.pcs(sc, 'OpChangeMembership', item)
    if not add: continue
    src = [pc for pc in e.pcs(sc, 'OpCheckValue', mode) if u.word(sc.ops[pc] + 0x2c) == 4]            # IF [Minigame Launch Mode] > 0
    ones = {u.ptr(op + 0x30) for op in sc.ops if u.obj_class(op) == 'OpCheckValue' and is_const(e, u.ptr(op + 0x30), 1)}
    assert len(add) == 1 and src and ones, (add, src, ones)
    o = e.op(sc.ops[src[0]], {mode: refs['Character_Switch']}, br=('rel', 3)); here = e.op(sc.ops[src[0]], {mode: refs['Switcher_Here']}, br=('rel', 2))
    e.words.append(((o.ref, 0x30), min(ones) - u.sec1)); e.insert(sc, add[0], [o, here]);
    # Switcher_Here is a heartbeat: 10 from every frame of a running switcher, one less per frame that is not paused
    PV = {u.tstr[u.word(v + 0x2c)]: v for v in sc.vars.values()}; top = e.pcs(sc, 'OpCheckValue', PV['do unpause next frame'])[0]; now = [pc for pc in e.pcs(sc, 'OpCheckValue', PV['pause state']) if u.word(sc.ops[pc] + 0x2c) == 1 and is_const(e, u.ptr(sc.ops[pc] + 0x30), 0)][0]
    down = next(o for o in sc.ops if u.obj_class(o) == 'OpDecValue'); up, = e.pcs(sc, 'OpIncValue', e.one('ValueInfo', 'SavedStats_LevelLoads')); assert u.osize(down) == u.osize(sc.ops[up]) == 0x28 and top < now
    less = e.op(down); e.poke((less.ref, 0x24), e.clone(u.ptr(sc.ops[up] + 0x24), {e.one('ValueInfo', 'SavedStats_LevelLoads'): refs['Switcher_Here']}))
    pause = (sc, top, src[0])
    e.insert(sc, top, [e.op(sc.ops[now], br=('rel', 3)), e.op(sc.ops[src[0]], {mode: refs['Switcher_Here']}, br=('rel', 2)), less]); done += 1; print('pause gate', u.name(si).split('/')[-1], add)
assert done == 1
# The photo album the game never switched on (TakePictureMaster.ai: "Do you want to keep this picture?", six places, a page that shows them): with DF_Photo_Album
# on (2) every picture asks; Photo_Request takes one or opens the page.
cam = e.script(next(u.name(a) for a in u.find('ScriptInfo') if (u.name(a) or '').endswith('/TakePictureMaster.ai'))); CV = {u.tstr[u.word(v + 0x2c)]: v for v in cam.vars.values()}
offer, take, show, qual = (CV[n] for n in ('offer_to_save_picture?', 'take_picture', 'show_pictures', 'photo_quality_value')); asks, = e.pcs(cam, 'OpCheckValue', offer)
idle = e.pcs(cam, 'OpCheckValue', take)[0]; clear = e.pcs(cam, 'OpSetValue', take)[0]; text = e.pcs(cam, 'OpCheckValue', qual)[0]
def cam_if(v, rel, n, br): o = e.const(e.op(cam.ops[asks], {offer: v}, br=br), n); e.words.append(((o.ref, 0x2c), rel)); return o
cam_set = lambda v, n: e.const(e.op(cam.ops[clear], {take: v}), n); req = refs['Photo_Request']
e.insert(cam, idle, [cam_if(req, 1, 1, ('rel', 3)), cam_set(req, 0), cam_set(take, 1), cam_if(req, 1, 2, ('rel', 3)), cam_set(req, 0), cam_set(show, 1)])
hide = text - 2; assert u.obj_class(cam.ops[hide]) == 'OpCheckValue' and u.obj_class(cam.ops[hide + 1]) == 'OpSetValue'
# asks for the player's own pictures; the safari and the photo shoot judge theirs and go on by their own clock: the good ones (2) are kept without a question
assert u.obj_class(cam.ops[asks - 4]) == 'OpCheckValue' and cam.br(asks - 4) > asks and qual in e.reach(cam.ops[asks - 1])      # IF shown for 3 s { text off, no text, not judged; IF offer ...
e.insert(cam, asks - 3, [cam_set(offer, 0), cam_if(album, 4, 1, ('rel', 6)), cam_set(offer, 1), cam_if(qual, 1, 1, ('rel', 2)), cam_set(offer, 0), cam_if(qual, 1, 2, ('rel', 2)), cam_set(offer, 2)])
e.poke(cam.ops[asks] + 0x2c, 2); spawn = next(pc for pc in range(asks, len(cam.ops)) if u.obj_class(cam.ops[pc]) == 'OpSpawn'); plain = next(o for o in cam.ops if u.obj_class(o) == 'OpFlow')
bad, = e.pcs(cam, 'OpSetReference', e.one('StringInfo', 'generic_bad_photo_string')); yes = e.op(cam.ops[bad], {CV['photo_quality_string']: CV['menu return'], e.one('StringInfo', 'generic_bad_photo_string'): e.one('StringInfo', 'Menu_Yes')})
e.insert(cam, asks + 2, [cam_if(offer, 1, 2, ('rel', 3)), yes, e.op(plain, br=('pc', cam.br(spawn)))])
e.insert(cam, hide, [cam_if(qual, 4, 0, ('pc', cam.br(hide)))])      # a picture nobody judges has no line of text (it said "Loading...")
each = [pc for pc, o in enumerate(cam.ops) if u.obj_class(o) == 'OpForEach']; free, close = each[-2:]; kept, stored = refs['Photo_Kept'], refs['Photo_Stored']; pic, cur_ = CV['temp_sprite'], CV['current_photo']
assert [u.obj_class(o)[2:] for o in cam.ops[free:free + 6]] == ['ForEach', 'CheckValue', 'SetReference', 'SetValue', 'Flow', 'FlowLoop'] and [u.obj_class(o)[2:] for o in cam.ops[close:close + 4]] == ['ForEach', 'SetValue', 'SetValue', 'FlowLoop']
last = max(e.pcs(cam, 'OpSetReference', pic, CV['scratch_photo'])); e.insert(cam, last + 1, [cam_set(kept, 1)])
swap = e.pcs(cam, 'OpChangeMembership', pic)[0]; assert free < swap < last; e.insert(cam, swap, [e.op(cam.ops[free + 3], {pic: CV['scratch_photo']})])      # the picture that goes in is "used" too, or the next one takes its place
first = e.pcs(cam, 'OpSetReference', cur_, CV['scratch_photo'])[0]; look = [e.op(cam.ops[first + k], {cur_: pic}) for k in (3, 6, 9)]                 # visible, fully transparent, take the frame
o = e.ops(cam, free, free + 6); more_ = look + [cam_set(stored, 2)]; k = len(more_)
for x in (0, 1, 5): o[x].br = (o[x].br[0], o[x].br[1] + (k if x < 5 else -k))
o[4].br = ('rel', 2); o[4:4] = more_
hidden = e.ops(cam, close, close + 4)
e.insert(cam, idle, [cam_if(stored, 1, 1, ('rel', len(o) + 2)), cam_set(stored, 4)] + o + [cam_if(stored, 1, 3, ('rel', len(hidden) + 2))] + hidden + [cam_set(stored, 0)])
# the picture goes beside the buttons of the question (it went behind the sign)
slide = [pc for pc, o in enumerate(cam.ops) if u.obj_class(o) == 'OpSlideValue' and pc > asks][:4]; toy = u.ptr(cam.ops[slide[3]] + 0x2c)
for pc, v in ((slide[2], -250), (slide[3], 95)): e.poke(cam.ops[pc] + 0x2c, e.clone(toy, lit={-160: v}))
# Pietro, monkey number 100 (the 101st): his name, and one more place in the three monkey lists. SaveGame gets its members (one saved word each) from the
# lists at start-up; they grow only after that, so the save files keep their format. Whether he was found is Monkey_Pietro (native_cheatvars.h saves it).
n0 = len([a for a in u.find('StringInfo') if not (u.name(a) or '').startswith('^')])
e.add_member(e.one('ScriptSet', 'Monkey Names'), e.string('Name100', src=e.one('StringInfo', 'Name099')))
save = e.one('ScriptSet', 'SaveGame'); grown = 0
def free(sc, pc):
    """the loop behind "MonkeyIDs has 100 entries" sets them to -1, not found; once more for all 101. The new entry was 0, a found monkey: Waterhole went straight to the monkeys, without Penguin Caper"""
    assert [u.obj_class(o) for o in sc.ops[pc:pc + 4]] == ['OpLoopValue', 'OpSetReference', 'OpSetValue', 'OpFlowLoop'] and is_const(e, u.ptr(sc.ops[pc + 2] + 0x28), 0xffffffff), pc
    return e.ops(sc, pc, pc + 4)      # (it counts to the size of the list)
for lst, n, more in (('MonkeyIDs', 100, 1), ('Monkey_ClothingConfigs', 300, 3), ('Monkey_CubeConfigs', 800, 8)):
    s = e.one('ScriptSet', lst)
    for si in u.find('ScriptInfo'):
        try: sc = e.script(u.name(si))
        except (Exception, SystemExit): continue
        size = [pc for pc in e.pcs(sc, 'OpSetValue', s) if is_const(e, u.ptr(sc.ops[pc] + 0x28), n)]
        if not size: continue
        into = e.pcs(sc, 'OpChangeMembership', s, save); assert len(size) == 1 and len(into) == 1 and into[0] > size[0], (lst, size, into)
        e.insert(sc, into[0] + 1, [e.op(sc.ops[size[0]], lit={n: n + more})] + (free(sc, size[0] + 1) if lst == 'MonkeyIDs' else [])); grown += 1; print(lst, n + more, 'in', u.name(si).split('/')[-1])
    if lst == 'MonkeyIDs':          # share of monkeys found: still out of 100
        pct = [(sc, pc) for sc in list(e.scripts.values()) for pc in e.pcs(sc, 'OpSetValue', s) if s in e.reach(u.ptr(sc.ops[pc] + 0x28))]
        for sc, pc in pct:
            h = [x for x in e.reach(sc.ops[pc]) if u.obj_class(x) == 'RHSValueStack' and s in e.reach(x)]; assert len(h) == 1 and u.word(h[0] + 8) == 2
            for o, v in ((8, 0), (0xC, 0), (0x1c, 0xd), (0x20, 100)): e.poke(h[0] + o, v)       # [MonkeyIDs, count] -> the integer 100
            grown += 10; print('percentage of 100 in', u.name(sc.si).split('/')[-1], pc)
assert grown == 14
# Extras and the checkpoints of Restart in the pause menu
import pausepage; from texts import LANGS
# pause menu > Progress: Volcano Rave has 6 monkeys and the game 101. The lists and 10_VolcanoRave_MonkeyCount themselves decide the size of the save file and stay as they are.
sc = e.script(next(u.name(a) for a in u.find('ScriptInfo') if (u.name(a) or '').endswith('/PauseController.ai'))); V = {u.tstr[u.word(v + 0x2c)]: v for v in sc.vars.values()}
cl = [u.obj_class(o) for o in sc.ops]; cur, top, vs = V['goal menu monkeys cur'], V['goal menu monkeys max'], V['value scratch']
rave, = e.pcs(sc, 'OpSetValue', e.one('ValueInfo', '10_VolcanoRave_MonkeyCount')); total, = e.pcs(sc, 'OpSetReference', e.one('ScriptSet', 'MonkeyCounts'))
assert cl[total + 1:total + 4] == ['OpSetValue', 'OpFlowLoop', 'OpFlow'] and {top, vs} <= e.reach(sc.ops[total + 1]) and top in e.reach(sc.ops[rave]) and sc.br(total - 1) == total + 3
for at in (rave + 1, total + 3): e.insert(sc, at, [e.op(sc.ops[total + 1], {top: v, vs: r}) for v, r in ((top, plus1), (cur, refs['Pietro']))])
names = [u.name(a) for a in u.find('StringInfo') if not (u.name(a) or '').startswith('^')]
pausepage.add(e, {new[k]: r for k, r in refs.items()})
# Duty Free puts Pietro into MonkeyIDs for its gallery (build_shop.py). The levels count that list, so he is taken out again when the next level is asked for
sc = pause[0]; cl = [u.obj_class(o) for o in sc.ops]; vs = V['value scratch']; ref = next(pc for pc in e.pcs(sc, 'OpSetReference', vs) if cl[pc + 1] == 'OpSetValue' and is_const(e, u.ptr(sc.ops[pc + 1] + 0x28), 1))
slot = next(pc for pc in e.pcs(sc, 'OpSetReference', e.one('ScriptReference', 'Level_CoinCount'), e.one('ScriptSet', 'CoinCollectedVals'))); first = min(e.pcs(sc, 'OpChangeMembership', e.one('ScriptSet', 'Level_AdditionalCoinCounts')))
e.insert(sc, first, [e.const(e.op(sc.ops[slot], {e.one('ScriptReference', 'Level_CoinCount'): vs, e.one('ScriptSet', 'CoinCollectedVals'): e.one('ScriptSet', 'MonkeyIDs')}), 100), e.const(e.op(sc.ops[ref + 1]), 0xffffffff)])
# Launch_Half (build_launch.py): the free roam below and at the plane is one level, and Skipper changes sides without a load. What this script sets for a level when it is picked
# (coins, monkeys, their counters) has to follow: 1 = ground, 2 = plane, 0 = nothing to do.
sc, top, src = pause; add = e.pcs(sc, 'OpSetReference', e.one('ScriptReference', 'Level_CoinCount')); clear = min(e.pcs(sc, 'OpChangeMembership', e.one('ScriptSet', 'Level_AdditionalCoinCounts')))
def half_if(rel, n, br): o = e.const(e.op(sc.ops[src], {mode: half}, br=br), n); e.words.append(((o.ref, 0x2c), rel)); return o
def side(coins):      # the lines from "coins of the level" on (not the third, *_GlobalRemoves: SaveInfoManager writes its whole list there, so the plane's saved list would be replaced by the ground's), and the other half's total
    at = [pc for pc in e.pcs(sc, 'OpChangeMembership', e.one('ScriptSet', 'CurrentLevel_Coins'), e.one('ScriptSet', coins))]; assert len(at) == 1 and at[0] + 3 in add, (at, add)
    more_ = next(pc for pc in e.pcs(sc, 'OpChangeMembership', e.one('ScriptSet', 'Level_AdditionalCoinCounts')) if pc > at[0]); assert more_ - at[0] == 8, more_
    return e.ops(sc, at[0], at[0] + 2) + e.ops(sc, at[0] + 3, at[0] + 5) + [e.op(sc.ops[clear]), e.op(sc.ops[more_])]
put = next(o for o in sc.ops if u.obj_class(o) == 'OpSetValue' and e.one('ValueInfo', 'Cutscene State') in e.reach(o) and not u.ptr(o + 0x2c) and any(is_const(e, u.ptr(o + q), 0) for q in (0x28, 0x30) if u.ptr(o + q) in u.objects))
ground, plane = side('02_PrepareForLaunch_Coins'), side('18_PrepareForLaunchPlane_Coins')
e.insert(sc, top, [half_if(4, 0, ('rel', len(ground) + len(plane) + 4)), half_if(1, 1, ('rel', len(ground) + 1))] + ground + [half_if(4, 1, ('rel', len(plane) + 1))] + plane + [e.op(put, {e.one('ValueInfo', 'Cutscene State'): half})])
# The story's place in the island, the launch levels and Alex's climb is saved. Free roam and the replays set these numbers too, and the next save kept them: the climb counted as done in a story that was not
# there yet. Now those levels work with numbers of their own (build_progress.py), and only a visit of the story brings them into the saved ones: before a save and when a level is left.
# When a level is asked for: IF Story_Here { saved = own }; own = saved; Story_Here = 0; IF start_point <= 10 { IF the level is one of the three { Story_Here = 1 } }      (above 10: free roam, replays)
keeper = e.script(next(u.name(a) for a in u.find('ScriptInfo') if (u.name(a) or '').endswith('/SaveGameManager_PC.ai'))); KV = {u.tstr[u.word(v + 0x2c)]: v for v in keeper.vars.values()}; pct = e.one('ValueInfo', 'SaveGame_CompletePct')
line = next(pc for pc in e.pcs(keeper, 'OpSetValue', pct, KV['math scratch']) if pct not in e.reach(u.ptr(keeper.ops[pc] + 0x28)) and KV['math scratch'] in e.reach(u.ptr(keeper.ops[pc] + 0x28)))      # SaveGame_CompletePct = math scratch
let = lambda a, b: e.op(keeper.ops[line], {pct: a, KV['math scratch']: b})
def story_if(v, rel, n, br): o = e.const(e.op(pause[0].ops[pause[2]], {mode: v}, br=br), n); e.words.append(((o.ref, 0x2c), rel)); return o
into_save = lambda: [story_if(story_here, 1, 1, ('rel', 4))] + [let(e.one('ValueInfo', n), story_own[k]) for k, n in STORY.items()]
note = lambda n: e.const(e.op(next(o for o in sc.ops if u.obj_class(o) == 'OpSetValue' and e.one('ValueInfo', 'Cutscene State') in e.reach(o) and any(is_const(e, u.ptr(o + q), 0) for q in (0x28, 0x30) if u.ptr(o + q) in u.objects)), {e.one('ValueInfo', 'Cutscene State'): story_here}), n)
bnw = e.one('StringInfo', 'filename_BraveNewWild'); asked = next(pc for pc in e.pcs(sc, 'OpCheckReference', bnw, e.one('ScriptReference', 'Change Level')) if pc > first)
is_level = [x for n in ('IslandFever', 'PrepareToLaunch', 'PrepareToLaunch_Plane') for x in (e.op(sc.ops[asked], {bnw: e.one('StringInfo', 'filename_' + n)}, br=('rel', 2)), note(1))]
e.insert(sc, first, into_save() + [let(story_own[k], e.one('ValueInfo', n)) for k, n in STORY.items()] + [note(0), story_if(e.one('ValueInfo', 'start_point'), 0, 10, ('rel', 1 + len(is_level)))] + is_level)
jeep = e.one('StringInfo', 'filename_JeepChase'); flow = next(o for o in sc.ops if u.obj_class(o) == 'OpFlow')
off = e.const(e.op(next(o for o in sc.ops if u.obj_class(o) == 'OpSetValue' and e.one('ValueInfo', 'Cutscene State') in e.reach(o) and any(is_const(e, u.ptr(o + q), 0) for q in (0x28, 0x30) if u.ptr(o + q) in u.objects)), {e.one('ValueInfo', 'Cutscene State'): refs['Convoy_Mode']}), 0)
e.insert(sc, first, [e.op(sc.ops[asked], {bnw: jeep}, br=('rel', 2)), e.op(flow, br=('rel', 2)), off])      # another level than Convoy Chase is asked for: Convoy_Mode = 0
icon = e.one('SpriteInfo', 'autosave_icon'); stamp, = [pc for pc in e.pcs(keeper, 'OpSetValue', KV['timer_savegame']) if icon in e.reach(keeper.ops[pc - 1])]; e.insert(keeper, stamp, into_save())      # (the line behind it starts the save)
# the shuffleboard and Lemur Rave of the first game go by the name of Hot Durian (native_mad1level.h): their own title on the loading screen and in the pause menu
hot = e.one('StringInfo', 'levelName_hot_durian'); at = e.pc1(sc, 'OpSetReference', hot); lm = e.one('ValueInfo', 'Minigame Launch Mode'); chk = next(pc for pc in e.pcs(sc, 'OpCheckValue', lm) if at - 30 < pc < at)
assert u.obj_class(sc.ops[at + 1]) == 'OpFlow'
rave = e.const(e.op(sc.ops[chk], {lm: refs['Mad1_Mode']}, br=('rel', 3)), 3); e.words.append(((rave.ref, 0x2c), 1))          # == 3
own = lambda test, name: [test, e.op(sc.ops[at], {hot: e.string(name)}), e.op(sc.ops[at + 1], br=('pc', sc.br(at + 1)))]
e.insert(sc, at, own(rave, 'Pause_Lemur_Rave') + own(e.op(sc.ops[chk], {lm: refs['Mad1_Mode']}, br=('rel', 3)), 'Pause_Shuffleboard'))
# Video options: the picture's size and shape follow at once (native_view.h), only the quality needs its shaders loaded anew. For that the original goes to the title; now the level that runs starts
# again, like Restart (native_doors.h exchanges the request), and says so before, with the words of the demo. On the title it stays as it was. (System.Load Level is empty until the first level has been loaded.)
vo = e.script(next(u.name(a) for a in u.find('ScriptInfo') if (u.name(a) or '').endswith('/VideoOptions_PC.ai'))); L = Lines(e, vo)
shape = e.pc1(vo, 'OpCheckValue', L.vars['current_resolution']); words = e.pc1(vo, 'OpSetReference', e.one('StringInfo', 'SG_settings_correct_PC_demo')); to_title = e.pc1(vo, 'OpSetReference', e.one('StringInfo', 'filename_Title'))
assert u.obj_class(vo.ops[words - 1]) == 'OpCheckValue' and u.obj_class(vo.ops[shape + 3]) == 'OpCheckValue' and [u.obj_class(o) for o in vo.ops[to_title + 1:to_title + 3]] == ['OpReset'] * 2 and u.obj_class(vo.ops[to_title + 6]) == 'OpSetBehavior'
L.insert(shape, f'GOTO @{shape + 3}')
for at, there in ((words - 1, words), (to_title + 1, to_title + 6)):
    L.insert(at, f'''IF [ActorInfo.players SetVariant.count] > 0 else none
      GOTO @{there}
      none:
      IFREF [System.Load Level] != [AbstractScriptGroup.null] else menu
      IFREF [System.Load Level] != [String:filename_Title] else menu
      GOTO @{there}
      menu:''')
# ... and the options of the pause page have the entry "Video" as well (the original leaves it out there, except in the demo)
pc = e.script(next(u.name(a) for a in u.find('ScriptInfo') if (u.name(a) or '').endswith('/PauseController.ai'))); at = e.pcs(pc, 'OpChangeMembership', e.one('StringInfo', 'Options_Opt_Video'))
at = [x for x in at if u.obj_class(pc.ops[x - 2]) == 'OpCheckValue' and u.obj_class(pc.ops[x - 1]) == 'OpFlow']; at = at[-1]      # the last one: "Options" chosen on the pause page
Lines(e, pc).insert(at - 2, f'GOTO @{at}')
ix = e.save(f'{O}/global.level.bld')
T = [u.name(a) if a in u.objects else '' for a in top_list(u)]
NL = len(e.values) - 2 - len(RH_LATE)      # (the values before the level texts; Unlimited_Mangoes, AnimalChess_Technoblade and RH_LATE were added behind them)
idx = {**{n: len(top_list(u)) + NL + i for i, n in enumerate(LEVEL_TEXTS)}, 'Mirror_Mode': 1559, 'Photo_Album': T.index('DF_Photo_Album'), **{k: ix[n] for k, n in new.items() if n != 'DF_Minigames_Animal_Chess_Technoblade'}, 'Unlimited_Mangoes': len(top_list(u)) + NL + len(LEVEL_TEXTS), 'AnimalChess_Technoblade': len(top_list(u)) + NL + len(LEVEL_TEXTS) + 1}
idx.update({k: len(top_list(u)) + NL + len(LEVEL_TEXTS) + 2 + j for j, k in enumerate(RH_LATE)})
idx['places'] = {n: T.index(n) for n in ('Coins Spent', 'MonkeyIDs', 'Minigame_Levels', 'levelName_Credits', 'levelName_animal_chess_minigame', 'Monkey_CubeConfigs', 'Monkey_ClothingConfigs', 'MonkeyGallery_Initialized', 'Reward Sequence State', 'Minigame Launch Mode', 'Tournament Mode Active',
                                       'DF_Minigames_Minigolf_Stop', 'option_bonusHoles_disable', 'Player_1_Golfer_ID', 'filename_golf_minigame', 'filename_golf_lovelylumps')}
json.dump(idx, open(f'{O}/global_index.json', 'w')); print(idx)
for l in [x for x in LANGS if os.path.exists(f'{B}/global.{x}.pak')]:
    p = Pak(f'{B}/global.{l}.pak'); own = pausepage.texts(B, l, [n for n in e.strings if n.startswith('Pause_')], dict(zip(names, p.texts))); k = names.index('Prompt_Take_Picture_Keep'); p.texts[k] = p.texts[k].strip(); p.texts = p.texts[:n0] + [own.get(n, 'Pietro') for n in e.strings]; p.save(f'{O}/global.{l}.pak')
