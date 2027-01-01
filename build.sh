#!/bin/sh
# Builds every program here and runs the host tests. Each folder has its own
# build.sh; its results go to build/<folder>/. No driver is needed to build.
#
#   ./build.sh               everything
#   ./build.sh camera        only the folders named
#
# Needs clang, python3, openssl and mingw-w64 (i686-w64-mingw32-gcc).
set -eu
here=$(cd "$(dirname "$0")" && pwd)
[ $# -gt 0 ] || set -- camera devscan laptop network bluetooth
for d in "$@"; do
    echo "==== $d"
    "$here/$d/build.sh" "$here/build/$d"
done
