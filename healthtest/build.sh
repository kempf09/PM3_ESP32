#!/bin/bash
# Usage: build.sh iphoneos|iphonesimulator   -> out/<sdk>/PM3HealthTest.app
set -euo pipefail
cd "$(dirname "$0")"
sdk=$1
suffix=""; platform=iPhoneOS
if [ "$sdk" = iphonesimulator ]; then suffix="-simulator"; platform=iPhoneSimulator; fi
app=out/$sdk/PM3HealthTest.app
mkdir -p "$app"
xcrun -sdk "$sdk" swiftc -O -swift-version 5 -parse-as-library \
    -target "arm64-apple-ios18.0$suffix" App.swift -o "$app/PM3HealthTest"
cp Info.plist "$app/Info.plist"
# Xcode normally adds these keys.
plutil -insert CFBundleSupportedPlatforms -json "[\"$platform\"]" "$app/Info.plist"
plutil -insert DTPlatformName -string "$sdk" "$app/Info.plist"
plutil -insert DTSDKName -string "$sdk$(xcrun -sdk "$sdk" --show-sdk-version)" "$app/Info.plist"
if [ "$sdk" = iphoneos ]; then
    # Ad hoc signature. It carries the Health entitlement, which xtool reads when it signs again.
    codesign --force --sign - --entitlements App.entitlements --generate-entitlement-der "$app"
else
    codesign --force --sign - "$app"
fi
