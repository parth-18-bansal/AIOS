/*
this is a linker script, by this we tell linker, how to arrange the different sections of kernel
in the memory

.c files ---> .o files
these .o files contains compiled machine code and data and each .o files has section like .text, .data
.bss

linker take these sections and arrange them in final kernel executable kernel.elf
*/

OUTPUT_ARCH( "riscv" )
ENTRY(_entry)

SECTIONS{
    /*
    ., this represent the current address
    */

    . = 0x80000000;

    /*
    final kernel execuation will have .text section in which:
    first we put the entry section after that we put
    the .text section of each .o file and then trampoline code
    */

    .text : {
        kernel/entry.o(_entry)
        *(.text .text.*)
        . = ALIGN(0x1000);
        _trampoline = .;
        *(trampsec)
        . = ALIGN(0x1000);
        ASSERT(. - _trampoline == 0x1000, "error: trampoline larger than one page");
        PROVIDE(etext = .);
    }

    .rodata : {
        . = ALIGN(16);
        *(.srodata .srodata.*)
        . = ALIGN(16);
        *(.rodata .rodata.*)
    }

    .data : {
        . = ALIGN(16);
        *(.sdata .sdata.*)
        . = ALIGN(16);
        *(.data .data.*)
    }

    .bss : {
        . = ALIGN(16);
        *(.sbss .sbss.*)
        . = ALIGN(16);
        *(.bss .bss.*)
    }

    PROVIDE(end = .);
}