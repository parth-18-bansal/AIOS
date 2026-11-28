#include "defs.h"
#include "memlayout.h"
#include "types.h"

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
    */

    *(volatile uint32 *)PLIC_SENABLE(hart) = (1 << UART0_IRQ) | (1 << VIRTIO0_IRQ);
}