#include "types.h"
#include "riscv.h"
#include "defs.h"

void main(){
    /*
    summary: up to know entry.S and start.c is running in each cpu core indivitually
    but there are few things that we want to run only one by any of the cpu core, so we
    are using the cpuid() == 0
    */
    if (cpuid() == 0){
        consoleinit();
        printkinit();
        printk("\n");
        printk("AIOS kernel is booting\n");
        printk("\n");
        kvminit();  // creates kernel page table
        kvminithart(); // turn on paging
        plicinit();
        plicinithart();
        binit();  // creating the buffer cache array
        iinit();  // creating the inode array
        userinit(); // start first user process
    }
}