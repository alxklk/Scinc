#!/usr/bin/env bash
# Builds a Scinc program as a native program with g++, on the sources the Scinc
# interpreter is made of: scinc-lang's native/graphics.h and native/sound.h
# (Scinc's own functions, drawn by the same rasterizer) and ground's window
# system and sound. Both repositories
# are looked for next to this one (../../scinc-lang, ../../ground from here);
# SCINC_LANG and GROUND override that.
#
#   ./b_g.sh path/prog.cpp        writes path/prog.cpp.out
#
# ground's ws_x11.cpp is compiled once into a cache folder
# (~/.cache/scinc_b_g, or $XDG_CACHE_HOME/scinc_b_g), again when ground changes.
set -euo pipefail
here="$(cd "$(dirname "$0")" && pwd)"
L="${SCINC_LANG:-$here/../../scinc-lang}"
G="${GROUND:-$here/../../ground}"
C="${XDG_CACHE_HOME:-$HOME/.cache}/scinc_b_g"
OPT="-O3 -std=c++17"
LIBS="-ldl -lGL -lX11 -lXext -lasound"

if [ $# -lt 1 ]; then
	echo "usage: $0 prog.cpp" >&2
	exit 1
fi
for d in "$L" "$G"; do
	[ -d "$d" ] || { echo "$d: not found (set SCINC_LANG / GROUND)" >&2; exit 1; }
done

mkdir -p "$C"
ws="$C/ws_x11.o"
if [ ! -f "$ws" ] || [ -n "$(find "$G" -maxdepth 1 \( -name '*.h' -o -name 'ws_x11.cpp' \) -newer "$ws" -print -quit)" ]; then
	echo "ws_x11.o"
	g++ $OPT -w -c "$G/ws_x11.cpp" -I"$G" -o "$ws"
fi

# graphics.h comes first (-include): a program may use Scinc's functions
# before it includes "graphics.h", as Scinc allows. -Wno-narrowing: Scinc
# takes int t[]={0xff000000}, g++ calls it narrowing
g++ -static-libgcc -static-libstdc++ $OPT -Wno-multichar -Wno-narrowing -include graphics.h -I"$L/native" -I"$G" \
	"$1" "$ws" -o "$1.out" $LIBS
