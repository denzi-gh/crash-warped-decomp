#ifndef PSYQ_H
#define PSYQ_H

#include "common.h"

typedef u32 size_t;

typedef struct {
    s16 x;
    s16 y;
    s16 w;
    s16 h;
} RECT;

typedef struct {
    u8 minute;
    u8 second;
    u8 sector;
    u8 track;
} CdlLOC;

#define CdlSetloc 0x02
#define CdlSeekL 0x15
#define CdlModeSpeed 0x80
#define CdlComplete 0x02
#define CdlDiskError 0x05

#define SPU_TRANSFER_PEEK 0
#define SPU_TRANSFER_WAIT 1

void *malloc(size_t size);
void *realloc(void *block, size_t size);
void free(void *block);
int printf(const char *format, ...);
char *strcpy(char *destination, const char *source);
int strncmp(const char *first, const char *second, size_t length);
int close(int file);

CdlLOC *CdIntToPos(int sector, CdlLOC *position);
int CdControl(u8 command, u8 *parameters, u8 *result);
int CdControlF(u8 command, u8 *parameters);
int CdRead(int sectors, u32 *buffer, int mode);
int CdReadSync(int mode, u8 *result);
int CdSync(int mode, u8 *result);
int CdDataSync(int mode);

u32 SpuSetTransferStartAddr(u32 address);
s32 SpuIsTransferCompleted(s32 flag);

#endif
