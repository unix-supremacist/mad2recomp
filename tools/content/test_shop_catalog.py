#!/usr/bin/env python3
"""Checks the canonical shop catalogue, generated C header and issue #1 economy.

Run from the repository root: python3 tools/content/test_shop_catalog.py
"""
import os
import re
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import shop_catalog as c

ROOT = os.path.dirname(os.path.dirname(HERE))


def fail(msg):
    raise SystemExit('test_shop_catalog: FAIL: ' + msg)


def parse_macro(text, name):
    m = re.search(r'^#define ' + re.escape(name) + r'((?:[^\n]*\\\n)*[^\n]*)$', text, re.M)
    if not m:
        fail('missing macro ' + name)
    return ' '.join(re.findall(r'"([^"]*)"', m.group(1))).split()


def main():
    # Disjoint roles and no missing/duplicate classification.
    b, co, g = set(c.BUYABLE_CHEATS), set(c.CODE_ONLY_CHEATS), set(c.GOODS)
    if b & co or b & g or co & g:
        fail('a variable is in more than one shop category')
    if len(co) != len(set(co)):
        fail('duplicate code-only cheat')
    if c.PRICE != {**c.BUYABLE_CHEATS, **c.GOODS}:
        fail('PRICE disagrees with buyable/goods tables')
    for k, v in c.NEW_KEY_VARS.items():
        if v not in b and v not in g and v not in co:
            fail('NEW key %s -> %s has no classification' % (k, v))
    if 'Cheat_FreeCam' in b or 'Cheat_FreeCam' in c.PRICE:
        fail('Free Camera must be code-only and off sale')
    if 'Cheat_FreeCam' in c.NEW_KEY_VARS.values() and c.NEW_KEY_VARS.get('Free_Cam') != 'Cheat_FreeCam':
        fail('Free_Cam key mapping changed unexpectedly')

    # Requested prices (issue #1 / PLAN-POST-RC20 section 3.6).
    expected = {'DF_Photo_Album': 10, 'Cheat_FruitMagnet': 10, 'DF_Minigames_CardMatch_Extra_1': 10,
                'Cheat_Debug_FixThePlane': 10, 'Cheat_CoinRepulser': 10, 'Cheat_MonkeyRepulser': 10,
                'Cheat_FruitRepulser': 10,
                # Issue #1 economy rebalance: three niche 25-coin items moved to the 10-coin tier.
                'Cheat_Debug_VolcanoRave': 10, 'Cheat_Debug_Upwarp': 10, 'Cheat_PalMort': 10}
    for retired in ('Cheat_DurianRepulser', 'Cheat_CubRepulser', 'Cheat_DurianMagnet', 'Cheat_CubMagnet'):
        if retired in c.PRICE or retired in c.BUYABLE_CHEATS:
            fail('retired entry %s is still sold' % retired)
    for k, v in expected.items():
        if c.PRICE.get(k) != v:
            fail('%s price is %r, expected %d' % (k, c.PRICE.get(k), v))

    # All Shop / All Cheats progress must count only buyable entries, never code-only cheats.
    if co & (b | g):
        fail('code-only cheat leaked into a buyable achievement list')


    # Shared pause categories cover every buyable/code-only cheat and shop good; retired entries and FreeCam are not in sale rows.
    import pausepage
    rows = {v for g in (pausepage.CHEATS, pausepage.COSTUMES, pausepage.GAMES) for v, _, _ in g}
    if 'Moves' in c.CATEGORY_ORDER:
        fail('the separate Moves group should be split into the character submenus')
    for cat in ('Cosmetics', 'Alex', 'Marty', 'Melman', 'Gloria', 'Mort'):
        if cat not in c.CATEGORY_ORDER:
            fail('missing menu category ' + cat)
    for v, cat in (('DF_Giant_Frogs', 'Cosmetics'), ('DF_Gloria_swims_backwards', 'Cosmetics'), ('Cheat_GiantMangoes', 'Cosmetics'),
                   ('Cheat_Penguin_Mangoes', 'Cosmetics'), ('Cheat_MortMangoes', 'Cosmetics'),
                   ('Cheat_AlexClaws', 'Alex'), ('Cheat_Mad1Moves_Alex', 'Alex'), ('Cheat_UnlimitedMangoes', 'Alex'), ('DF_Invincible_Alex', 'Alex'),
                   ('Cheat_Marty_SprintJuice', 'Marty'), ('DF_Invincible_Marty', 'Marty'), ('Cheat_Mad1Moves_Marty', 'Marty'),
                   ('DF_Invincible_Melman', 'Melman'), ('Cheat_Mad1Moves_Melman', 'Melman'),
                   ('DF_Invincible_Gloria', 'Gloria'), ('DF_Gloria_Buttbounce', 'Gloria'), ('Cheat_Mad1Moves_Gloria', 'Gloria'),
                   ('Cheat_PalMort', 'Mort'), ('DF_Invincible_Mort', 'Mort')):
        if c.category(v) != cat:
            fail('%s is in %s, expected %s' % (v, c.category(v), cat))
    for v in ('DF_Invincible_Mort', 'DF_Invincible_Melman'):
        if v not in c.BUYABLE_CHEATS or c.PRICE.get(v) != 25 or v not in rows:
            fail('%s must be a 25-coin buyable cheat with a pause row' % v)
    for retired in c.RETIRED_CHEATS:
        if retired in rows:
            fail('retired entry %s is still in pause rows' % retired)
    if 'Cheat_FreeCam' in rows:
        fail('Free Camera is still in pause rows')
    for pg in (pausepage.CHEATS, pausepage.COSTUMES, pausepage.GAMES):
        for v, p, _ in pg:
            if p is not None and c.PRICE.get(v) != p:
                fail('%s pause price %r disagrees with catalogue %r' % (v, p, c.PRICE.get(v)))
            if c.category(v) not in c.CATEGORY_ORDER:
                fail('%s has no pause category' % v)
    for v in ('DF_Minigames_CardMatch_Extra_1', 'DF_Minigames_Diving_Extra_1', 'DF_Minigames_Minigolf_Hole_1',
              'DF_Minigames_Animal_Chess_SunTzu', 'DF_Minigames_Animal_Chess_Technoblade', 'DF_Minigames_Volcano_Rave_Song_4', 'Cheat_Mad1Golf'):
        if v not in rows:
            fail('minigame good %s is missing from pause Minigames' % v)
    for v in c.COSTUME_KEY_VARS.values():
        if v not in rows or c.category(v) != 'Costumes':
            fail('penguin costume %s is not a Costume row' % v)
    # C concatenates adjacent string literals verbatim (no inserted spaces): the runtime sees the same word lists.
    h = open(os.path.join(ROOT, 'source', 'runtime', 'native_shoplist.h')).read()
    def c_words(name):
        m = re.search(r'^#define ' + re.escape(name) + r'((?:[^\n]*\\\n)*[^\n]*)$', h, re.M)
        if not m:
            fail('missing macro ' + name)
        return ''.join(re.findall(r'"([^"]*)"', m.group(1))).split()
    if c_words('ACH_CHEATS') != list(c.BUYABLE_CHEATS) or c_words('ACH_GOODS') != list(c.GOODS) or c_words('ACH_CODE_CHEATS') != list(c.CODE_ONLY_CHEATS):
        fail('C string concatenation of a shop macro changes its word list')
    import texts
    for lang in texts.LANGS:
        if not texts.PAUSE['Exit'].get(lang):
            fail('Pause_Exit text is missing for %s' % lang)
        if not texts.NEW.get('AnimalChess_Technoblade', {}).get(lang) or not texts.CHESS_AI.get(lang):
            fail('Technoblade texts are missing for %s' % lang)
    ach = open(os.path.join(ROOT, 'source', 'runtime', 'native_achlist.h')).read()
    he_line = next((ln for ln in ach.splitlines() if 'A("he_cheated"' in ln), '')
    if 'ach_t_cheat' not in he_line or 'ACH_CODE_CHEATS' not in he_line:
        fail('he_cheated no longer notices code-only cheats')

    # Generated header sync.
    r = subprocess.run([sys.executable, os.path.join(HERE, 'gen_shoplist.py'), '--check'], cwd=ROOT, capture_output=True, text=True)
    if r.returncode:
        fail((r.stderr or r.stdout).strip())
    h = open(os.path.join(ROOT, 'source', 'runtime', 'native_shoplist.h')).read()
    if parse_macro(h, 'ACH_CHEATS') != list(c.BUYABLE_CHEATS):
        fail('ACH_CHEATS header does not match BUYABLE_CHEATS')
    if parse_macro(h, 'ACH_GOODS') != list(c.GOODS):
        fail('ACH_GOODS header does not match GOODS')
    if parse_macro(h, 'ACH_CODE_CHEATS') != list(c.CODE_ONLY_CHEATS):
        fail('ACH_CODE_CHEATS header does not match CODE_ONLY_CHEATS')
    if parse_macro(h, 'ACH_CHEATS') + parse_macro(h, 'ACH_GOODS') != list(c.BUYABLE_CHEATS) + list(c.GOODS):
        fail('runtime All Shop argument would have duplicates or reorder')

    # Economy audit from global.bld's 18 CoinValue variables (13_Minigolf is 0).
    supply = c.COIN_SUPPLY
    total = c.total_cost()
    print('test_shop_catalog: %d buyable cheats, %d goods, %d code-only cheats' % (len(b), len(g), len(co)))
    print('test_shop_catalog: total permanent buyable cost %d vs %d obtainable coins (margin %+d)' % (total, supply, supply - total))
    if total > supply:
        fail('total buyable cost %d exceeds %d obtainable coins' % (total, supply))
    if getattr(c, 'ECONOMY_PENDING_OVERAGE', 0):
        fail('ECONOMY_PENDING_OVERAGE must be gone after the issue #1 economy pass')
    # Only tiers with a shared RH_Price_* global (5/10/25/50) are scalable in pause, plus Give Coins at 100.
    for var, price in c.PRICE.items():
        if var == 'Cheat_GiveCoins':
            if price != 100: fail('Give Coins must stay 100 coins')
        elif price not in (5, 10, 25, 50):
            fail('%s price %r has no shared RH_Price tier' % (var, price))
    if total != supply:
        fail('expected the vanilla economy to cost exactly the %d coins obtainable, got %d' % (supply, total))
    print('test_shop_catalog: PASS')


if __name__ == '__main__':
    main()
