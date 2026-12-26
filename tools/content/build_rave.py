"""VolcanoRave.bld: bring back the cut sixth song, "Samba De Amigos".
usage: build_rave.py BASE OUT        BASE: VolcanoRave.level.bld + paks; OUT/global_index.json comes from build_global.py

What the game still had: the title text (set "Rave Song Titles_UNUSED"), the whole song (RaveMus_SambaDeJaniero, 104.31 s) and its fill (used by three
other songs). Missing: the Track_ actor with the note chart. It is made here from Track_IkoIko: same script, own notes.

How a track works (Rave_Track_*.ai + Rave_TrackReader.ai): beat k reaches the dancers when the music has (song init time - k * song beat val) seconds
left; the track sets "beat patterns"[k] to L.R = where the two hands go (6/7/8 and 2/3/4), nothing = rest, -1 = the song is over.
"Difficulty" 0/1/2 decides which notes exist. Shipped charts have about 0.8 / 1.2 / 2.3 notes a second.
Samba measured from the audio: 132.97 bpm, eighth note 0.22562 s, bar line (kick drum) at 0.4067 s; no drift over the song."""
import json, os, shutil, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from igs import Edit, Op, Ref, glob_key, rc
from igzappend import Job
B, O = sys.argv[1:3]
IX = json.load(open(f'{O}/global_index.json')); GI = IX['places']; LAUNCH = GI['Minigame Launch Mode']
DUR, EIGHTH, START = 104.31, 0.22562, 0.4067
S = 'C:/TFB/Content/Levels/VolcanoRave/scripts/'


# ---- the chart: bars of 8 eighths. Every bar has a hard / medium / easy rhythm and hand positions; easy <= medium <= hard
def chart():
    R = {   # rhythm: hard, medium, easy
        'rest':  ('........', '........', '........'),
        'soft':  ('x.x.x.x.', 'x...x...', 'x.......'),
        'walk':  ('x.x.x.xx', 'x...x.x.', 'x...x...'),
        'samba': ('x..xx.x.', 'x...x...', 'x.......'),
        'drive': ('xxx.x.x.', 'x.x.x...', 'x...x...'),
        'roll':  ('xxxxx.x.', 'x.x.x.x.', 'x...x...'),
        'stop':  ('x...x...', 'x...x...', 'x...x...')}
    M = {   # hand positions along a bar: downbeats stay on the three plain ones, the rest moves around them
        'a': '7.3 7.3 8.2 8.2 7.3 6.4 6.4 7.3', 'b': '8.2 8.2 7.3 7.3 6.4 7.3 8.2 7.3', 'c': '6.4 6.4 7.3 7.3 8.2 7.3 6.4 7.3',
        'd': '7.3 8.3 8.3 7.2 7.3 6.3 6.3 7.4', 'e': '8.2 7.2 7.2 6.2 7.3 7.4 8.4 7.4', 'f': '6.4 7.4 7.4 8.4 7.3 7.2 6.2 7.2',
        'g': '7.3 6.2 6.2 7.3 7.3 8.4 8.4 7.3', 'h': '8.2 8.3 8.4 7.4 6.4 6.3 6.2 7.2'}
    song = [    # (rhythm, hands) for bars 0.. ; the comments are the parts of the music
        *zip(['rest', 'soft', 'soft', 'soft'], 'aaba'), *zip(['walk', 'soft', 'walk', 'stop'], 'abcb'),                  # drums alone
        *zip(['soft', 'soft', 'soft', 'walk'], 'acab'), *zip(['walk', 'samba', 'walk', 'stop'], 'abcb'),                 # break, melody comes in
        *zip(['samba', 'drive', 'samba', 'roll'], 'adbe'), *zip(['samba', 'drive', 'samba', 'stop'], 'adbh'),            # full band
        *zip(['walk', 'walk', 'samba', 'soft'], 'cbca'), *zip(['samba', 'drive', 'samba', 'roll'], 'cfad'),              # quieter, then full again
        *zip(['drive', 'samba', 'drive', 'stop'], 'gbgh'), *zip(['walk', 'samba', 'walk', 'roll'], 'abch'),
        *zip(['drive', 'roll', 'samba', 'drive'], 'adbe'), *zip(['drive', 'roll', 'samba', 'walk'], 'cfag'),             # the long loud part
        *zip(['samba', 'drive', 'roll', 'drive'], 'aebd'), *zip(['drive', 'roll', 'drive', 'roll'], 'ghgh'),
    ]
    out = {}
    for b, (r, m) in enumerate(song):
        hard, med, easy = R[r]; hands = M[m].split()
        for i in range(8):
            if hard[i] == 'x' or med[i] == 'x' or easy[i] == 'x':
                out[8 * b + i] = (0 if easy[i] == 'x' else 1 if med[i] == 'x' else 2, hands[i])
    last = 8 * len(song); out[last] = (0, '7.3'); out[last + 4] = (0, '-1')
    return out


CH = chart()
if os.environ.get('RAVE_CHART'):                                                         # a beat map (tools/rave/beatmap.py, either game's) in place of the Samba's notes, to try it out: the recording stays the Samba's
    sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'rave')); import beatmap
    m = beatmap.Map.load(os.environ['RAVE_CHART']); m = m if m.kind == 'mad2' else m.convert(); EIGHTH, START = m.step, m.start - m.step      # one step on: the game leaves out beat 0
    CH = {k + 1: [(d, h) for d, h in enumerate(v) if h != '-' and (d == 0 or h != v[d - 1])] for k, v in m.n.items() if START + (k + 5) * EIGHTH < DUR}
    lost = [k for k, v in m.n.items() if '-' in v[v.index(next(h for h in v if h != '-')):]]; print('chart', m.summary(), '| %d notes behind the end, %d only on easier levels' % (len(m.n) - len(CH), len(lost)))
    CH[max(CH) + 4] = (0, '-1')
RHYTHM = round(30 / EIGHTH)
PIETRO, PSTART, PLEN = glob_key(IX['Pietro']), next(k for k in range(290, 400) if k not in CH), 96          # his part of the song: 12 bars, about 22 s
if os.environ.get('RAVE_TEST_PIETRO'):                                                  # tests: his part is short and needs no player input
    PSTART, PLEN = next(k for k in range(34, 60) if k not in CH), 16; CH = {k: ((0, '7.3') if v[1] != '-1' else v) for k, v in CH.items()}
COUNT = max(CH) + 8
assert START + max(CH) * EIGHTH < DUR
e = Edit(f'{B}/VolcanoRave.level.bld'); u = e.u
f32 = lambda v: struct.unpack('<I', struct.pack('<f', v))[0]
sc = e.script(S + 'Rave_Track_IkoIko.ai'); act = e.one('ActorInfo', 'Track_IkoIko'); diff = e.one('ValueInfo', 'Difficulty')
cls = [u.obj_class(o) for o in sc.ops]
L = cls.index('OpLoopValue'); END = sc.br(L) - 1; FIRST = L + 2                          # loop; its last op; the check "index == 0"
rhs = lambda pc, k: next(u.word(x + 0x20) for x in e.reach(u.ptr(sc.ops[pc] + k)) | {u.ptr(sc.ops[pc] + k)} if u.obj_class(x) == 'RHSValueStack')
first = sc.ops[FIRST]; assert cls[FIRST] == 'OpCheckValue' and rhs(FIRST, 0x30) == 0
IDX = max((pc for pc in range(FIRST + 1, END) if cls[pc] == 'OpCheckValue' and first in e.reach(u.ptr(sc.ops[pc] + 0x28)) and u.word(sc.ops[pc] + 0x2c) == 1),
          key=lambda pc: rhs(pc, 0x30)); IDXV = rhs(IDX, 0x30); assert IDXV > 100
GE1 = next(pc for pc in range(FIRST, END) if cls[pc] == 'OpCheckValue' and diff in e.reach(u.ptr(sc.ops[pc] + 0x28)) and u.word(sc.ops[pc] + 0x2c) == 2 and rhs(pc, 0x30) == 1)
EQ2 = next(pc for pc in range(FIRST, END) if cls[pc] == 'OpCheckValue' and diff in e.reach(u.ptr(sc.ops[pc] + 0x28)) and u.word(sc.ops[pc] + 0x2c) == 1 and rhs(pc, 0x30) == 2)
NOTE = {}
for pc in range(FIRST, END):
    if cls[pc] == 'OpSetValue':
        w = rhs(pc, 0x28); NOTE.setdefault(('-1' if w in (0xffffffff, f32(-1.0)) else '-48.0') if w >> 31 else '%.1f' % struct.unpack('<f', struct.pack('<I', w))[0], pc)
FLOW = next(pc for pc in range(FIRST, END) if cls[pc] == 'OpFlow' and sc.br(pc) == END)
MONKEY = e.pc1(sc, 'OpSetReference', e.one('ActorInfo', 'Rave_Monkey_(1)'))
MUSIC = e.pc1(sc, 'OpSetReference', e.one('SoundInfo', 'RaveMus_IkoIko'))

# ---- the new actor: actor, script, variables and the ops around the chart are copied, the old chart is left out
keep = [pc for pc in range(len(sc.ops)) if pc <= FIRST or pc == FLOW or pc >= END]; old = {sc.ops[pc] for pc in range(len(sc.ops))} - {sc.ops[pc] for pc in keep}
own = {act, sc.si, sc.oplist, u.ptr(sc.si + 0x24),        # +0x24: the list of declared variables, or the copy has none
        *(sc.ops[pc] for pc in keep), *sc.vars.values()}
def bound(a):
    if a in own: return None
    return ('u', a) if a in old or e.shared(a) else None
lit = {f32(114.228): f32(DUR), 106: RHYTHM, f32(106.0): f32(float(RHYTHM)), f32(0.566): f32(EIGHTH), f32(108.666): f32(DUR - START), 300: COUNT}
job = e.app.add(Job(u, [act], boundary=bound, lit_remap=lit, renames={act: 'Track_Samba', sc.si: S + 'Rave_Track_Samba.ai'}, top=True, label='Track_Samba'))
new = lambda a: Ref(job, a)
samba = e.one('SoundInfo', 'RaveMus_SambaDeJaniero')
m1 = e.one('ActorInfo', 'Rave_Monkey_(1)'); pietro = e.clone(m1, name='Rave_Monkey_(6)', top=True)
e.words += [((pietro, 0xe4), 100), ((pietro, 0x50), 32.0)]                                # +0xE4 = number of the monkey (name, gallery place); +0x50 off stage, next to the others
e.add_member(e.one('ScriptSet', 'Rave Monkeys'), pietro)                                 # the level controller hides and shows the monkeys of this set
SKIP = [pc for pc in range(FIRST, END) if cls[pc] == 'OpCheckValue' and u.word(sc.ops[pc] + 0x2c) == 4 and rhs(pc, 0x30) == 0 and sc.br(pc) == pc + 2]    # IF Minigame Launch Mode > 0 { rest }
ACTIVE = [pc for pc in range(FIRST, END) if cls[pc] == 'OpCheckValue' and u.word(sc.ops[pc] + 0x2c) == 0 and rhs(pc, 0x30) == 0 and sc.br(pc) == pc + 2]  # IF Monkey_Collection_Activated <= 0 { rest }: monkeys remove themselves then
NEG = NOTE.pop('-48.0'); assert len(SKIP) == 1 and len(ACTIVE) == 1, (SKIP, ACTIVE)
music = e.op(sc.ops[MUSIC], {e.one('SoundInfo', 'RaveMus_IkoIko'): samba, **{v: new(v) for v in sc.vars.values()}, **{sc.ops[pc]: new(sc.ops[pc]) for pc in keep if pc != MUSIC}})
var = {**{v: new(v) for v in sc.vars.values()}, first: new(first), sc.ops[L]: new(sc.ops[L]), sc.ops[L + 1]: new(sc.ops[L + 1])}
flow = lambda: e.op(sc.ops[FLOW], var, br=('pc', END))
notes = [e.op(sc.ops[FLOW], var, br=('pc', END))]                                        # index 0: nothing
for k, v in sorted({**CH, PSTART: (0, 'pietro')}.items()):
    if k == 0: continue
    d, hand = v if isinstance(v, tuple) else v[0]
    if isinstance(v, list) and len(v) > 1:                                               # other hands on the harder levels: easy, then over it medium, then hard
        body = [o for dd, h in v for o in ([e.op(sc.ops[GE1 if dd == 1 else EQ2], var, br=('rel', 2))] if dd else []) + [e.op(sc.ops[NOTE[h]], var)]] + [flow()]
        notes += [e.op(sc.ops[IDX], var, lit={IDXV: k}, br=('rel', len(body) + 1))] + body; continue
    if hand == 'pietro':                                                                 # IF Monkey_Pietro > 0 { nothing }; else "-length" starts a monkey part
        neg = e.const(e.op(sc.ops[NEG], var), f32(-float(PLEN)) if rhs(NEG, 0x28) == f32(-48.0) else (-PLEN) & 0xffffffff)
        notes += [e.op(sc.ops[IDX], var, lit={IDXV: k}, br=('rel', 7)), e.op(sc.ops[SKIP[0]], var, ext={glob_key(LAUNCH): PIETRO}, br=('rel', 2)), flow(), e.op(sc.ops[ACTIVE[0]], var, br=('rel', 2)), flow(), neg, flow()]; continue
    body = [e.op(sc.ops[NOTE[hand]], var), flow()]
    if d: body.insert(0, e.op(sc.ops[GE1 if d == 1 else EQ2], var, br=('rel', 2)))
    notes += [e.op(sc.ops[IDX], var, lit={IDXV: k}, br=('rel', len(body) + 1))] + body
order = []; at = {}
for pc in range(len(sc.ops)):
    at[pc] = len(order)
    if pc == MONKEY: order.append(e.op(sc.ops[pc], {m1: pietro, **{v: new(v) for v in sc.vars.values()}})); continue
    if pc == MUSIC: order.append(music); continue
    if pc <= FIRST: order.append(Op(new(sc.ops[pc]), ('rel', 2) if pc == FIRST else None))
    if pc == FIRST: order += notes
    if pc >= END: order.append(Op(new(sc.ops[pc]), None))
at[len(sc.ops)] = len(order)
arr = e.app.new_array(lambda app: [e._off(o.ref) for o in order])
def patch(app):
    W = lambda o, v: struct.pack_into('<I', app.sec, o, v); ol = e._off(new(sc.oplist)); n = len(order)
    W(ol + 0x14, app.array_off(arr)); W(ol + 8, n); W(ol + 0xC, n); W(ol + 0x10, (u.word(sc.oplist + 0x10) & 0xff000000) | (n * 4))
    for i, o in enumerate(order):
        a = o.ref.src; c = u.obj_class(a); p = e._off(o.ref)
        if c == 'OpUserBehavior': W(p + 0x28, i)
        if c not in rc.BRANCH_CLASSES: continue
        if o.br: W(p + rc.BRANCH_OFF, i + o.br[1] if o.br[0] == 'rel' else at[o.br[1]])
        else:
            v = u.word(a + rc.BRANCH_OFF); W(p + rc.BRANCH_OFF, v if v == 0xFFFFFFFF else at[v])
e.app.post(patch)

# ---- picking him up: "IF this.ID > 99 { Monkey_Pietro = 1 }" instead of writing him into the save's lists, which have no room for him
p = e.script('C:/TFB/Content/Levels/Includes/GameElement_MonkeyPickup/scripts/MonkeyPickup.ai'); kl = [u.obj_class(o) for o in p.ops]
IDS = e.app.u.ext_keys.index(glob_key(GI['MonkeyIDs']))
def stacks(o): return [x for x in e.reach(o) | {o} if u.obj_class(x) in ('ReferenceStack', 'ValueStack', 'ScriptGroupStack', 'RHSValueStack')]
def exts(o):
    r = []
    for x in stacks(o):
        li = u.list_info(x)
        if li: r += [u.word(li[0] + 4 * i) & 0xffffff for i in range(li[1]) if u.word(li[0] + 4 * i) >> 24 == 0x80]
    return r
find = [pc for pc, c in enumerate(kl) if c == 'OpFindSubSet' and IDS in exts(p.ops[pc])][0]; own_id = find + 2; assert kl[own_id] == 'OpSetValue' and kl[find + 1] == 'OpSetReference'
past = p.br(find + 5 + 0) if kl[find + 5] == 'OpFindSubSet' else None; assert past, kl[find:find + 9]
vref = p.vars['value ref']; rnd = p.vars['random number']; coll = p.vars['collected']; mc = p.vars['monkey collected?']
chk = [pc for pc in e.pcs(p, 'OpCheckValue', coll) if u.word(p.ops[pc] + 0x2c) == 4][0]; one = e.pcs(p, 'OpSetValue', mc)[0]
RS = u.ext_keys.index(glob_key(GI['Reward Sequence State'])); st = [pc for pc in range(find) if kl[pc] == 'OpSetValue' and exts(p.ops[pc]) == [RS]][0]
e.insert(p, find, [e.op(p.ops[own_id], {vref: rnd}), e.const(e.op(p.ops[chk], {coll: rnd}, br=('rel', 3)), 99),
                   e.const(e.op(p.ops[st], ext={glob_key(GI['Reward Sequence State']): PIETRO}), 1), e.op(sc.ops[FLOW], br=('pc', past))])

# ---- menus: the song is listed last and, like the other bonus songs, only playable once it was bought in Duty Free
title = e.one('StringInfo', 'Rave_SongTitle_Samba'); track = new(act)
e.add_member(e.one('ScriptSet', 'Rave Song Actors'), track); e.add_member(e.one('ScriptSet', 'Rave Song Titles'), title)
m = e.script(S + 'Rave_start_game_menus.ai'); sh = e.one('StringInfo', 'Rave_SongTitle_Shango'); sa = e.one('ActorInfo', 'Track_Shango')
adds = e.pcs(m, 'OpChangeMembership', sh); acts = e.pcs(m, 'OpChangeMembership', sa); print('title ops', adds, 'actor ops', acts)
e.insert(m, adds[0] + 1, [e.op(m.ops[adds[0]], {sh: title})])                             # list shown in the menu
chk = max(pc for pc in range(acts[1]) if u.obj_class(m.ops[pc]) == 'OpCheckValue'); stop = m.br(chk)
assert stop == adds[-1] + 1 or stop == adds[-1] + 2, (chk, stop)
gate = min(pc for pc in range(acts[0], acts[1]) if u.obj_class(m.ops[pc]) == 'OpCheckValue')     # in front of the other three: two players have every song, that branch jumps past them
e.insert(m, gate, e.ops(m, chk, stop, repl={sh: title, sa: track}, ext={glob_key(1360): glob_key(IX['Song4'])}))
e.save(f'{O}/VolcanoRave.level.bld')
for n in os.listdir(B):
    if n.startswith('VolcanoRave.') and n.endswith('.pak'): shutil.copy(f'{B}/{n}', f'{O}/{n}')
for d in (0, 1, 2):
    k = [i for i, v in sorted(CH.items()) for x, h in (v if isinstance(v, list) else [v])[:1] if x <= d and h != '-1']; print('difficulty', d, len(k), 'notes, %.2f a second' % (len(k) / ((k[-1] - k[0]) * EIGHTH)))
print('rave:', len(order), 'ops, song over at beat', max(CH), 'of', COUNT)
