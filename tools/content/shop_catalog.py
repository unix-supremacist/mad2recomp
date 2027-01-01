"""Canonical shop catalogue shared by the content builders and the generated runtime header.

Every cheat is either **buyable** (sold in Duty Free and/or the pause Extras pages, with a
code that is only another way to unlock the same thing) or **code-only** (never sold). Every
non-cheat shop item is a **good** (media, costumes, minigame/content unlocks).

The totals for issue #1 are audited by tools/content/test_shop_catalog.py:

  * BUYABLE_CHEATS + GOODS are the complete set of permanent buyables.  Monkey Gallery decor
    placements (cost_monkey_*, 5 coins per placement) are repeatable room decorations stored
    in Monkey_CubeConfigs, not one-time unlocks, and are not part of All Shop.
  * The cheapest fair-play completion must not cost more than the 18 levels' 1600 coins.

Do not duplicate these lists in the builders or in C: gen_shoplist.py writes
source/runtime/native_shoplist.h from this module, and the builders import it directly.
"""

# ---- buyable cheats: variable -> price ------------------------------------------------------
BUYABLE_CHEATS = {
    # The original game's 15 Duty Free cheat items.
    'Cheat_Marty_SprintJuice': 25, 'DF_Invincible_Alex': 25, 'DF_Invincible_Gloria': 25, 'DF_Invincible_Marty': 25,
    'DF_Gloria_Pepper_Charge': 25, 'DF_Giant_Frogs': 25, 'DF_Gloria_swims_backwards': 25, 'DF_Invisible_Zooster': 25,
    'DF_Alex_Fast_Mango': 25, 'Cheat_GiantMangoes': 25, 'Cheat_Penguin_Mangoes': 25, 'DF_Gloria_Buttbounce': 25,
    'Cheat_Debug_FixThePlane': 10,      # Melman's Trash
    # Issue #1 economy pass: these three niche debug/option cheats moved from 25 to 10, bringing the
    # 40 buyable cheats + 32 goods from 1645 to exactly the 1600 coins obtainable in the 18 levels.
    'Cheat_Debug_VolcanoRave': 10, 'Cheat_Debug_Upwarp': 10,
    # Original hidden cheats and the mod's own buyable cheats.
    'Cheat_MirrorMode': 25, 'Cheat_Switcher': 25, 'Cheat_CoinMagnet': 25,
    # Monkey + Cub share one family (old Cheat_CubMagnet/Cheat_CubRepulser are retired and migrate to these).
    'Cheat_MonkeyMagnet': 25, 'Cheat_MonkeyRepulser': 10,
    # Fruit = peppers, carrots, durians and mangoes (old Cheat_DurianMagnet/Cheat_DurianRepulser are retired).
    'Cheat_FruitMagnet': 10, 'Cheat_FruitRepulser': 10, 'Cheat_CoinRepulser': 10,
    'Cheat_AlexClaws': 25, 'Cheat_MartyKick': 25, 'Cheat_SkipMonkeys': 25, 'Cheat_MortMangoes': 25,
    'Cheat_PalMort': 10, 'DF_Photo_Album': 10, 'DF_Minigames_Minigolf_Stop': 25,
    'Cheat_Golf72Stop': 25, 'Cheat_GolfStopNow': 25,
    'Cheat_Mad1Moves_Alex': 25, 'Cheat_Mad1Moves_Marty': 25, 'Cheat_Mad1Moves_Gloria': 25, 'Cheat_Mad1Moves_Melman': 25,
    'Cheat_GiveCoins': 100, 'Cheat_UnlimitedMangoes': 25,
    # Added with the menu reorganization (2026-12-31): Mort and Melman invulnerability.
    'DF_Invincible_Mort': 25, 'DF_Invincible_Melman': 25,
}

# ---- code-only cheats: never sold, must stay out of All Shop/all_cheats and master unlock ---
CODE_ONLY_CHEATS = [
    'Cheat_Debug_Checkpoint', 'Cheat_Debug_MinigameFix', 'Cheat_Golf_Hole10', 'Cheat_Golf_Hole11', 'Cheat_Golf_Hole12',
    'Cheat_Supercheat', 'DEBUG_CHEATS_ENABLED', 'Cheat_Heads', 'Cheat_FreeCam',
    'Cheat_Test', 'Cheat_Wii_2ndPointer',
]

# ---- retired cheat variables: still in global.bld for old saves, hidden from every sale/menu/list.
# Their sidecar values migrate to the canonical variable and their old codes unlock it too.
RETIRED_CHEATS = {
    'Cheat_CubMagnet': 'Cheat_MonkeyMagnet', 'Cheat_CubRepulser': 'Cheat_MonkeyRepulser',
    'Cheat_DurianMagnet': 'Cheat_FruitMagnet', 'Cheat_DurianRepulser': 'Cheat_FruitRepulser',
}

# ---- shop-buyable non-cheat goods: variable -> price ---------------------------------------
GOODS = {
    'DF_Monkey_Gallery': 10,
    'DF_Video_1': 50, 'DF_Video_2': 50, 'DF_Video_4': 50, 'DF_Video_5': 50,
    # Costumes and the four penguin hats.
    'DF_Alex_Foam_Finger': 10, 'DF_Alex_Fruit_Hat': 10, 'DF_Gloria_Snorkel': 10, 'DF_Gloria_Swimwear': 10,
    'DF_Marty_Sunglasses': 10, 'DF_Marty_Hat': 10, 'DF_Melman_Witchdoctor': 10, 'DF_Melman_Clockhead': 10,
    'DF_MotoMoto_Mustache': 10, 'DF_Julien_Crown': 10,
    'Cheat_Hat_Skipper': 10, 'Cheat_Hat_Private': 10, 'Cheat_Hat_Kowalski': 10, 'Cheat_Hat_Rico': 10,
    # Minigame/content unlocks.
    'DF_Minigames_Diving_Extra_1': 25, 'DF_Minigames_Diving_Extra_2': 25,
    'DF_Minigames_Minigolf_Hole_1': 25, 'DF_Minigames_Minigolf_Hole_2': 25, 'DF_Minigames_Minigolf_Hole_3': 25,
    'DF_Minigames_Animal_Chess_SunTzu': 25,
    'DF_Minigames_Animal_Chess_Technoblade': 25,
    'DF_Minigames_Volcano_Rave_Song_1': 25, 'DF_Minigames_Volcano_Rave_Song_2': 25,
    'DF_Minigames_Volcano_Rave_Song_3': 25, 'DF_Minigames_Volcano_Rave_Song_4': 25,
    'DF_Minigames_CardMatch_Extra_1': 10,
    'Cheat_Mad1Golf': 25,
}

PRICE = {**BUYABLE_CHEATS, **GOODS}

# New-shop-item keys used by tools/content/texts.py NEW -> global variable.
NEW_KEY_VARS = {
    'Mirror_Mode': 'Cheat_MirrorMode', 'Character_Switch': 'Cheat_Switcher', 'Coin_Magnet': 'Cheat_CoinMagnet',
    'Monkey_Magnet': 'Cheat_MonkeyMagnet', 'Give_Coins': 'Cheat_GiveCoins', 'Fruit_Magnet': 'Cheat_FruitMagnet',
    'Coin_Repulser': 'Cheat_CoinRepulser', 'Monkey_Repulser': 'Cheat_MonkeyRepulser',
    'Fruit_Repulser': 'Cheat_FruitRepulser', 'Marty_Kick': 'Cheat_MartyKick', 'Skip_Monkeys': 'Cheat_SkipMonkeys',
    'Mort_Mangoes': 'Cheat_MortMangoes', 'Alex_Claws': 'Cheat_AlexClaws', 'Free_Cam': 'Cheat_FreeCam',
    'Photo_Album': 'DF_Photo_Album', 'Stop_72': 'Cheat_Golf72Stop', 'Stop_Now': 'Cheat_GolfStopNow',
    'First_Golf': 'Cheat_Mad1Golf', 'PAL_Mort': 'Cheat_PalMort', 'Unlimited_Mangoes': 'Cheat_UnlimitedMangoes',
    'Moves_Alex': 'Cheat_Mad1Moves_Alex', 'Moves_Marty': 'Cheat_Mad1Moves_Marty',
    'Moves_Gloria': 'Cheat_Mad1Moves_Gloria', 'Moves_Melman': 'Cheat_Mad1Moves_Melman',
    'AnimalChess_Technoblade': 'DF_Minigames_Animal_Chess_Technoblade',
    'Invuln_Mort': 'DF_Invincible_Mort', 'Invuln_Melman': 'DF_Invincible_Melman',
}
COSTUME_KEY_VARS = {
    'Hat_Skipper': 'Cheat_Hat_Skipper', 'Hat_Private': 'Cheat_Hat_Private',
    'Hat_Kowalski': 'Cheat_Hat_Kowalski', 'Hat_Rico': 'Cheat_Hat_Rico',
}

# global_index.json key for each newer buyable variable (build_title.py's master-code injection).
GLOB_KEY = {
    'Cheat_MirrorMode': 'Mirror_Mode', 'Cheat_Switcher': 'Character_Switch', 'Cheat_CoinMagnet': 'Coin_Magnet',
    'Cheat_MonkeyMagnet': 'Monkey_Magnet', 'Cheat_MonkeyRepulser': 'Monkey_Repulser',
    'Cheat_FruitMagnet': 'Fruit_Magnet', 'Cheat_FruitRepulser': 'Fruit_Repulser',
    'Cheat_CoinRepulser': 'Coin_Repulser', 'Cheat_PalMort': 'PAL_Mort', 'DF_Photo_Album': 'Photo_Album',
    'Cheat_Golf72Stop': 'Stop_72', 'Cheat_GolfStopNow': 'Stop_Now', 'Cheat_Mad1Moves_Alex': 'Moves_Alex',
    'Cheat_Mad1Moves_Marty': 'Moves_Marty', 'Cheat_Mad1Moves_Gloria': 'Moves_Gloria',
    'Cheat_Mad1Moves_Melman': 'Moves_Melman', 'Cheat_GiveCoins': 'Give_Coins',
    'Cheat_AlexClaws': 'Alex_Claws', 'Cheat_MartyKick': 'Marty_Kick', 'Cheat_SkipMonkeys': 'Skip_Monkeys',
    'Cheat_MortMangoes': 'Mort_Mangoes', 'Cheat_UnlimitedMangoes': 'Unlimited_Mangoes',
    'DF_Minigames_Animal_Chess_Technoblade': 'AnimalChess_Technoblade',
    'DF_Invincible_Mort': 'Invuln_Mort', 'DF_Invincible_Melman': 'Invuln_Melman',
}

assert not (set(BUYABLE_CHEATS) & set(CODE_ONLY_CHEATS))
assert not (set(BUYABLE_CHEATS) & set(GOODS))
assert not (set(RETIRED_CHEATS) & set(PRICE))
assert set(RETIRED_CHEATS.values()) <= set(BUYABLE_CHEATS)
for _k, _v in NEW_KEY_VARS.items():
    if _v not in PRICE and _v not in CODE_ONLY_CHEATS:
        raise AssertionError('NEW key without classification: %s -> %s' % (_k, _v))
for _k, _v in COSTUME_KEY_VARS.items():
    assert _v in GOODS, _v
for _v in RETIRED_CHEATS:
    assert _v not in NEW_KEY_VARS.values()


# ---- shared pause-menu categories (PLAN-POST-RC20 §3.2 + user's menu notes 2026-12-31): labels/order come from texts.PAUSE.
# Every buyable, code-only cheat and every buyable good belongs to exactly one category.
CATEGORY_ORDER = ('Cheats', 'Alex', 'Marty', 'Melman', 'Gloria', 'Mort', 'Cosmetics', 'Costumes', 'Minigames')
_CHARACTER_VARS = {
    'Alex': {'Cheat_AlexClaws', 'DF_Alex_Fast_Mango', 'Cheat_UnlimitedMangoes', 'DF_Invincible_Alex', 'Cheat_Mad1Moves_Alex'},
    'Marty': {'Cheat_MartyKick', 'Cheat_Marty_SprintJuice', 'DF_Invincible_Marty', 'Cheat_Mad1Moves_Marty'},
    'Melman': {'Cheat_Mad1Moves_Melman', 'DF_Invincible_Melman'},
    'Gloria': {'DF_Gloria_Pepper_Charge', 'DF_Gloria_Buttbounce', 'DF_Invincible_Gloria', 'Cheat_Mad1Moves_Gloria'},
    'Mort': {'Cheat_PalMort', 'DF_Invincible_Mort'},
}
_COSMETIC_VARS = {'DF_Giant_Frogs', 'DF_Gloria_swims_backwards', 'Cheat_GiantMangoes', 'Cheat_Penguin_Mangoes', 'Cheat_MortMangoes'}
_COSTUME_VARS = {'DF_Alex_Foam_Finger', 'DF_Alex_Fruit_Hat', 'DF_Gloria_Snorkel', 'DF_Gloria_Swimwear',
                 'DF_Marty_Sunglasses', 'DF_Marty_Hat', 'DF_Melman_Witchdoctor', 'DF_Melman_Clockhead',
                 'DF_MotoMoto_Mustache', 'DF_Julien_Crown'} | set(COSTUME_KEY_VARS.values())
_MINIGAME_VARS = {'DF_Minigames_Diving_Extra_1', 'DF_Minigames_Diving_Extra_2',
                  'DF_Minigames_Minigolf_Hole_1', 'DF_Minigames_Minigolf_Hole_2', 'DF_Minigames_Minigolf_Hole_3',
                  'DF_Minigames_Animal_Chess_SunTzu', 'DF_Minigames_Animal_Chess_Technoblade', 'DF_Minigames_Volcano_Rave_Song_1', 'DF_Minigames_Volcano_Rave_Song_2',
                  'DF_Minigames_Volcano_Rave_Song_3', 'DF_Minigames_Volcano_Rave_Song_4', 'DF_Minigames_CardMatch_Extra_1',
                  'Cheat_Mad1Golf', 'DF_Minigames_Minigolf_Stop', 'Cheat_Golf72Stop', 'Cheat_GolfStopNow',
                  'Cheat_Golf_Hole10', 'Cheat_Golf_Hole11', 'Cheat_Golf_Hole12', 'Cheat_Debug_MinigameFix'}
_CATEGORY_BUCKETS = [('Cosmetics', _COSMETIC_VARS), ('Costumes', _COSTUME_VARS), ('Minigames', _MINIGAME_VARS)] + list(_CHARACTER_VARS.items())


def category(var):
    """Pause category of a cheat/good variable (also used by tests and docs)."""
    for name, members in _CATEGORY_BUCKETS:
        if var in members: return name
    return 'Cheats'

COIN_SUPPLY = 1600  # sum of the 18 levels' CoinValue values in global.bld (13_Minigolf is 0)
# Issue #1 economy pass: the permanent buyable set (40 buyable cheats + 32 goods) costs exactly 1600 coins,
# matching the 18 levels' supply (Give Coins is 100 charged and returns 1, so a complete fair-play purchase
# costs 1599 net and leaves 1 coin). Keep ECONOMY_PENDING_OVERAGE = 0: the catalogue must stay affordable.


def total_cost():
    return sum(PRICE.values())


def _c_string(words, width=105):
    """A quoted C string, wrapped with backslash continuations."""
    if not words:
        return '""'
    out, line = [], ''
    for w in words:
        add = (' ' if line else '') + w
        if line and len(line) + len(add) > width:
            out.append(line)
            line = w
        else:
            line += add
    if line:
        out.append(line)
    # Adjacent C string literals are concatenated without a separator, so every line but the last needs a trailing space.
    parts = ['"%s "' % s for s in out[:-1]] + ['"%s"' % out[-1]]
    return ' \\\n    '.join(parts)


def header_text():
    return (
        '/* Generated by tools/content/gen_shoplist.py from tools/content/shop_catalog.py. Do not edit. */\n'
        '#ifndef NATIVE_SHOPLIST_H\n#define NATIVE_SHOPLIST_H\n'
        '/* Buyable cheats: sold in Duty Free / pause; a code is just another unlock method. */\n'
        '#define ACH_CHEATS ' + _c_string(list(BUYABLE_CHEATS)) + '\n'
        '/* Shop-buyable goods (media, costumes, minigame/content unlocks). */\n'
        '#define ACH_GOODS ' + _c_string(list(GOODS)) + '\n'
        '/* Code-only cheats: never sold, excluded from All Shop/all_cheats and the unlock-all code. */\n'
        '#define ACH_CODE_CHEATS ' + _c_string(CODE_ONLY_CHEATS) + '\n'
        '#endif\n'
    )


if __name__ == '__main__':
    print('buyable cheats:', len(BUYABLE_CHEATS), 'goods:', len(GOODS), 'total cost:', total_cost(), 'coins:', COIN_SUPPLY)
