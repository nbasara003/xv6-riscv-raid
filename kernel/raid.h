//
// Created by os on 1/18/25.
//

#ifndef RAID_STRUCTURES_H
#define RAID_STRUCTURES_H

#define MAGIC_NUMBER 0x12344321
#define BLKCNT_PER_DISK ((DISK_CAPACITY * 1024 * 1024)/BSIZE - 1)
#define DISK_CAPACITY (256)

#define MIN_DISK_RAID0 2
#define MIN_DISK_RAID1 2
#define MIN_DISK_RAID0_1 4
#define MIN_DISK_RAID4 3
#define MIN_DISK_RAID5 3

typedef struct RaidFunc{
  //int (*init_raid)(void*);
  int (*read_raid)(int, uchar*);
  int (*write_raid)(int, uchar*);
  int (*info_raid)(uint*, uint*, uint*);
  int (*destroy_raid)();
  int (*repair_disk)(int);
  int (*disk_failure)(int);
}raid_function_table;

extern raid_function_table* functions;

typedef struct Raid_info {
    int magicNumber;
    RAID_TYPE type;
    int faulty;
}raid_info;

typedef struct Raid0{
  int raidDisks;
}raid0_info;

typedef struct Raid1{
  int OG_diskStart;
  int COPY_diskStart;
  int diskCnt; //broj diskova za originalne i alternativne (kopije) raid diskove
}raid1_info;

typedef struct Raid01{ //iako je isto kao za raid1, sada se podaci koriste u sklopu block striping-a
    int OG_diskStart;
    int COPY_diskStart;
    int diskCnt; //broj diskova za originalne i alternativne (kopije) raid diskove
}raid0_1_info;

typedef struct Raid4{
  int raidDisks; //bice DISKS - 1
  int parity_disk; //bice DISKS
}raid4_info;

typedef struct Raid5{
    int raidDisks; //bice DISKS - 1
}raid5_info;


#endif //RAID_STRUCTURES_H
