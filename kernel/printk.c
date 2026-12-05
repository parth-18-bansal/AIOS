#include "defs.h"
#include <stdarg.h>
#include "spinlock.h"

volatile int panicking = 0;
volatile int panicked = 0;


static struct{
    struct spinlock lock;
} pr;

/*
summary:
*/
static void printint(long long xx, int base, int sign){
    char buf[20];
    int i;
    unsigned long long x;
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

        if(c0 == 'd'){

        }



    }


}