#include "types.h"
#include "spinlock.h"
#include "riscv.h"
#include "defs.h"
#include <stdarg.h>

volatile int panicking = 0;
volatile int panicked = 0;


static struct{
    struct spinlock lock;
} pr;

static char digits[] = "0123456789abcdef";

/*
summary: it takes the number and print that number in the console.
*/
static void printint(long long xx, int base, int sign){
    char buf[20];
    int i;
    unsigned long long x;

    /*
    sign tells whether we have to treat the integer as signed 
    integer or unsigned integer

    so if signed and xx is negative then also print - e.g. -568
    other wise print 568
    */
    if(sign && (sign = (xx < 0))){
        x = -xx;
    }
    else{
        x = xx;
    }

    i = 0;
    
    /*
    here we are extracting each digit of the number and storing it in
    an array

    here we used do while to also capture xx = 0
    */
    do{
        buf[i++] = digits[x % base];
    } while ((x /= base) != 0);

    // if number is signed and negative then print '-'
    if(sign){
        buf[i++] = '-';
    }

    // now we printing that number in the console
    while( --i >= 0){
        consputc(buf[i]);
    }
}


/*
summary: it is printing the hexadecimal representation of the number in the console
*/
static void printptr(uint64 x){
    int i;

    /*
    hexadecimal number is represented with 0x prefix. and it's one digit represent
    4 digits of binary so if number is uint64 it means it has 64 bits, so it's hexadecimal
    representation will have 16 digits
    */
    consputc('0');
    consputc('x');

    // so we will traverse the loop 16 times, size of uint64 is 8 bytes
    for(i = 0; i < (sizeof(uint64) * 2); i++, x <<= 4){
        // here we are taking the 4 left most bits and converting the 
        // those 4 bits into hexadecimal digit.
        consputc(digits[x >> (sizeof(uint64) * 8 - 4)]);
    }


}



/*
summary: it takes a string or pointer to character then ... tells the it can take variable
number of arguments
*/
int printk(char *fmt, ...){
    va_list ap;

    int i, cx, c0, c1, c2;

    char *s;

    if(panicking == 0){
        acquire(&pr.lock);
    }

    va_start(ap, fmt);

    /*
    here we are reading the fmt string character wise,
    if it is normal character then we are just printing it in console
    other wise if it is %<X> then we are applying the format operation
    */
    for(i = 0; (cx = fmt[i] & 0xff) != 0; i++){
        // if cx is normal character then just print it on console
        if(cx != '%'){
            consputc(cx);
            continue;
        }

        i++;

        c0 = fmt[i + 0] & 0xff;
        c1 = c2 = 0;
        if (c0){
            c1 = fmt[i + 1] & 0xff;
        }
        if(c1){
            c2 = fmt[i + 2] & 0xff;
        }

        // if signed integer
        if(c0 == 'd'){
            printint(va_arg(ap, int), 10, 1);
        }
        else if(c0 == 'l' && c1 == 'd'){
            printint(va_arg(ap, uint64), 10, 1);
            i += 1;
        }
        else if(c0 == 'l' && c1 == 'l' && c2 == 'd'){
            printint(va_arg(ap, uint64), 10, 1);
            i += 2;
        }
        // unsigned integer
        else if(c0 == 'u'){
            printint(va_arg(ap, uint32) , 10, 0);
        }
        else if(c0 == 'l' && c1 == 'u'){
            printint(va_arg(ap, uint64), 10, 0);
            i += 1;
        }
        else if(c0 == 'l' && c1 == 'l' && c2 == 'u'){
            printint(va_arg(ap, uint64), 10, 0);
            i += 2;
        }
        // hexadecimal number
        else if(c0 == 'x'){
            printint(va_arg(ap, uint32) , 16, 0);
        }
        else if(c0 == 'l' && c1 == 'x'){
            printint(va_arg(ap, uint64), 16, 0);
            i += 1;
        }
        else if(c0 == 'l' && c1 == 'l' && c2 == 'x'){
            printint(va_arg(ap, uint64), 16, 0);
            i += 2;
        }
        else if(c0 == 'p'){
            printptr(va_arg(ap, uint64));
        }
        else if(c0 == 'c'){
            consputc(va_arg(ap, uint));
        }
        else if(c0 == 's'){
            if((s = va_arg(ap, char *)) == 0){
                s = "(null)";
            }
            for(; *s; s++){
                consputc(*s);
            }
        }
        else if(c0 == '%'){
            consputc('%');
        }
        else if(c0 == 0){
            break;
        }
        else{
            consputc('%');
            consputc(c0);
        }
    }

    va_end(ap);

    if(panicking == 0){
        release(&pr.lock);
    }

    return 0;
}


void panic(char *s){
    panicking = 1;
    printk("panic: ");
    printk("%s\n", s);
    panicked = 1;

    for(;;){
        ;
    }
}

void printkinit(void){
    initlock(&pr.lock, "pr");
}