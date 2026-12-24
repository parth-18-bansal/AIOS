#include "types.h"
#include "riscv.h"
#include "defs.h"
#include "memlayout.h"


/*
Plic is a platform level interrupt controller

The interrupts produced by devices like uart, virtio will reach Plic hardware
, which then decide which interrupt should go to cpu and to which core of the cpu
*/

/*
summary:
setting the priority value for uart and virtio equal to 1
*/
void plicinit(void){
    /*
    PLIC hardware has a priority register for each device, which stores the priority of that device
    And each register is of 4 byte length

    here we are setting the priority value for uart and virtio equal to 1

    the device which has highest priority value, that device's interrupt will be handle first
    and if priority value is 0 means that device's interrupt will not be forwarded to cpu
    */

    *(volatile uint32 *)(PLIC + UART0_IRQ * 4) = 1;
    *(volatile uint32 *)(PLIC + VIRTIO0 * 4) = 1;
}


/*
summary:
plicinithart will be run for each cpu core
enablng the uart and virtio interrupts and setting thresold
*/
void plicinithart(void){
    int hart = cpuid();

    /*
    there are two modes here:
        s-mode = supervisor mode
        m-mode = machine mode

    and there is SENABLE register = supervisor enable register, lly we will have MENABLE register

    now each bit of the SENABLE register represents a device for example IRQ of uart is 10 so 10th bit
    of SENABLE register represents uart

    and if 10th bit is 1 then interrupt from uart is allowed and if 10th bit is 0 then interrupt from
    uart is not allowed

    so here we are enabling the interrupt from uart and virtio to forward to cpu via plic

    and for each hart(cpu core) there is a SENABLE register in plic hardware

    so here for each hart we are enabling interrupt from uart and virtio.

    so there is SENABLE AND MENABLE, so if SENABLE is set the plic send the interrupt to s-mode of the hart
    and if MENABLE is set then plic send the interrupt to m-mode

    so there is SEIP bit in sip register and MEIP bit in mip register, so whoever is enable, plic set 
    respective bits equal to 1 and by that cpu gets to know who will handle the interrupt s-mode or m-mode

    with this also SEIE bit in sie register and SIE Bit in sstatus bit(global interrupt on or off) also
    set to 1 other wise s-mode will not handle the interrupt
    */

    *(volatile uint32 *)PLIC_SENABLE(hart) = (1 << UART0_IRQ) | (1 << VIRTIO0_IRQ);


    /*
    it is threshold s-mode hart will only handle those interrupts whose priority is greater than
    this value
    */
    *(volatile uint32 *)PLIC_SPRIORITY(hart) = 0;
}



/*
summary: returns the irq of the interrupt.
*/
int plic_claim(void){
    int hart = cpuid();

    /*
    there is claim/complete register in plic hardware, it is single register
    when any one read this register then plic internal logic run and it returns the irq of highest
    priority interrupt.

    devintr() will call this funtion, and then it get the irq of the highest priority interrupt
    */
    int irq = *(volatile uint32 *)PLIC_SCLAIM(hart);

    return irq;
}

/*
summary: it write back the same value of irq in the claim/complete register
*/
void plic_complete(int irq){
    int hart = cpuid();

    /*
    it write irq value of the handled interrupt in the same claim/complete register,
    and writing in this register means that interrupt is resolved

    and this claim/compelete register is per-hart, means each hart has its own register

    so devintr() will call the respective interrupt and handler and after resolving it calls 
    this funtion
    */
    *(volatile uint32 *)PLIC_SCLAIM(hart) = irq;
}