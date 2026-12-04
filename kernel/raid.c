//
// Created by os on 1/20/25.
//
#include "types.h"
#include "memlayout.h"
#include "param.h"
#include "riscv.h"
#include "defs.h"
#include "fs.h"
#include "raid.h"
#include "spinlock.h"
#include "sleeplock.h"





static void* raid_descriptor = 0;
raid_function_table* functions = 0;
//static char *strings[7] = {"RDISK1","RDISK2","RDISK3","RDISK4","RDISK5","RDISK6","RDISK7"};
struct sleeplock lock;
//sve ove fje ispod ne zaboraviti da dodam u defs.h

int faulty_precheckAll(int disknumToSkip,int disks){
	int faultydisks = 0;
	raid_info* inf = kalloc();
	for(int i = 1; i < disks+1; i++){
		//if(inf->faulty && i == parityDisk){(*writeParityFaulty) = 1;}
		if(i == disknumToSkip){continue;}
		read_block(i,0,(uchar*)inf);
		if(inf->magicNumber != MAGIC_NUMBER || inf->faulty){faultydisks++;break;}
	}
	kfree(inf);
 	return faultydisks;
}

void xorblock(uchar* src1, uchar* src2, int size){ // src1 = src1 ^ src2
  uchar* cursor1 = src1;
  uchar* cursor2 = src2;
  for(int i = 0; i < size; i++){
    *cursor1 ^= *cursor2;
    cursor1++;
    cursor2++;
  }
}

int RWreconstructStripe(int disknum, int stripeblk, int disks,int parityDisk ,int operation,uchar* src1, uchar* src2){ //operation 0 = read, 1 = write
	int subjectedDisk = (operation) ? disknum : parityDisk;
	int faultydisks = faulty_precheckAll(disknum, disks);
	if(faultydisks >= 1){ return -1;}
    for(int i = 1; i < disks+1; i++){
		if(i == subjectedDisk){continue;}
		if(i == parityDisk && operation){continue;}
		read_block(i,stripeblk,src2);
		xorblock(src1,src2,BSIZE);
	}
	if(operation) write_block(parityDisk,stripeblk,src1);

	return 0;
}

int read_raid0(int blkn,uchar* dat){
  if(raid_descriptor == 0 || blkn + ((raid0_info*) raid_descriptor)->raidDisks> BLKCNT_PER_DISK * ((raid0_info*) raid_descriptor)->raidDisks){printf("invalid\n");return -1;}
  int disknum = ((blkn + ((raid0_info*) raid_descriptor)->raidDisks ) % ((raid0_info*) raid_descriptor)->raidDisks) + 1;
  int blknum_real = ((blkn + ((raid0_info*) raid_descriptor)->raidDisks) / ((raid0_info*) raid_descriptor)->raidDisks);

	lockD(disknum);

  raid_info* inf = kalloc();
  read_block(disknum,0,(uchar*)inf);
  if(inf->magicNumber != MAGIC_NUMBER || inf->faulty){kfree(inf);unlockD(disknum);return -2;}
  read_block(disknum,blknum_real,dat);
	unlockD(disknum);
  kfree(inf);
  return 0;
}

int write_raid0(int blkn,uchar* dat){
  if(raid_descriptor == 0 || blkn + ((raid0_info*) raid_descriptor)->raidDisks > BLKCNT_PER_DISK * ((raid0_info*) raid_descriptor)->raidDisks){printf("invalid\n");return -1;}

  int disknum = (blkn % ((raid0_info*) raid_descriptor)->raidDisks) + 1;
  int blknum_real = ((blkn + ((raid0_info*) raid_descriptor)->raidDisks) / ((raid0_info*) raid_descriptor)->raidDisks);
	lockD(disknum);
  raid_info* inf = kalloc();
  read_block(disknum,0,(uchar*)inf);
  if(inf->magicNumber != MAGIC_NUMBER || inf->faulty){kfree(inf);unlockD(disknum);return -2;}

  write_block(disknum,blknum_real,dat);
	unlockD(disknum);
  kfree(inf);
  return 0;
}

int info_raid0(uint* blkn, uint* blks, uint* diskn){
  	if(raid_descriptor == 0){return -1;}

	(*blkn) =  (BLKCNT_PER_DISK - 1) * ((raid0_info*) raid_descriptor)->raidDisks;
    (*blks) = BSIZE;
    (*diskn) = ((raid0_info*) raid_descriptor)->raidDisks;
    return 0;
}

int read_raid1(int blkn,uchar* dat){
  if(raid_descriptor == 0 || blkn + 1> BLKCNT_PER_DISK * ((raid1_info*) raid_descriptor)->diskCnt){printf("invalid\n");return -1;}

  int disknum = ((blkn + 1) / BLKCNT_PER_DISK) + 1;
  int blknum_real = ((blkn + 1) - ((disknum - 1) * (BLKCNT_PER_DISK)));
  if(blknum_real % BLKCNT_PER_DISK == 0){
  blknum_real++;
  }
	lockD(disknum);
  raid_info* inf = kalloc();
  read_block(disknum,0,(uchar*)inf);
  if(inf->magicNumber != MAGIC_NUMBER || inf->faulty){
	unlockD(disknum);
    disknum += ((raid1_info*) raid_descriptor)->diskCnt;
	lockD(disknum);
    read_block(disknum,0,(uchar*)inf);
    if(inf->magicNumber != MAGIC_NUMBER || inf->faulty){kfree(inf);unlockD(disknum);return -2;}
  }
  unlockD(disknum);
  read_block(disknum,blknum_real,dat);
  kfree(inf);
  return 0;
}

int write_raid1(int blkn,uchar* dat){
  if(raid_descriptor == 0 || blkn + 1> BLKCNT_PER_DISK * ((raid1_info*) raid_descriptor)->diskCnt){printf("invalid\n");return -1;}

  //int disknum = (blkn / BLKCNT_PER_DISK) + 1;
  //int blknum_real = ((blkn + ((raid1_info*) raid_descriptor)->diskCnt) - ((disknum - 1) * (BLKCNT_PER_DISK)));
  int disknum = ((blkn + 1) / BLKCNT_PER_DISK) + 1;
  int blknum_real = ((blkn + 1) - ((disknum - 1) * (BLKCNT_PER_DISK)));
  if(blknum_real % BLKCNT_PER_DISK == 0){
    blknum_real++;
  }
  lockD(disknum);

  raid_info* inf = kalloc();
  read_block(disknum,0,(uchar*)inf);
  if(inf->magicNumber != MAGIC_NUMBER || inf->faulty){
	unlockD(disknum);
    disknum += ((raid1_info*) raid_descriptor)->diskCnt;
	lockD(disknum);
    read_block(disknum,0,(uchar*)inf);
    if(inf->magicNumber != MAGIC_NUMBER || inf->faulty){kfree(inf);unlockD(disknum);return -2;}
    write_block(disknum,blknum_real,dat);
  }else{
	write_block(disknum + ((raid1_info*) raid_descriptor)->diskCnt,blknum_real,dat);
  	write_block(disknum,blknum_real,dat);
  }
  unlockD(disknum);
  kfree(inf);
  return 0;
}

int info_raid1(uint* blkn, uint* blks, uint* diskn){
  if(raid_descriptor == 0){return -1;}

  (*blkn) =  (BLKCNT_PER_DISK - 1) * ((raid1_info*) raid_descriptor)->diskCnt;
  (*blks) = BSIZE;
  (*diskn) = ((raid1_info*) raid_descriptor)->diskCnt;
  return 0;
}

int read_raid_0_1(int blkn, uchar* dat){
  if(raid_descriptor == 0 || blkn + ((raid0_1_info*) raid_descriptor)->diskCnt > BLKCNT_PER_DISK * ((raid0_1_info*) raid_descriptor)->diskCnt){printf("invalid\n");return -1;}

  int disknum = (blkn % ((raid0_1_info*) raid_descriptor)->diskCnt) + 1;
  int blknum_real = ((blkn + ((raid0_1_info*) raid_descriptor)->diskCnt) / ((raid0_1_info*) raid_descriptor)->diskCnt);

  lockD(disknum);

  raid_info* inf = kalloc();
  read_block(disknum,0,(uchar*)inf);
  if(inf->faulty){
	unlockD(disknum);
    disknum += ((raid0_1_info*) raid_descriptor)->diskCnt;
	lockD(disknum);
    read_block(disknum,0,(uchar*)inf);
    if(inf->magicNumber != MAGIC_NUMBER || inf->faulty){kfree(inf);unlockD(disknum);return -2;}
  } //prebaci se na disk kopije, ako je i on kvaran - onda greska
  unlockD(disknum);
  read_block(disknum,blknum_real,dat);
  kfree(inf);
  return 0;
}

int write_raid_0_1(int blkn, uchar* dat){
  if(raid_descriptor == 0 || blkn + ((raid0_1_info*) raid_descriptor)->diskCnt> BLKCNT_PER_DISK * ((raid0_1_info*) raid_descriptor)->diskCnt){printf("invalid\n");return -1;}

  int disknum = (blkn % ((raid0_1_info*) raid_descriptor)->diskCnt) + 1;
  int blknum_real = ((blkn + ((raid0_1_info*) raid_descriptor)->diskCnt) / ((raid0_1_info*) raid_descriptor)->diskCnt);

  lockD(disknum);

  raid_info* inf = kalloc();
  read_block(disknum,0,(uchar*)inf);
  if(inf->faulty){
	unlockD(disknum);
    disknum += ((raid0_1_info*) raid_descriptor)->diskCnt;
	lockD(disknum);
    read_block(disknum,0,(uchar*)inf);
    if(inf->magicNumber != MAGIC_NUMBER || inf->faulty){kfree(inf);unlockD(disknum);return -2;}
    write_block(disknum,blknum_real,dat);
  }else{
    write_block(disknum + ((raid0_1_info*) raid_descriptor)->diskCnt,blknum_real,dat);
    write_block(disknum,blknum_real,dat);
  } //prebaci se na disk kopije, ako je i on kvaran - onda greska
  unlockD(disknum);
  kfree(inf);
  return 0;
}

int info_raid_0_1(uint* blkn, uint* blks, uint* diskn){
  if(raid_descriptor == 0){return -1;}

  (*blkn) =  (BLKCNT_PER_DISK - 1) * ((raid0_1_info*) raid_descriptor)->diskCnt;
  (*blks) = BSIZE;
  (*diskn) = ((raid0_1_info*) raid_descriptor)->diskCnt;
  return 0;

}

int read_raid4(int blkn, uchar* dat){
  if(raid_descriptor == 0 || blkn + 1 + ((raid4_info*) raid_descriptor)->raidDisks > BLKCNT_PER_DISK * ((raid4_info*) raid_descriptor)->raidDisks){printf("invalid\n");return -1;}

  int disknum = ((blkn + 1 + ((raid4_info*) raid_descriptor)->raidDisks) % ((raid4_info*) raid_descriptor)->raidDisks) + 1;
  int blknum_real = ((blkn + 1 + ((raid4_info*) raid_descriptor)->raidDisks) / ((raid4_info*) raid_descriptor)->raidDisks) + 1;

	lockAll();

  raid_info* inf = kalloc();
  uchar* src1 = kalloc();
  uchar* src2 = kalloc();
  read_block(disknum,0,(uchar*)inf);
  if(inf->magicNumber != MAGIC_NUMBER || inf->faulty){
  	int success = RWreconstructStripe(disknum, blknum_real, ((raid4_info*) raid_descriptor)->raidDisks + 1,((raid4_info*) raid_descriptor)->parity_disk,0,src1,src2);
    if(success != 0){
	unlockAll();
	kfree(inf);
  	kfree(src1);
  	kfree(src2);
	return -2;}
  	memmove(dat,src1,BSIZE);
  }else{
	read_block(disknum,blknum_real,dat);
  }
  unlockAll();
  kfree(inf);
  kfree(src1);
  kfree(src2);
  return 0;
}

int write_raid4(int blkn, uchar* dat){
  if(raid_descriptor == 0 || blkn + 1 + ((raid4_info*) raid_descriptor)->raidDisks > BLKCNT_PER_DISK * ((raid4_info*) raid_descriptor)->raidDisks){printf("invalid\n");return -1;}

  int disknum = ((blkn + 1 + ((raid4_info*) raid_descriptor)->raidDisks ) % ((raid4_info*) raid_descriptor)->raidDisks) + 1;
  int blknum_real = ((blkn + 1 + ((raid4_info*) raid_descriptor)->raidDisks) / ((raid4_info*) raid_descriptor)->raidDisks) + 1;

	lockAll();

  raid_info* inf = kalloc();
  read_block(disknum,0,(uchar*)inf);
  uchar* src1 = kalloc();
  uchar* src2 = kalloc();
  memmove(src1,dat,BSIZE);
  if(inf->magicNumber != MAGIC_NUMBER || inf->faulty){
  	int success = RWreconstructStripe(disknum, blknum_real, ((raid4_info*) raid_descriptor)->raidDisks + 1,((raid4_info*) raid_descriptor)->parity_disk,1,src1,src2);
    if(success != 0){
	unlockAll();
	kfree(inf);
  	kfree(src1);
  	kfree(src2);
	return -2;}
  }else{
	write_block(disknum,blknum_real,dat);
	int success = RWreconstructStripe(disknum, blknum_real, ((raid4_info*) raid_descriptor)->raidDisks + 1,((raid4_info*) raid_descriptor)->parity_disk,1,src1,src2);
    if(success != 0){
	unlockAll();
	kfree(inf);
  	kfree(src1);
  	kfree(src2);
	return -2;}
  }
  unlockAll();
  kfree(inf);
  kfree(src1);
  kfree(src2);
  return 0;
}

int info_raid4(uint* blkn, uint* blks, uint* diskn){
  if(raid_descriptor == 0){return -1;}
  (*blkn) =  (BLKCNT_PER_DISK - 1) * ((raid4_info*) raid_descriptor)->raidDisks;
  (*blks) = BSIZE;
  (*diskn) = ((raid4_info*) raid_descriptor)->raidDisks + 1;
  return 0;
}

int read_raid5(int blkn,uchar* dat){
  if(raid_descriptor == 0 || blkn + ((raid5_info*) raid_descriptor)->raidDisks - 1> BLKCNT_PER_DISK * ((raid5_info*) raid_descriptor)->raidDisks){printf("invalid\n");return -1;}


  int nonParityDisks = ((raid5_info*) raid_descriptor)->raidDisks - 1;
  int disknum_reduced = ((blkn + nonParityDisks) % nonParityDisks) + 1;
  int blknum_real = (blkn + nonParityDisks) / nonParityDisks;
  int parity_disk = (blknum_real % ((raid5_info*) raid_descriptor)->raidDisks) + 1;
  int disknum = (disknum_reduced >= parity_disk) ? disknum_reduced + 1: disknum_reduced;

	lockAll();

  raid_info* inf = kalloc();
  uchar* src1 = kalloc();
  uchar* src2 = kalloc();
  read_block(disknum,0,(uchar*)inf);
  if(inf->magicNumber != MAGIC_NUMBER || inf->faulty){
  	int success = RWreconstructStripe(disknum, blknum_real, ((raid5_info*) raid_descriptor)->raidDisks,parity_disk,0,src1,src2);
    if(success != 0){
	unlockAll();
	kfree(inf);
  	kfree(src1);
  	kfree(src2);
	return -2;}
  	memmove(dat,src1,BSIZE);
  }else{
	read_block(disknum,blknum_real,dat);
  }
  unlockAll();
  kfree(inf);
  kfree(src1);
  kfree(src2);
  return 0;
}

int write_raid5(int blkn,uchar* dat){
  if(raid_descriptor == 0 || blkn + ((raid5_info*) raid_descriptor)->raidDisks - 1 > BLKCNT_PER_DISK * ((raid5_info*) raid_descriptor)->raidDisks){printf("invalid\n");return -1;}

  int nonParityDisks = ((raid5_info*) raid_descriptor)->raidDisks - 1;
  int disknum_reduced = ((blkn + nonParityDisks) % nonParityDisks) + 1;
  int blknum_real = (blkn + nonParityDisks) / nonParityDisks;
  int parity_disk = (blknum_real % ((raid5_info*) raid_descriptor)->raidDisks) + 1;
  int disknum = (disknum_reduced >= parity_disk) ? disknum_reduced + 1: disknum_reduced;

  lockAll();
  raid_info* inf = kalloc();
  read_block(disknum,0,(uchar*)inf);
  uchar* src1 = kalloc();
  uchar* src2 = kalloc();
  memmove(src1,dat,BSIZE);
  if(inf->magicNumber != MAGIC_NUMBER || inf->faulty){
  	int success = RWreconstructStripe(disknum, blknum_real, ((raid5_info*) raid_descriptor)->raidDisks,parity_disk,1,src1,src2);
    if(success != 0){
	unlockAll();
	kfree(inf);
  	kfree(src1);
  	kfree(src2);
	return -2;}
  }else{
	write_block(disknum,blknum_real,dat);
	int success = RWreconstructStripe(disknum, blknum_real, ((raid5_info*) raid_descriptor)->raidDisks,parity_disk,1,src1,src2);
    if(success != 0){
	unlockAll();
	kfree(inf);
  	kfree(src1);
  	kfree(src2);
	return -2;}
  }
  unlockAll();
  kfree(inf);
  kfree(src1);
  kfree(src2);

  return 0;
}

int info_raid5(uint* blkn, uint* blks, uint* diskn){
  if(raid_descriptor == 0){return -1;}
  (*blkn) =  (BLKCNT_PER_DISK - 1) * (((raid5_info*) raid_descriptor)->raidDisks - 1);
  (*blks) = BSIZE;
  (*diskn) = ((raid5_info*) raid_descriptor)->raidDisks;
  return 0;
}

int disk_fail(int disknum){
  if(raid_descriptor == 0){return -1;}
    printf("disk_fail\n");
  lockD(disknum);
  raid_info* inf = kalloc();
  read_block(disknum,0,(uchar*)inf);

  if(inf->magicNumber != MAGIC_NUMBER && inf->faulty){
	unlockD(disknum);
    return -1;
  }

  inf->faulty = 1;
  write_block(disknum,0,(uchar*)inf);
  kfree(inf);
  unlockD(disknum);
  return 0;
}

int destrory_raid(){
  if(raid_descriptor == 0){return -1;}
  raid_descriptor = 0;
  for(int i = 1; i <= DISKS + 1; i++){
    write_block(i,0,0);
  }
  return 0;
}


int raid1_reconstruct(int disknum){
  int copydisk = disknum + ((raid1_info*) raid_descriptor)->diskCnt;
  raid_info* inf = kalloc();
  read_block(copydisk,0,(uchar*)inf);

  if(inf->magicNumber != MAGIC_NUMBER || inf->faulty){
    return -1;
  }
  void* src = inf;
  for(int i = 1; i < BLKCNT_PER_DISK; i++){
     read_block(copydisk,i,(uchar*)src);
     write_block(disknum,i,(uchar*)src);
  }
  kfree(src);
  return 0;
}

int raid4_reconstruct(int disknum){
  uchar* src1 = kalloc();
  uchar* src2 = kalloc();
//lockAll();
  for(int i = 1; i < BLKCNT_PER_DISK; i++){
	memset(src1,0,BSIZE);
	int success = RWreconstructStripe(disknum, i, ((raid4_info*) raid_descriptor)->raidDisks + 1,((raid4_info*) raid_descriptor)->parity_disk,0,src1,src2);
	if(success != 0){unlockAll();return -1;}
    //printf("kokolo\n");
	write_block(disknum,i,src1);
	}
//unlockAll();
  kfree(src1);
  kfree(src2);
  return 0;
}

int raid5_reconstruct(int disknum){
  uchar* src1 = kalloc();
  uchar* src2 = kalloc();
  int parity_disk = 0;
	//lockAll();
  for(int i = 1; i < BLKCNT_PER_DISK; i++){
	memset(src1,0,BSIZE);
    parity_disk = (i % ((raid5_info*) raid_descriptor)->raidDisks) + 1;
	int success = RWreconstructStripe(disknum, i, ((raid5_info*) raid_descriptor)->raidDisks,parity_disk,0,src1,src2);
	if(success != 0){unlockAll();return -1;}
	write_block(disknum,i,src1);
	}
//unlockAll();
  kfree(src1);
  kfree(src2);
 return 0;
}
int raid0_1_reconstruct(int disknum){
  int copydisk = disknum + ((raid0_1_info*) raid_descriptor)->diskCnt;
  raid_info* inf = kalloc();
  read_block(copydisk,0,(uchar*)inf);

  if(inf->magicNumber != MAGIC_NUMBER || inf->faulty){
    return -1;
  }
  void* src = inf;
  for(int i = 1; i < BLKCNT_PER_DISK; i++){
    read_block(copydisk,i,(uchar*)src);
    printf("kokolo\n");
    write_block(disknum,i,(uchar*)src);
  }
  kfree(src);
  return 0;
}

int disk_repair(int disknum){
  if(raid_descriptor == 0){return -1;}
  lockD(disknum);
  raid_info* inf = kalloc();
  read_block(disknum,0,(uchar*)inf);

  if(inf->magicNumber != MAGIC_NUMBER || !inf->faulty){
	unlockD(disknum);
    return -1;
  }

  inf->faulty = 0;
  write_block(disknum,0,(uchar*)inf);
  RAID_TYPE type = inf->type;
  int success = 0;
  switch(type){
    case RAID0:
	success = 1;
    break;
    case RAID1:
    //success = raid1_reconstruct(disknum);
    success = 1;
    break;
    case RAID4:
	//unlockD(disknum);
    //success = raid4_reconstruct(disknum);
	//lockD(disknum);
    success = 1;
    break;
    case RAID5:
	//unlockD(disknum);
    //success = raid5_reconstruct(disknum);
	//lockD(disknum);
    success = 1;
    break;
    case RAID0_1:
    //success = raid0_1_reconstruct(disknum);
    success = 1;
    break;
  }
  kfree(inf);
  unlockD(disknum);
  return success;
}

int raid_init_nonsyscall(RAID_TYPE tip) {
    printf("raid_init_nonsyscall\n");
  raid_info* diskInfo;
  diskInfo = (raid_info*) kalloc();
  uchar* test = ((uchar*) diskInfo);
  read_block(1,0,test);
  if(raid_descriptor == 0) {
	functions = kalloc();
    switch(tip) {
      case RAID0:
        if(DISKS < MIN_DISK_RAID0){return -1;}
        raid0_info* info0 = kalloc();
        info0->raidDisks = DISKS;
        raid_descriptor = info0;
        //---
		functions->read_raid = read_raid0;
 		functions->write_raid = write_raid0;
		functions->info_raid = info_raid0;
        break;
      case RAID1:
        if(DISKS < MIN_DISK_RAID1){return -1;}
        raid1_info* info1 = kalloc();
        info1->OG_diskStart = 1;
        info1->diskCnt = DISKS/2;
        info1->COPY_diskStart = (DISKS/2) + 1;
        raid_descriptor = info1;
		//---
		functions->read_raid = read_raid1;
		functions->write_raid = write_raid1;
		functions->info_raid = info_raid1;
        break;
      case RAID0_1:
        if(DISKS < MIN_DISK_RAID0_1){return -1;}
        raid0_1_info* info01 = kalloc();
        info01->OG_diskStart = 1;
        info01->diskCnt = DISKS/2;
        info01->COPY_diskStart = (DISKS/2) + 1;
        raid_descriptor = info01;
		//---
		functions->read_raid = read_raid_0_1;
		functions->write_raid = write_raid_0_1;
		functions->info_raid = info_raid_0_1;
        break;
      case RAID4:
        if(DISKS < MIN_DISK_RAID4){return -1;}
        raid4_info* info4 = kalloc();
        info4->raidDisks = DISKS - 1;
        info4->parity_disk = DISKS; //mozda malo redudantno al nema veze
        raid_descriptor = info4;
		//----
		functions->read_raid = read_raid4;
		functions->write_raid = write_raid4;
		functions->info_raid = info_raid4;
        break;
      case RAID5:
        if(DISKS < MIN_DISK_RAID5){return -1;}
        raid5_info* info5 = kalloc();
        info5->raidDisks = DISKS;
        raid_descriptor = info5;
		//----
		functions->read_raid = read_raid5;
		functions->write_raid = write_raid5;
		functions->info_raid = info_raid5;
        break;
      default:
        return -1;
    }
	functions->disk_failure = disk_fail;
	functions->repair_disk = disk_repair;
	functions->destroy_raid = destrory_raid;

	initsleeplock(&lock,"raidlock");
  }else{
    printf("Raid vec inicijalizovan u ovoj sesiji\n");

    return -2;
  }

  if(diskInfo->magicNumber != MAGIC_NUMBER) {
	diskInfo->magicNumber = MAGIC_NUMBER;
    diskInfo->type = tip;
    diskInfo->faulty = 0;
    for(int i = 1; i < DISKS+1; i++) {
    write_block(i,0,test);
 	}
    printf("Raid%d uspesno inicijalizovan! Ukupno ima %d raid diskova\n",diskInfo->type);


  }else{
    printf("Raid %d vec inicijalizovan na disku - clean da bi se reinicijalizovao\n",diskInfo->type);
	return -3;
  }

  return 0;
}

void lockD(int disknum){
	//acquire(&locks[disknum-1]);
	acquiresleep(&lock);
}

void unlockD(int disknum){
	//release(&locks[disknum-1]);
	releasesleep(&lock);
}

void lockAll(){
	for(int i = 0; i < DISKS; i++){
	//acquire(&locks[i]);
    }
	acquiresleep(&lock);
}

void unlockAll(){
	for(int i = 0; i < DISKS; i++){
		//release(&locks[i]);
	}
	releasesleep(&lock);
}
















