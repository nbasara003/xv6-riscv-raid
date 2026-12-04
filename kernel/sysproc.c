#include "types.h"
#include "riscv.h"
#include "defs.h"
#include "param.h"
#include "memlayout.h"
#include "spinlock.h"
#include "proc.h"
#include "raid.h"
//extern raid_function_table* functions;

uint64
sys_exit(void)
{
  int n;
  argint(0, &n);
  exit(n);
  return 0;  // not reached
}

uint64
sys_getpid(void)
{
  return myproc()->pid;
}

uint64
sys_fork(void)
{
  return fork();
}

uint64
sys_wait(void)
{
  uint64 p;
  argaddr(0, &p);
  return wait(p);
}

uint64
sys_sbrk(void)
{
  uint64 addr;
  int n;

  argint(0, &n);
  addr = myproc()->sz;
  if(growproc(n) < 0)
    return -1;
  return addr;
}

uint64
sys_sleep(void)
{
  int n;
  uint ticks0;

  argint(0, &n);
  acquire(&tickslock);
  ticks0 = ticks;
  while(ticks - ticks0 < n){
    if(killed(myproc())){
      release(&tickslock);
      return -1;
    }
    sleep(&ticks, &tickslock);
  }
  release(&tickslock);
  return 0;
}

uint64
sys_kill(void)
{
  int pid;

  argint(0, &pid);
  return kill(pid);
}

// return how many clock tick interrupts have occurred
// since start.
uint64
sys_uptime(void)
{
  uint xticks;

  acquire(&tickslock);
  xticks = ticks;
  release(&tickslock);
  return xticks;
}

uint64
sys_init_raid(void)
{
  int type = 0;
  argint(0, &type);
  uint64 retval = raid_init_nonsyscall(type);
  return retval;
}

uint64
sys_read_raid(void)
{
   int blkn;
  argint(0, &blkn);
  uint64 addr;
  argaddr(1, &addr);
  uchar* kernel_buf = kalloc();

  int retval = functions->read_raid(blkn, kernel_buf);
  if(retval == 0){
   memmove((void*)addr, kernel_buf, 1024);
  }
  kfree(kernel_buf);
  return retval;
}

uint64
sys_write_raid(void)
{
  int blkn;
  argint(0, &blkn);
  uint64 addr;
  argaddr(1, &addr);
  uchar* kernel_buf = kalloc();

  memmove(kernel_buf, (void*)addr, 1024);

  int retval = functions->write_raid(blkn, kernel_buf);
  kfree(kernel_buf);
  return retval;

}

uint64
sys_disk_fail_raid(void)
{
  int diskn;
  argint(0, &diskn);
  int retval = functions->disk_failure(diskn);
  return retval;
}

uint64
sys_disk_repaired_raid(void)
{
  int diskn;
  argint(0, &diskn);
  int retval = functions->repair_disk(diskn);
  return retval;
}

uint64
sys_info_raid(void)
{
  uint64 blkn;
  argaddr(0, &blkn);
  uint64 blks;
  argaddr(1, &blks);
  uint64 diskn;
  argaddr(2, &diskn);
  uint blknsmall = 0;
  uint blkssmall = 0;
  uint disknsmall = 0;
  printf("blkn %d dosao ovde\n",blkn);
  int retval = functions->info_raid(&blknsmall, &blkssmall, &disknsmall);
  blkn = blknsmall;
  blks = blkssmall;
  diskn = disknsmall;
  return retval;
}

uint64
sys_destroy_raid(void)
{
  int retval = functions->destroy_raid();
  return retval;
}