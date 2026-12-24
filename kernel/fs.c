#include "types.h"
#include "fs.h"
#include "spinlock.h"
#include "param.h"
#include "sleeplock.h"
#include "file.h"
#include "buf.h"
#include "stat.h"
#include "riscv.h"
#include "proc.h"
#include "defs.h"

#define min(a,b) ((a) < (b) ? (a) : (b))


struct superblock sb;

/*
itable stores the cached inode in RAM that we fetch from the disk
*/
struct{
    struct spinlock lock;
    struct inode inode[NINODE];
} itable;

// reading the sb and copying at sb
static void readsb(int dev, struct superblock *sb){
    struct buf *bp;

    bp = bread(dev, 1);

    memmove(sb, bp->data, sizeof(*sb));

    brelse(bp);
}

// init fs
void fsinit(int dev){
    readsb(dev, &sb);

    if(sb.magic != FSMAGIC){
        panic("invalid file system");
    }

    initlog(dev, &sb);

    // before starting the system we make sure that we don't have any orphaned inode from
    // last session
    ireclaim(dev);
}


static void bzero(int dev, int bno){
    struct buf *bp;

    bp = bread(dev,bno);
    memset(bp->data, 0, BSIZE);

    log_write(bp);

    brelse(bp);
}

/*
summary":
1) first we cached the bitmap block from the disk to buffer 
2) then we change the value of the crossponding bit to 0.
3) but this change is in buffer so update the disk with the change we call the log_write().
*/
static void bfree(int dev, uint b){
    struct buf *bp;
    int bi,m;

    bp = bread(dev, BBLOCK(b,sb));
    bi = b % BPB;
    m = 1 << (bi % 8);

    if((bp->data[bi / 8] & m) == 0){
        panic("freeing free block");
    }

    bp->data[bi/8] &= ~m;

    log_write(bp);

    brelse(bp);
}

/*
summary:
it allocates a free zero data block
so it traverse the bit map block, and if any block is free then it returns the block number
of that block
*/
static uint balloc(uint dev){
    int b, bi, m;
    struct buf *bp;

    bp = 0;
    for(b = 0; b < sb.size; b += BPB){
        bp = bread(dev, BBLOCK(b, sb));
        for(bi = 0; bi < BPB && b + bi < sb.size; bi++){
            m = 1 << (bi%8);
            if((bp -> data[bi/8] & m) == 0){
                bp->data[bi/8] |= m;
                log_write(bp);
                brelse(bp);
                bzero(dev, b+bi);
                return b + bi;
            }
        }

        brelse(bp);
    }

    printk("balloc: out of blocks\n");
    return 0;
}

/*
summary:
1) traverse inode array(in memory cache of inodes) and check whether we have requested inode
or not.
2) if yes then returns that inode and if no then check whether there is any empty element in the 
array or not
3) if there is no space for new inode then gives error otherwise create new inode entry
in the array and return that inode address

iget() only set the dev,inum, ref,valid attributes in the new inode element, other things
are copied by ilock()
*/
static struct inode *iget(uint dev, uint inum){
    struct inode *ip, *empty;

    acquire(&itable.lock);

    empty = 0;

    for(ip=&itable.inode[0]; ip < &itable.inode[NINODE]; ip++){
        if(ip->ref > 0 && ip->dev == dev && ip->inum == inum){
            ip->ref++;
            release(&itable.lock);
            return ip;
        }

        if(empty == 0 && ip->ref == 0){
            empty = ip;
        }
    }

    if(empty == 0){
        panic("iget: no inodes");
    }

    ip = empty;
    ip->dev = dev;
    ip->inum = inum;
    ip->valid = 0;
    ip->ref = 1;

    release(&itable.lock);

    return ip;
};

/*
summary:
traversing each inode and if there is free inode then set it type and return it.
and if there is no free inode then return 0.
*/
struct inode *ialloc(uint dev, short type){
    int inum;
    struct buf *bp;
    struct dinode *dip;

    // traversing each inode
    for(inum = 1; inum < sb.ninodes; inum++){
        bp = bread(dev, IBLOCK(inum, sb));

        // getting the inum inode
        dip = (struct dinode *)bp->data + inum % IPB;

        if(dip->type == 0){ // type = 0 means free inode
            memset(dip, 0 , sizeof(*dip));
            dip->type = type;
            log_write(bp);
            brelse(bp);
            return iget(dev, inum);
        }

        brelse(bp);
    }

    printk("ialloc: no inodes\n");
    return 0;
}

/*
summary: 
here we pass the inode and the nth index of the addrs[] array
then it returns block number(value stored at nth index) that is store or
get store in the addrs array 
*/
static uint bmap(struct inode *ip, uint bn){
    uint addr, *a;

    struct buf *bp;

    if(bn < NDIRECT){
        if((addr = ip->addrs[bn]) == 0){
            addr = balloc(ip->dev);
            // returning zero if out of disk
            if(addr == 0){
                return 0;
            }
            ip->addrs[bn] = addr;
        }

        return addr;
    }

    bn -= NDIRECT;

    if(bn < NINDIRECT){
        /*
        if there is no indirect addr block i.e block number 13th then creates
        a indirect block
        */
        if((addr = ip->addrs[NDIRECT]) == 0 ){
            addr = balloc(ip->dev);
            if(addr == 0){
                return 0;
            }
            ip->addrs[NDIRECT] = addr;
        }

        bp = bread(ip->dev, addr);

        a = (uint *)bp->data;

        /*
        if in 13th block there is no address for bn then create a new block
        */
        if((addr = a[bn]) == 0){
            addr = balloc(ip->dev);
            if(addr){
                a[bn] = addr;
                log_write(bp);
            }
        }

        brelse(bp);
        return addr;
    }

    panic("bmap: out of range");

}



/*
summary:
*/
void iinit(){
    int i = 0;

    initlock(&itable.lock, "itable");

    for(i = 0; i < NINODE; i++){
        initsleeplock(&itable.inode[i].lock, "inode");
    }
}

static struct inode *iget(uint dev, uint inum);


struct inode *idup(struct inode *ip){
    acquire(&itable.lock);

    ip->ref++;

    release(&itable.lock);

    return ip;
}



/*
summary:
this function is just to acquire the lock of the inode. and if inode does not have the disk
dinode data then we copies the data from the disk to the buffer then to the inode(RAM).
*/
void ilock(struct inode *ip){
    struct buf *bp;
    struct dinode *dip;

    if(ip == 0 || ip->ref < 1){
        panic("ilock");
    }

    acquiresleep(&ip->lock);

    /*
    if inode has not been copied in the ram from the disk then it will first read the disk
    block and cached it in the buffer then copied the values of the dinode into the inode.
    */
    if(ip->valid == 0){
        // here we are getting the buffer which cached the disk block were that inode is stored
        bp = bread(ip->dev, IBLOCK(ip->inum, sb));

        // inum % ipb tells the position of the requried inode in that data block.
        dip = (struct dinode *)bp->data + ip->inum % IPB;

        ip->type = dip->type;
        ip->major = dip->major;
        ip->minor = dip->minor;
        ip->nlink = dip->nlink;
        ip->size = dip->size;

        memmove(ip->addrs, dip->addrs, sizeof(ip->addrs));

        brelse(bp);

        ip->valid = 1;

        if(ip->type == 0){
            panic("ilock: no type");
        }
    }
}

// unlock the given inode
void iunlock(struct inode *ip){
    if(ip == 0 || !holdingsleep(&ip->lock) || ip->ref < 1){
        panic("iunlock");
    }

    releasesleep(&ip->lock);
}

/*
summary:
it traverse the addrs array in which block numbers are stored, and mark those blocks
empty by the help of bfree function.
*/
void itrunc(struct inode *ip){
    int i,j;

    struct buf *bp;

    uint *a;

    for(i = 0; i<NDIRECT; i++){
        if(ip->addrs[i]){
            bfree(ip->dev, ip->addrs[i]);
            ip->addrs[i]=0;
        }
    }

    if(ip->addrs[NDIRECT]){
        bp = bread(ip->dev, ip->addrs[NDIRECT]);
        a = (uint *)bp->data;
        for (j=0; j<NINDIRECT; j++){
            if(a[j]){
                bfree(ip->dev, a[j]);
            }
        }

        brelse(bp);
        bfree(ip->dev, ip->addrs[NDIRECT]);
        ip->addrs[NDIRECT] = 0;
    }

    ip->size = 0;

    iupdate(ip);
}

/*
summary:
here if we modified the in memory inode then we are copying those changes in the dinode(disk)
It should be run aftre every change
 
*/
void iupdate(struct inode *ip){
    struct buf *bp;
    struct dinode *dip;

    bp = bread(ip->dev, IBLOCK(ip->inum, sb));

    dip = (struct dinode *)bp->data + ip->inum % IPB;

    dip->type = ip->type;
    dip->major = ip->major;
    dip->minor = ip->minor;
    dip->nlink = ip->nlink;
    dip->size = ip->size;

    memmove(dip->addrs, ip->addrs, sizeof(ip->addrs));

    log_write(bp);

    brelse(bp);
}

/*
summary:
this function free the dinode from the disk. and type = 0 means dinode is free.
*/
static void ifree(uint dev, uint inum){
    struct buf *bp = bread(dev, IBLOCK(inum, sb));
    struct dinode *dip = (struct dinode *)bp->data + inum % IPB;

    dip->type = 0;

    log_write(bp);

    brelse(bp);
}

/*
summary: iput means putting back inode, so here we just decreasing the reference count
of the in memory inode, ,means we have used the inode and now we are putting it back.

and if it is last reference and nlink is also 0 then we are freeing the inode means
removing the dinode from the disk because nlink is 0 so no files is connected to that
dinode.
*/
void iput(struct inode *ip){
    acquire(&itable.lock);

    int last = (ip->ref == 1 && ip->valid && ip->nlink == 0);
    uint dev = ip->dev, inum = ip->inum;

    if(last){
        acquiresleep(&ip->lock);
        release(&itable.lock);

        itrunc(ip);

        ip->valid = 0;

        releasesleep(&ip->lock);

        acquire(&itable.lock);
    }

    ip->ref--;

    release(&itable.lock);

    if(last){
        ifree(dev,inum);
    }

}

void iunlockput(struct inode *ip){
    iunlock(ip);
    iput(ip);   
}

/*
summary:
here we are finding orphaned inode, orphaned inode is one which has 0 nlinks
and then releasing that inode using the iput function.

some times files linked to the inodes get deleted by dinode is not released so for that
there is ireclaim
*/
void ireclaim(int dev){
    for(int inum =1; inum < sb.ninodes; inum++){
        struct inode *ip = 0;

        // buffer of disk block where that inode is stored
        struct buf *bp = bread(dev, IBLOCK(inum, sb));

        // from that block getting ith dinode
        struct dinode *dip = (struct dinode *)bp->data + inum % IPB;

        if(dip->type != 0 && dip->nlink == 0){
            printk("ireclaim: orphaned inode %d\n", inum);
            ip = iget(dev,inum);
        }

        brelse(bp);

        if(ip){
            begin_op();
            ilock(ip);
            iunlock(ip);
            iput(ip);
            end_op();
        }
    }
}

void stati(struct inode *ip, struct stat *st){
    st->dev = ip->dev;
    st->ino = ip->inum;
    st->type = ip->type;
    st->nlink = ip->nlink;
    st->size = ip->size;
}

/*
summary: 
it copy the n bytes form the file starting off offset
*/
int readi(struct inode *ip, int user_dst, uint64 dst, uint off, uint n){
    // tot = number of bytes read so far
    // m = number of bytes to read in this iteration
    // n = number of bytes to read
    // off = offset, from which byte to start reading
    uint tot, m;

    struct buf *bp;

    /*
    here we are checking two things:
    1) if file size is let say 1000 bytes but off is 1200 bytes then starting is outside 
    the file so return 0
    2) if off + n < off, here let say uint is 8 bits then 250 + 8 is 4 so to prevent this type of things
    */
    if(off > ip->size || off + n < off){
        return 0;
    }

    /*
    here let say offset = 800 bytes and n = 500 bytes and size = 1000 bytes
    then we decrease the n to 200 bytes because file size is only 1000 bytes
    */
    if(off + n > ip->size){
        n = ip->size - off;
    }

    for(tot = 0; tot < n; tot += m, off += m, dst += m){
        // get the block number in which that part of the file is store
        int addr = bmap(ip, off / BSIZE);

        if(addr == 0){
            break;
        }

        // get that block buffer
        bp = bread(ip->dev, addr);

        /*
        finding the minimum, to calculate how much to read in this interation
        */
        m = min(n - tot, BSIZE - off % BSIZE);

        // copy the data from src to dst
        if(either_copyout(user_dst, dst, bp->data + (off % BSIZE), m) == -1){
            // if we can not copy then run break return -1
            brelse(bp);
            tot = -1;
            break;
        }
        brelse(bp);
    }

    return tot;
}


/*
summary:
ip = inode of file
user_src = src is user-space or kernel-space
src = buffer containing data to write
off = offset inside the file
n = number of bytes to write

to write n bytes in a file. we first need block number in which we have to write then we take the buffer
of that block and then write in that buf and then we commit changes into the real block.
*/
int writei(struct inode *ip, int user_src, uint64 src, uint off, uint n){
    struct buf *bp;
    uint tot, m;

    // for appending in file off == ip->size
    // to avoid holes in files
    if(off > ip->size || off + n < off){
        return -1;
    }

    if(off + n > MAXFILE * BSIZE){
        return -1;
    }

    for(tot = 0; tot < n; tot +=m, off +=m, src += m){
        uint addr = bmap(ip, off / BSIZE );

        if(addr == 0){
            break;
        }

        bp = bread(ip->dev, addr);

        m = min(n - tot, BSIZE - off % BSIZE);
        
        /*
        here we are copying the data from user or kerenl to kernel because buffer is in kernel
        memory, so we are using either_copyin.
        */
        if(either_copyin(bp->data + (off % BSIZE),user_src, src, m) == -1){
            // might have partially updated the block so we need to log it.
            log_write(bp);
            brelse(bp);
            break;
        }

        log_write(bp);
        brelse(bp);
    }

    //  increasing the file size in inode
    if(off > ip->size){
        ip->size = off;
    }


    // saving the changes of inode into dinode.
    iupdate(ip);

    return tot;
}

/*
summary:
poff = pointer to offset

it is searching the file in the directory and returning that files inode.
*/
struct inode *dirlookup(struct inode *dp, char *name, uint *poff){
    if(dp->type != T_DIR){
        panic("dirlookup not DIR");
    }

    uint off, inum;
    struct dirent de;

    for(off = 0; off < dp->size; off += sizeof(de)){
        // dp is the inode of directory and here we are copying one directory entry
        // into de from that directory file
        if(readi(dp, 0, (uint64)&de, off, sizeof(de)) != sizeof(de)){
            panic("dirlookup read");
        }

        if(de.inum == 0){
            continue;
        }

        /*
        checking whether file name and name of file in directory if yes then
        return the inode of that file

        also set the byte offset of that file equal to *poff
        */
        if(namecmp(name, de.name) == 0){
            if(poff){
                *poff = off;
            }
            inum = de.inum;
            return iget(dp->dev, inum);
        }
    }

    return 0;
}

/*
summary: it enters the new file entry in the directory inode and dinode

for this first we have to check that is there any file of that name in tha folder or not. then 
we find the empty entry space and then enter the file in the directory's inode and dinode.
*/
int dirlink(struct inode *dp, char *name, uint inum){
    int off;
    struct dirent de;
    struct inode *ip;

    // check there is a file of that name or not already present in folder
    if((ip = dirlookup(dp, name, 0)) != 0){
        iput(ip);
        return -1;
    }

    // look for an empty dirent.
    for(off = 0; off < dp->size; off += sizeof(de)) {
        if(readi(dp, 0, (uint64)&de, off, sizeof(de)) != sizeof(de)){
            panic("dirlink read");
        }
        if(de.inum == 0){
            break;
        }
    }

    // enter the name and inum in the dirent
    strncpy(de.name, name, DIRSIZ);
    de.inum = inum;

    // writing the changes into disk
    if(writei(dp, 0, (uint64)&de, off, sizeof(de)) != sizeof(de)){
        return -1;
    }

    return 0;

}


/*
summary:
skipelem = skip element
it is used to extract the path element from the path and return the remaining path

for example /usr/bin/ls
then path elements are the usr, bin, ls

then we extract the first path element and stores it in the name, so name = usr

and return the remaing path = bin/ls

*/
static char *skipelem(char *path, char *name){
    char *s;
    int len;

    while(*path == '/'){
        path++;
    }

    if(*path == 0){
        return 0;
    }

    s = path;
    
    while(*path != '/' && *path != 0){
        path++;
    }

    len = path - s;

    if(len>=DIRSIZ){
        memmove(name, s, DIRSIZ);
    }
    else{
        memmove(name, s, len);
        name[len] = 0;
    }

    while(*path == '/'){
        path++;
    }

    return path;
}


// name comparison
int namecmp(const char *s, const char *t){
    return strncmp(s, t, DIRSIZ);
}

/*
summary:
*/
static struct inode *namex(char *path, int nameiparent, char *name){
    struct inode *ip, *next;

    /*
    there can two type of paths: /a/b/c or a/b/c
    if there is / in the starting then it means path is from root / and if
    ther is no / in the starting then in means <current working dir>/path

    so here we are storing the inode of the starting folder in ip
    */
    if(*path == '/'){
        ip = iget(ROOTDEV, ROOTINO);
    }
    else{
        ip = idup(myproc()->cwd);
    }


    /*
    here in path a/b/c or /a/b/c then we are one by one we are traversing the path
    and at last return the inode of the last or second last folder's inode
    */
    while((path = skipelem(path, name)) != 0){
        ilock(ip);

        if(ip->type != T_DIR){
            iunlockput(ip);
            return 0;
        }

        if(ip->nlink == 0){
            iunlockput(ip);
            return 0;
        }

        /*
        path is like this a/b/c or /a/b/c
        now nameiparent means give inode of parent folder means inode of b
        so if nameiparent is true then gives inode of parent else give inode of "c"
        */
        if(nameiparent && *path == '\0'){
            iunlock(ip);
            return ip;
        }

        /*
        here we are looking the inner directory and storing of inode of inner dir
        e.g. a/b/c then next stores the inode of b if ip is inode of a.
        */
        if((next = dirlookup(ip, name, 0)) == 0){
            iunlockput(ip);
            return 0;
        }

        iunlockput(ip);
        ip = next;
    }

    /*
    this will run if there is no parent like "/" or "" (empty path)
    */
    if(nameiparent){
        iput(ip);
        return 0;
    }

    return ip;
}

struct inode *namei(char *path){
    char name[DIRSIZ];

    return namex(path, 0, name);

}

struct inode *nameiparent(char *path, char *name){
    return namex(path, 1, name);
}