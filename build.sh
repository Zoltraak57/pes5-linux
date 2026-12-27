#!/usr/bin/env bash
# PES5 (original Xbox release, statically recompiled) running natively on Linux x86-64: recompiles default.xbe on
# this PC when needed, then builds the native executable with the SDK's Linux runtime, the game's sources in src
# and the Linux host in linux/.
set -e
GAME_TITLE="Pro Evolution Soccer 5"
GAME_XBE=default.xbe
cd "$(dirname "$0")"

echo
echo "  $GAME_TITLE on Linux x86-64"
echo "  ==========================="
echo

fail() {
    echo
    echo "  BUILD FAILED. $1"
    echo
    exit 1
}

if [ ! -f "assets/$GAME_XBE" ]; then
    echo "  Put the game in the assets folder first:"
    echo "    $PWD/assets"
    echo "  It needs $GAME_XBE, or the disc image (.iso) beside it."
    fail ""
fi

# ---------------------------------------------------------------- recompiled code
echo "[1/2] Recompiled code"
if [ -f generated/game/x86_func_mapping.cpp ]; then
    echo "      generated/game is there"
else
    echo "      building xbe_recomp and recompiling $GAME_XBE: 15 to 60 minutes ..."
    cmake -S tools/host -B out/host -G Ninja -DCMAKE_BUILD_TYPE=Release >/dev/null || fail "Read the last message above."
    cmake --build out/host || fail "Read the last message above."
    ./out/host/xbe_recomp config/game.toml --xdk sdk/xdk || fail "Read the last message above."
fi

# ---------------------------------------------------------------- executable
echo "[2/2] Linux executable"
cmake -S linux -B out/build -G Ninja -DCMAKE_BUILD_TYPE=Release || fail "Read the last message above."
cmake --build out/build -j"$(nproc)" || fail "Read the last message above."

echo
echo "  $GAME_TITLE built."
echo "  out/build/pes5"
echo
