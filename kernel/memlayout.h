// physical memory layout

/*
we have physical address space and we assign a portion of it to the RAM, Disk and lly to other
i/o devices like uart etc

things work like this when cpu get any load/store instruction then it send this instruction to the 
address checker via data bus then address checker based on the address range redirect that
instruction to the RAM, Disk, UART etc.

so here we are defining like this:

10000000 -- uart0
*/

// uart0 is the starting address of a virtual page whose offset addresses
// are mapped with uart registers
#define UART0 0x10000000L

// every device has interrupt request id, it's value depends on the Plic hardware
// by this plic get to know which device has produced the interrupt
#define UART0_IRQ 10

// VIRTIO0 is the starting address of a  virtual page.
// virtio is the virtual disk
#define VIRTIO0 0x10001000

#define VIRTIO0_IRQ 1

// PLIC = platform level interrupt controller
#define PLIC 0x0c000000L

/*
in plic enable register start from PLIC + 0X2000, so first enable register is at PLIC + 0X2000

now for each hart, we have two context M-mode and S-mode and each register is of 128 bytes = 0x80 size
so for each hart there are two register each of size 0x80 so one hart will take 0x80 + 0x80 = 0x100

now first we have M-mode enable register then S-mode enable register, so we want to set for s-mode so we
are adding extra 0x80 so it is 0x2080 now each hart in total take 0x100 that is why hart * 0x100

so this give the address of each hart's senable register
*/
#define PLIC_SENABLE(hart) (PLIC + 0x2080 + (hart) * 0x100)
#define PLIC_SPRIORITY(hart) (PLIC + 0x201000 + (hart) * 0x2000)
#define PLIC_SCLAIM(hart) (PLIC + 0x201004 + (hart) * 0x2000)

// this is ram starting address, here kernel code starts
#define KERNBASE 0x80000000L

// this is RAM last address
#define PHYSTOP (KERNBASE + 128*1024*1024)

/*
SO trampoline is in the last virtual memory page
*/
#define TRAMPOLINE (MAXVA - PGSIZE)


/*
there is a kernel stack for each process and here we are calculating
the va for a kernel stack

here we are multiplying the pgsize because there is empty page after each stack
for guarding one stack from the other 

it is like this:
               HIGH VIRTUAL ADDRESS
                        │
                        ▼
              ┌──────────────────┐
              │   TRAMPOLINE     │
              ├──────────────────┤
              │                  │
              │  guard page      │
              │  (unmapped)      │
              ├──────────────────┤
              │  kernel stack 0  │
              │     1 page       │
              ├──────────────────┤
              │                  │
              │  guard page      │
              │  (unmapped)      │
              ├──────────────────┤
              │  kernel stack 1  │
              │     1 page       │
              ├──────────────────┤
              │                  │
              │  guard page      │
              ├──────────────────┤
              │  kernel stack 2  │
              │     1 page       │
              └──────────────────┘
                 LOW VIRTUAL ADDRESS
                 
*/
#define KSTACK(p) (TRAMPOLINE - ((p)+1) * 2 * PGSIZE)


#define TRAPFRAME (TRAMPOLINE - PGSIZE)