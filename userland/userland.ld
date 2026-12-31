SECTIONS { . = 0x200; .text : { *(.text.start) *(.text*) *(.rodata*) } /DISCARD/ : { *(.note*) *(.comment) *(.eh_frame) } }
