#include "level.h"
#include "objects.h"
#include "pages.h"
#include "psyq.h"
#include "sound.h"

#define MIN(a, b) ((a) < (b) ? (a) : (b))

#define ONE 0x1000
#define FIXED(number) ((number) << 8)

#define VOICE_COUNT 24
#define MAX_VOLUME 0x3FFF
#define SCALED_VOLUME(volume) ((volume) * MAX_VOLUME >> 8)
#define MIDI_VOLUME(volume) ((volume) >> 7)

#define NO_SOUND -99
#define SOUND_FAILED -14

#define CALLER ((Object *)1)
#define IS_ADDRESS(sound) ((sound) & 1)

#define FADE_TICKS 30
#define FAST_FADE 0x667
#define MUSIC_ENTRY_COUNT 7
#define SEQUENCE_COUNT 2

/* sounds of func_80033C54 */
enum {
    ALL_SOUNDS = -2,
    SOUNDS_OF_OBJECT = -1,
    NEXT_SOUND = 0
};

enum {
    SOURCE_NONE,
    SOURCE_DISC,
    SOURCE_PAGE,
    SOURCE_SOUND_PAGE
};

enum {
    MUSIC_OFF,
    MUSIC_STARTING,
    MUSIC_LOADING,
    MUSIC_PLAYING,
    MUSIC_FADING
};

enum {
    SEQUENCE_PLAY,
    SEQUENCE_STOP,
    SEQUENCE_PAUSE,
    SEQUENCE_REPLAY,
    SEQUENCE_VOLUME
};

typedef struct {
    u32 isStopped : 1;
    u32 isStoppedAfterSteps : 1;
    u32 isInSteps : 1;
    u32 isUsed : 1;
    u32 isDelayed : 1;
    u32 unk5 : 1;
    u32 changesVolume : 1;
    u32 changesPitch : 1;
    u32 unk8 : 1;
    u32 range : 4;
    u32 hasReverb : 1;
    u32 isDebugged : 1;
    u32 source : 3;
    u32 isWaiting : 1;
    u32 voice : 6;
    u32 unk25 : 7;
} SoundFlags;

typedef struct {
    SoundFlags flags;
    s32 unk04;
    Object *object;
    EntryReference reference;
    EntryReference follower;
    Page *page;
    u8 repeats;
    u8 priority;
    s16 volume;
    s16 delay;
    u16 pitch;
    Vector position;
    Vector objectPosition;
    s16 targetVolume;
    u16 targetPitch;
    s32 volumeSteps;
    s32 volumeStep;
    s32 pitchSteps;
    s32 pitchStep;
} Sound;

typedef struct {
    s32 id;
    Sound sound;
} Voice;

/* second item of a sound */
typedef struct {
    s32 count;
    u8 pairs[1];
} SoundLevels;

typedef struct {
    s16 index;
    s32 state;
    u8 unk08[8];
    s16 volumeLeft;
    s16 volumeRight;
} Sequence;

/* first item of the music */
typedef struct {
    u16 sequenceCount;
    EntryReference instruments;
    EntryReference unk08[MUSIC_ENTRY_COUNT];
} MusicHeader;

#define MUSIC_HEADER(entry) ((MusicHeader *)(entry)->items[0])

extern s32 D_80060888;
extern Voice D_8006C7D8[VOICE_COUNT];
extern char D_8006CF58[VOICE_COUNT];
extern Sound D_8006CF78;
extern Sequence D_8006CFC8[SEQUENCE_COUNT];
extern char D_8006CFF8[SS_SEQ_TABSIZ * SEQUENCE_COUNT];

s32 D_80060A00 = 30;
s32 D_80060A04 = 0;
s32 D_80060A08 = 0;
s16 D_80060A0C = 0;
EntryReference *D_80060A10 = NULL;
s32 D_80060A14 = -1;
s32 D_80060A18 = -1;
s32 D_80060A1C = 0;
s32 D_80060AE8;
SpuVolume D_80060AEC;
s16 D_80060AF0;
s16 D_80060AF2;
u32 D_80060AF8;
s16 D_80060AFC;
s16 D_80060AFE;
s16 D_80060B00;
s32 D_80060B04;
s32 D_80060B08;
char D_80060B10[SPU_MALLOC_RECSIZ];
s32 D_80060B18;
s16 D_80060B1C;
s16 D_80060B1E;

void func_80013E64(Page *page);
Page *func_8001418C(Entry *entry);
Entry *func_800142B4(EntryReference *reference, s32 flags, s32 users);
s32 func_8001440C(EntryReference *reference, s32 users);
Page *func_80015414(u32 name);
s32 func_800202CC(Vector *position, Vector *result, s32 unknown);
s32 func_80032160(s32 limit);
void func_80033280(s16 volume);
s32 func_80033C54(s32 id, u32 command, u32 *argument, Object *object);
void func_80034B00(s16 volume);
void func_80035078(EntryReference *reference);
void func_80035224(Sequence *sequence, s32 volumes, s32 index, s32 unknown);
void func_8003529C(s16 sep, s32 closeInstruments);
s32 func_800352FC(Sequence *sequence, s32 action, s32 value);
s32 func_8003AE90(s32 x, s32 z);
s32 func_8003C364(s32 angle);
void func_80051274(s32 isOn, u32 voices);
void func_80052F60(s16 sep, s16 song, s16 volume, s32 ticks);
void func_800531E8(s16 sep, s16 song, s16 volume, s32 ticks);
void func_800533C8(void);
void func_80056950(s16 sep, s16 song);
void func_80056DAC(s16 sep, s16 song, s16 left, s16 right);
void func_8005AA14(void);
void func_8005AA28(void);
long ratan2(long y, long x);

void func_80032FC8(s32 left, s32 right) {
    SpuCommonAttr attributes;

    attributes.mask = SPU_COMMON_MVOLL | SPU_COMMON_MVOLR;
    attributes.mvol.left = left * 129;
    attributes.mvol.right = left * 129;
    SpuSetCommonAttr(&attributes);
}

s32 func_80033000(void) {
    switch (D_80061030.unk014->levelNumber) {
    case 5:
    case 10:
    case 13:
    case 14:
    case 17:
    case 19:
    case 20:
    case 21:
    case 23:
    case 25:
    case 28:
    case 31:
    case 32:
    case 33:
    case 37:
    case 39:
        return 6;
    default:
        return 5;
    }
}

void func_80033050(void) {
    D_8006CF78.object = CALLER;
    D_8006CF78.repeats = 1;
    D_8006CF78.priority = 128;
    D_8006CF78.volume = MAX_VOLUME;
    D_8006CF78.follower.name = NAME_NONE;
    D_8006CF78.pitch = ONE;
    D_8006CF78.delay = 0;
    D_8006CF78.page = NULL;
    D_8006CF78.position.x = 0;
    D_8006CF78.position.y = 0;
    D_8006CF78.position.z = 0;
    D_8006CF78.flags.isStoppedAfterSteps = 0;
    D_8006CF78.flags.isStopped = 0;
    D_8006CF78.flags.isInSteps = 0;
    D_8006CF78.flags.isUsed = 0;
    D_8006CF78.flags.isDelayed = 0;
    D_8006CF78.flags.unk5 = 0;
    D_8006CF78.flags.changesVolume = 0;
    D_8006CF78.flags.changesPitch = 0;
    D_8006CF78.flags.unk8 = 0;
    D_8006CF78.flags.range = func_80033000();
    D_8006CF78.flags.hasReverb = 1;
    D_8006CF78.flags.isDebugged = 0;
    D_8006CF78.flags.source = SOURCE_NONE;
    D_8006CF78.flags.isWaiting = 0;
}

void func_8003314C(void) {
}

void func_80033154(s32 unknown) {
}

void func_8003315C(void) {
    SpuCommonAttr attributes;
    s32 i;

    D_80060A04 = 1;
    for (i = 0; i < VOICE_COUNT; i++) {
        D_8006C7D8[i].sound.flags.isUsed = 0;
    }
    func_800533C8();
    SsSetTableSize(D_8006CFF8, 1, SEQUENCE_COUNT);
    SpuInitMalloc(0, D_80060B10);
    attributes.mask = SPU_COMMON_MVOLL | SPU_COMMON_MVOLR;
    attributes.mvol.left = MAX_VOLUME;
    attributes.mvol.right = MAX_VOLUME;
    SpuSetCommonAttr(&attributes);
    SpuSetTransferMode(SPU_TRANSFER_BY_DMA);
    func_80033050();
    func_80033280(SCALED_VOLUME(D_80068E98.unk0E8));
    D_80060AFE = MAX_VOLUME;
    D_80060B00 = 0;
    func_80032FC8(127, 127);
    D_80060B08 = 0;
}

void func_80033238(void) {
    SpuReverbAttr attributes;

    if (D_80060A04) {
        attributes.mask = SPU_REV_MODE | SPU_REV_DEPTHL | SPU_REV_DEPTHR;
        attributes.mode = SPU_REV_MODE_OFF;
        attributes.depth.left = 0;
        attributes.depth.right = 0;
        SpuSetReverbModeParam(&attributes);
        SpuSetReverb(SPU_OFF);
        D_80060A04 = 0;
    }
}

void func_80033280(s16 volume) {
    D_80060AF0 = volume;
}

SpuVolume *func_8003328C(Sound *sound, Vector *position, s32 volume) {
    s32 range;
    s32 x;
    s32 z;
    s32 halfSquare;
    s32 direction;
    s32 cosine;
    s32 scaledVolume;
    s32 left;
    s32 right;

    range = sound ? sound->flags.range : 5;
    x = position->x >> (range + 6);
    z = (position->z - 0x4B000) >> (range + 6);
    halfSquare = func_8003AE90(x, z);
    if (halfSquare < 0x8000) {
        D_80060AEC.left = volume;
        D_80060AEC.right = volume;
    } else {
        direction = ratan2(z, x);
        cosine = func_8003C364(direction) + ONE;
        scaledVolume = (volume << 15) / halfSquare;
        if (D_80068E98.unk0E4) {
            left = right = scaledVolume;
        } else {
            left = (scaledVolume + scaledVolume * (2 * ONE - cosine)) >> 11;
            right = (scaledVolume + scaledVolume * cosine) >> 11;
        }
        if (left < volume) {
            D_80060AEC.left = left < 0 ? 0 : left;
        } else {
            D_80060AEC.left = volume;
        }
        if (right < volume) {
            D_80060AEC.right = right < 0 ? 0 : right;
        } else {
            D_80060AEC.right = volume;
        }
    }
    if (sound->flags.isDebugged) {
        printf("x:%d y:%d z:%d dist2:%d\ndir:%d cos:%d vol:%d svol:%d   %d/%d\n", x, z, 0, halfSquare,
               direction, cosine, volume, scaledVolume, D_80060AEC.left, D_80060AEC.right);
    }
    D_80060AEC.left = MIN(D_80060AEC.left, MAX_VOLUME);
    D_80060AEC.right = MIN(D_80060AEC.right, MAX_VOLUME);
    return &D_80060AEC;
}

void func_800334D0(Object *object) {
    Voice *voice;
    u32 volume;
    s32 i;

    if (object) {
        for (i = D_80060B04, voice = &D_8006C7D8[i]; i < VOICE_COUNT; i++, voice++) {
            if (voice->sound.flags.isUsed && voice->sound.object == object) {
                volume = 0;
                D_80060A00 = 60;
                func_80033C54(voice->id, COMMAND_STOP_AFTER_STEPS | SET_VOLUME, &volume, voice->sound.object);
                voice->sound.object = NULL;
                voice->sound.priority = 0;
            }
        }
    }
}

s32 func_8003359C(void) {
    SpuVoiceAttr attributes;
    Voice *voice;
    s32 quietest = MAX_VOLUME;
    s32 lowest = 255;
    s32 found;
    s32 volume;
    s32 i;

    for (found = D_80060B04, voice = &D_8006C7D8[found]; found < VOICE_COUNT; found++, voice++) {
        lowest = MIN(lowest, voice->sound.priority);
        if (!voice->sound.flags.isUsed) {
            return found;
        }
    }
    if (lowest > D_8006CF78.priority) {
        return -1;
    }
    found = -1;
    for (i = D_80060B04, voice = &D_8006C7D8[i]; i < VOICE_COUNT; i++, voice++) {
        if (voice->sound.priority == lowest) {
            attributes.voice = 1 << i;
            SpuGetVoiceAttr(&attributes);
            volume = ABS(attributes.volume.left) > ABS(attributes.volume.right) ? attributes.volume.left
                                                                               : attributes.volume.right;
            volume = ABS(volume);
            if (volume < quietest) {
                found = i;
                quietest = volume;
            }
        }
    }
    if (lowest == D_8006CF78.priority && quietest >= 0x800 && func_80032160(100) >= 50) {
        return -1;
    }
    return found;
}

s32 func_80033760(Sound *sound, EntryReference *reference, Object *object) {
    Page *page;
    Entry *entry;
    s32 address;

    page = func_80015414(reference->name & 1 ? reference->name : reference->place->name);
    sound->flags.source = SOURCE_NONE;
    sound->reference = *reference;
    sound->page = page;
    if (page) {
        address = 0;
        sound->flags.source = SOURCE_PAGE;
        sound->flags.isWaiting = 1;
    } else {
        entry = func_800142B4(reference, 0, 1);
        if (entry && IS_ERROR(entry)) {
            return SOUND_FAILED;
        }
        if (entry && IS_SOUND_ID(entry)) {
            address = SOUND_ADDRESS(entry);
        } else {
            address = 0;
            sound->flags.source = SOURCE_DISC;
            sound->flags.isWaiting = 1;
        }
    }
    return address;
}

s32 func_80033864(Object *object, s32 addressOrReference, s32 volume) {
    SpuVoiceAttr attributes;
    Vector position;
    Voice *voice;
    Object *owner;
    s32 index;
    s32 address;

    if (D_80068E98.unk0E8 && (D_80068E98.unk084 & 0x1000 || object->stateFlags & 0x40000)) {
        index = func_8003359C();
        if (index > 0) {
            voice = &D_8006C7D8[index];
            if (IS_ADDRESS(addressOrReference)) {
                address = addressOrReference & ~1;
            } else {
                address = func_80033760(&D_8006CF78, (EntryReference *)addressOrReference, object);
                if (address == SOUND_FAILED) {
                    func_80033050();
                    return NO_SOUND;
                }
                if (D_8006CF78.flags.source) {
                    D_8006CF78.flags.isWaiting = 1;
                }
            }
            voice->sound = D_8006CF78;
            voice->sound.volume = volume * D_80060AF0 >> 14;
            if (voice->sound.flags.changesVolume) {
                voice->sound.volumeStep = (voice->sound.targetVolume - voice->sound.volume) / voice->sound.volumeSteps;
            }
            if (voice->sound.object == CALLER) {
                voice->sound.object = object;
            }
            owner = voice->sound.object;
            if (owner) {
                voice->sound.objectPosition = owner->transform.position;
                func_800202CC(&owner->transform.position, &position, 1);
                voice->sound.position = position;
            }
            func_80033050();
            voice->sound.flags.voice = index;
            attributes.mask = SPU_VOICE_VOLL | SPU_VOICE_VOLR | SPU_VOICE_PITCH | SPU_VOICE_WDSA | SPU_VOICE_ADSR_AMODE
                | SPU_VOICE_ADSR_SMODE | SPU_VOICE_ADSR_RMODE | SPU_VOICE_ADSR_AR | SPU_VOICE_ADSR_DR
                | SPU_VOICE_ADSR_SR | SPU_VOICE_ADSR_RR | SPU_VOICE_ADSR_SL;
            attributes.voice = 1 << index;
            if (((voice->sound.object->unk120 & 0xFF) == 6 || (voice->sound.object->unk120 & 0xFF) == 7)
                || !voice->sound.flags.range) {
                attributes.volume.left = attributes.volume.right =
                    voice->sound.volume < MAX_VOLUME ? (voice->sound.volume < 0 ? 0 : voice->sound.volume) : MAX_VOLUME;
                voice->sound.flags.range = 0;
            } else {
                if (voice->sound.flags.isDebugged) {
                    printf("vol %d*%d = %d\n", volume, D_80060AF0, voice->sound.volume);
                }
                attributes.volume = *func_8003328C(&voice->sound, &voice->sound.position, voice->sound.volume);
            }
            attributes.pitch = voice->sound.pitch * D_80068E98.unk21C / ONE;
            attributes.addr = address;
            attributes.a_mode = SPU_VOICE_LINEARIncN;
            attributes.s_mode = SPU_VOICE_LINEARIncN;
            attributes.r_mode = SPU_VOICE_LINEARDecN;
            attributes.ar = 0;
            attributes.dr = 0;
            attributes.sr = 0;
            attributes.rr = 0;
            attributes.sl = 15;
            SpuSetVoiceAttr(&attributes);
            func_80051274(voice->sound.flags.hasReverb, attributes.voice);
            if (!voice->sound.flags.isDelayed && !voice->sound.flags.isWaiting) {
                SpuSetKey(SPU_ON, attributes.voice);
            }
            voice->id = ++D_80060AE8;
            voice->sound.flags.isUsed = 1;
            return voice->id;
        }
    }
    func_80033050();
    return NO_SOUND;
}

s32 func_80033C54(s32 id, u32 command, u32 *argument, Object *object) {
    SpuVoiceAttr attributes;
    Vector position;
    Vector viewPosition;
    Voice *voice;
    Sound *sound;
    Entry *entry;
    SoundLevels *levels;
    s32 tick;
    u8 pair;
    s32 i;

    if (!(D_80068E98.unk084 & 0x1000) && !(object->stateFlags & 0x40000)) {
        return 0;
    }
    if (id <= NO_SOUND) {
        return 0;
    }
    for (i = D_80060B04, voice = &D_8006C7D8[i]; i < VOICE_COUNT; i++, voice++) {
        if (id != NEXT_SOUND && id != ALL_SOUNDS && id != SOUNDS_OF_OBJECT && voice->id != id) {
            continue;
        }
        if (id == SOUNDS_OF_OBJECT && voice->sound.object != object) {
            continue;
        }
        sound = id == NEXT_SOUND ? &D_8006CF78 : &voice->sound;
        if (id != NEXT_SOUND && !sound->flags.isUsed) {
            continue;
        }
        if (command & COMMAND_STOP) {
            sound->flags.isStopped = 1;
        }
        if (command & COMMAND_STOP_AFTER_STEPS) {
            sound->flags.isStoppedAfterSteps = 1;
        }
        if (command & COMMAND_IN_STEPS) {
            sound->flags.isInSteps = 1;
        }
        attributes.mask = 0;
        switch (COMMAND(command)) {
        case SET_VOLUME:
            if (sound->flags.isInSteps) {
                sound->targetVolume = *argument * D_80060AF0 >> 14;
                sound->volumeSteps = D_80060A00;
                if (id != NEXT_SOUND) {
                    sound->volumeStep = (sound->targetVolume - sound->volume) / sound->volumeSteps;
                }
                sound->flags.changesVolume = 1;
            } else {
                sound->volume = *argument * D_80060AF0 >> 14;
                if (id != NEXT_SOUND) {
                    attributes.mask |= SPU_VOICE_VOLL | SPU_VOICE_VOLR;
                    attributes.volume = *func_8003328C(sound, &sound->position, sound->volume);
                }
            }
            break;
        case SET_PITCH:
            if (sound->flags.isInSteps) {
                sound->targetPitch = *argument;
                sound->pitchSteps = D_80060A00;
                sound->pitchStep = (sound->targetPitch - sound->pitch) / sound->pitchSteps;
                sound->flags.changesPitch = 1;
            } else {
                sound->pitch = *argument;
                if (id != NEXT_SOUND) {
                    attributes.mask = SPU_VOICE_PITCH;
                    attributes.pitch = sound->pitch * D_80068E98.unk21C / ONE;
                }
            }
            break;
        case SET_POSITION:
            position = *(Vector *)argument;
            func_800202CC(&position, (Vector *)argument, 1);
        case SET_VIEW_POSITION:
            viewPosition = *(Vector *)argument;
            if (!sound->flags.isInSteps) {
                sound->position = *(Vector *)argument;
                if (id != NEXT_SOUND) {
                    voice->sound.position = *(Vector *)argument;
                    attributes.mask = SPU_VOICE_VOLL | SPU_VOICE_VOLR;
                    attributes.volume = *func_8003328C(sound, &sound->position, sound->volume);
                }
            }
            break;
        case SET_REPEATS:
            sound->repeats = *argument;
            break;
        case SET_OBJECT:
            sound->object = (Object *)*argument;
            break;
        case GET_STATE:
            if (*argument == FIXED(1)) {
                return !sound->flags.isDelayed && !sound->flags.isWaiting;
            }
            entry = func_800142B4(&voice->sound.reference, OPEN_AND_WAIT, 0);
            if (IS_ERROR(entry) || entry->itemCount < 2) {
                return 0;
            }
            levels = (SoundLevels *)entry->items[1];
            tick = sound->object->unk0DC - sound->object->unk0E0 + 2;
            if (tick < 0) {
                return 0;
            }
            if (tick < levels->count) {
                pair = levels->pairs[tick / 2];
                if (tick & 1) {
                    return pair >> 4;
                }
                return pair & 0xF;
            }
            return 0;
        case SET_FOLLOWER:
            if (argument) {
                sound->follower.name = *argument;
            } else {
                return sound->follower.name != NAME_NONE;
            }
            break;
        case SET_STEPS:
            D_80060A00 = *argument;
            if (D_80060A00 == 0) {
                D_80060A00 = 1;
            }
            break;
        case SET_DELAY:
            sound->delay = *argument;
            sound->flags.isDelayed = 1;
            break;
        case SET_RANGE:
            if (*argument == 1) {
                sound->flags.range = func_80033000();
            } else {
                sound->flags.range = *argument;
            }
            break;
        case SET_DEBUG:
            sound->flags.isDebugged = *argument >> 8;
            break;
        case SET_REVERB:
            sound->flags.hasReverb = *argument >> 8;
            break;
        case SET_PRIORITY:
            sound->priority = *argument;
            break;
        }
        if (attributes.mask) {
            attributes.voice = 1 << i;
            SpuSetVoiceAttr(&attributes);
        }
        if (id >= 0) {
            return 0;
        }
    }
    if (id >= 0) {
        return -1;
    }
    return 0;
}

void func_800342B8(Voice *voice) {
    SpuSetKey(SPU_OFF, 1 << voice->sound.flags.voice);
    voice->sound.flags.isUsed = 0;
    if (voice->sound.page) {
        func_80013E64(voice->sound.page);
    }
}

void func_80034310(void) {
    SpuVoiceAttr attributes;
    Voice *voice;
    Entry *entry;
    Page *page;
    Page *memory;
    Object *owner;
    Entry *id;
    s32 isChanging = 0;
    s32 address;
    s32 i;

    if (D_80068E98.unk0E8 != D_80060A18) {
        D_80060A18 = D_80068E98.unk0E8;
        func_80033280(SCALED_VOLUME(D_80068E98.unk0E8));
    }
    if (D_80068E98.unk0EC != D_80060A14) {
        D_80060A14 = D_80068E98.unk0EC;
        func_80034B00(SCALED_VOLUME(D_80068E98.unk0EC));
    }
    if (D_80065C90.zone) {
        func_80035078(&((ZoneHeader *)D_80065C90.zone->items[0])->settings.music);
    }
    if (D_80060B00) {
        if (D_80060B00 < 0 && D_80060AFE < -D_80060B00) {
            D_80060AFE = 0;
            D_80060B00 = 0;
        }
        if (D_80060B00 > 0 && MAX_VOLUME - D_80060AFE < D_80060B00) {
            D_80060AFE = MAX_VOLUME;
            D_80060B00 = 0;
        }
        D_80060AFE += D_80060B00;
        func_80032FC8(MIDI_VOLUME(D_80060AFE), MIDI_VOLUME(D_80060AFE));
    }
    if (D_80060888 == 1) {
        D_80060B00 = -MAX_VOLUME / FADE_TICKS;
        if (D_80060B08 && D_80060AFC >= SEQUENCE_COUNT && D_80060B18 == MUSIC_PLAYING) {
            func_800352FC(&D_8006CFC8[1], SEQUENCE_PAUSE, 0);
        }
    }
    if (D_80060888 == -1) {
        D_80060B00 = FAST_FADE;
        if (D_80060B08 && D_80060AFC >= SEQUENCE_COUNT && D_80060B18 == MUSIC_PLAYING) {
            func_800352FC(&D_8006CFC8[1], SEQUENCE_REPLAY, 0);
        }
    }
    SpuGetAllKeysStatus(D_8006CF58);
    for (i = D_80060B04, voice = &D_8006C7D8[i]; i < VOICE_COUNT; i++, voice++) {
        if (!voice->sound.flags.isUsed) {
            continue;
        }
    nextSound:
        switch (voice->sound.flags.source) {
        case SOURCE_SOUND_PAGE:
            attributes.addr = voice->sound.page->unk1C;
            goto start;
        case SOURCE_DISC:
            if (!func_8001440C(&voice->sound.reference, 0)) {
                break;
            }
            id = func_800142B4(&voice->sound.reference, OPEN_AND_WAIT, 0);
            if (IS_SOUND_ID(id)) {
                attributes.addr = SOUND_ADDRESS(id);
                goto start;
            }
            voice->sound.flags.source = SOURCE_PAGE;
        case SOURCE_PAGE:
            entry = func_800142B4(&voice->sound.reference, OPEN_AND_WAIT, 0);
            page = func_80015414(entry->name);
            if (page) {
                if (page->state == STATE_FREE) {
                    page->state = STATE_LOADED;
                } else if (!IS_LOADED(page)) {
                    break;
                }
                attributes.addr = page->unk1C;
                page->users++;
                voice->sound.page = page;
                func_80013E64(func_8001418C(entry));
                goto start;
            }
            memory = func_8001418C(entry);
            if (IS_LOADED(memory) && memory->kind == PAGE_MEMORY) {
                memory->state = STATE_SOUND_WAITING;
                memory->name = entry->name;
                D_80061030.waitingCount++;
            }
            break;
        start:
            attributes.mask = SPU_VOICE_WDSA;
            attributes.voice = 1 << i;
            SpuSetVoiceAttr(&attributes);
            voice->sound.flags.source = SOURCE_NONE;
            voice->sound.flags.isWaiting = 0;
            if (!voice->sound.flags.isDelayed || !voice->sound.delay) {
                voice->sound.flags.isDelayed = 1;
                voice->sound.delay = 1;
            }
            break;
        }
    started:
        if (voice->sound.flags.isWaiting) {
            continue;
        }
        if (voice->sound.flags.isDelayed) {
            if (--voice->sound.delay) {
                continue;
            }
            voice->sound.flags.isDelayed = 0;
            SpuSetKey(SPU_ON, 1 << i);
            D_8006CF58[i] = SPU_ON;
        }
        if (D_8006CF58[i] == SPU_ON_ENV_OFF) {
            if (voice->sound.repeats >= 2) {
                voice->sound.repeats--;
                SpuSetKey(SPU_ON, 1 << i);
                D_8006CF58[i] = SPU_ON;
            } else if (voice->sound.follower.name != NAME_NONE) {
                SpuVoiceAttr followerAttributes;

                if (voice->sound.page) {
                    func_80013E64(voice->sound.page);
                }
                address = func_80033760(&voice->sound, &voice->sound.follower, voice->sound.object);
                voice->sound.follower.name = NAME_NONE;
                if (!address) {
                    goto nextSound;
                }
                followerAttributes.addr = address;
                followerAttributes.mask = SPU_VOICE_WDSA;
                followerAttributes.voice = 1 << i;
                SpuSetVoiceAttr(&followerAttributes);
                SpuSetKey(SPU_ON, 1 << i);
                D_8006CF58[i] = SPU_ON;
                goto started;
            } else {
                func_800342B8(voice);
                goto stop;
            }
        }
        attributes.mask = 0;
        if (voice->sound.flags.changesVolume) {
            voice->sound.volume += voice->sound.volumeStep;
            if (--voice->sound.volumeSteps > 0) {
                isChanging = 1;
            } else {
                voice->sound.flags.changesVolume = 0;
            }
            attributes.mask |= SPU_VOICE_VOLL | SPU_VOICE_VOLR;
            if ((voice->sound.object->unk120 & 0xFF) == 6 || (voice->sound.object->unk120 & 0xFF) == 7) {
                attributes.volume.left = attributes.volume.right =
                    voice->sound.volume < MAX_VOLUME ? (voice->sound.volume < 0 ? 0 : voice->sound.volume) : MAX_VOLUME;
            } else {
                attributes.volume = *func_8003328C(&voice->sound, &voice->sound.position, voice->sound.volume);
            }
        }
        if (voice->sound.flags.changesPitch) {
            voice->sound.pitch += voice->sound.pitchStep;
            if (--voice->sound.pitchSteps > 0) {
                isChanging = 1;
            } else {
                voice->sound.flags.changesPitch = 0;
            }
            attributes.mask |= SPU_VOICE_PITCH;
            attributes.pitch = voice->sound.pitch * D_80068E98.unk21C / ONE;
        }
        if (voice->sound.flags.range && (owner = voice->sound.object)) {
            Vector position;

            voice->sound.objectPosition = owner->transform.position;
            func_800202CC(&owner->transform.position, &position, 1);
            voice->sound.position = position;
            attributes.mask |= SPU_VOICE_VOLL | SPU_VOICE_VOLR;
            attributes.volume = *func_8003328C(&voice->sound, &voice->sound.position, voice->sound.volume);
        }
        if (attributes.mask) {
            attributes.voice = 1 << i;
            SpuSetVoiceAttr(&attributes);
        }
    stop:
        if (voice->sound.flags.isStopped || (!isChanging && voice->sound.flags.isStoppedAfterSteps)) {
            func_800342B8(voice);
        }
    }
}

void func_80034B00(s16 volume) {
    s32 midiVolume;
    s32 i;

    D_80060AF2 = volume;
    if (D_80060B18 == MUSIC_PLAYING) {
        midiVolume = MIDI_VOLUME(volume);
        for (i = 0; i < D_80060AFC; i++) {
            func_80056DAC(D_80060B1E, D_8006CFC8[i].index, midiVolume, midiVolume);
        }
    }
}

void func_80034B8C(void) {
    D_80060A08 = 1;
    SsSetTickMode(SS_TICK60);
    func_80034B00(SCALED_VOLUME(D_80068E98.unk0EC));
    D_80060AF8 = NAME_NONE;
    D_80060B18 = MUSIC_OFF;
    D_80060B1E = -1;
    D_80060B1C = -1;
    D_80060B04 = 16;
    SsSetReservedVoice(D_80060B04);
}

void func_80034C0C(void) {
    D_80060B00 = -0x1F0;
}

void func_80034C1C(s32 mode) {
    if (D_80060AFC < 2 || D_80060B18 != MUSIC_PLAYING) {
        return;
    }
    switch (mode >> 8) {
    case 1:
    case 2:
    default:
        func_800352FC(&D_8006CFC8[1], SEQUENCE_STOP, 0);
        func_800352FC(&D_8006CFC8[0], SEQUENCE_REPLAY, 0);
        D_80060B08 = 0;
        break;
    case 3:
        if (D_80068E98.unk0EC || D_80068E98.unk0E8) {
            D_80060B08 = MAX_VOLUME;
        } else {
            D_80060B08 = 0;
        }
        func_800352FC(&D_8006CFC8[0], SEQUENCE_PAUSE, 0);
        func_800352FC(&D_8006CFC8[1], SEQUENCE_PLAY, 1);
        break;
    }
    func_80056DAC(D_80060B1E, D_8006CFC8[1].index, D_80060B08, D_80060B08);
}

s32 func_80034D14(EntryReference *reference) {
    EntryReference old;
    Entry *entry;
    s32 isFirst = D_80060B1C == -1;
    s32 unknown;
    s32 i;

    if (D_80060B08) {
        return -1;
    }
    if (D_80060B18 == MUSIC_STARTING) {
        if (D_80060A1C++ < 3) {
            return 0;
        }
        D_80060A1C = 0;
        if (D_80060AF8 != NAME_NONE) {
            SsSepClose(D_80060B1E);
            old.name = D_80060AF8;
            func_8001440C(&old, 1);
        }
        if (reference->name != NAME_NONE) {
            entry = func_800142B4(reference, OPEN_AND_WAIT, 1);
            D_80060AF8 = entry->name;
            for (i = 0; i < MUSIC_ENTRY_COUNT; i++) {
                if ((MUSIC_HEADER(entry)->unk08 + i)->name != NAME_NONE) {
                    func_800142B4(MUSIC_HEADER(entry)->unk08 + i, 0, 1);
                }
            }
        } else {
            D_80060AF8 = reference->name;
            return 0;
        }
    }
    if (reference->name == NAME_NONE) {
        D_80060AF8 = reference->name;
        D_80060B18 = MUSIC_OFF;
        return 0;
    }
    D_80060B18 = MUSIC_LOADING;
    entry = func_800142B4(reference, OPEN_AND_WAIT, 0);
    D_80060A10 = NULL;
    for (i = 0; i < MUSIC_ENTRY_COUNT; i++) {
        if ((MUSIC_HEADER(entry)->unk08 + i)->name != NAME_NONE && !func_8001440C(MUSIC_HEADER(entry)->unk08 + i, 0)) {
            return 0;
        }
    }
    D_80060AFC = MUSIC_HEADER(entry)->sequenceCount;
    D_80060B18 = MUSIC_PLAYING;
    if (D_80060B1C == -1) {
        D_80060B1C = SsVabFakeHead(func_800142B4(&MUSIC_HEADER(entry)->instruments, OPEN_AND_WAIT, 1)->items[1],
                                   -1, D_80061030.unkA30);
        if (D_80060B1C == -1) {
            exit(-1);
        }
        D_80060B1C = SsVabFakeBody(D_80060B1C);
        if (D_80060B1C == -1) {
            exit(-1);
        }
        SsStart();
    }
    D_80060B1E = SsSepOpen((u32 *)entry->items[2], D_80060B1C, D_80060AFC);
    if (D_80060B1E == -1) {
        exit(-1);
    }
    for (i = 0; i < D_80060AFC; i++) {
        if (isFirst) {
            func_80035224(&D_8006CFC8[i], MIDI_VOLUME(D_80060AF2) | MIDI_VOLUME(D_80060AF2) << 16, i, unknown);
        } else {
            func_80035224(&D_8006CFC8[i], 0, i, unknown);
            func_80052F60(D_80060B1E, D_8006CFC8[i].index, MIDI_VOLUME(D_80060AF2), FADE_TICKS);
        }
    }
    func_800352FC(&D_8006CFC8[0], SEQUENCE_PLAY, 0);
    return 0;
}

void func_8003505C(EntryReference *reference) {
    if (D_80060B18 == MUSIC_OFF) {
        D_80060B18 = MUSIC_STARTING;
    }
}

void func_80035078(EntryReference *reference) {
    if (D_80060B18 == MUSIC_OFF) {
        return;
    }
    if (D_80060B18 == MUSIC_FADING) {
        if (D_80060A0C == 0 || --D_80060A0C == 0) {
            D_80060B18 = MUSIC_STARTING;
        }
    }
    if (D_80060B18 == MUSIC_PLAYING
        && D_80060AF8 != (reference->name & 1 ? reference->name : reference->place->name) && !D_80060B08
        && D_80060B1C != -1 && !D_80060A10) {
        func_800531E8(D_80060B1E, D_8006CFC8[0].index, MIDI_VOLUME(D_80060AF2), FADE_TICKS);
        D_80060A0C = FADE_TICKS;
        D_80060A10 = reference;
        D_80060B18 = MUSIC_FADING;
        return;
    }
    switch (D_80060B18) {
    case MUSIC_STARTING:
    case MUSIC_LOADING:
        func_80034D14(reference);
        break;
    case MUSIC_PLAYING:
        if (D_80068E98.unk0E4) {
            func_8005AA14();
        } else {
            func_8005AA28();
        }
        break;
    }
}

void func_800351EC(void) {
    if (D_80060A08) {
        func_8003529C(D_80060B1E, 1);
        SsEnd();
        D_80060A08 = 0;
    }
}

void func_80035224(Sequence *sequence, s32 volumes, s32 index, s32 unknown) {
    if (D_80060AFC >= 2 && index == 1) {
        sequence->volumeLeft = sequence->volumeRight = D_80060B08;
    } else {
        sequence->volumeLeft = volumes >> 16;
        sequence->volumeRight = volumes;
    }
    sequence->index = index;
    sequence->state = -1;
    func_80056DAC(D_80060B1E, index, sequence->volumeLeft, sequence->volumeRight);
}

void func_8003529C(s16 sep, s32 closeInstruments) {
    if (sep != -1) {
        SsSepClose(sep);
    }
    if (closeInstruments && D_80060B1C != -1) {
        SsVabClose(D_80060B1C);
    }
}

s32 func_800352FC(Sequence *sequence, s32 action, s32 value) {
    s32 i;

    if (sequence) {
        switch (action) {
        case SEQUENCE_PLAY:
            sequence->state = 1;
            SsSepPlay(D_80060B1E, sequence->index, SSPLAY_PLAY, value);
            break;
        case SEQUENCE_STOP:
            sequence->state = 2;
            func_80056950(D_80060B1E, sequence->index);
            break;
        case SEQUENCE_PAUSE:
            sequence->state = 0;
            SsSepPause(D_80060B1E, sequence->index);
            break;
        case SEQUENCE_REPLAY:
            sequence->state = 1;
            SsSepReplay(D_80060B1E, sequence->index);
            break;
        case SEQUENCE_VOLUME:
            sequence->volumeLeft = value >> 16;
            sequence->volumeRight = value;
            for (i = 0; i < D_80060AFC; i++) {
                func_80056DAC(D_80060B1E, sequence->index, sequence->volumeLeft, sequence->volumeRight);
            }
            break;
        }
    }
}
