/* SPDX-License-Identifier: LGPL-2.1-or-later
 * FDV.APP link script for the IC-705 (ICAP ABI 3 split image), after q65_split705.ld of the ICAP SDK.
 * WIN / REG are the ICAP app memory of the loader in release 20261204v17 (what icap_mem_info()
 * reports): segment 1 (.text/.data/.bss) in the app window, segment 2 (.rodata: codec2 codebooks,
 * LDPC and filter tables) at the base of the app data region; the heap (icap_heap) follows it. */
ENTRY(_icap_start)
MEMORY
{
  WIN (rwx) : ORIGIN = 0x20831000, LENGTH = 0x14000   /* 80 KiB: image + BSS (stack is separate) */
  REG (r)   : ORIGIN = 0x207F0000, LENGTH = 0x3C000   /* 240 KiB: .rodata here, heap after      */
}
SECTIONS
{
  .text : {
    KEEP(*(.icap_start)) *(.text .text.*) *(.glue_7) *(.glue_7t) *(.vfp11_veneer) *(.v4_bx)
    . = ALIGN(4);
  } > WIN
  .data : { . = ALIGN(4); *(.data .data.*) . = ALIGN(4); } > WIN
  _icap_image_end = .;
  PROVIDE(__exidx_start = .); PROVIDE(__exidx_end = .);
  .rodata : { . = ALIGN(8); _icap_seg2_start = .; *(.rodata .rodata.*) . = ALIGN(8); _icap_seg2_end = .; } > REG
  .bss (NOLOAD) : { . = ALIGN(8); _icap_bss_start = .; *(.bss .bss.* COMMON) . = ALIGN(8); _icap_bss_end = .; } > WIN
  /DISCARD/ : { *(.ARM.exidx*) *(.ARM.extab*) *(.comment) *(.note*) *(.got*) *(.dynamic) *(.interp) *(.init_array*) *(.fini_array*) }
}
