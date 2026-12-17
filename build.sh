#!/bin/sh
set -eu

: "${VITASDK:?Set VITASDK to the root of your VitaSDK installation}"
export VITASDK
cd "$(dirname "$0")"
root=$(pwd)
work="$root/build"
libzt="$work/libzt"
pin=a707ea6ae0910efdc1125d04758c411e2e9ea4f9
mkdir -p "$work"

if [ ! -f "$work/libzt-patched" ]; then
    if [ ! -d "$libzt/.git" ]; then
        git clone https://github.com/zerotier/libzt.git "$libzt"
    fi
    git -C "$libzt" checkout --detach "$pin"
    git -C "$libzt" submodule update --init
    git -C "$libzt" apply "$root/patches/libzt.patch"
    git -C "$libzt/ext/ZeroTierOne" apply "$root/patches/ZeroTierOne.patch"
    git -C "$libzt/ext/lwip-contrib" apply "$root/patches/lwip-contrib.patch"
    touch "$work/libzt-patched"
fi

toolchain="$VITASDK/share/vita.toolchain.cmake"
cmake -S "$libzt" -B "$work/core" -DCMAKE_TOOLCHAIN_FILE="$toolchain" \
    -DCMAKE_POLICY_VERSION_MINIMUM=3.5 -DCMAKE_BUILD_TYPE=MinSizeRel \
    -DBUILD_SHARED_LIB=OFF -DBUILD_HOST_SELFTEST=OFF -DALLOW_INSTALL_TARGET=OFF \
    -DZTS_DISABLE_CENTRAL_API=ON \
    -DCMAKE_C_FLAGS='-D__vita__ -DVITA_ZT_LEAN' \
    -DCMAKE_CXX_FLAGS='-D__vita__ -DVITA_ZT_LEAN -D__BYTE_ORDER=1234 -D__LITTLE_ENDIAN=1234 -D__BIG_ENDIAN=4321 -D_POSIX_C_SOURCE=200809L'
cmake --build "$work/core" --target zt-static --parallel "${JOBS:-4}"
cmake -S "$root" -B "$work/app" -DCMAKE_TOOLCHAIN_FILE="$toolchain" \
    -DCMAKE_BUILD_TYPE=MinSizeRel -DZT_SOURCE="$libzt" -DZT_LIBRARY="$work/core/lib/libzt.a"
cmake --build "$work/app" --parallel "${JOBS:-4}"
python3 "$root/tools/package.py" "$work/app" "$work/ZeroVita.vpk"
