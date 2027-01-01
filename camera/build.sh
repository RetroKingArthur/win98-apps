#!/bin/sh
# Build CAMERA.EXE: live picture, pictures and video from any Video for
# Windows camera. No C runtime.
#
#   ./build.sh [outdir]       default outdir: ./build
#
# Needs: i686-w64-mingw32-gcc (brew install mingw-w64).
set -eu
here=$(cd "$(dirname "$0")" && pwd)
out=${1:-$here/build}
mkdir -p "$out"
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT

CC=i686-w64-mingw32-gcc
UCFLAGS="-Os -march=i586 -mno-sse -mno-mmx -fno-stack-protector -fno-asynchronous-unwind-tables
         -mno-stack-arg-probe -fno-builtin -Wall -Wextra -Wno-unused-parameter
         -DWINVER=0x0400 -D_WIN32_WINNT=0x0400"
printf '1 ICON "%s/camera.ico"\n' "$here" > "$work/camera.rc"
i686-w64-mingw32-windres "$work/camera.rc" -O coff -o "$work/camera_res.o"
# shellcheck disable=SC2086
$CC $UCFLAGS -DRT_GUI -Wno-cast-function-type -o "$out/CAMERA.EXE" "$here/camera.c" \
    "$here/../common/rt.c" "$work/camera_res.o" \
    -nostdlib -mwindows -Wl,--subsystem,windows:4.0 -Wl,--major-os-version,4 -Wl,--minor-os-version,0 \
    -Wl,--disable-dynamicbase -Wl,--disable-nxcompat -Wl,--no-insert-timestamp -Wl,--strip-all -e _WinMainCRTStartup \
    -lavicap32 -lshell32 -ladvapi32 -lgdi32 -luser32 -lkernel32 -lgcc
ls -l "$out/CAMERA.EXE"
