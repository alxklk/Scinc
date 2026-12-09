#!/usr/bin/env bash
# build.sh - Scinc programs as native Linux programs, compiled by g++ from the
# same sources the Scinc interpreter runs (nothing of them is copied here):
#
#   claude/native/build.sh                   the emulators: pcxt, pcat286,
#                                            pcat386, zx and c64
#   claude/native/build.sh path/prog.cpp ... any program, by its path
#   claude/native/build.sh --check prog.cpp  compile only, report errors
#
# The programs go to claude/native/build/, named after their .cpp. Run them
# from their own folder, as the Scinc ones (they read ROMs, disks and
# includes relative to it); the options are the same:
#
#   cd claude/pcxt && ../native/build/pcat386 -a disks/freedos.img
#
# This folder holds what Scinc provides by itself: scinc_native.h (Time,
# Wait, Scinc's float being double), graphics.h and sound.h with
# sdl_native.cpp (the window, input, Scinc's font, sound, dropped files on
# SDL2), and http_native.cpp (../net/http_dl.cpp linked in for downloads).
# It covers what the emulators use from graphics.h; a program calling more
# of it fails to compile or to link here.
# Needs g++ and SDL2's development files (Debian/Ubuntu: libsdl2-dev).
# CXX and OPT (default -O2) can be set in the environment.
set -euo pipefail
here="$(cd "$(dirname "$0")" && pwd)"
B="$here/build"
mkdir -p "$B"
CXX=${CXX:-g++}
OPT=${OPT:--O2}
BASE="-std=c++17 -w -fpermissive -pthread"
SDL_CFLAGS=$(sdl2-config --cflags)
SDL_LIBS=$(sdl2-config --libs)

check=0
if [ "${1:-}" = "--check" ]; then check=1; shift; fi

progs=("$@")
if [ ${#progs[@]} -eq 0 ]; then
    E="$here/.."
    progs=("$E/pcxt/pcxt.cpp" "$E/pcxt/pcat286.cpp" "$E/pcxt/pcat386.cpp" \
           "$E/zxspectrum/zx.cpp" "$E/c64/c64.cpp")
fi

# a newer layer source or header than the object: build it again
stale() {
    local o="$1"; shift
    [ -f "$o" ] || return 0
    for s in "$@"; do [ "$s" -nt "$o" ] && return 0; done
    return 1
}

# what Scinc provides
if [ $check -eq 0 ]; then
    if stale "$B/sdl_native.o" "$here"/sdl_native.cpp "$here"/*.h; then
        echo "sdl_native.o"
        $CXX $BASE $OPT $SDL_CFLAGS -I"$here" -c "$here/sdl_native.cpp" -o "$B/sdl_native.o"
    fi
    if stale "$B/http_native.o" "$here/http_native.cpp" "$here/../net/http_dl.cpp" "$here/../net/http.h"; then
        echo "http_native.o"
        $CXX $BASE $OPT -c "$here/http_native.cpp" -o "$B/http_native.o"
    fi
fi

# the programs, from their Scinc sources as they are: Scinc's int
# arithmetic wraps round; its char is signed, as g++'s
fail=0
for p in "${progs[@]}"; do
    n=$(basename "$p" .cpp)
    echo "$n"
    if [ $check -eq 1 ]; then
        $CXX $BASE -fsyntax-only -fwrapv -include "$here/scinc_native.h" -I"$here" "$p" || fail=1
        continue
    fi
    if $CXX $BASE $OPT -fwrapv -include "$here/scinc_native.h" -I"$here" \
            -c "$p" -o "$B/$n.o" &&
       $CXX $BASE -o "$B/$n" "$B/$n.o" "$B/sdl_native.o" "$B/http_native.o" $SDL_LIBS -ldl; then
        :
    else
        echo "$n: failed" >&2
        fail=1
    fi
done
exit $fail
