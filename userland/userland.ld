SECTIONS {
  . = 0x200;
  .text : { *(.text.start) *(.text*) *(.rodata*) }
  .writable : { *(.data*) *(.bss*) *(COMMON) }
  /DISCARD/ : { *(.note*) *(.comment) *(.eh_frame) }
}
ASSERT(SIZEOF(.writable) == 0, "dyld and hello_dyn cannot have global variables")
