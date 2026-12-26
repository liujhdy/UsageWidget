#!/bin/sh
# 用 MinGW-w64（GCC 11+，如 w64devkit）构建。CXX / CC / WINDRES / OUT 可覆盖。
set -e
cd "$(dirname "$0")"
OBJ=${OBJ:-build}; OUT=${OUT:-UsageWidget.exe}
mkdir -p "$OBJ"
[ "$OBJ/quickjs.o" -nt third_party/quickjs/quickjs-amalgam.c ] ||
  "${CC:-gcc}" -std=gnu11 -Os -ffunction-sections -fdata-sections -D_GNU_SOURCE -D_WIN32_WINNT=0x0A00 -w -c third_party/quickjs/quickjs-amalgam.c -o "$OBJ/quickjs.o"
"${WINDRES:-windres}" UsageWidget.rc "$OBJ/res.o"
"${CXX:-g++}" -std=c++17 -Os -Wall -Wno-unknown-pragmas -Wno-unused-parameter -ffunction-sections -fdata-sections -municode -mwindows \
  -DUNICODE -D_UNICODE -D_WIN32_WINNT=0x0A00 -DWINVER=0x0A00 -DNTDDI_VERSION=0x0A00000B \
  UsageWidget.cpp "$OBJ/quickjs.o" "$OBJ/res.o" -o "$OUT" -static -s -Wl,--gc-sections \
  -luser32 -lgdi32 -lshell32 -ladvapi32 -ldwmapi -limm32 -lwinhttp -lwindowscodecs -lcomdlg32 -lole32 -luuid -lcrypt32 -lcomctl32
echo "Build OK: $OUT"
