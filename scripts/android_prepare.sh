#!/usr/bin/env bash
# Prepare the Android project without committing third-party or game content.
# Usage:
#   ANDROID_HOME=/path/to/Sdk scripts/android_prepare.sh
# Optional env:
#   PC_ROOT, WA1_ROOT, WA1_GAME_DIR, CMAKE_DIR, GRADLE_WRAPPER_DIR
set -euo pipefail

REPO_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
ANDROID_DIR="$REPO_ROOT/android"
THIRD="$ANDROID_DIR/third_party"

die() { echo "error: $*" >&2; exit 1; }
note() { echo "[prepare] $*"; }

: "${ANDROID_HOME:?set ANDROID_HOME to the Android SDK}"
: "${CMAKE_DIR:=/usr}"
: "${PC_ROOT:=/root/workspace/pcrecomp}"
: "${WA1_ROOT:=/root/workspace/wa1-1998}"
: "${WA1_GAME_DIR:=$WA1_ROOT/game}"
: "${GRADLE_WRAPPER_DIR:=/root/workspace/android-sdk-linux-arm64/tests}"

[ -d "$ANDROID_HOME" ] || die "ANDROID_HOME does not exist: $ANDROID_HOME"

mkdir -p "$THIRD"

fetch() { # name url sha256
  local name="$1" url="$2" sum="$3"
  if [ ! -f "$THIRD/$name" ]; then
    note "downloading $name"
    curl -fL --retry 3 --connect-timeout 20 -o "$THIRD/$name" "$url"
  fi
  echo "$sum  $name" | (cd "$THIRD" && sha256sum -c -) || die "bad sha256: $name"
}

fetch SDL2-2.32.10.tar.gz \
  "https://github.com/libsdl-org/SDL/releases/download/release-2.32.10/SDL2-2.32.10.tar.gz" \
  "5f5993c530f084535c65a6879e9b26ad441169b3e25d789d83287040a9ca5165"
fetch SDL2_ttf-2.24.0.tar.gz \
  "https://github.com/libsdl-org/SDL_ttf/releases/download/release-2.24.0/SDL2_ttf-2.24.0.tar.gz" \
  "0b2bf1e7b6568adbdbc9bb924643f79d9dedafe061fa1ed687d1d9ac4e453bfd"

for d in SDL2-2.32.10 SDL2_ttf-2.24.0; do
  [ -d "$THIRD/$d" ] || { note "extracting $d"; tar -xzf "$THIRD/$d.tar.gz" -C "$THIRD"; }
done

SDL_JAVA="$THIRD/SDL2-2.32.10/android-project/app/src/main/java/org"
SDL_RES="$THIRD/SDL2-2.32.10/android-project/app/src/main/res"
[ -d "$SDL_JAVA" ] || die "SDL Android Java template missing"
[ -d "$SDL_RES" ]  || die "SDL Android resource template missing"

copy_missing() { # src-dir dst-dir; never overwrite files already in the repo
  local src="$1" dst="$2" f
  (cd "$src" && find . -type f -print0) | while IFS= read -r -d '' f; do
    mkdir -p "$dst/$(dirname "$f")"
    [ -e "$dst/$f" ] || cp "$src/$f" "$dst/$f"
  done
}

note "copying SDL Android Java and assets template (without clobbering our files)"
mkdir -p "$ANDROID_DIR/app/src/main/java/org" "$ANDROID_DIR/app/src/main/res"
copy_missing "$SDL_JAVA" "$ANDROID_DIR/app/src/main/java/org"
copy_missing "$SDL_RES" "$ANDROID_DIR/app/src/main/res"

if [ ! -x "$ANDROID_DIR/gradlew" ]; then
  [ -f "$GRADLE_WRAPPER_DIR/gradlew" ] || die "Gradle wrapper not found in GRADLE_WRAPPER_DIR=$GRADLE_WRAPPER_DIR"
  note "copying Gradle wrapper from $GRADLE_WRAPPER_DIR"
  cp -f "$GRADLE_WRAPPER_DIR/gradlew" "$ANDROID_DIR/gradlew"
  [ -f "$GRADLE_WRAPPER_DIR/gradlew.bat" ] && cp -f "$GRADLE_WRAPPER_DIR/gradlew.bat" "$ANDROID_DIR/gradlew.bat"
  [ -d "$GRADLE_WRAPPER_DIR/gradle" ] && cp -r "$GRADLE_WRAPPER_DIR/gradle" "$ANDROID_DIR/"
  chmod +x "$ANDROID_DIR/gradlew"
fi

if [ -d "$WA1_GAME_DIR" ]; then
  note "staging game assets from $WA1_GAME_DIR (saves excluded)"
  mkdir -p "$ANDROID_DIR/app/src/main/assets/game"
  for f in "$WA1_GAME_DIR"/*; do
    [ -f "$f" ] || continue
    base="$(basename "$f")"
    case "$base" in
      WAsav*.sav|build-report.json|启动游戏.cmd) continue ;;
    esac
    ln -f "$f" "$ANDROID_DIR/app/src/main/assets/game/$base" 2>/dev/null || \
      cp -f "$f" "$ANDROID_DIR/app/src/main/assets/game/$base"
  done
else
  note "WARNING: WA1_GAME_DIR not found; APK will build but the game assets will be missing: $WA1_GAME_DIR"
fi

printf 'sdk.dir=%s\ncmake.dir=%s\n' "$ANDROID_HOME" "$CMAKE_DIR" > "$ANDROID_DIR/local.properties"
note "wrote $ANDROID_DIR/local.properties"
note "next: PC_ROOT='$PC_ROOT' WA1_ROOT='$WA1_ROOT' scripts/android_build.sh"
