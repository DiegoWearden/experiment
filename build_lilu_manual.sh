#!/bin/bash

# Manual Lilu build script for command line tools
# This builds the modified Lilu with proc_info_internal monitoring

set -e

LILU_DIR="/Users/diego/Desktop/Lilu"
BUILD_DIR="$LILU_DIR/build_manual"
KEXT_DIR="$BUILD_DIR/Lilu.kext"

echo "Building modified Lilu with proc_info_internal monitoring..."

# Clean and create build directory
rm -rf "$BUILD_DIR"
mkdir -p "$KEXT_DIR/Contents/MacOS"

# Copy Info.plist
cp "$LILU_DIR/Lilu/Info.plist" "$KEXT_DIR/Contents/"

# Compiler settings for kernel extension
CFLAGS="-arch x86_64 -fno-builtin -fno-stack-protector -fno-common -nostdlib -stdlib=libc++"
CFLAGS="$CFLAGS -mkernel -mno-red-zone -mno-mmx -mno-sse -mno-sse2 -mno-sse3 -mno-3dnow"
CFLAGS="$CFLAGS -DKERNEL -DKERNEL_PRIVATE -DDRIVER_PRIVATE -DAPPLE -DNeXT"
CFLAGS="$CFLAGS -I$LILU_DIR -I$LILU_DIR/Lilu"
CFLAGS="$CFLAGS -I/System/Library/Frameworks/Kernel.framework/Headers"
CFLAGS="$CFLAGS -I/Library/Developer/KDKs/KDK_12.7.4_21H1123.kdk/System/Library/Frameworks/Kernel.framework/Headers"
CFLAGS="$CFLAGS -mmacosx-version-min=10.8"

# Source files to compile
SOURCES="
$LILU_DIR/Lilu/Sources/kern_start.cpp
$LILU_DIR/Lilu/Sources/kern_patcher.cpp
$LILU_DIR/Lilu/Sources/kern_proc_monitor.cpp
$LILU_DIR/Lilu/Sources/kern_api.cpp
$LILU_DIR/Lilu/Sources/kern_compression.cpp
$LILU_DIR/Lilu/Sources/kern_cpu.cpp
$LILU_DIR/Lilu/Sources/kern_crypto.cpp
$LILU_DIR/Lilu/Sources/kern_devinfo.cpp
$LILU_DIR/Lilu/Sources/kern_disasm.cpp
$LILU_DIR/Lilu/Sources/kern_efi.cpp
$LILU_DIR/Lilu/Sources/kern_file.cpp
$LILU_DIR/Lilu/Sources/kern_iokit.cpp
$LILU_DIR/Lilu/Sources/kern_mach.cpp
$LILU_DIR/Lilu/Sources/kern_memmem.cpp
$LILU_DIR/Lilu/Sources/kern_nvram.cpp
$LILU_DIR/Lilu/Sources/kern_policy.cpp
$LILU_DIR/Lilu/Sources/kern_qsort.cpp
$LILU_DIR/Lilu/Sources/kern_rtc.cpp
$LILU_DIR/Lilu/Sources/kern_ubsan.c
$LILU_DIR/Lilu/Sources/kern_user.cpp
$LILU_DIR/Lilu/Sources/kern_util.cpp
"

# Assembly files
ASM_SOURCES="
$LILU_DIR/Lilu/Sources/kern_efi_trampoline_x86_64.s
"

echo "Compiling C++ sources..."
OBJECTS=""
for src in $SOURCES; do
    if [ -f "$src" ]; then
        obj="$BUILD_DIR/$(basename "$src" .cpp).o"
        if [[ "$src" == *.c ]]; then
            obj="$BUILD_DIR/$(basename "$src" .c).o"
            echo "  Compiling C: $(basename "$src")"
            clang $CFLAGS -c "$src" -o "$obj"
        else
            echo "  Compiling C++: $(basename "$src")"
            clang++ $CFLAGS -std=c++14 -c "$src" -o "$obj"
        fi
        OBJECTS="$OBJECTS $obj"
    else
        echo "Warning: Source file not found: $src"
    fi
done

echo "Assembling ASM sources..."
for src in $ASM_SOURCES; do
    if [ -f "$src" ]; then
        obj="$BUILD_DIR/$(basename "$src" .s).o"
        echo "  Assembling: $(basename "$src")"
        clang $CFLAGS -c "$src" -o "$obj"
        OBJECTS="$OBJECTS $obj"
    fi
done

echo "Linking kernel extension..."
clang++ -arch x86_64 -Wl,-kext -nostdlib -lkmodc++ -lkmod -lcc_kext $OBJECTS -o "$KEXT_DIR/Contents/MacOS/Lilu"

echo "Setting permissions..."
chmod 755 "$KEXT_DIR/Contents/MacOS/Lilu"
chmod 644 "$KEXT_DIR/Contents/Info.plist"

echo ""
echo "Build completed successfully!"
echo "Modified Lilu.kext location: $KEXT_DIR"
echo ""
echo "To install the modified Lilu:"
echo "1. Backup current Lilu: sudo cp -r /System/Library/Extensions/Lilu.kext /System/Library/Extensions/Lilu.kext.backup"
echo "2. Install new version: sudo cp -r '$KEXT_DIR' /System/Library/Extensions/"
echo "3. Add 'procmonitor=1' to your OpenCore boot arguments"
echo "4. Rebuild kext cache: sudo kextcache -i /"
echo "5. Reboot to test"