#!/bin/sh
# Builds build-pcw/rtj.exe with MSYS2 MinGW (while CMakeLists.txt is missing).
# Same flags as the old build-pcw/build.ninja. Run from Git Bash: sh tools/build_pc.sh
set -e
cd "$(dirname "$0")/.."
export PATH="/c/msys64/mingw64/bin:$PATH"
SDK="F:/Star Wars New/external/VectorPie/sdk"
OBJ=build-pcw/obj
mkdir -p "$OBJ"
for f in main menu common jedi v3d models sfx lvl_forest lvl_space lvl_core lvl_walker; do
    gcc -O3 -DNDEBUG -DRTJ_REC_WRAP -std=gnu99 -Wall -Wextra -I"$SDK/include" \
        -isystem C:/msys64/mingw64/include/SDL2 -c "src/$f.c" -o "$OBJ/$f.o"
done
g++ -O3 -static "$OBJ"/*.o -o build-pcw/rtj.exe build-pcw/vectorpie/libvectorpie.a \
    -Wl,--wrap=vp_color -Wl,--wrap=vp_moveto -Wl,--wrap=vp_lineto \
    -Wl,--wrap=vp_dvg_set_clip -Wl,--wrap=vp_dvg_reset_clip \
    C:/msys64/mingw64/lib/libSDL2.dll.a -lkernel32 -luser32 -lgdi32 -lwinspool -lshell32 \
    -lole32 -loleaut32 -luuid -lcomdlg32 -ladvapi32
mkdir -p build-pcw/sounds
cp -r package/sounds/sfx package/sounds/music build-pcw/sounds/
echo "built build-pcw/rtj.exe"
