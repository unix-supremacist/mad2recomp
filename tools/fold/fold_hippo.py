"""Fold the Juicy Juicy minigame (HungryHippo) into Wooing_Gloria (one level file, story or Juicy Juicy by "Minigame Launch Mode").

usage: python3 -I fold_hippo.py WOOING_GLORIA_level.bld OUT.bld

Wooing Gloria already holds the whole hungry-hippos game at the same positions as the standalone level: every ScriptInfo
HungryHippo has except setMinigameLaunchModeTo1.ai, all 76 of its actors with the same activation settings, and no dangling
references (fold_soccer.null_slots finds 0). With the flag at 1, WG already shows the Juicy Juicy menu (over its story intro)
and starts a round, but the round is played around the story spawn because WG's story master spawns Gloria there.
HungryHippo has no story master: hungry_hippos_start_game_menus (always live) moves the default camera to
Hungry_Hippo_Hurt/GloriaStart, the arena actors wake up near it, "StartUp Script" (Game_Startup.ai) sets
Master (Gloria)'s deactivation buffer to 0 and HippoMaster spawns Gloria in the arena.
So the fold is only gates: in minigame mode WG's story master, its intro cutscene and the always-live story save writers remove
themselves (see STORY_GATES).
The recomp redirects HungryHippo.bld/.arc to Wooing_Gloria.bld/.arc and sets the flag (patch.json "redirects").
"""
import os, sys
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import fold_soccer as fs  # noqa: E402  (sets up the tool paths)
from igzappend import Appender  # noqa: E402
from igz import Level  # noqa: E402

GATE_SRC = 'hungry_hippos_start_game_menus.ai'
STORY_GATES = {
    'startup.ai': 1,                # WG story master: save point -> spawn, story state; also consumes start_point
    'HippoResortIntroCine.ai': 1,   # Cine_HippoResortIntro, the level intro cutscene (always-live actor)
    # story save writers ("Savegame Request") that HungryHippo does not have, so removing them in minigame mode matches it:
    'HungryHippoOutroCine.ai': 1,   # Cine_HungryHippoOutro, always live: plays the story outro once "Exit Hungry Hippo Game" = 1
    'Water_Sprayer.ai': 1,          # Sprayer (pump sprayer goal), always live
    'MyBoardPlacement.ai': 1,       # Diving_BoardPlacement, always live
    'Hippo_Daisy.ai': 1,            # Hippo_Daisy1(RedHat)
}


def main():
    args = [a for a in sys.argv[1:] if not a.startswith('--')]
    if len(args) != 2: raise SystemExit(__doc__)
    I = Level(args[0])
    app = Appender(I)
    fs.add_gates(app, I, STORY_GATES, GATE_SRC)
    app.plan()
    data = app.build()
    open(args[1], 'wb').write(data)
    print('fold ->', args[1], len(data))


if __name__ == '__main__':
    main()
