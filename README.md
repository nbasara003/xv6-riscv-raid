# RAID in xv6 (RISC-V)

Software RAID added to the [xv6-riscv](https://github.com/mit-pdos/xv6-riscv) teaching operating system. Several virtual disks are combined into one logical block device, which user programs reach through new system calls. The array keeps working when a disk fails and stays on disk across reboots.

This was the project for the *Operating Systems 2* course at the School of Electrical Engineering, University of Belgrade. The original assignment text, in Serbian, is in [`ASSIGNMENT_sr.txt`](ASSIGNMENT_sr.txt).

## Supported RAID levels

| Level | Layout | Min. disks | Survives one failed disk |
|---|---|---|---|
| **RAID 0** | Blocks striped across all disks | 2 | No |
| **RAID 1** | First half of the disks mirrored onto the second half | 2 | Yes, by reading from or writing to the mirror |
| **RAID 0+1** | Striped set mirrored onto a second striped set | 4 | Yes, through the mirror |
| **RAID 4** | Striping plus one dedicated XOR parity disk | 3 | Yes, by rebuilding the block from the parity stripe |
| **RAID 5** | Striping with parity rotated across the disks | 3 | Yes, by rebuilding the block from the parity stripe |

## System calls

```c
typedef enum {RAID0, RAID1, RAID0_1, RAID4, RAID5} RAID_TYPE;

int init_raid(RAID_TYPE raid);                      // create the array and write metadata to every disk
int read_raid(int blkn, uchar *data);               // read one logical block
int write_raid(int blkn, uchar *data);              // write one logical block
int disk_fail_raid(int diskn);                      // mark disk 1..7 as failed
int disk_repaired_raid(int diskn);                  // mark a failed disk as replaced
int info_raid(uint *blkn, uint *blks, uint *diskn); // usable blocks, block size, disk count
int destroy_raid();                                 // invalidate the array
```

## How it works (`kernel/raid.c`)

- **Metadata on disk**: block 0 of every RAID disk holds a header with a magic number, the RAID type and a *faulty* flag. The array therefore survives a reboot, and a failed disk is detected on every access.
- **Function table**: `init_raid` fills a table of function pointers (`read`, `write`, `info`, `disk_failure`, `repair_disk`, `destroy`) for the chosen level. The system calls then call through that table without needing to know the level.
- **Address mapping**: each level turns a logical block number into a disk number and a block on that disk. For RAID 5, the parity disk changes from stripe to stripe (`stripe % disks`).
- **Parity**: on RAID 4 and RAID 5, every write updates the stripe's parity block by XOR. A read from a failed disk XORs the remaining blocks of the stripe to rebuild the missing data.
- **Concurrency**: a kernel sleep-lock serializes RAID operations, so the system calls are safe to call from several processes at once.
- **Disk access**: built on the provided interrupt-driven virtio helpers `read_block` and `write_block` (`kernel/virtio_disk.c`).

Rebuild routines that copy a replaced disk's contents back (`raid1_reconstruct`, `raid4_reconstruct`, `raid5_reconstruct`) are in the code, but `disk_repaired_raid` currently only clears the faulty flag.

Other files changed: `kernel/syscall.{c,h}`, `kernel/sysproc.c`, `kernel/defs.h`, `kernel/main.c` (sets up the extra virtio disks), `user/user.h`, `user/usys.pl` and the `Makefile`.

## Build & run

Requires the `riscv64` GNU toolchain and `qemu-system-riscv64`.

```bash
make qemu DISKS=4 DISK_SIZE=256M   # creates disk_0.img ... disk_3.img on first run
```

Inside xv6, run the test program, which writes 512 blocks, fails disk 2, checks every block, repairs the disk and checks again:

```
$ javni_test
```

## License

xv6 is © MIT (Frans Kaashoek, Robert Morris, Russ Cox), MIT license. See [LICENSE](LICENSE).
