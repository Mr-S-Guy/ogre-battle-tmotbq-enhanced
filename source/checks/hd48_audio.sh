#!/bin/bash
# Run 5,000 actual field/combat boundary replays with seeded APU, timing,
# muted output, menu audio, speed and resolution changes. Also simulate
# device replacement in the frontend during play, Sounds and the guide.
# Inputs are the HD38 field files and local game data.
# bash checks/hd48_audio.sh SOURCE BUILD GAME CAMPAIGN_DIRECTORY
set -eu
s=$(realpath "$1");b=$(realpath "$2");g=$(realpath "$3");c=$(realpath "$4")
REPS=2500 LIMIT=28 bash "$s/checks/hd40.sh" "$s" "$b" "$g" transitions "$c"
CASES='40 42 43 44 45 46 47' COUNT=14 bash "$s/checks/hd40_devices.sh" "$s" "$b" "$g" "$c/field_00.state"
