#!/bin/sh
# SPDX-License-Identifier: LGPL-2.1-or-later
# Build FDV.APP for the IC-705 (split image) and the PC test harness.
#   CODEC2=<path to a codec2 checkout with a host build in build_host/> sh build.sh   (run from this directory)
set -e
CODEC2=${CODEC2:?set CODEC2 to a codec2 checkout (github.com/drowe67/codec2) built in build_host/}; ICAP=${ICAP:-../..}
S=$CODEC2/src; G=$CODEC2/build_host/src; GH=$CODEC2/build_host
GCC=${GCC:-arm-none-eabi-gcc}; PY=${PYTHON:-python3}
MODES="-DFREEDV_MODE_EN_DEFAULT=0 -DFREEDV_MODE_700D_EN=1 -DFREEDV_MODE_700E_EN=1 -DCODEC2_MODE_EN_DEFAULT=0 -DCODEC2_MODE_700C_EN=1"
C2DEF="-D__EMBEDDED__ -DGIT_HASH=\"fdv\" $MODES"
C2SRC=$(sed -n '/set(CODEC2_SRCS/,/)/p' $S/CMakeLists.txt | grep '\.c' | sort -u | grep -v codec2_math_arm \
        | while read f; do [ -f $S/$f ] && echo $S/$f || echo $G/$f; done)
B=build; mkdir -p $B/705 $B/host

# PC harness (same fdv_core, same allocator)
gcc -O2 -DFDV_OWN_MALLOC $C2DEF -I$S -I$G -I$GH -w fdv_host.c fdv_core.c fdv_alloc.c c2math.c $C2SRC -lm -o $B/host/fdv_host

# radio: codec2 as Thumb (-Os, size), app shell as Thumb, all in one fully linked split image
CF="-mcpu=cortex-a9 -mthumb -mfpu=neon-vfpv3 -mfloat-abi=hard -Os -ffreestanding -fno-pic -mword-relocations \
    -fno-common -ffunction-sections -fdata-sections -fno-section-anchors -fno-math-errno -fno-tree-loop-distribute-patterns"
D=$B/705; rm -f $D/*.o
$GCC $CF -c $ICAP/tools/icap_start.S -o $D/icap_start.o
for f in fdv_icap.c; do $GCC $CF -Wall -I$ICAP -I$S -c $f -o $D/$(basename $f .c).o; done
for f in fdv_core.c fdv_alloc.c fdv_libc.c c2math.c; do $GCC $CF -DFDV_OWN_MALLOC $C2DEF -I$S -I$G -I$GH -w -c $f -o $D/$(basename $f .c).o; done
for f in $C2SRC; do $GCC $CF $C2DEF -I$S -I$G -I$GH -w -c $f -o $D/c2_$(basename $f .c).o; done
$GCC $CF -nostdlib -T fdv_split705.ld -Wl,--gc-sections -Wl,--no-dynamic-linker -Wl,-Map=$D/fdv.map \
     $D/*.o -lm -lc -lgcc -o $D/fdv.elf
if ${GCC%gcc}nm -u $D/fdv.elf | grep -q .; then echo "UNDEFINED:"; ${GCC%gcc}nm -u $D/fdv.elf; exit 1; fi
${GCC%gcc}size -A $D/fdv.elf | grep -E '^\.(text|data|rodata|bss)'
$PY $ICAP/apps/q65/mkapp_split.py $D/fdv.elf $D/FDV.APP --name FDV --models 1 --abi 3 --background \
    --mode 700D --mode 700E --stack 16384
ls -l $D/FDV.APP

# 32-bit ARM harness under qemu-user (accurate heap figures for the radio), if the cross gcc is there
if command -v arm-linux-gnueabihf-gcc >/dev/null; then
  R="-Dmalloc=fdv_malloc -Dcalloc=fdv_calloc -Dfree=fdv_free"
  AF="-static -mcpu=cortex-a9 -mthumb -mfpu=neon-vfpv3 -mfloat-abi=hard -Os $C2DEF -I$S -I$G -I$GH -w"
  arm-linux-gnueabihf-gcc $AF -c fdv_host.c -o $B/host/fdv_host_arm.o
  arm-linux-gnueabihf-gcc $AF -DFDV_RENAMED_MALLOC $R $B/host/fdv_host_arm.o fdv_core.c fdv_alloc.c c2math.c $C2SRC -lm -o $B/host/fdv_host_arm
fi
