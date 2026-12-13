#!/bin/sh
# SPDX-License-Identifier: LGPL-2.1-or-later
# Build CAP.APP (relocatable, IC-705 and IC-9700). Run from this directory.
set -e
T=../../tools; GCC=${GCC:-arm-none-eabi-gcc}
CF="-mcpu=cortex-a9 -mthumb -mfpu=neon-vfpv3 -mfloat-abi=hard -Os -ffreestanding -nostdlib -fno-builtin -fno-pic -mword-relocations -fno-common -fno-tree-loop-distribute-patterns -fno-section-anchors -Wall -I../.."
mkdir -p build
$GCC $CF -c $T/icap_start.S -o build/icap_start.o
$GCC $CF -c cap.c -o build/cap.o
$GCC $CF -nostdlib -T $T/app.ld -Wl,--emit-relocs -Wl,--no-dynamic-linker build/icap_start.o build/cap.o -lgcc -o build/cap.elf
python3 $T/mkapp.py build/cap.elf build/CAP.APP --name CAP --models 3 --stack 4096 --abi 3
