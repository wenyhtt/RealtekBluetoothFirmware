#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
set -euo pipefail
cd "$(dirname "$0")/.."
test -f MacKernelSDK/Headers/IOKit/IOService.h
for variant in A-control B-skip-empty; do
    flag=0
    if [[ $variant = B-skip-empty ]]; then flag=1; fi
    base="$PWD/build/$variant"
    mkdir -p "$base"
    xcodebuild -quiet -project RealtekBluetoothFirmware.xcodeproj \
        -target RealtekBluetoothFirmware -configuration Release -arch x86_64 \
        CODE_SIGNING_ALLOWED=NO SYMROOT="$base" OBJROOT="$base/obj" \
        MODULE_CACHE_DIR="$PWD/build/ModuleCache" \
        "OTHER_CPLUSPLUSFLAGS=\$(inherited) -DRTBT_OMIT_EMPTY_CONFIG=$flag"
    kext="$base/Release/RealtekBluetoothFirmware.kext"
    plutil -lint "$kext/Contents/Info.plist"
    exe="$kext/Contents/MacOS/RealtekBluetoothFirmware"
    lipo "$exe" -verify_arch x86_64
    strings "$exe" | grep -Fx "$variant"
done
