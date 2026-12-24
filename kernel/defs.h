struct inode;
struct proc;
struct spinlock;
struct context;
struct stat;
struct buf;
struct sleeplock;
struct superblock;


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

// log.c
void                initlog(int, struct superblock*);
void                log_write(struct buf*);
void                begin_op(void);
void                end_op(void);

// proc.c
int                 cpuid(void);
struct cpu*         mycpu(void);
struct proc*        myproc();
void                procdump();
void                proc_mapstacks(pagetable_t);
pagetable_t         proc_pagetable(struct proc *);
void                proc_freepagetable(pagetable_t, uint64);
int                 either_copyout(int user_dst, uint64 dst, void *src, uint64 len);
int                 either_copyin(void *dst, int user_src, uint64 src, uint64 len);
void                userinit(void);
int                 growproc(int);
void                sched(void);
void                sleep_prepare(void *chan);
void                sleep(void);
void                wakeup(void*);
int                 killed(struct proc*);
void                kexit(int);
void                procdump(void);


// plic.c
void                plicinit(void);
void                plicinithart(void);
int                 plic_claim(void);
void                plic_complete(int);

// printk.c
int                 printk(char*, ...) __attribute__ ((format (printf , 1 , 2)));
void                panic(char*) __attribute__((noreturn));
void                printkinit(void);

// sleeplock.c
void                initsleeplock(struct sleeplock*, char*);
void                acquiresleep(struct sleeplock*);
void                releasesleep(struct sleeplock*);
int                 holdingsleep(struct sleeplock*);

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

// fs.c
void                iinit();
void                fsinit(int);
struct inode*       ialloc(uint, short);
struct inode*       idup(struct inode*);
void                ilock(struct inode*);
void                iunlock(struct inode*);
void                itrunc(struct inode*);
void                iupdate(struct inode*);
void                iput(struct inode*);
void                iunlockput(struct inode*);
void                ireclaim(int);
void                stati(struct inode*, struct stat*);
int                 readi(struct inode*, int, uint64, uint, uint);
int                 writei(struct inode*, int, uint64, uint, uint);
struct inode*       dirlookup(struct inode*, char*, uint*);
int                 dirlink(struct inode*, char*, uint);
int                 namecmp(const char*, const char*);
struct inode*       namei(char*);
struct inode*       nameiparent(char*, char*);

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

// virtio_disk.c
void                virtio_disk_init(void);
void                virtio_disk_rw(struct buf *, int);

// number of element in fixed size array
#define NELEM(x) (sizeof(x) / sizeof(x[0]))