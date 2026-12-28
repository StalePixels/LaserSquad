#!/bin/bash
# usage: play.sh STEPS        plays the steps in a file in the emulator
# SQUAD_HARNESS is the folder of pinesy-harness. SQUAD_BUILD is debug or release.
# SQUAD_RUNS is where the runs go. The pictures are in its folder latest/.
set -e
: "${SQUAD_HARNESS:?is not set: the folder of pinesy-harness}"
export SQUAD_GAME=$(cd "$(dirname "$0")/../.." && pwd)
export SQUAD_BUILD=${SQUAD_BUILD:-debug}
export SQUAD_MAP=$SQUAD_GAME/build/$SQUAD_BUILD/tmp/LaserSquad.map
export SQUAD_STEPS=$(cd "$(dirname "$1")" && pwd)/$(basename "$1")
export PINESY_HARNESS_PROBE=$SQUAD_GAME/test/next/drive.lua
export PINESY_HARNESS_RUNS=${SQUAD_RUNS:-$SQUAD_GAME/build/runs}/$(basename "$1" .txt)
export PINESY_HARNESS_IMAGES=${SQUAD_IMAGES:?is not set: the folder for SD card images}/$(basename "$1" .txt)
o=$SQUAD_GAME/original
export SQUAD_1="$o/Laser Squad Plus Scenarios 1 & 2.tzx" SQUAD_2="$o/Laser Squad Scenarios 3 - 5.tzx"
export SQUAD_3="$o/Laser Squad Scenario 6.tzx" SQUAD_4="$o/Laser Squad Scenario 7.tzx"
mkdir -p "$PINESY_HARNESS_RUNS" "$PINESY_HARNESS_IMAGES"
cd "$SQUAD_HARNESS"
exec ./run.py "$SQUAD_GAME/test/next/play.scn"
