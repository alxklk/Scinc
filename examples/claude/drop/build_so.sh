#!/usr/bin/env bash
# Builds drop_dl.so (drag and drop + clipboard for drop.h) on Linux/X11.
# Needs the X11 development headers (libx11-dev); libXRes is loaded at run
# time, so its headers are not needed.
set -euo pipefail
cd "$(dirname "$0")"

g++ -O2 -std=c++17 -shared -fPIC -fvisibility=hidden -o drop_dl.so drop_dl.cpp -lX11 -ldl
