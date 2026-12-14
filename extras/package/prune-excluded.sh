#!/bin/sh
# Removes the plugins and Lua scripts listed in ljt-excluded.txt from an installed tree.
#
#   prune-excluded.sh PLUGINS_DIR LUA_DIR
#
# PLUGINS_DIR holds the plugin categories (access/, codec/, ...), LUA_DIR holds
# intf/, playlist/, sd/, meta/, extensions/. Works for Linux (.so, .luac) and
# Windows (.dll, .luac) trees. A name that is not there is only reported:
# platforms build slightly different sets.
set -eu
HERE=$(cd "$(dirname "$0")" && pwd)
PLUGINS=${1:?plugins directory}
LUA=${2:?lua directory}
LIST=${LIST:-$HERE/ljt-excluded.txt}

removed=0
missing=0
while read -r kind name rest; do
    case "$kind" in ''|'#'*) continue ;; esac
    found=0
    case "$kind" in
        plugin)
            for f in "$PLUGINS"/*/lib"${name}"_plugin.so "$PLUGINS"/*/lib"${name}"_plugin.dll; do
                [ -e "$f" ] && { rm -f "$f"; found=1; }
            done ;;
        lua)
            for f in "$LUA/$name.lua" "$LUA/$name.luac"; do
                [ -e "$f" ] && { rm -f "$f"; found=1; }
            done ;;
        *) echo "prune-excluded: bad line: $kind $name" >&2; exit 1 ;;
    esac
    if [ $found = 1 ]; then removed=$((removed + 1)); else missing=$((missing + 1)); echo "prune-excluded: not present: $kind $name"; fi
done < "$LIST"
echo "prune-excluded: removed $removed entries ($missing not present)"
