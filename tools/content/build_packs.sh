#!/bin/bash
# Rebuild patches/new-cheats (and then patches/demo-levels, which builds on its global.bld) from the saved base pack plus the build_*.py edits.
# usage: build_packs.sh RETAIL_DIR DEMO_DIR WORK_DIR      WORK_DIR: scratch, about 1.5 GB. Extracted files already there are reused.
#   LEVELS="global title DutyFree"   levels to put back into the pack (default: all of them)
#   CZECH=DIR POLISH=DIR RUSSIAN=DIR  Content/Streams/win of those releases: needed for patches/languages (their texts build on these packs, so give all three every time)
# Re-run at idle CPU/IO priority so a rebuild leaves the desktop responsive (best effort).
if [ -z "${MAD2_BP_LOW:-}" ]; then
    export MAD2_BP_LOW=1
    if command -v ionice >/dev/null 2>&1; then exec nice -n 19 ionice -c 3 bash "$0" "$@"; fi
    if command -v nice >/dev/null 2>&1; then exec nice -n 19 bash "$0" "$@"; fi
fi
set -e
R=$(cd "$1" && pwd); D=$(cd "$2" && pwd); mkdir -p "$3"; W=$(cd "$3" && pwd); HERE=$(cd "$(dirname "$0")" && pwd); ROOT=$(cd "$HERE/../.." && pwd); S=Content/Streams/win
ALL="global title DutyFree animal_chess"; [ -f "$HERE/build_rave.py" ] && ALL="$ALL VolcanoRave"; ALL="$ALL ConvoyChase FixThePlane Waterhole RoP_MusicalChairs RitesOfPassage IslandFever MartyRace BraveNewWild DrMelman map Watercaves Wooing_Gloria DivingLocation_IslandFever DivingLocation_PrepareToLaunch DivingLocation_RitesOfPassage DivingLocation_Waterhole"
FR="Morts_Adventure Prepare2Launch Prepare2Launch_Plane Golf_minigame golf_3holes golf_baggagecheck golf_cake golf_cratercrossing golf_crossedpaths golf_foosaBall golf_junkyard golf_lovelylumps golf_maze golf_ravenousRhinos golf_targetTree"      # (build_framerate.py)
ALL="$ALL $FR Dam_Busters"; SRC="penguins"; LEVELS=${LEVELS:-$ALL}
PJOBS=${PJOBS:-1}      # parallel level jobs: 1 (serial, lowest memory/IO load) by default; raise explicitly if wanted
export XDG_CONFIG_HOME=$W/cfg MAD2_GAME_DIR=$R; ML=$ROOT/launcher/mad2launcher; mkdir -p "$W/cfg" "$W/base" "$W/retail" "$W/out" "$W/root"
ln -sfn "$HERE/base-packs" "$W/root/patches"; : > "$W/root/run.sh"      # (the launcher knows a recomp folder by its run script)
{
    for l in $ALL; do
        [ -f "$W/base/$l.level.bld" ] || echo "base $l"
        [ -f "$W/retail/$l.level.bld" ] || echo "retail $l"
    done
    for l in $SRC; do [ -f "$W/retail/$l.level.bld" ] || echo "retail $l"; done
} | xargs -r -P "$PJOBS" -n 2 sh -c '
    ml=$1; wr=$2; w=$3; s=$4; kind=$5; l=$6
    if [ "$kind" = base ]; then "$ml" --root "$wr" --extract "$w/base" "$s/$l.bld" > /dev/null
    else "$ml" --root "$wr" --raw --extract "$w/retail" "$s/$l.bld" > /dev/null; fi
' _ "$ML" "$W/root" "$W" "$S"      # (models and scripts are copied from these)
RELS=(); for x in CZECH POLISH RUSSIAN; do [ -n "${!x}" ] && RELS+=("$x=${!x}"); done
[ ${#RELS[@]} = 0 ] || { mkdir -p "$W/lang"; python3 "$HERE/../lang/fit_releases.py" prep "$W" "${RELS[@]}"; }
MONKEYS="Waterhole BraveNewWild ConvoyChase DrMelman MartyRace Watercaves RitesOfPassage DivingLocation_RitesOfPassage Wooing_Gloria"; for l in $ALL; do cp "$W/base/$l.level.bld" "$W/out/"; done      # (anew every time: some steps go on with what is in out, and lines of an earlier run would stay)
python3 "$HERE/build_global.py" "$W/base" "$W/out"            # first: the others need its list positions
python3 "$HERE/build_mango_global.py" "$W/base" "$W/out"      # reusable mango throw assets, appended to global
python3 "$HERE/build_mango.py" "$W/base" "$W/out" IslandFever Prepare2Launch Prepare2Launch_Plane FixThePlane Dam_Busters      # bind their unresolved mango refs to global
python3 "$HERE/build_chess.py" "$W/base" "$W/out"      # Animal Chess Technoblade: needs global_index.json
python3 "$HERE/build_freecam.py" "$W/out"      # behind build_global.py
python3 "$HERE/build_map.py" "$W/retail" "$W/out"
if [ "$PJOBS" -gt 1 ]; then
    python3 "$HERE/build_title.py" "$W/base" "$W/out" & P1=$!; python3 "$HERE/build_shop.py" "$W/base" "$W/retail" "$W/out" & P2=$!
    if [ -f "$HERE/build_rave.py" ]; then python3 "$HERE/build_rave.py" "$W/base" "$W/out" & P3=$!; wait $P3; fi
    python3 "$HERE/build_hats.py" "$W/base" "$W/retail" "$W/out" & P4=$!; python3 "$HERE/build_chairs.py" "$W/base" "$W/out"; wait $P4; wait $P1; wait $P2
else
    python3 "$HERE/build_title.py" "$W/base" "$W/out"; python3 "$HERE/build_shop.py" "$W/base" "$W/retail" "$W/out"
    if [ -f "$HERE/build_rave.py" ]; then python3 "$HERE/build_rave.py" "$W/base" "$W/out"; fi
    python3 "$HERE/build_hats.py" "$W/base" "$W/retail" "$W/out"; python3 "$HERE/build_chairs.py" "$W/base" "$W/out"
fi
python3 "$HERE/build_card.py" "$W/base" "$W/out"      # behind build_hats.py (FixThePlane)
python3 "$HERE/build_convoy.py" "$W/base" "$W/out"      # behind build_hats.py (ConvoyChase)
for l in $FR ConvoyChase FixThePlane MartyRace BraveNewWild RitesOfPassage Waterhole; do echo $l; done | xargs -P "$PJOBS" -I{} python3 "$HERE/build_framerate.py" "$W/base" "$W/out" {}      # behind build_hats.py/build_card.py/build_convoy.py
python3 "$HERE/build_voices.py" "$W/base" "$W/out"      # behind build_framerate.py (golf)
python3 "$HERE/build_sprint.py" "$W/base" "$W/retail" "$W/out"      # behind build_hats.py (Waterhole)
python3 "$HERE/build_convoy.py" "$W/base" "$W/out" jeep      # behind build_sprint.py (Waterhole)
python3 "$HERE/build_gloria.py" "$W/base" "$W/out"
python3 "$HERE/build_checkpoints.py" "$W/base" "$W/retail" "$W/out"      # behind build_sprint.py (IslandFever) and build_framerate.py (launch levels)
python3 "$HERE/build_switcher.py" "$W/base" "$W/out"      # behind build_checkpoints.py (launch levels)
python3 "$HERE/build_voices.py" "$W/base" "$W/out" beams      # last: Alex's script in levels others have rebuilt
python3 "$HERE/build_magnet.py" "$W/base" "$W/out" $MONKEYS VolcanoRave      # behind everything that changes these levels (VolcanoRave: only the counter)
python3 "$HERE/build_durian.py" "$W/base" "$W/out"
python3 "$HERE/build_pull.py" "$W/base" "$W/out" "$W/retail"      # cubs, peppers, carrots; behind everything that changes these levels, in front of build_launch.py
for l in Waterhole BraveNewWild RitesOfPassage; do echo $l; done | xargs -P "$PJOBS" -I{} python3 "$HERE/build_mort.py" "$W/base" "$W/out" {}      # behind build_voices.py beams and build_magnet.py (the same levels)
for l in Waterhole BraveNewWild RitesOfPassage IslandFever FixThePlane Prepare2Launch Prepare2Launch_Plane Dam_Busters; do echo $l; done | xargs -P "$PJOBS" -I{} python3 "$HERE/build_unlimited.py" "$W/base" "$W/out" {}      # behind build_mort.py and the other Player_Alex edits
for l in Waterhole BraveNewWild RitesOfPassage IslandFever FixThePlane Prepare2Launch Prepare2Launch_Plane Dam_Busters; do echo $l; done | xargs -P "$PJOBS" -I{} python3 "$HERE/build_kick.py" "$W/base" "$W/out" {}      # behind build_sprint.py (it exchanges Marty's script in some)
python3 "$HERE/build_match.py" "$W/base" "$W/out"      # behind build_kick.py (FixThePlane): Monkey Match completed-round award
for l in Waterhole BraveNewWild RitesOfPassage IslandFever FixThePlane Prepare2Launch Prepare2Launch_Plane Wooing_Gloria Morts_Adventure; do echo $l; done | xargs -P "$PJOBS" -I{} python3 "$HERE/build_invincible.py" "$W/base" "$W/out" {}      # behind everything that changes these levels, in front of build_launch.py (the plane's shared scripts are joined into the ground)
python3 "$HERE/build_launch.py" "$W/base" "$W/retail" "$W/out"      # behind everything: joins the finished launch levels (the plane goes into Prepare2Launch)
python3 "$HERE/build_progress.py" "$W/out" IslandFever Prepare2Launch Prepare2Launch_Plane      # behind everything: free roam leaves the saved story alone
python3 "$HERE/build_gloria.py" "$W/base" "$W/out" check      # (still there behind all the others)
python3 "$HERE/build_monkey_global.py" "$W/base" "$W/out"      # reusable monkey pickup in global (from finished Waterhole), before romhack patches and figures
for l in $ALL; do case $l in title|DutyFree) continue;; esac; echo $l; done | xargs -P "$PJOBS" -I{} python3 "$HERE/build_romhack.py" "$W/out" {}
python3 "$HERE/build_romhack_policy.py" "$W/base" "$W/out"      # price/counter/gate hooks after every script builder
for l in $ALL; do echo $l; done | xargs -P "$PJOBS" -I{} python3 "$HERE/check_scopes.py" "$W/base/{}.level.bld" "$W/out/{}.level.bld" || { echo "a copied script line uses another script's variables (above)"; exit 1; }
mv -f "$W/out/global.level.bld" "$W/out/global.plain.bld"; python3 -I "$HERE/../fold/figures_global.py" "$W/out/global.plain.bld" "$W/retail" "$W/out/global.level.bld"      # behind everything: bodies for players 2 to 4, at the end of global's list
echo '[{"archive":"Content/Streams/win/Waterhole.bld","entry":"level.bld"},{"archive":"Content/Streams/win/RitesOfPassage.bld","entry":"level.bld"},{"archive":"Content/Streams/win/Wooing_Gloria.bld","entry":"level.bld"},{"archive":"Content/Streams/win/penguins.bld","entry":"level.bld"}]' > "$W/out/global.level.bld.also.json"
for l in $LEVELS; do for f in "$W/out/$l".level.bld "$W/out/$l".*.pak; do
    [ -f "$f" ] || continue; e=${f##*/$l.}; case $e in CZECH.pak|POLISH.pak|RUSSIAN.pak) continue;; esac; cmp -s "$f" "$W/retail/$l.$e" || "$ML" --root "$ROOT" --make-patch new-cheats --patch-game retail $S/$l.bld "$e" "$f" $([ -f "$f.also.json" ] && echo "$f.also.json") | tail -1
done; done
case " $LEVELS " in *" global "*) mkdir -p "$W/demo"; bash "$ROOT/tools/demo-levels/build_demo_pack.sh" "$R" "$D" "$W/demo" | tail -3;; esac
if [ ${#RELS[@]} = 0 ]; then echo "NOTE: patches/languages was not rebuilt (no CZECH= POLISH= RUSSIAN= folders); it only fits the title, DutyFree and global of the packs it was made with"
elif [ -d "$W/demo/out" ]; then RETAIL_WIN=$R/$S python3 "$HERE/../lang/fit_releases.py" finish "$W" "$D/$S"; "$ML" --root "$ROOT" --make-lang-pack "$W/lang/out" "${RELS[@]}"; fi
