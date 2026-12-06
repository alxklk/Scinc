#!/usr/bin/env bash
# build.sh - the emulators as native Linux programs, compiled by g++ from the
# same sources the Scinc interpreter runs (nothing of them is copied here):
#
#   native/build.sh [pcxt|pcat286|pcat386 ...]     all three when none named
#   native/build/pcat386 -a disks/freedos.img      run from the pcxt folder
#
# This folder holds what Scinc provides by itself: scinc_native.h (Time,
# Wait, Scinc's float being double), graphics.h and sound.h with
# sdl_native.cpp (the window, input, Scinc's font, sound, dropped files on
# SDL2), and http_native.cpp (../net/http_dl.cpp linked in for downloads).
# Needs g++ and SDL2's development files (Debian/Ubuntu: libsdl2-dev).
# The emulators run 30 to 60 times faster than in the interpreter.
set -euo pipefail
cd "$(dirname "$0")"
B=build
mkdir -p "$B"
CXX=${CXX:-g++}
OPT=${OPT:--O2}
BASE="-std=c++17 -w -fpermissive -pthread"
SDL_CFLAGS=$(sdl2-config --cflags)
SDL_LIBS=$(sdl2-config --libs)

progs=("$@")
if [ ${#progs[@]} -eq 0 ]; then progs=(pcxt pcat286 pcat386); fi

# what Scinc provides
if [ ! -f "$B/sdl_native.o" ] || [ sdl_native.cpp -nt "$B/sdl_native.o" ] || [ graphics.h -nt "$B/sdl_native.o" ] || [ sound.h -nt "$B/sdl_native.o" ]; then
    echo "sdl_native.o"
    $CXX $BASE $OPT $SDL_CFLAGS -c sdl_native.cpp -o "$B/sdl_native.o"
fi
if [ ! -f "$B/http_native.o" ] || [ http_native.cpp -nt "$B/http_native.o" ] || [ ../../net/http_dl.cpp -nt "$B/http_native.o" ]; then
    echo "http_native.o"
    $CXX $BASE $OPT -c http_native.cpp -o "$B/http_native.o"
fi

# the emulators, from their Scinc sources as they are: Scinc's int arithmetic
# wraps round, its char is unsigned
for p in "${progs[@]}"; do
    echo "$p"
    $CXX $BASE $OPT -fwrapv -funsigned-char -include scinc_native.h -I. \
        -c "../$p.cpp" -o "$B/$p.o"
    $CXX $BASE -o "$B/$p" "$B/$p.o" "$B/sdl_native.o" "$B/http_native.o" $SDL_LIBS -ldl
done
