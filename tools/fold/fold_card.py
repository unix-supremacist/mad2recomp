"""Fold the Monkey Match minigame (Card_Match_Game) into FixThePlane (one level file, story or Monkey Match by the global
"Minigame Launch Mode").

usage: python3 -I fold_card.py FIXTHEPLANE_level.bld OUT.bld

Fix The Plane already holds the whole card game at the same coordinates as the standalone level (about 2300 units from the story
area): every game script is op-for-op the same, every shared ScriptSet has the same members, and card_match_start_game_menus.ai
is always live and removes itself when the flag is 0. The only dangling references (fold_soccer.null_slots: 2) are the menu script's
Pick_Player_UI_actor / pickPlayerUI_result, the controller pick for 2 players, and that branch only runs when "Hardware Platform"
is <= 1 (consoles; PC is 2 and goes straight to the match), so nothing is grafted.
So the fold is only gates (fold_soccer.add_gates), "remove when the flag is 1", for the always-live story actors: see STORY_GATES.
The recomp redirects Card_Match_Game.bld/.arc to FixThePlane.bld/.arc and sets the flag (patch.json "redirects").
"""
import os, sys
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import fold_soccer as fs  # noqa: E402  (sets up the tool paths)
from igzappend import Appender  # noqa: E402
from igz import Level  # noqa: E402

GATE_SRC = 'card_match_start_game_menus.ai'
STORY_GATES = {
    'A_Start_Level.ai': 1,                # story master: start_point -> Save Point, spawns the player, intro, music
    'Activator_Card_Match.ai': 1,         # story card game driver (Phil), saves the story
    'Slot_Machine_Controller_3.ai': 1,    # slot machine, saves the story
    'Vewportsettings_fixplane_PC.ai': 1,  # FTP fog / depth of field / far clip on the default camera; the card game has its own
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
