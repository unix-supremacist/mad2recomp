"""Pause menu additions in the game's own menus (PauseController.ai of global.bld), called by build_global.py:

  Extras         (new item, the coins that are left as its subtext)
     Cheats / Costumes / Minigames -> a list in the style of Toggle Cheats: owned things are switched On/Off, others show their price;
     choosing one that is not owned opens Buy / Cancel. Same variables and same bookkeeping as Duty Free (DutyFree_master.ai).
     Take a Photo / View Photos -> only with the Photo Album on: closes the menu and tells TakePictureMaster.ai (Photo_Request, build_global.py)
  Exit           Restart / Exit to Map / Exit Story, in place of the old top-level Restart / Exit to Map / Exit Story items (their original handlers are reused)
  Restart        with the Checkpoint Select cheat on: a list with the checkpoints of the level (start_point) instead of restarting at once

Everything uses the menu actor of the game (MenuManager.ai): variables "title", "items", "item subtexts" (parallel to items), "item subtext mapping"
(per item: 0 = no subtext), "show data" = 1 and "data" (per item: the number that "@" shows), "new subtext" (replaces the subtext of the selected item). The chosen StringInfo comes
back in the variable "menu return" of the pause controller, whose handler is one long IF chain; the additions sit inside that chain.
Costumes are read when a level starts, so they are worn after Restart; nearly all cheats are read while playing."""
from igs import Ref
from shop_catalog import PRICE, CATEGORY_ORDER, category
from texts import BALL_SLOW, HATS, LANGS, MOVES, NEW, NEW_COSTUMES, PAUSE, pick
from pak import Pak

# (variable, price or None = only listed once its code was entered, where the name comes from: level of the base pack + StringInfo, or a key of NEW).
# Prices and buyable/code-only membership live in shop_catalog.py; the assertions below keep these pause rows in sync with Duty Free.
# Free Camera is code-only now (issue #1), so it is deliberately absent from this sale list; its code/toggle/state remain.
D, T = 'DutyFree', 'title'
CHEATS = [('Cheat_Marty_SprintJuice', PRICE['Cheat_Marty_SprintJuice'], (T, 'Cheat_MartySprint')), ('DF_Invincible_Alex', PRICE['DF_Invincible_Alex'], (T, 'Cheat_AlexInvinc')), ('DF_Invincible_Gloria', PRICE['DF_Invincible_Gloria'], (T, 'Cheat_GloriaInvinc')),
          ('DF_Invincible_Marty', PRICE['DF_Invincible_Marty'], (T, 'Cheat_Martyinvinc')), ('DF_Gloria_Pepper_Charge', PRICE['DF_Gloria_Pepper_Charge'], (T, 'Cheat_GloriaPepperCharge')), ('DF_Giant_Frogs', PRICE['DF_Giant_Frogs'], (T, 'Cheat_GiantFrogs')),
          ('DF_Gloria_swims_backwards', PRICE['DF_Gloria_swims_backwards'], (T, 'Cheat_GloriaSwimBackw')), ('DF_Invisible_Zooster', PRICE['DF_Invisible_Zooster'], (T, 'Cheat_InvisZoosters')), ('DF_Alex_Fast_Mango', PRICE['DF_Alex_Fast_Mango'], (T, 'Cheat_AlexFastMangoes')),
          ('Cheat_GiantMangoes', PRICE['Cheat_GiantMangoes'], (T, 'Cheat_BigMangoes')), ('Cheat_Penguin_Mangoes', PRICE['Cheat_Penguin_Mangoes'], (T, 'Cheat_PenguinMangoes')), ('DF_Gloria_Buttbounce', PRICE['DF_Gloria_Buttbounce'], (T, 'Cheat_Buttbounce')),
          ('Cheat_Debug_FixThePlane', PRICE['Cheat_Debug_FixThePlane'], (T, 'DEBUG: prompt_set_startPoint')), ('Cheat_Debug_VolcanoRave', PRICE['Cheat_Debug_VolcanoRave'], (T, 'DEBUG: Deletion finishes')), ('Cheat_Debug_Upwarp', PRICE['Cheat_Debug_Upwarp'], (T, 'DEBUG: Low storage Situation')),
          ('Cheat_MirrorMode', PRICE['Cheat_MirrorMode'], 'Mirror_Mode'), ('Cheat_Switcher', PRICE['Cheat_Switcher'], 'Character_Switch'), ('Cheat_CoinMagnet', PRICE['Cheat_CoinMagnet'], 'Coin_Magnet'), ('Cheat_MonkeyMagnet', PRICE['Cheat_MonkeyMagnet'], 'Monkey_Magnet'), ('Cheat_FruitMagnet', PRICE['Cheat_FruitMagnet'], 'Fruit_Magnet'),
          *((f'Cheat_{k}Repulser', PRICE[f'Cheat_{k}Repulser'], k + '_Repulser') for k in ('Coin', 'Monkey', 'Fruit')),
          ('Cheat_AlexClaws', PRICE['Cheat_AlexClaws'], 'Alex_Claws'), ('Cheat_MartyKick', PRICE['Cheat_MartyKick'], 'Marty_Kick'), ('Cheat_SkipMonkeys', PRICE['Cheat_SkipMonkeys'], 'Skip_Monkeys'), ('Cheat_MortMangoes', PRICE['Cheat_MortMangoes'], 'Mort_Mangoes'), ('Cheat_GiveCoins', PRICE['Cheat_GiveCoins'], 'Give_Coins'), ('Cheat_PalMort', PRICE['Cheat_PalMort'], 'PAL_Mort'), ('DF_Photo_Album', PRICE['DF_Photo_Album'], 'Photo_Album'), ('DF_Minigames_Minigolf_Stop', PRICE['DF_Minigames_Minigolf_Stop'], 'Ball_Slow'), ('Cheat_Golf72Stop', PRICE['Cheat_Golf72Stop'], 'Stop_72'), ('Cheat_GolfStopNow', PRICE['Cheat_GolfStopNow'], 'Stop_Now'), ('Cheat_UnlimitedMangoes', PRICE['Cheat_UnlimitedMangoes'], 'Unlimited_Mangoes'), ('DF_Invincible_Mort', PRICE['DF_Invincible_Mort'], 'Invuln_Mort'), ('DF_Invincible_Melman', PRICE['DF_Invincible_Melman'], 'Invuln_Melman'),
          ('Cheat_Heads', None, (T, 'Cheat_Heads')), ('Cheat_Debug_Checkpoint', None, (T, 'DEBUG: Load finishes')), ('Cheat_Debug_MinigameFix', None, (T, 'DEBUG: saving game')),
          *(('Cheat_Mad1Moves_' + n, PRICE['Cheat_Mad1Moves_' + n], 'Moves_' + n) for n in MOVES),
          # (asked: Checkpoint Select, A Head of the Game and Forced Story Mode are never for sale, above)
          # the bonus holes are sold under Minigames, and Unlock Levels gives the story away: these need their code first
          ('Cheat_Golf_Hole10', None, (T, 'DEBUG: Delete corrupt savegame')), ('Cheat_Golf_Hole11', None, (T, 'DEBUG: Gone to Wii Menu')), ('Cheat_Golf_Hole12', None, (T, 'Cheat_GolfHole')),
          ('Cheat_Supercheat', None, (T, 'Cheat_UnlockLevelsCode')), ('DEBUG_CHEATS_ENABLED', None, (T, 'Cheat_DEBUGENABLED'))]
COSTUMES = [(v, PRICE[v], (D, 'lemurLoot_item_' + s)) for v, s in (('DF_Alex_Foam_Finger', 'Alex_Finger'), ('DF_Alex_Fruit_Hat', 'Alex_RitesHat'), ('DF_Gloria_Snorkel', 'Gloria_Snorkel'),
            ('DF_Gloria_Swimwear', 'Gloria_Swimsuit'), ('DF_Marty_Sunglasses', 'Marty_Sunglasses'), ('DF_Marty_Hat', 'Marty_Hat'), ('DF_Melman_Witchdoctor', 'Melman_DrGear'),
            ('DF_Melman_Clockhead', 'Melman_Clockhead'), ('DF_MotoMoto_Mustache', 'MotoMoto_Mustache'), ('DF_Julien_Crown', 'CardMatch_2'))] + [('Cheat_Hat_' + n, PRICE['Cheat_Hat_' + n], 'Hat_' + n) for n in HATS]
GAMES = [(v, PRICE[v], (D, 'lemurLoot_item_' + s)) for v, s in (('DF_Minigames_Diving_Extra_1', 'Diver_1'), ('DF_Minigames_Diving_Extra_2', 'Diver_2'), ('DF_Minigames_Minigolf_Hole_1', 'Minigolf_Hole1'),
         ('DF_Minigames_Minigolf_Hole_2', 'Minigolf_Hole2'), ('DF_Minigames_Minigolf_Hole_3', 'Minigolf_Hole3'), ('DF_Minigames_Animal_Chess_SunTzu', 'AnimalChess_SunTzu'))] + \
        [('DF_Minigames_Animal_Chess_Technoblade', PRICE['DF_Minigames_Animal_Chess_Technoblade'], 'AnimalChess_Technoblade')] + \
        [(v, PRICE[v], (D, 'lemurLoot_item_' + s)) for v, s in (('DF_Minigames_Volcano_Rave_Song_1', 'VRave_Song1'), ('DF_Minigames_Volcano_Rave_Song_2', 'VRave_Song2'), ('DF_Minigames_Volcano_Rave_Song_3', 'VRave_Song3'),
         ('DF_Minigames_Volcano_Rave_Song_4', 'VRave_Song4'), ('DF_Minigames_CardMatch_Extra_1', 'CardMatch_1'))] + [('Cheat_Mad1Golf', PRICE['Cheat_Mad1Golf'], 'First_Golf')]
assert all((p is None) != (v in PRICE) and (p is None or PRICE[v] == p) for g in (CHEATS, COSTUMES, GAMES) for v, p, _ in g)
assert len({v for g in (CHEATS, COSTUMES, GAMES) for v, _, _ in g}) == len(CHEATS) + len(COSTUMES) + len(GAMES)
# last checkpoint of the levels that read start_point (their scripts compare/set these save points)
POINTS = {'filename_PrepareToLaunch': 9, 'filename_PrepareToLaunch_Plane': 9, 'filename_IslandFever': 10, 'filename_BraveNewWild': 6, 'filename_DamBusters': 3, 'filename_FixThePlane': 5,
          'filename_MortsAdventure': 12, 'filename_PenguinSafari': 6, 'filename_PenguinGetaway': 8, 'filename_RitesOfPassage': 14, 'filename_Waterhole': 10, 'filename_WooingGloria': 7}

FREE = {'filename_PrepareToLaunch': (20, 21), 'filename_PrepareToLaunch_Plane': (20, 21), 'filename_IslandFever': (20,), 'filename_JeepChase': (20, 1, 2)}      # build_checkpoints.py, build_convoy.py: 20 = free roam, 21 = at the plane; Convoy Chase: 1 = monkey hunt, 2 = chase


COINS = ('01_IslandFever 02_PrepareForLaunch 03_BraveNewWild 04_Waterhole 05_PenguinSafari 06_PlaneRepair 07_RitesOfPassage 08_JeepChase 09_WooingGloria 10_VolcanoRave 11_MortsAdventures '
         '12_DamBusters 13_Minigolf 14_WaterCaves 15_DrMelman 16_MartyRace 17_PenguinGetaway 18_PrepareForLaunchPlane').split()


class Lab:
    pos = None


class Code:
    """ops with labels -> the relative branches Edit.insert wants"""
    def __init__(self): self.ops = []; self.br = []
    def put(self, op, to=None): self.br.append(to); self.ops.append(op); return op.ref
    def lab(self, l): l.pos = len(self.ops)
    def done(self):
        for i, (o, t) in enumerate(zip(self.ops, self.br)): o.br = None if t is None else t if isinstance(t, tuple) else ('rel', t.pos - i)
        return self.ops


def add(e, new):
    """e: Edit of global.level.bld before save, new: {name: Ref} of variables made by build_global.py"""
    u = e.u; sc = e.script(next(u.name(a) for a in u.find('ScriptInfo') if (u.name(a) or '').endswith('/PauseController.ai')))
    V = {u.tstr[u.word(v + 0x2c)]: v for v in sc.vars.values()}; cls = [u.obj_class(o) for o in sc.ops]
    S = lambda n: e.one('StringInfo', n); val = lambda n: new.get(n) or e.one('ValueInfo', n)
    fname = lambda pc: u.tstr[u.word(sc.ops[pc] + 0x30)] if cls[pc] == 'OpFindVariable' else None
    one = lambda l: l[0] if len(l) == 1 else (_ for _ in ()).throw(SystemExit(f'pause page: pattern found {l}'))
    # ---- patterns: existing ops of the script
    opt = one([pc for pc in e.pcs(sc, 'OpCheckReference', S('Paused_Opt_Options'))])                       # IF chosen == Options { spawn the options menu ...
    sp = next(pc for pc in range(opt, len(cls)) if cls[pc] == 'OpSpawn'); end = sc.br(sp)                  # its ops up to `end`
    rng = lambda name: one([pc for pc in range(sp, end) if fname(pc) == name])
    P_items, P_subs, P_map, SET0, REFACT = rng('items'), rng('item subtexts'), rng('item subtext mapping'), sp + 1, sp + 2
    assert cls[SET0] == 'OpSetValue' and cls[REFACT] == 'OpSetReference' and V['options menu current actor'] in e.reach(sc.ops[REFACT])
    ADDITEM = one([pc for pc in range(sp, end) if cls[pc] == 'OpChangeMembership' and S('Options_Opt_Sound') in e.reach(sc.ops[pc])])
    ADDSUB = one([pc for pc in range(sp, end) if cls[pc] == 'OpChangeMembership' and S('Menu_Off') in e.reach(sc.ops[pc])])
    MAPCOUNT = P_map + 1; assert cls[MAPCOUNT] == 'OpSetValue'
    MAP0 = P_map + 2; SETV = P_map + 3; assert cls[MAP0] == 'OpSetReference' and cls[SETV] == 'OpSetValue' and V['value scratch'] in e.reach(sc.ops[SETV])
    mapidx = next(pc for pc in range(end, len(cls)) if cls[pc] == 'OpSetReference' and V['value scratch'] in e.reach(sc.ops[pc]) and cls[pc - 1] == 'OpSetValue' and fname(pc - 2) == 'item subtext mapping')
    IDXMAP = one([pc for pc in range(end, len(cls)) if fname(pc) == 'item subtext mapping' and pc == mapidx - 2]); IDX1 = mapidx + 2                       # value scratch = mapping[1]
    tit = one([pc for pc in e.pcs(sc, 'OpSetReference', S('Paused_ExitToMapConfirm'))]); P_title = tit - 1; assert fname(P_title) == 'title'
    CHK = one([pc for pc in e.pcs(sc, 'OpCheckReference', V['menu return'], S('DEBUG_SGEd_ToggleCompletes'))])                 # IF menu return == a string
    RESTART = one([pc for pc in e.pcs(sc, 'OpCheckReference', S('Paused_GamePausedTempExitToMenu'))])
    OUT = sc.br(next(pc for pc in range(CHK, len(cls)) if cls[pc] == 'OpFlow'))
    FLOW = next(pc for pc in range(CHK, len(cls)) if cls[pc] == 'OpFlow')
    REMOVE = min(pc for pc in e.pcs(sc, 'OpCheckReference', S('Menu_No')) if pc > CHK) + 1; assert cls[REMOVE] == 'OpRemove'
    SETSTR = one([pc for pc in e.pcs(sc, 'OpSetReference', V['string scratch'], S('filename_Map'))])                              # string scratch = a string
    COPY = RESTART + 1; assert cls[COPY] == 'OpSetReference' and {V['string scratch'], V['loaded level']} <= e.reach(sc.ops[COPY])  # string scratch = another variable
    SWREQ = one([pc for pc in e.pcs(sc, 'OpSetValue', e.one('ValueInfo', 'Switcher_Open_Request'))])                              # global = 1
    IFVAR = one([pc for pc in e.pcs(sc, 'OpCheckValue', V['show options menu']) if u.word(sc.ops[pc] + 0x2c) == 1][:1])          # IF local == const
    NEWSUB = next(pc for pc in range(opt, len(cls)) if fname(pc) == 'new subtext' and S('Menu_On') in e.reach(sc.ops[pc + 1])); assert V['options menu current actor'] in e.reach(sc.ops[NEWSUB])
    tot = one([pc for pc in e.pcs(sc, 'OpLoopValue') if cls[pc + 1] == 'OpSetReference' and e.one('ScriptSet', 'CoinCollectedVals') in e.reach(sc.ops[pc + 1])])
    ZERO, SUM = tot - 1, tot + 2; assert cls[ZERO] == cls[SUM] == 'OpSetValue' and cls[tot + 3] == 'OpFlowLoop'
    cur = V['goal menu coins cur']; assert cur in e.reach(sc.ops[SUM])
    vrhs = next(u.ptr(o + 0x28) for pc, o in enumerate(sc.ops) if cls[pc] == 'OpSetValue' and V['no sprite lights remembered'] in e.reach(u.ptr(o + 0x28)) and u.word(u.ptr(o + 0x28) + 0xc) == 0xffffffff)
    SHOW = one([pc for pc in range(tit, tit + 5) if cls[pc] == 'OpSetValue' and fname(pc - 1) == 'text box as title'])               # variable of the menu = 1
    LEVEL = one([pc for pc in e.pcs(sc, 'OpCheckReference', V['loaded level'], S('filename_Map'))][:1])
    first_story = one([pc for pc in e.pcs(sc, 'OpChangeMembership', S('Paused_Opt_ExitToMap'))]); q = [pc for pc in e.pcs(sc, 'OpChangeMembership', S('Paused_Opt_Continue')) if pc < opt]
    M_items = one([pc for pc in range(first_story) if fname(pc) == 'items' and pc > first_story - 60]); M_subs = one([pc for pc in range(M_items, first_story) if fname(pc) == 'item subtexts'])
    first_other = max(q) - 1; assert cls[first_other] == 'OpChangeMembership' and first_other > first_story

    ops = sc.ops
    def words(o, *w): e.words += [((o.ref if hasattr(o, 'ref') else o, a), v) for a, v in w]; return o
    # ---- small builders
    flow = lambda c, to: c.put(e.op(ops[FLOW]), to)
    def if_str(c, a, s, to): c.put(e.op(ops[CHK], {V['menu return']: V[a], S('DEBUG_SGEd_ToggleCompletes'): s}), to)                    # IF a == s, else -> to
    def if_val(c, v, rel, n, to, var=None):                                                                                            # IF v rel n (or another variable), else -> to
        o = e.op(ops[IFVAR], {V['show options menu']: v}); words(o, (0x2c, {'<=': 0, '==': 1, '>=': 2, '<': 3, '>': 4, '!=': 5}[rel]))
        if var is None: e.const(o, n)
        else: words(o, (0x30, e.clone(vrhs, {V['no sprite lights remembered']: var})))
        c.put(o, to)
    def set_val(c, v, n): c.put(e.const(e.op(ops[SETV], {V['value scratch']: v}), n))
    def set_ref(c, a, s): c.put(e.op(ops[SETSTR], {V['string scratch']: V[a], S('filename_Map'): s}))
    def add_op(c, v, src, minus=False):                                                                                               # v = v +/- src
        o = e.op(ops[SUM], {cur: v, V['value scratch']: src})
        if minus: words(Ref(o.ref.job, u.ptr(ops[SUM] + 0x28)), (0xc, 1))
        c.put(o)
    def new_sub(c, actor, s):
        l = Lab(); f = c.put(e.op(ops[NEWSUB], {V['options menu current actor']: V[actor]}), l); on = S('Menu_On')
        c.put(e.op(ops[NEWSUB + 1], {ops[NEWSUB]: f, on: s})); flow(c, l); c.lab(l)
    def money(c):                                                                                                                      # math scratch 4 = coins left
        # written out, like Duty Free's "Total Money": a copy of the game's LOOP over the set CoinCollectedVals only ever added the first level (until 2026-12-22)
        v = V['math scratch 4']; c.put(e.op(ops[ZERO], {cur: v}))
        for n in COINS: add_op(c, v, val(n + '_Coin_Collected'))
        add_op(c, v, val('RH_Extra_CoinValue_Collected'))
        add_op(c, v, val('Coins Spent'), minus=True)
    def find(c, s, name, to, like=None):                                                                                               # variable `name` of the menu s; op `like` finds one of the same type
        k = like or P_map; o = e.op(ops[k], {spawn_of(k): s}); words(o, (0x30, u.tstr.index(name))); return c.put(o, to)
    def numbers(c, s, body):
        """subtexts with a number: body(subtexts, (mapping, data)); every item needs a subtext of its own then, also when its mapping is 0"""
        ls, lm, ld, lw = (Lab() for _ in range(4)); b = c.put(e.op(ops[P_subs], {ops[sp]: s}), ls); m = find(c, s, 'item subtext mapping', lm); d = find(c, s, 'data', ld)
        w = find(c, s, 'show data', lw, SHOW - 1); c.put(e.op(ops[SHOW], {ops[SHOW - 1]: w})); flow(c, lw); c.lab(lw)
        for x in (m, d): c.put(e.const(e.op(ops[IDXMAP + 1], {ops[IDXMAP]: x}), 48))
        body(b, (m, d))
        for l in (ld, lm, ls): flow(c, l); c.lab(l)
    def spawn(c, actor, title, body):
        """a menu: body(c, items, subtexts, mapping) fills it"""
        l, li, ls, lm, lt = (Lab() for _ in range(5)); s = c.put(e.op(ops[sp]), l); c.put(e.op(ops[SET0], {ops[sp]: s})); c.put(e.op(ops[REFACT], {ops[sp]: s, V['options menu current actor']: V[actor]}))
        i = c.put(e.op(ops[P_items], {ops[sp]: s}), li); numbers(c, s, lambda b, m: body(c, i, b, m)); flow(c, li); c.lab(li)
        t = c.put(e.op(ops[P_title], {spawn_of(P_title): s}), lt); c.put(e.op(ops[tit], {ops[P_title]: t, S('Paused_ExitToMapConfirm'): title})); flow(c, lt); c.lab(lt); flow(c, l); c.lab(l)
    def spawn_of(pc): return one([a for a in e.reach(ops[pc]) if u.obj_class(a) == 'OpSpawn'])
    # RHS "items.count", taken from the mapping.count = items.count of the options menu
    count_rhs = lambda i: e.clone(u.ptr(ops[MAPCOUNT] + 0x28), {ops[P_items]: i})
    item = lambda c, i, s: c.put(e.op(ops[ADDITEM], {ops[P_items]: i, S('Options_Opt_Sound'): s}))
    def sub(c, i, b, m, s, n, var=None):                                                                                                         # subtext s (shown number: n or the variable var) for the item that is added next
        k = rc_index(e, ops[IDX1])
        for x in m:
            o = e.op(ops[IDX1], {ops[IDXMAP]: x}); words(o, (k, count_rhs(i))); c.put(o)
            if x is m[0]: set_val(c, V['value scratch'], 1)
        if var is None: set_val(c, V['value scratch'], n)
        else: o = e.op(ops[SETV]); words(o, (0x28, e.clone(vrhs, {V['no sprite lights remembered']: var}))); c.put(o)
        c.put(e.op(ops[ADDSUB], {ops[P_subs]: b, S('Menu_Off'): s}))

    # ---- strings
    on, off, back = S('Menu_On'), S('Menu_Off'), S('Menu_Cancel'); src = S('Menu_On'); st = lambda n: e.string(n, src=src)
    s_shop = st('Pause_Shop'); s_exit = st('Pause_Exit'); s_photo = [st('Pause_Photo_Take'), st('Pause_Photo_View')]; s_cat = [st('Pause_' + n) for n in CATEGORY_ORDER]; cat_s = dict(zip(CATEGORY_ORDER, s_cat)); s_worn, s_poor, s_buy, s_own, s_last = (st('Pause_' + n) for n in ('Worn', 'Poor', 'Buy', 'Owned', 'Last_Save')); s_cost = e.string('Pause_Cost', src=S('SG_percent_completion_1'))     # (a text with a number: flag 0x800)
    # One shared category list (shop_catalog.py): cheats are toggle rows (kind 0), costumes kind 1, goods kind 2.
    entries = ([(v, p, w, 0) for v, p, w in CHEATS] + [(v, p, w, 1) for v, p, w in COSTUMES] + [(v, p, w, 2) for v, p, w in GAMES])
    entries = [(v, p, st('Pause_Item_' + v), kind, category(v)) for v, p, w, kind in entries]
    assert len({v for v, *_ in entries}) == len(entries)
    groups = [[x for x in entries if x[4] == cat] for cat in CATEGORY_ORDER]
    assert sum(map(len, groups)) == len(entries)
    # Every row needs its own copies on every list (the game de-duplicates its item strings).
    row = {k: [e.string('Pause_%s_%d' % (k, i), src=s) for i in range(len(entries))] for k, s in (('On', on), ('Off', off), ('Cost', S('SG_percent_completion_1')), ('Owned', src))}
    s_free = {20: st('Pause_Free'), 21: st('Pause_Free_Plane'), 1: st('Pause_Hunt'), 2: st('Pause_Chase')}; s_cp = [st('Pause_Point_%d' % n) for n in range(1, max(POINTS.values()) + 1)]

    # ---- 1. the item in the pause menu, after the way out: the menu shows six items at a time and the fourth of seven is the one off the page
    PAD = one([pc for pc in e.pcs(sc, 'OpLoopValue', V['paused excluded actors'])][:1])
    def shop_item(at):
        c = Code(); skip = Lab(); it, sb = ops[M_items], ops[M_subs]; lhs = e.clone(u.ptr(ops[MAPCOUNT] + 0x24), {ops[P_map]: sb})
        o = e.op(ops[IFVAR]); e.const(o, 0); words(o, (0x2c, 1), (0x28, lhs)); c.put(o, skip); money(c)                                  # (menus of a level that adds items with subtexts stay as they are)
        def coins(b, m):
            l = Lab(); lp = c.put(e.op(ops[PAD], {V['paused excluded actors']: it}), l); c.put(e.op(ops[ADDSUB], {ops[P_subs]: b, S('Menu_Off'): s_cost})); c.put(e.op(ops[tot + 3], {ops[tot]: lp})); c.lab(l)
            sub(c, it, b, m, s_cost, 0, V['math scratch 4'])
        numbers(c, spawn_of(M_items), coins); c.lab(skip); c.put(e.op(ops[first_story], {S('Paused_Opt_ExitToMap'): s_shop})); e.insert(sc, at, c.done())
    quits = [pc for pc in e.pcs(sc, 'OpChangeMembership', V['pause quit out string']) if first_story < pc < first_other + 4]; assert len(quits) == 2, quits
    for q in quits: shop_item(q + 1)

    # ---- 1b. Exit submenu: in the normal story pause list, one Exit item replaces the top-level Exit to Map, Restart and Exit Story items.
    # The old membership ops stay in the script but are skipped by a guard that is always false there (Minigame Launch Mode is 0 in this branch).
    def skip_member(pc):
        c = Code(); if_val(c, val('Minigame Launch Mode'), '>', 0, ('rel', 2)); e.insert(sc, pc, c.done())
    restart_item = one([pc for pc in e.pcs(sc, 'OpChangeMembership', S('Paused_GamePausedTempExitToMenu')) if pc > first_story])
    c = Code(); c.put(e.op(ops[first_story], {S('Paused_Opt_ExitToMap'): s_exit})); if_val(c, val('Minigame Launch Mode'), '>', 0, ('rel', 2)); e.insert(sc, first_story, c.done())
    skip_member(restart_item); skip_member(quits[0])

    # ---- 2. Restart with Checkpoint Select on: choose where
    outside = ('pc', OUT); c = Code(); no = Lab(); if_str(c, 'menu return', S('Paused_GamePausedTempExitToMenu'), no); if_val(c, val('Cheat_Debug_Checkpoint'), '>', 1, no)
    def points(c, i, b, m):
        item(c, i, s_last); end_ = Lab()
        for f, n in {**dict.fromkeys(FREE, 0), **POINTS}.items():
            nx = Lab(); c.put(e.op(ops[LEVEL], {S('filename_Map'): S(f)}), nx)
            for k in range(n): item(c, i, s_cp[k])
            for k in FREE.get(f, ()): item(c, i, s_free[k])
            flow(c, end_); c.lab(nx)
        c.lab(end_)
    spawn(c, 'pause menu current actor', S('Paused_GamePausedTempExitToMenu'), points); flow(c, outside); c.lab(no)
    again, no = Lab(), Lab()
    for k, s in [*enumerate(s_cp, 1), *s_free.items(), (0, s_last)]:
        nx = Lab(); if_str(c, 'menu return', s, nx); set_val(c, e.one('ValueInfo', 'start_point'), k); flow(c, again); c.lab(nx)
    flow(c, no); c.lab(again)
    r = e.ops(sc, RESTART + 1, sc.br(RESTART)); c.ops.append(r[0]); c.br.append(r[0].br)          # (which level: string scratch = loaded level)
    pair, done, at_ = Lab(), Lab(), e.one('ValueInfo', 'start_point'); low, high = S('filename_PrepareToLaunch'), S('filename_PrepareToLaunch_Plane')      # one story level in two files: 1-4 and all of the free roam (20, 21: build_launch.py) are in the first
    nx = Lab(); c.put(e.op(ops[LEVEL], {S('filename_Map'): low}), nx); flow(c, pair); c.lab(nx); c.put(e.op(ops[LEVEL], {S('filename_Map'): high}), done); c.lab(pair); if_val(c, at_, '>', 0, done)
    up, down = Lab(), Lab(); if_val(c, at_, '>', 4, down); if_val(c, at_, '<', 20, down); set_ref(c, 'string scratch', high); flow(c, done); c.lab(down); set_ref(c, 'string scratch', low); c.lab(done)
    c.ops += r[1:]; c.br += [x.br for x in r[1:]]; c.lab(no); e.insert(sc, RESTART, c.done())

    # ---- 3. the shop pages
    c = Code(); no = Lab(); if_str(c, 'menu return', s_shop, no)
    def extras(c, i, b, m):
        for s in s_cat: item(c, i, s)
        l = Lab(); if_val(c, val('DF_Photo_Album'), '>', 1, l)
        for s in s_photo: item(c, i, s)
        c.lab(l)
    spawn(c, 'options menu current actor', s_shop, extras); flow(c, outside); c.lab(no)
    assert cls[SWREQ - 1] == 'OpSetValue' and cls[SWREQ + 1] == 'OpRemove'                                                                # Character Switch: on with the game, request = 1, away with the menu
    for k, s in enumerate(s_photo, 1):
        no = Lab(); if_str(c, 'menu return', s, no); c.put(e.op(ops[SWREQ - 1])); set_val(c, val('Photo_Request'), k)
        c.put(e.op(ops[REMOVE], {V['pause menu current actor']: V['options menu current actor']})); c.put(e.op(ops[SWREQ + 1])); flow(c, outside); c.lab(no)
    for g, cat in zip(groups, CATEGORY_ORDER):
        name = cat_s[cat]; no = Lab(); if_str(c, 'menu return', name, no)
        def fill(c, i, b, m):
            for r, (v, p, s, kind, _) in enumerate(g):
                idx = entries.index((v, p, s, kind, cat))
                els, end_, hide = Lab(), Lab(), Lab()
                if p is None: if_val(c, val(v), '>', 0, hide)
                if_val(c, val(v), '>', 0, els)
                if kind == 2: sub(c, i, b, m, row['Owned'][idx], 1)
                else: l1, l2 = Lab(), Lab(); if_val(c, val(v), '>', 1, l1); sub(c, i, b, m, row['On'][idx], 1); flow(c, l2); c.lab(l1); sub(c, i, b, m, row['Off'][idx], 1); c.lab(l2)
                flow(c, end_); c.lab(els)
                if p:
                    if v == 'Cheat_GiveCoins': sub(c, i, b, m, row['Cost'][idx], p)      # Give Coins is exempt from scaling
                    else:
                        tier = new.get('RH_Price_%d' % p); assert tier is not None, p
                        sub(c, i, b, m, row['Cost'][idx], 0, tier)
                c.lab(end_); item(c, i, s); c.lab(hide)
        spawn(c, 'options menu current actor', s_worn if cat == 'Costumes' else name, fill); flow(c, outside); c.lab(no)
    # which thing was chosen: in a list, or (Buy) the title of the page
    no = Lab(); if_str(c, 'menu return', back, no); c.put(e.op(ops[REMOVE])); flow(c, outside); c.lab(no)
    c.put(e.op(ops[COPY], {V['loaded level']: V['menu return']})); no, lt, common, none = Lab(), Lab(), Lab(), Lab(); if_str(c, 'menu return', s_buy, no)
    t = c.put(e.op(ops[NEWSUB], {V['options menu current actor']: V['pause menu current actor']}), lt); words(t, (0x30, u.tstr.index('title')))
    title_of = e.op(ops[COPY], {V['loaded level']: t}); c.put(title_of); flow(c, lt); c.lab(lt); flow(c, no); c.lab(no)
    price, kind, thing = V['math scratch 2'], V['math scratch 3'], V['value scratch 2']
    for v, p, s, k, cat in entries:
        nx = Lab(); if_str(c, 'string scratch', s, nx); set_ref(c, 'value scratch 2', val(v))
        if p is None: set_val(c, price, 0)
        elif v == 'Cheat_GiveCoins': set_val(c, price, p)      # Give Coins keeps its 100 -> 99 net semantics
        else:
            tier = new.get('RH_Price_%d' % p); assert tier is not None, p
            set_val(c, price, 0); add_op(c, price, tier)      # copy/lock the effective price for this dialog
        set_val(c, kind, k); flow(c, common); c.lab(nx)
    flow(c, none); c.lab(common); not_buy, poor, game1, game2, toggle, turn_on, heads = (Lab() for _ in range(7))
    if_str(c, 'menu return', s_buy, not_buy); money(c); if_val(c, V['math scratch 4'], '>=', 0, poor, var=price)
    full = Lab(); give_s = next(s for v, _, s, _, _ in entries if v == 'Cheat_GiveCoins')
    if_str(c, 'string scratch', give_s, full); set_val(c, price, 99); c.lab(full)      # Give Coins costs 100 and gives 1 back: that is all it does
    add_op(c, val('Coins Spent'), price); one_more = e.op(ops[SETV], {V['value scratch']: kind}); e.const(one_more, 1)
    if_val(c, kind, '==', 2, game1); set_val(c, thing, 1); new_sub(c, 'options menu current actor', s_own); flow(c, game2); c.lab(game1); set_val(c, thing, 2); new_sub(c, 'options menu current actor', on); c.lab(game2)
    c.put(one_more); add_op(c, val('Number_Items_Purchased'), kind); c.put(e.op(ops[REMOVE])); money(c)
    # the coins that are left, on the item Extras of the menu below: it has the only subtext there
    lt, ll = Lab(), Lab(); t = c.put(e.op(ops[NEWSUB], {V['options menu current actor']: V['pause MAIN menu actor']}), lt); words(t, (0x30, u.tstr.index('menu option subtext sprites')), (0x28, 0x1c), (0x2c, 8))
    nums = V['goal menu numeric sprites']; at = one([pc for pc in e.pcs(sc, 'OpLoopValue', nums)][:1]); show = one([pc for pc in e.pcs(sc, 'OpSetValue', V['sprite scratch'], cur)][:1])
    lp = c.put(e.op(ops[at], {nums: t}), ll); c.put(e.op(ops[at + 1], {ops[at]: lp, nums: t})); c.put(e.op(ops[show], {cur: V['math scratch 4']})); c.put(e.op(ops[tot + 3], {ops[tot]: lp})); c.lab(ll); flow(c, lt); c.lab(lt); flow(c, heads)
    c.lab(poor); new_sub(c, 'pause menu current actor', s_poor); flow(c, outside)
    c.lab(not_buy); if_val(c, thing, '==', 0, toggle)
    def buy(c, i, b, m): sub(c, i, b, m, s_cost, 0, price); item(c, i, s_buy); item(c, i, back)
    spawn(c, 'pause menu current actor', s_buy, buy)
    # the page's title is the thing itself: replace "Buy" by the chosen string
    lt = Lab(); t = c.put(e.op(ops[NEWSUB], {V['options menu current actor']: V['pause menu current actor']}), lt); words(t, (0x30, u.tstr.index('title')))
    c.put(e.op(ops[NEWSUB + 1], {ops[NEWSUB]: t, on: V['string scratch']})); flow(c, lt); c.lab(lt); flow(c, outside)
    c.lab(toggle); if_val(c, kind, '<', 2, ('pc', OUT)); if_val(c, thing, '==', 2, turn_on); set_val(c, thing, 1); new_sub(c, 'options menu current actor', off); flow(c, outside)
    c.lab(turn_on); set_val(c, thing, 2); new_sub(c, 'options menu current actor', on); c.lab(heads)                                       # Melman has one head: the other one goes off, like in the shop
    names = {v: s for v, _, s, _, _ in entries}
    for a, b in (('DF_Melman_Clockhead', 'DF_Melman_Witchdoctor'), ('DF_Melman_Witchdoctor', 'DF_Melman_Clockhead')):
        nx = Lab(); if_str(c, 'string scratch', names[a], nx); if_val(c, val(a), '==', 2, nx); if_val(c, val(b), '==', 2, nx); set_val(c, val(b), 1); flow(c, outside); c.lab(nx)
    flow(c, outside); c.lab(none); e.insert(sc, opt, c.done())
    # ---- 4. the Exit submenu: its three items return the strings of the original handlers (Restart, Exit to Map, Exit Story)
    c = Code(); no = Lab(); if_str(c, 'menu return', s_exit, no)
    def exit_page(c, i, b, m):
        item(c, i, S('Paused_GamePausedTempExitToMenu')); item(c, i, S('Paused_Opt_ExitToMap')); item(c, i, S('Paused_Opt_ExitStory'))
    spawn(c, 'pause menu current actor', s_exit, exit_page); flow(c, outside); c.lab(no)
    e.insert(sc, opt, c.done())
    print('pause page:', len(c.ops), 'ops,', len(e.strings), 'strings')


def rc_index(e, op):
    """offset of the pointer to the index of "ref = list[index]": the operand that is a plain number"""
    r = [k for k in range(0x20, e.u.osize(op), 4) if e.u.ptr(op + k) in e.u.objects and e.u.obj_class(e.u.ptr(op + k)) == 'ValueRHSVariant']
    if len(r) != 1: raise SystemExit(f'index operand: {r}')
    return r[0]


def texts(B, lang, names, glob):
    """texts of the strings `names` (without prefix Pause_) in one language; B: folder of the base pack's files, glob: the texts of global.bld by name"""
    from igs import Edit
    out = {}; d = {}
    for l in (D, T):
        if l not in texts.cache: u = Edit(f'{B}/{l}.level.bld').u; texts.cache[l] = [u.name(a) for a in u.find('StringInfo') if not (u.name(a) or '').startswith('^')]
        d[l] = dict(zip(texts.cache[l], Pak(f'{B}/{l}.{lang}.pak').texts))
    clean = lambda s: ' '.join(s.split())
    src = {v: w for g in (CHEATS, COSTUMES, GAMES) for v, _, w in g}
    for n in names:
        k = n[len('Pause_'):]
        if k.startswith(('On_', 'Off_')): out[n] = glob['Menu_' + k.split('_')[0]]; continue
        if k.startswith(('Cost_', 'Owned_')): k = k.split('_')[0]
        if k.startswith('Item_'):
            w = src[k[5:]]
            if isinstance(w, str): out[n] = pick({**NEW, **NEW_COSTUMES, 'Ball_Slow': BALL_SLOW}[w], lang)
            elif w[1].endswith('VRave_Song4'): out[n] = clean(d[D]['lemurLoot_item_VRave_Song3']).replace('3', '4')
            else: out[n] = clean(d[w[0]][w[1]])
        elif k == 'Level_Free': out[n] = pick(PAUSE['Free'], lang)
        elif k.startswith('Level_'): out[n] = '{ ' + pick(PAUSE[k[6:]], lang)      # { = the button Y / triangle
        elif k.startswith('Point_'): out[n] = pick(PAUSE['Point'], lang) + ' ' + k[6:]
        elif k in ('Cost', 'Buy', 'Owned'): out[n] = clean(d[D][{'Cost': 'Item_Cost', 'Buy': 'Item_Buy', 'Owned': 'Item_Bought'}[k]])
        else: out[n] = pick(PAUSE[k], lang)
    return out


texts.cache = {}
