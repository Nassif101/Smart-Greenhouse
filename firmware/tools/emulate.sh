#!/bin/sh
# emulate.sh - Run one of our STM32 programs in the Renode emulator.
#
#   firmware/tools/emulate.sh lesson_09_outputs
#
# Build the program first. Renode: https://renode.io, in ~/Applications.
# The emulator shows what the program does, not whether the circuits work.
set -e
cd "$(dirname "$0")/.."

elf=$(find build/debug -name "$1.elf" 2>/dev/null | head -1)
if [ -z "$1" ] || [ -z "$elf" ]; then
    echo "Usage: emulate.sh <program>. Programs that are built:"
    find build/debug -name '*.elf' -exec basename {} .elf \; | sort
    exit 1
fi

exec "$HOME/Applications/Renode.app/Contents/MacOS/renode" --console --disable-xwt \
    -e "\$elf=@$PWD/$elf; include @$PWD/tools/emulator.resc"
