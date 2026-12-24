#!/bin/sh
# Builds build-pi/rtj for the cabinet (Raspberry Pi, Linux arm64) from Windows:
# clang + lld against a copy of the cabinet's libraries (the Tempest 2000 port's
# sysroot) and the VectorPie SDK as Star Wars Enhanced builds it for the Pi
# (F:/Star Wars New/build-pi). Same flags as the Pi build there. Git Bash:
#   sh tools/build_pi.sh
set -e
cd "$(dirname "$0")/.."
SDK="F:/Star Wars New/external/VectorPie/sdk"
VPLIB="F:/Star Wars New/build-pi/vectorpie/libvectorpie.a"
SYS="F:/Tempest 2000 Port/build/pi-sysroot"
OBJ=build-pi/obj
mkdir -p "$OBJ"
for f in main menu common jedi v3d models sfx lvl_forest lvl_space lvl_core lvl_walker; do
    clang --target=aarch64-linux-gnu --sysroot="$SYS" -O3 -DNDEBUG -std=gnu99 -Wall -Wextra \
        -I"$SDK/include" -isystem "$SYS/usr/include/SDL2" -c "src/$f.c" -o "$OBJ/$f.o"
done
clang++ --target=aarch64-linux-gnu --sysroot="$SYS" -fuse-ld=lld -static-libstdc++ -static-libgcc \
    -Wl,--allow-shlib-undefined "$OBJ"/*.o -o build-pi/rtj -Wl,-rpath,/usr/lib/aarch64-linux-gnu \
    "$VPLIB" "$SYS/usr/lib/aarch64-linux-gnu/libSDL2-2.0.so.0" -lm
echo "built build-pi/rtj"
