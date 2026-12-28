#!/bin/sh
# lua_names.sh FILE...: names that a mod uses and nobody defines (a local that is defined further down counts as one)
K=' assert error getmetatable ipairs load dofile next pairs pcall print rawequal rawget rawlen rawset require select setmetatable tonumber tostring type math string table io os coroutine utf8 debug modloader mem input cheatvars gfx fx characters sound achievements vars objects ui hud log '
bad=0; for f in "$@"; do for n in $(luac5.4 -l -p "$f" 2>/dev/null | sed -n 's/.*GETTABUP.*_ENV "\([^"]*\)".*/\1/p' | sort -u); do
  case "$K" in *" $n "*) ;; *) luac5.4 -l -p "$f" | grep -q "SETTABUP.*_ENV \"$n\"" || { echo "$f: $n"; bad=1; } ;; esac; done; done; exit $bad
