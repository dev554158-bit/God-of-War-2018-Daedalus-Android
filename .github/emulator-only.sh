#!/usr/bin/env bash
# Create the disposable APK only inside the emulator job. Never upload it.
set -euo pipefail
bt=$(find -L "$ANDROID_HOME/build-tools" -name apksigner -type f | sort -V | tail -1)
test -x "$bt"
mkdir -p out/release
# Before the offline signing input was renamed, the aligned file had an APK suffix.
if [[ ! -f staging/unsigned.bin && -f staging/bionic-aligned.apk ]]; then
    mv staging/bionic-aligned.apk staging/unsigned.bin
fi
key=$(mktemp -d)
trap 'rm -f "$key/test.p12"; rmdir "$key"' EXIT
keytool -genkeypair -keystore "$key/test.p12" -alias emulator -storepass android -keypass android -dname "CN=Local emulator only" -keyalg RSA -validity 2
"$bt" sign --ks "$key/test.p12" --ks-pass pass:android --out out/release/test.apk staging/unsigned.bin
"$bt" verify out/release/test.apk
