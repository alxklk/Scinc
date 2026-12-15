#!/usr/bin/env bash
# Builds a Scinc program as a native program with g++, on the sources the Scinc
# interpreter is made of. scinc-lang/native has graphics.h, sound.h and svg.h:
# the declarations of Scinc's own functions, all a program sees of them. They
# are defined in a library made of scinc-lang's Graph.cpp (the drawing code
# the interpreter uses), native/*.cpp, and ground's window system (ws_x11.cpp),
# with ground's and savagery's headers. scinc-lang, ground and savagery are
# looked for next to this repository (../../scinc-lang, ../../ground from
# here); SCINC_LANG and GROUND override that (savagery is next to scinc-lang).
#
#   ./b_g.sh path/prog.cpp        writes path/prog.cpp.out
#
# A [[scinc::dynlink("lib", ...)]] library is linked as lib.so, looked up as
# Scinc does: next to the file that declares it, then next to the program,
# then in the current folder. Its header declares plain functions for a
# native program (__SCINC_NATIVE__), and the .so exports them besides its
# Scinc wrappers (see claude/net/http.h). The program finds it at run time
# by its path relative to the program's own folder (rpath $ORIGIN/...).
#
# The library (libscinc_native.a) and the key codes header it goes with
# (scinc_keys.h, made by native/keys_gen.cpp) are built once into a cache
# folder (~/.cache/scinc_b_g, or $XDG_CACHE_HOME/scinc_b_g), again when a
# source of scinc-lang, ground or savagery is newer.
set -euo pipefail
here="$(cd "$(dirname "$0")" && pwd)"
L="${SCINC_LANG:-$here/../../scinc-lang}"
G="${GROUND:-$here/../../ground}"
C="${XDG_CACHE_HOME:-$HOME/.cache}/scinc_b_g"
LIBS="-ldl -lGL -lX11 -lXext -lasound"

if [ $# -lt 1 ]; then
	echo "usage: $0 prog.cpp" >&2
	exit 1
fi
for d in "$L" "$G" "$L/../savagery"; do
	[ -d "$d" ] || { echo "$d: not found (set SCINC_LANG / GROUND)" >&2; exit 1; }
done

mkdir -p "$C"
nlib="$C/libscinc_native.a"
S="$L/../savagery"
# one build at a time (programs built in parallel share the cache)
exec 9>"$C/lock"
flock 9
if [ ! -f "$nlib" ] || [ -n "$(find "$L" "$L/native" "$G" "$S" -maxdepth 1 \( -name '*.h' -o -name '*.cpp' \) -newer "$nlib" -print -quit)" ]; then
	echo "libscinc_native.a"
	t="$(mktemp -d "$C/build.XXXXXX")"
	g++ -std=c++17 -w -I"$G" "$L/native/keys_gen.cpp" -o "$t/keys_gen"
	"$t/keys_gen" > "$t/scinc_keys.h"
	# the drawing code compiled as in the interpreter (buildscripts/build_opt.sh)
	LF=(-std=c++17 -O2 -ffast-math -funroll-loops -w -Wno-multichar -I"$t" -I"$L" -I"$G")
	pids=()
	for src in "$L/Graph.cpp" "$L/native/graphics.cpp" "$L/native/sound.cpp" "$L/native/svg.cpp" "$G/ws_x11.cpp"; do
		g++ "${LF[@]}" -c "$src" -o "$t/$(basename "$src" .cpp).o" &
		pids+=($!)
	done
	ok=1
	for p in "${pids[@]}"; do wait "$p" || ok=0; done
	[ $ok = 1 ] || { rm -rf "$t"; echo "libscinc_native.a: not built" >&2; exit 1; }
	ar rcs "$t/libscinc_native.a" "$t"/*.o
	mv "$t/scinc_keys.h" "$C/scinc_keys.h"
	mv "$t/libscinc_native.a" "$nlib"
	rm -rf "$t"
fi
flock -u 9

# graphics.h comes first (-include): a program may use Scinc's functions
# before it includes "graphics.h", as Scinc allows. -Wno-narrowing: Scinc
# takes int t[]={0xff000000}, g++ calls it narrowing. -Wno-attributes: g++
# ignores [[scinc::dynlink]]. -fpermissive: Scinc passes a const char* for a
# char* (warned only). No ground or savagery headers: the program sees only
# Scinc's declarations
CF=(-std=c++17 -fpermissive -Wno-multichar -Wno-narrowing -Wno-attributes -include graphics.h -I"$L/native" -I"$C")

# the dynlink libraries: the preprocessed source gives each declaration's
# library name and the file it is declared in
dl=()
while IFS=$'\t' read -r file lib; do
	found=
	for d in "$(dirname "$file")" "$(dirname "$1")" .; do
		if [ -f "$d/$lib.so" ]; then found="$(realpath "$d/$lib.so")"; break; fi
	done
	[ -n "$found" ] || { echo "$lib.so (declared in $file): not found" >&2; exit 1; }
	rel="$(realpath --relative-to="$(realpath "$(dirname "$1")")" "$(dirname "$found")")"
	dl+=(-L"$(dirname "$found")" -l:"$(basename "$found")" "-Wl,-rpath,\$ORIGIN/$rel")
done < <(g++ "${CF[@]}" -E "$1" | awk '
	/^# [0-9]+ "/ { f=$3; gsub(/"/,"",f); next }
	{ s=$0; while ((i=index(s,"scinc::dynlink")) > 0) {
		s=substr(s,i+14)
		if (match(s,/^[ \t]*\([ \t]*"[^"]*"/)) { l=substr(s,1,RLENGTH); sub(/^[^"]*"/,"",l); sub(/"$/,"",l); print f "\t" l }
	} }' | sort -u)

g++ -static-libgcc -static-libstdc++ -O3 "${CF[@]}" \
	"$1" "$nlib" -o "$1.out" ${dl[@]+"${dl[@]}"} $LIBS
