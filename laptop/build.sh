#!/bin/sh
# Builds the laptop programs and runs their host tests:
#
#   FNKEYS.EXE    Fn keys: volume, mute, brightness
#   FNHOOK.DLL    its system-wide keyboard hook
#   LAPMGR.EXE    Laptop Manager: processor speed, battery, card drives
#
# for the VAIO VPCW11S1E (machine/vaio_vpcw11.h), and in samsung-n150/
# LAPMGR.EXE for the Samsung N150.
#
#   ./build.sh [outdir]       default outdir: ./build
#
# Needs: clang, i686-w64-mingw32-gcc (brew install mingw-w64).
set -eu
here=$(cd "$(dirname "$0")" && pwd)
out=${1:-$here/build}
mkdir -p "$out/samsung-n150"
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
K=$here/fnkeys
M=$here/lapmgr
INC="-I$here/machine -I$here/drivers -I$K -I$M"

# ---- the layers stay apart
"$here/tools/check_layers.sh"

# ---- host tests: Fn keys and levels, processor speed and load, battery
# shellcheck disable=SC2086
cc -Wall -Wextra $INC -o "$work/test_hk" "$here/tests/test_hk.c" "$K/hklogic.c"
"$work/test_hk"
# shellcheck disable=SC2086
cc -Wall -Wextra $INC -o "$work/test_cpu" "$here/tests/test_cpu.c" "$M/cpulogic.c"
"$work/test_cpu"
# shellcheck disable=SC2086
cc -Wall -Wextra $INC -o "$work/test_battery" "$here/tests/test_battery.c" "$M/battery.c"
"$work/test_battery"
N150='-DMACHINE_FILE="samsung_n150.h"'
# shellcheck disable=SC2086
cc -Wall -Wextra $INC "$N150" -o "$work/test_battery_n150" "$here/tests/test_battery_n150.c" "$M/battery.c"
"$work/test_battery_n150"

# ---- the programs: Win32, no C runtime
CC=i686-w64-mingw32-gcc
UCFLAGS="-Os -march=i586 -mno-sse -mno-mmx -fno-stack-protector -fno-asynchronous-unwind-tables
         -mno-stack-arg-probe -fno-builtin -Wall -Wextra -Wno-unused-parameter
         -DWINVER=0x0400 -D_WIN32_WINNT=0x0400 $INC"
W98LINK="-nostdlib -Wl,--major-os-version,4 -Wl,--minor-os-version,0
         -Wl,--disable-dynamicbase -Wl,--disable-nxcompat -Wl,--no-insert-timestamp -Wl,--strip-all"
printf '1 ICON "%s/fnkeys.ico"\n' "$K" > "$work/fnkeys.rc"
i686-w64-mingw32-windres "$work/fnkeys.rc" -O coff -o "$work/fnkeys_res.o"
# shellcheck disable=SC2086
$CC $UCFLAGS -DRT_GUI -o "$out/FNKEYS.EXE" "$K/fnkeys.c" "$K/hklogic.c" \
    "$here/../common/rt.c" "$work/fnkeys_res.o" \
    $W98LINK -mwindows -Wl,--subsystem,windows:4.0 -e _WinMainCRTStartup \
    -lwinmm -ladvapi32 -lgdi32 -luser32 -lkernel32 -lgcc
# shellcheck disable=SC2086
$CC $UCFLAGS -shared -o "$out/FNHOOK.DLL" "$K/fnhook.c" "$K/hklogic.c" \
    $W98LINK -Wl,--subsystem,windows:4.0 -Wl,--kill-at -Wl,--image-base,0x10E00000 \
    -e _DllMainCRTStartup@12 -luser32 -lkernel32 -lgcc
printf '1 ICON "%s/lapmgr.ico"\n' "$M" > "$work/lapmgr.rc"
i686-w64-mingw32-windres "$work/lapmgr.rc" -O coff -o "$work/lapmgr_res.o"
# shellcheck disable=SC2086
$CC $UCFLAGS -DRT_GUI -o "$out/LAPMGR.EXE" "$M/lapmgr.c" "$M/cpulogic.c" "$M/battery.c" \
    "$here/../common/rt.c" "$work/lapmgr_res.o" \
    $W98LINK -mwindows -Wl,--subsystem,windows:4.0 -e _WinMainCRTStartup \
    -lshell32 -ladvapi32 -lgdi32 -luser32 -lkernel32 -lgcc

# ---- the Samsung N150: only what its machine file covers, the battery
# shellcheck disable=SC2086
$CC $UCFLAGS "$N150" -DRT_GUI -o "$out/samsung-n150/LAPMGR.EXE" "$M/lapmgr.c" "$M/cpulogic.c" "$M/battery.c" \
    "$here/../common/rt.c" "$work/lapmgr_res.o" \
    $W98LINK -mwindows -Wl,--subsystem,windows:4.0 -e _WinMainCRTStartup \
    -lshell32 -ladvapi32 -lgdi32 -luser32 -lkernel32 -lgcc

ls -l "$out/FNKEYS.EXE" "$out/FNHOOK.DLL" "$out/LAPMGR.EXE" "$out/samsung-n150/LAPMGR.EXE"
