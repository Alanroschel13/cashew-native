#!/usr/bin/env bash
# build-turnip.sh <work dir> <out.zip>: Mesa's Turnip (Vulkan for Adreno) from source, for the Moto G100 edition (docs/MOTO-G100.md), as a driver zip GpuDriver installs.
# Android 12 (API 31), Qualcomm's KGSL kernel driver, tuned for the Snapdragon 870's cores. Needs ANDROID_NDK_HOME, meson, ninja, glslang, bison, flex, patchelf, zip.
set -euo pipefail
work=$1 out=$2
VERSION=26.3.3 COMMIT=fdf425f62482414d8de33b623f2519819b5cb6a0   # the tag mesa-26.3.3; git checks the bytes against it whatever server sends them
API=31
mkdir -p "$work"; cd "$work"
if [ ! -d mesa ]; then
    git init -q mesa
    for url in https://gitlab.freedesktop.org/mesa/mesa.git https://github.com/chaotic-cx/mesa-mirror.git; do
        git -C mesa fetch -q --depth 1 "$url" "$COMMIT" && break || echo "not from $url"
    done
fi
git -C mesa checkout -q "$COMMIT"
bin="$ANDROID_NDK_HOME/toolchains/llvm/prebuilt/linux-x86_64/bin"
mkdir -p pc
printf 'Name: zlib\nDescription: the NDK zlib\nVersion: 1.2.13\nLibs: -lz\nCflags:\n' > pc/zlib.pc
flags="'-march=armv8.2-a+fp16+dotprod', '-mtune=cortex-a77', '-fno-exceptions', '-fno-unwind-tables', '-fno-asynchronous-unwind-tables'"
cat > cross.txt <<EOF
[binaries]
ar = '$bin/llvm-ar'
c = ['$bin/aarch64-linux-android$API-clang', $flags]
cpp = ['$bin/aarch64-linux-android$API-clang++', $flags, '--start-no-unused-arguments', '-static-libstdc++', '--end-no-unused-arguments']
c_ld = 'lld'
cpp_ld = 'lld'
strip = '$bin/llvm-strip'
pkg-config = ['env', 'PKG_CONFIG_LIBDIR=$work/pc', '/usr/bin/pkgconf']

[host_machine]
system = 'android'
cpu_family = 'aarch64'
cpu = 'armv8'
endian = 'little'
EOF
rm -rf build
meson setup build mesa --cross-file cross.txt -Dbuildtype=release -Db_ndebug=true -Dstrip=true -Dplatforms=android -Dplatform-sdk-version=$API -Dandroid-stub=true \
    -Dandroid-libbacktrace=disabled -Dvulkan-drivers=freedreno -Dfreedreno-kmds=kgsl -Dgallium-drivers= -Dopengl=false -Degl=disabled -Dgbm=disabled -Dglx=disabled \
    -Dllvm=disabled -Dvalgrind=disabled -Dlibunwind=disabled -Dzstd=disabled -Dvideo-codecs= -Dbuild-tests=false
ninja -C build src/freedreno/vulkan/libvulkan_freedreno.so
rm -rf zip; mkdir zip
lib=vulkan.ad0650.so
"$bin/llvm-strip" -o "zip/$lib" build/src/freedreno/vulkan/libvulkan_freedreno.so
patchelf --set-soname "$lib" "zip/$lib"
"$bin/llvm-readelf" -Ws --dyn-syms "zip/$lib" | grep -w HMI > /dev/null || { echo "no HMI symbol: the loader could not open it"; exit 1; }
"$bin/llvm-readelf" -d "zip/$lib" | grep -E 'NEEDED|SONAME'
cp mesa/docs/license.rst zip/MESA-LICENSE.rst
cat > zip/meta.json <<EOF
{
  "schemaVersion": 1,
  "name": "Turnip $VERSION Moto G100",
  "description": "Mesa $COMMIT, built for the Adreno 650 on Android 12",
  "author": "Mesa",
  "packageVersion": "1",
  "vendor": "Mesa",
  "driverVersion": "$VERSION",
  "minApi": $API,
  "libraryName": "$lib"
}
EOF
rm -f "$out"; (cd zip && zip -q -9 "$out" ./*)
ls -l "$out"
