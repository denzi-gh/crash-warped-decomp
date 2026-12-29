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
    RECT clip;
    s16 ofs[2];
    RECT tw;
    u16 tpage;
    u8 dtd;
    u8 dfe;
    u8 isbg;
    u8 r0;
    u8 g0;
    u8 b0;
    u32 dr_env[16];
} DRAWENV;

typedef struct {
    RECT disp;
    RECT screen;
    u8 isinter;
    u8 isrgb24;
    u8 pad0;
    u8 pad1;
} DISPENV;

typedef struct {
    s16 m[3][3];
    s32 t[3];
} MATRIX;

typedef struct {
    u8 minute;
    u8 second;
    u8 sector;
    u8 track;
} CdlLOC;

#define CdlSetloc 0x02
#define CdlStop 0x08
#define CdlSeekL 0x15
#define CdlModeSpeed 0x80
#define CdlComplete 0x02
#define CdlDiskError 0x05

typedef struct DIRENTRY {
    char name[20];
    s32 attr;
    s32 size;
    struct DIRENTRY *next;
    s32 head;
    char system[4];
} DIRENTRY;

typedef struct {
    u8 prior;
    u8 mode;
    u8 vol;
    u8 pan;
    u8 center;
    u8 shift;
    u8 min;
    u8 max;
    u8 vibW;
    u8 vibT;
    u8 porW;
    u8 porT;
    u8 pbmin;
    u8 pbmax;
    u8 reserved1;
    u8 reserved2;
    u16 adsr1;
    u16 adsr2;
    s16 prog;
    s16 vag;
    s16 reserved[4];
} VagAtr;

#define O_RDONLY 1
#define O_WRONLY 2
#define O_CREAT 0x200

#define RCntCNT2 0xF2000002

#define SPU_TRANSFER_PEEK 0
#define SPU_TRANSFER_WAIT 1

void exit(int code);
void *malloc(size_t size);
void *realloc(void *block, size_t size);
void *calloc(size_t count, size_t size);
void free(void *block);
int printf(const char *format, ...);
int sprintf(char *buffer, const char *format, ...);
char *strcpy(char *destination, const char *source);
char *strcat(char *destination, const char *source);
size_t strlen(const char *text);
int strcmp(const char *first, const char *second);
int strncmp(const char *first, const char *second, size_t length);
void *memcpy(void *destination, const void *source, size_t size);
void *memset(void *destination, int value, size_t size);
void bzero(void *destination, size_t size);
int open(const char *path, int mode);
int close(int file);
int read(int file, void *buffer, int size);
int write(int file, const void *buffer, int size);
int format(const char *path);
DIRENTRY *nextfile(DIRENTRY *entry);
int TestEvent(int event);
int CloseEvent(int event);
int DisableEvent(int event);
int EnterCriticalSection(void);
void ExitCriticalSection(void);
int StopRCnt(u32 counter);
int StopCallback(void);
int VSyncCallback(void (*callback)(void));
int VSync(int mode);
void _96_init(void);
void _96_remove(void);
int LoadExec(const char *path, u32 stack, u32 stackSize);

void AddPrim(void *ordering, void *primitive);
DRAWENV *SetDefDrawEnv(DRAWENV *drawing, int x, int y, int width, int height);

void StopCARD(void);
int _card_info(int channel);
int _card_load(int channel);
int _card_clear(int channel);
int _card_read(int channel, int block, u8 *buffer);
int _card_write(int channel, int block, u8 *buffer);
void _new_card(void);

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
