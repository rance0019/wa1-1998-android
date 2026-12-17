#!/usr/bin/env bash
# Build the release APK after android_prepare.sh.
set -euo pipefail

REPO_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
: "${ANDROID_HOME:?set ANDROID_HOME to the Android SDK}"
: "${PC_ROOT:=/root/workspace/pcrecomp}"
: "${WA1_ROOT:=/root/workspace/wa1-1998}"
: "${WA1_GAME_DIR:=$WA1_ROOT/game}"

export ANDROID_HOME PC_ROOT WA1_ROOT WA1_GAME_DIR
"$REPO_ROOT/scripts/android_prepare.sh"

cd "$REPO_ROOT/android"
./gradlew --no-daemon --max-workers=4 :app:assembleRelease
APK="$REPO_ROOT/android/app/build/outputs/apk/release/app-release.apk"
ls -lh "$APK"
sha256sum "$APK"
