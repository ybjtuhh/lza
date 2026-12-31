#!/bin/sh
set -eu
cd "$(dirname "$0")"
zig cc -target x86_64-windows-gnu -O2 -s -Wl,--subsystem,windows \
    -Wall -Wextra clicker.c quicktap.rc -o QuickTap.exe -lgdi32 -luser32
