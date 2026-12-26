#!/bin/bash
# run_app.sh SECS [SETTING=value ...]   start the app on the connected phone or emulator (ANDROID_SERIAL picks one); OUT=dir gets picture and log (default .)
# The settings go to my-settings.txt there, for this run only (an own my-settings.txt is put back).
ADB=$(command -v adb || echo "${ANDROID_HOME:-$HOME/Android/Sdk}/platform-tools/adb"); F=/sdcard/Android/data/recomp.mad2/files; T=${1:?}; shift; O=${OUT:-.}; W=$(mktemp -d)
"$ADB" shell am force-stop recomp.mad2
"$ADB" pull $F/my-settings.txt "$W/own" > /dev/null 2>&1; { cat "$W/own" 2>/dev/null; printf '%s\n' "$@"; } > "$W/my-settings.txt"; "$ADB" push "$W/my-settings.txt" $F/ > /dev/null; "$ADB" shell chmod a+rw $F/my-settings.txt
"$ADB" logcat -c; "$ADB" shell am start -n recomp.mad2/org.libsdl.app.SDLActivity > /dev/null
for ((i = 0; i < T; i++)); do sleep 1; "$ADB" shell pidof recomp.mad2 > /dev/null || { echo "ended after ${i} s"; break; }; done
"$ADB" exec-out screencap -p > "$O/app.png"; "$ADB" shell am force-stop recomp.mad2; "$ADB" pull $F/mad2.log "$O/app.log" > /dev/null
if [ -f "$W/own" ]; then "$ADB" push "$W/own" $F/my-settings.txt > /dev/null; "$ADB" shell chmod a+rw $F/my-settings.txt; else "$ADB" shell rm /sdcard/Android/data/recomp.mad2/files/my-settings.txt; fi
echo "ran ${i} s; $(grep -a 'PRESENT [0-9]*$' "$O/app.log" | tail -1)"; grep -a "CRASH\|guest address\|cannot open\|fps=" "$O/app.log" | tail -5
"$ADB" logcat -d | grep -E "F DEBUG +: (Abort|signal|  *#0)|FATAL EXC" | cut -c1-200 | head
