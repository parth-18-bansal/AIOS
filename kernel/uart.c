#include "types.h"
#include "riscv.h"
#include "memlayout.h"
#include "spinlock.h"
#include "defs.h"




/*
reg = register
uart chip has various registers so we set/get the values of those registers using load/store 
instructions and in load/store instruction we use the UART0 + nbyte memory address, then
due to the address checker and data bus that instruction reached the respective register and
uart chip.
*/

// it only give the address of a uart's register
// here UART0 is the starting address and reg is the byte after that.
#define Reg(reg) ((volatile unsigned char*) (UART0 + (reg)))

// here we are writing in the uart's registers
#define WriteReg(reg, v) (*(Reg(reg)) = (v))

// it read the value of a uart's register
#define ReadReg(reg) (*(Reg(reg)))

// it is the transmit holding register: it stores a byte to transmit(output)
#define THR 0

// it is the receive holding register: it stores a byte to read(input)
// when uart gets a input byte then it stores it here and then transfer it to the THR for transmit
#define RHR 0

// it is interrupt enable register, it means can uart raise interrupt or not
#define IER 1

// it means does uart can interrupt when there a value get stored in the RHR
#define IER_RX_ENABLE (1 << 0)

// it means can uart interrupt when a value get stored in the THR
#define IER_TX_ENABLE (3 << 0)


#define FCR    2
#define FCR_FIFO_ENABLE (1 << 0)
#define FCR_FIFO_CLEAR  (3 << 1)

// ISR = interrupt status register
// it stores the reason of the interrupt like if data input happen then uart stores a value in it.
// On reading that value we can know why interrupt occured
#define ISR 2

// by this register we can configure few things in uart chip 
#define LCR 3

#define LCR_EIGHT_BITS (3 << 0)
#define LCR_BAUD_LATCH (1 << 7)



// line status register, it stores the status of the uart chip, 
// if THR is empty then it is able to store the transmit data so then nth bit will be zero
// and by that we get to know that THR is empty, lly if data is ready in the RHR then a particular
// bit is 1 etc.
#define LSR 5

// means if 5th bit in LSR is 1 then it means THR is empty
#define LSR_TX_IDLE (1 << 5)

// means if 0th bit in the LSR is 1 then data is read in the RHR register to transmit.
#define LSR_RX_READY (1<<0)


static struct spinlock tx_lock;

// is uart busy sending?
static int tx_busy;

// &tx_chan is th wait channel
static int tx_chan;

extern volatile int panicking;
extern volatile int panicked;  



/*
summary
*/
void uartinit(void){
    /*
    uart chip has a register whose value controls which events in uart can generate interrupt singal
    and sends the signal to interrupt controller of CPU

    events like character received, error occured, transmitter is ready etc.

    uart chip ----> interrupt controller ---> cpu.
    */
    // disabling interrupts so now no event in uart can generate interrupt signal and sends that to cpu.
    WriteReg(IER, 0x00);

    // special mode to set baud rate.
    WriteReg(LCR, LCR_BAUD_LATCH);

    // LSB for baud rate of 38.4K.
    WriteReg(0, 0x03);

    // MSB for baud rate of 38.4K.
    WriteReg(1, 0x00);

    // leave set-baud mode,
    // and set word length to 8 bits, no parity.
    WriteReg(LCR, LCR_EIGHT_BITS);

    // reset and enable FIFOs.
    WriteReg(FCR, FCR_FIFO_ENABLE | FCR_FIFO_CLEAR);


    // enable transmit and receive interrupts
    WriteReg(IER, IER_TX_ENABLE | IER_RX_ENABLE);

    initlock(&tx_lock, "uart");

}


/*
summary: storing the character c in THR, which then read by prink() to echo the character on 
screen.
*/
void uartputc_sync(int c){
    // here we are checking whether kernel is going or resolving any error or not.
    if(panicking == 0){
        /*
        push_off disables interupts globally, so before storing the character in THR 
        we are disabling interupts so that while doing nothing can interupt it. 
        */
        push_off();
    }

    // if kernel is in panick state then stop all the works by running infinite loop.
    if(panicked){
        for(;;){
            ;
        }
    }
    /*
    LSR stores the status, so here we are cheking whether THR register
    is empty or not
    */
    while((ReadReg(LSR) & LSR_TX_IDLE) == 0){
        ;
    }

    // if THR register is empty then we are storing c in it, printK() will read it.
    WriteReg(THR, c);

    if(panicking == 0){
        pop_off();
    }
}

/*
summary: it transfer byte from buf array to THR register, one byte at a time.
*/
void uartwrite(char buf[], int n){
    acquire(&tx_lock);

    int i = 0;

    /*
    from buf array it stores the bytes into THR register, but one byte at a time.
    from there it can be read by different destinations like stdout etc.
    */
    while(i < n){
        // if there is already a byte stored in THR then process will go for sleep.
        while(tx_busy != 0){
            // sleeping at &tx_chan channel
            sleep_prepare(&tx_chan);
            release(&tx_lock);
            sleep();
            acquire(&tx_lock);
        }

        WriteReg(THR, buf[i]);
        i += 1;
        // set THR register busy indicating a byte is stored in THR register.
        tx_busy = 1;
    }

    release(&tx_lock);
}


/*
summary: 
uart is chip, in this chip there is a register RHR.

when we write something in terminal which is running QEMU, then QEMU will store
that we wrote (a byte at a time) in RHR and 0th bit of LSR is change to 1

now uartintr calls uartgetc which reads the value that QEMU stored at RHR and 
return it.
*/
static int uartgetc(void){
    // is input ready to read
    // checking the status of RHR by LSR's 0th bit, if 0th bit is 0 then not ready and if 1 then ready
    if(ReadReg(LSR) & LSR_RX_READY){
        // returns RHR register's value
        return ReadReg(RHR);
    }
    else{
        return -1;
    }
}


/*
summary: it is uart interrupt handler, it will run if we type 
anything(giving input). or if THR get empty.
*/
void uartintr(void){
    ReadReg(ISR); // acknowledge the interrupt

    /*
    THR stores a byte to transmit, if THR is busy and any process wants to 
    transmit, then that process will go for sleep at &tx_chan and when THR
    gets empty then uartintr will get call and this block will wake all the 
    processes that are sleeping at &tx_chan*/
    acquire(&tx_lock);
    if(ReadReg(LSR) && LSR_TX_IDLE){
        tx_busy = 0;
        wakeup(&tx_chan);
    }
    release(&tx_lock);
    
    // whenever we type something(input) then this will run
    // although it will run in transmitting case also but in that case 
    // does not impact anything
    while (1){
        int c = uartgetc();
        if(c == -1){
            break;
        }
        consoleintr(c);
    }
}