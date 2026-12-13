**Linker**
1. Our kernel is in C, we complied it and produce the .o object files
2. we have linker and linker script, and our kernel get loaded into RAM during booting by bootloader from disk
3. Linker links the different parts of the kernel according to linker script and produce the .elf file
4. And then cpu starts executing the kernel
