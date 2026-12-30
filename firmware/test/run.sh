#!/bin/bash
# Runs the tests on a Linux computer, against a simulated SEQTRAK. usage: run.sh <esp dir>   (the folder filled by setup.sh)
# Pictures of the screens end up in /tmp/shots. On the board the program's memory starts at zero; the compiler flag
# -ftrivial-auto-var-init=zero gives the test the same start.
set -e
F=$(cd "$(dirname "$0")/.." && pwd); G=$1/gfx/src; O=$(mktemp -d); mkdir -p /tmp/shots
export G O
find "$G/lgfx/v1" "$G/lgfx/utility" "$G/lgfx/Fonts" \( -name '*.c' -o -name '*.cpp' \) -not -path '*/platforms/*' -print0 |
  xargs -0 -P 4 -I{} bash -c 'o=$O/$(echo "{}" | tr / _).o; case {} in *.c) gcc -O1 -w -DLGFX_LINUX_FB -I"$G" -c "{}" -o "$o";; *) g++ -std=c++17 -O1 -w -DLGFX_LINUX_FB -I"$G" -c "{}" -o "$o";; esac'
g++ -std=c++17 -O1 -w -ftrivial-auto-var-init=zero -DLGFX_LINUX_FB -I"$G" "$F/test/host.cpp" "$F/src/seqtrak.cpp" "$O"/*.o -lpthread -o "$O/host"
"$O/host"
