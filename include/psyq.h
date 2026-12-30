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
    s16 vx;
    s16 vy;
    s16 vz;
    s16 pad;
} SVECTOR;

typedef struct {
    u8 minute;
    u8 second;
    u8 sector;
    u8 track;
} CdlLOC;

#define getScratchAddr(offset) ((u32 *)(0x1F800000 + (offset) * 4))

#define PADLup 0x1000
#define PADLright 0x2000
#define PADLdown 0x4000
#define PADLleft 0x8000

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

typedef struct {
    s16 left;
    s16 right;
} SpuVolume;

typedef struct {
    u32 voice;
    u32 mask;
    SpuVolume volume;
    SpuVolume volmode;
    SpuVolume volumex;
    u16 pitch;
    u16 note;
    u16 sample_note;
    s16 envx;
    u32 addr;
    u32 loop_addr;
    s32 a_mode;
    s32 s_mode;
    s32 r_mode;
    u16 ar;
    u16 dr;
    u16 sr;
    u16 rr;
    u16 sl;
    u16 adsr1;
    u16 adsr2;
} SpuVoiceAttr;

typedef struct {
    SpuVolume volume;
    s32 reverb;
    s32 mix;
} SpuExtAttr;

typedef struct {
    u32 mask;
    SpuVolume mvol;
    SpuVolume mvolmode;
    SpuVolume mvolx;
    SpuExtAttr cd;
    SpuExtAttr ext;
} SpuCommonAttr;

typedef struct {
    u32 mask;
    s32 mode;
    SpuVolume depth;
    s32 delay;
    s32 feedback;
} SpuReverbAttr;

#define O_RDONLY 1
#define O_WRONLY 2
#define O_CREAT 0x200

#define RCntCNT2 0xF2000002

#define SPU_TRANSFER_PEEK 0
#define SPU_TRANSFER_WAIT 1
#define SPU_TRANSFER_BY_DMA 0
#define SPU_OFF 0
#define SPU_ON 1

#define SPU_VOICE_VOLL 0x0001
#define SPU_VOICE_VOLR 0x0002
#define SPU_VOICE_PITCH 0x0010
#define SPU_VOICE_WDSA 0x0080
#define SPU_VOICE_ADSR_AMODE 0x0100
#define SPU_VOICE_ADSR_SMODE 0x0200
#define SPU_VOICE_ADSR_RMODE 0x0400
#define SPU_VOICE_ADSR_AR 0x0800
#define SPU_VOICE_ADSR_DR 0x1000
#define SPU_VOICE_ADSR_SR 0x2000
#define SPU_VOICE_ADSR_RR 0x4000
#define SPU_VOICE_ADSR_SL 0x8000
#define SPU_VOICE_LINEARIncN 1
#define SPU_VOICE_LINEARDecN 3

#define SPU_COMMON_MVOLL 0x01
#define SPU_COMMON_MVOLR 0x02

#define SPU_REV_MODE 0x01
#define SPU_REV_DEPTHL 0x02
#define SPU_REV_DEPTHR 0x04
#define SPU_REV_MODE_OFF 0

#define SPU_MALLOC_RECSIZ 8

#define SS_TICK60 1
#define SS_SEQ_TABSIZ 172
#define SSPLAY_PLAY 1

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
MATRIX *MulMatrix(MATRIX *first, MATRIX *second);
MATRIX *ScaleMatrix(MATRIX *matrix, Vector *scale);
void SetRotMatrix(MATRIX *matrix);
s32 RotTransPers(SVECTOR *vector, s32 *screen, s32 *depth, s32 *flags);
void RotTrans(SVECTOR *vector, Vector *result, s32 *flags);

DRAWENV *SetDefDrawEnv(DRAWENV *drawing, int x, int y, int width, int height);

void StopCARD(void);
int _card_info(int channel);
int _card_load(int channel);
int _card_clear(int channel);
int _card_read(int channel, int block, u8 *buffer);
int _card_write(int channel, int block, u8 *buffer);
void _new_card(void);

int abs(int value);
CdlLOC *CdIntToPos(int sector, CdlLOC *position);
int CdControl(u8 command, u8 *parameters, u8 *result);
int CdControlF(u8 command, u8 *parameters);
int CdRead(int sectors, u32 *buffer, int mode);
int CdReadSync(int mode, u8 *result);
int CdSync(int mode, u8 *result);
int CdDataSync(int mode);

u32 SpuSetTransferStartAddr(u32 address);
s32 SpuIsTransferCompleted(s32 flag);
s32 SpuInitMalloc(s32 count, char *table);
s32 SpuSetTransferMode(s32 mode);
void SpuSetCommonAttr(SpuCommonAttr *attributes);
s32 SpuSetReverb(s32 isOn);
s32 SpuSetReverbModeParam(SpuReverbAttr *attributes);
void SpuSetKey(s32 isOn, u32 voices);
void SpuSetVoiceAttr(SpuVoiceAttr *attributes);
void SpuGetVoiceAttr(SpuVoiceAttr *attributes);

void SsSetTableSize(char *table, s16 seqCount, s16 songCount);
void SsSetTickMode(s32 mode);
void SsSetReservedVoice(u8 count);
void SsStart(void);
void SsEnd(void);
s16 SsVabFakeHead(u8 *head, s16 vab, u32 address);
s16 SsVabFakeBody(s16 vab);
void SsVabClose(s16 vab);
s16 SsSepOpen(u32 *data, s16 vab, s16 count);
void SsSepClose(s16 sep);
void SsSepPlay(s16 sep, s16 song, u8 mode, s16 repeats);
void SsSepPause(s16 sep, s16 song);
void SsSepReplay(s16 sep, s16 song);

#endif
