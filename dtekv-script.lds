/* dtekv-script.lds - course linker script: decides where in the DTEK-V's
 * memory each part of the program goes. */

/* Output: a 32-bit little-endian RISC-V ELF file (default, big-endian and
 * little-endian variants all the same). */
OUTPUT_FORMAT("elf32-littleriscv", "elf32-littleriscv",
              "elf32-littleriscv")
OUTPUT_ARCH(riscv)

ENTRY(_start)            /* first instruction to run: _start in boot.S */
STARTUP(boot.o)         /* link boot.o FIRST, so its trap vector lands at
                           address 0 (that is why the Makefile filters
                           boot.o out of the normal object list) */

MEMORY
{
    /* 32 MB of SDRAM starting at address 0; x = executable, r/w = data */
    RAM (xrw)   : ORIGIN = 0x00000000, LENGTH = 32M
}

SECTIONS
{
    /* Stack size: 0x100000 = 1 MB unless set on the command line. Far
     * more than the game needs (the big Game struct is a global). */
    __stack_size = DEFINED(__stack_size) ? __stack_size : 0x100000;
    PROVIDE(__stack_size = __stack_size);
    /* Heap: 0x800 = 2 KB (unused: there is no malloc without a C library) */
    __heap_size = DEFINED(__heap_size) ? __heap_size : 0x800;

    . = 0x0;                            /* start placing at address 0 */
    .text : {*(.text*); }               /* all code, boot.o first */

    .data : {
        *(.data*)                       /* initialised global variables */
        /* gp-relative addressing: loads/stores have a signed 12-bit
         * offset (-2048 .. +2047), so with gp pointing 0x800 (2 KB) past
         * the start of .sdata, one instruction (lw x, offset(gp)) can
         * reach the 4 KB window around it, where the compiler puts small
         * globals (.sdata). boot.S loads gp with this address. */
        PROVIDE( __global_pointer = . + 0x800 );
        *(.sdata*)                      /* small initialised globals */
    }

    .bss : { *(.bss) }                  /* zero-initialised globals (g_game) */
    .rodata : { *(.rodata) }            /* constants: level strings, sprites, font */
    .comment : { *(.comment) }          /* compiler version text, not loaded */
    /* The stack: an empty block of __stack_size bytes after everything
     * else. _stack_end (its top) is where boot.S points sp, because the
     * stack grows downwards towards _stack_begin. */
    .stack : {
        PROVIDE(_stack_begin = .);
        . = ALIGN(4);                   /* sp must be word-aligned */
        . += __stack_size;
        PROVIDE(_stack_end = .);
    }
}
