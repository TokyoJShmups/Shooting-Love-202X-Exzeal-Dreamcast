OUTPUT_FORMAT("elf32-shl")
ENTRY(_start)
SECTIONS {
  /* resident part: boot code and the shims the game keeps using, below the shims' RAM block at 0x8c016000 */
  . = 0x8c010000;
  .text : { *(.text.start) *(EXCLUDE_FILE(menu.o) .text*) *(.shim.text) }
  .rodata : { *(EXCLUDE_FILE(menu.o) .rodata*) *(.shim.data) }
  .data : { *(EXCLUDE_FILE(menu.o) .data*) }
  . = ALIGN(32);
  __bss_start = .;
  .bss : { *(EXCLUDE_FILE(menu.o) .bss*) *(.shim.bss) *(EXCLUDE_FILE(menu.o) COMMON) }
  . = ALIGN(4);
  __bss_end = .;
  ASSERT(. <= 0x8c016000, "resident loader overlaps the shim RAM block")
  /* Trizeal chainload stub: runs from 0x8c00f800 (copied there), so Trizeal can load over everything above */
  __chain_lma = __bss_end;
  .chain 0x8c00f800 : AT(__chain_lma) { *(.chain.text) *(.chain.rodata) }
  __chain_size = SIZEOF(.chain);
  _chain_lma = __chain_lma; _chain_size = __chain_size;
  ASSERT(__chain_size <= 0x800, "chain stub too big")
  /* menu: code and pictures, only used before the game is loaded over it (0x8c018000 up) */
  .menu 0x8c018000 : AT(0x8c018000) { *(.menu.text) menu.o(.text* .rodata* .data*) }
  .menubss (NOLOAD) : { menu.o(.bss* COMMON) }
  _menubss_start = ADDR(.menubss); _menubss_end = ADDR(.menubss) + SIZEOF(.menubss);
}
