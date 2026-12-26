/* the pictures, as one block (also used by the N64 build) */
#ifdef __mips__
    .section .rodata
#else
    .section .rdata,"dr"
#endif
    .balign 16
    .globl assets_bin
assets_bin:
    .incbin "assets.bin"
    .balign 16
