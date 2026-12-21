struct inode;
struct proc;
struct spinlock;
struct context;

// bio.c
void                binit(void);
struct buf*         bread(uint, uint);
void                brelse(struct buf *);
void                bwrite(struct buf*);
void                bpin(struct buf*);
void                bunpin(struct buf*);

// console.c
void                consoleintr(int);
void                consputc(int);
void                consoleinit(void);

// kalloc
void*               kalloc(void);
void                kfree(void *);
void                kinit(void);

// proc.c
int                 cpuid(void);
struct cpu*         mycpu(void);
struct proc*        myproc();
void                procdump();
int                 either_copyout(int user_dst, uint64 dst, void *src, uint64 len);
int                 either_copyin(void *dst, int user_src, uint64 src, uint64 len);

// plic.c
void                plicinit(void);
void                plicinithart(void);
int                 plic_claim(void);
void                plic_complete(int);

// printk.c
int                 printk(char*, ...) __attribute__ ((format (printf , 1 , 2)));
void                panic(char*) __attribute__((noreturn));
void                printkinit(void);

// spinklock.c
void                acquire(struct spinlock*);
int                 holding(struct spinlock*);
void                initlock(struct spinlock*, char*);
void                pop_off(void);
void                push_off(void);
void                release(struct spinlock*);

// string.c
void*               memmove(void*, const void*, uint);
void*               memset(void*, int, uint);
int                 strncmp(const char*, const char*, int);
char*               strncpy(char*, const char*, int);

// syscall.c
void                syscall(void);

// swtch.S
void                swtch(struct context*, struct context*);

// trap.c
void                prepare_return(void);

// uart.c
void                uartintr(void);
void                uartwrite(char [], int);
void                uartputc_sync(int);
void                uartinit(void);

// vm.c
void                kvminit(void);
void                kvmmap(pagetable_t, uint64, uint64, uint64, int);
void                kvminithart(void);
pte_t*              walk(pagetable_t, uint64, int);
uint64              walkaddr(pagetable_t, uint64);
int                 ismapped(pagetable_t, uint64);
uint64              vmfault(pagetable_t, uint64, uint64, int);
int                 mappages(pagetable_t, uint64, uint64, uint64, int);
pagetable_t         uvmcreate(void);
void                uvmunmap(pagetable_t, uint64, uint64, int);
void                uvmfree(pagetable_t, uint64);
uint64              uvmalloc(pagetable_t, uint64, uint64, int);
uint64              uvmdealloc(pagetable_t, uint64, uint64);
int                 copyout(pagetable_t, uint64, uint64, char *, uint64);
int                 copyin(pagetable_t, uint64, char *, uint64, uint64);

// number of element in fixed size array
#define NELEM(x) (sizeof(x) / sizeof(x[0]))