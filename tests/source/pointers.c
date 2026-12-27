#include "../compiler/common.h"
#include "include/access.h"

s32 cast_plus(Object *object) {
    return *((s32 *)object + 5); /* offset */
}

s32 cast_plus_write(Object *object, s32 count) {
    *((s32 *)object + 5) = count; /* offset */
    *((s16 *)object + 12) = count; /* offset */
    return ((s32 *)object + 7)[1]; /* offset */
}

s32 address_of_field_index(Object *object) {
    return (&object->type)[5]; /* offset */
}

s32 address_of_field_plus(Object *object) {
    return *(&object->type + 5); /* offset */
}

s32 array_outside(Object *object) {
    return object->unk_08[0x44] + object->unk_08[-4]; /* offset */
}

typedef struct {
    u8 unk_00[0x14];
    s32 value;
} View;
s32 view_struct(Object *object) {
    return ((View *)object)->value; /* pointer */
}

typedef struct { /* unknown */
    u8 unk_00[0x1000];
} Blob;
typedef struct { /* unknown */
    s32 unk_00;
    s32 unk_04;
    s32 unk_08;
} Small;
typedef struct { /* unknown */
    s32 unk_00, unk_04, unk_08, unk_0C, unk_10;
} Comma;
s32 view_struct_three(Small *small, Comma *comma, Blob *blob) {
    return small->unk_08 + comma->unk_10 + blob->unk_00[4];
}

s32 param_is_words(s32 *object) {
    return object[5] + object[7]; /* index */
}

s32 void_detour(void *object) {
    s32 *words = object;
    return words[5]; /* index */
}

extern void *D_80060A90;
s32 void_detour_global(void) {
    s32 *words = D_80060A90;
    return words[5]; /* index */
}

s32 variable_plus(Object *object) {
    s32 *words = (s32 *)object + 5; /* offset */
    return *words;
}

s32 step_pointer(Object *object) {
    s32 *words = (s32 *)object;
    words += 5; /* offset */
    return *words;
}

s32 step_pointer_inc(Object *object) {
    s32 *words = (s32 *)object;
    words++;
    words++; /* index */
    return *words++ + *words;
}

typedef union { /* union */
    Object object;
    s32 words[20];
} Reach;
s32 union_reach(Reach *reach) {
    return reach->words[5];
}

#define WORD(object, number) ((s32 *)(object))[number]
#define WORD_AT(object, number) (*((s32 *)(object) + (number)))
s32 macro_reach(Object *object) {
    return WORD_AT(object, 5); /* offset */
}

#define WORD_OF(object, number) ((s32 *)(object))[number]
s32 macro_index_only(Object *object) {
    return WORD_OF(object, 5); /* offset */
}

s32 ram_float(void) {
    return *(s32 *)(u32)2147879568.0; /* address */
}

s32 ram_conditional(void) {
    return *(s32 *)(0x80060000 | sizeof(s32)); /* address */
}

extern s32 func_80010000(s32 place);
s32 scratch_int(void) {
    return func_80010000(0x1F800000) + 0x1F801810; /* hardware */
}

#define SCRATCH 0x1F800000
s32 scratch_variable(void) {
    s32 *place = (s32 *)SCRATCH;
    return place[3]; /* index */
}

#define SCRATCH_WORDS ((s32 *)0x1F800000)
s32 scratch_macro_offset(void) {
    return SCRATCH_WORDS[3] + *(SCRATCH_WORDS + 4); /* index */
}

#define HIGH 0x8006
#define LOW 0x0A90
s32 ram_macro_split(void) {
    return *(s32 *)((HIGH << 16) + LOW); /* address */
}

s32 ram_cached(void) {
    return *(s32 *)(0x40030548 + 0x40030548); /* address, warning */
}

s32 ram_sum_unknown(void) {
    return *(s32 *)(sizeof(s32) * 0x200182A4); /* address */
}

extern s32 D_80060000[]; /* size */
s32 ram_not_pointer(void) {
    return D_80060000[0x2A4]; /* index */
}

s32 ram_negated_sizeof(void) {
    return *(s32 *)-(0x7FF9F570 * (sizeof(u8))); /* address */
}

typedef struct {
    s32 skip : 16;
    s32 value : 16;
} Bits;
s32 bitfields(Object *object) {
    return ((Bits *)object)->value; /* pointer */
}

s32 offset_as_string_pointer(Object *object) {
    return *(s32 *)((char *)object)[0x14]; /* offset, pointer, warning */
}

s32 double_ampersand(Object *object) {
    return *(s32 *)&((u8 *)object)[0x14]; /* offset */
}

s32 struct_offset_pointer(Object *object) {
    return ((Vector *)object)[1].z + (*(Vector *)object).y; /* offset, pointer */
}

s32 cast_to_struct_field(Object *object) {
    return ((Vector *)object)->z; /* pointer */
}

s32 two_dims(s32 object[][5]) {
    return object[1][0]; /* index */
}

s32 pointer_to_array_cast(Object *object) {
    return (*(s32 (*)[8])object)[5]; /* pointer */
}

s32 pointer_to_array_var(Object *object) {
    s32 (*words)[8] = (s32 (*)[8])object;
    return (*words)[5];
}

s32 two_pointers_one_line(u8 *place, s32 count) {
    return *(s32 *)(place + count) + *(s16 *)(place - count); /* pointer */
}

typedef struct { /* unknown */
    s32 words[20];
} Words;
s32 cast_struct_whole(Object *object) {
    return ((Words *)object)->words[5]; /* pointer */
}

s32 minus_index(Object *object) {
    return object[-1].type + (&object->first)[-1]->type; /* index, offset */
}

s32 address_int_variable(s32 place) {
    return *(s32 *)place + *(s32 *)(place); /* pointer */
}

s32 address_field_int(Object *object) {
    return *(s16 *)((s32)&object->type) + *((s8 *)&object->type + 1); /* casts, pointer */
}

s32 function_pointer(Object *object) {
    ObjectVisitor visit = (ObjectVisitor)0x80012345; /* address, hardware */
    return visit(object, 5);
}

s32 ternary_reach(Object *object) {
    s32 *place = &object->type;

    return place[5] + place[7]; /* index */
}

s32 parameter_offset(u8 *object) {
    s32 *place = (s32 *)&object[0x14]; /* offset */

    return *place;
}

s32 pick(s32 *list);
s32 array_argument(Object *object) {
    return pick(&object->type + 5) + pick((s32 *)object + 5) + pick((s32 *)(object->unk_08 + 0x44)); /* offset */
}

enum { PLACE = 0x80060A90 }; /* hardware */
s32 ram_through_enum(void) {
    return *(s32 *)PLACE; /* address */
}

s32 ram_string_math(void) {
    return *(s32 *)(('\200' << 24) + ('\6' << 16) + 0xA90); /* address */
}

extern s32 D_80060000[]; /* size */
s32 ram_minus_ident(void) {
    return *(s32 *)((u32)D_80060000 + 0xA90) + ((s32 *)D_80060000)[5]; /* casts, index, offset, superfluous */
}

s32 ram_lui(s32 count) {
    u32 high = 0x80060000; /* hardware */

    return *(s32 *)(high + 0xA90) + count; /* offset */
}

s32 ram_16(s32 count) {
    u32 high = 0x8006;

    high = high * 0x10000;
    return *(s32 *)(high | 0xA90) + count; /* offset */
}

typedef struct HeapBlock {
    struct HeapBlock *next;
    s32 size;
} HeapBlock;
HeapBlock *header(void *memory) {
    return (HeapBlock *)memory - 1;
}
void *body(HeapBlock *block) {
    return (u8 *)block + 8; /* offset */
}
void *body_rest(HeapBlock *block) {
    return (void *)((u8 *)block + 8); /* offset */
}

void *align_up(void *place) {
    return (void *)((u32)place + 3); /* offset */
}

typedef struct {
    s32 magic;
    s32 offsets[1];
} Table;
s16 *entry(Table *table, s32 index) {
    return (s16 *)((u8 *)table + table->offsets[index]); /* pointer */
}
s16 *entry_from_end(Table *table, s32 index) {
    return (s16 *)((u8 *)table + table->offsets[index + 1] - 4); /* pointer */
}

#define FIELD(object, type, place) (*((type *)(object) + (place)))
s32 field_offset_macro(Object *object) {
    return FIELD(object, s32, 5) + FIELD(object, s16, 12) + FIELD(object, u8, 0x31); /* casts, offset */
}

s32 double_reads(ObjectList *list, s32 count) {
    s32 place = (s32)list;

    place += 4;
    return *(s32 *)place + count; /* pointer */
}

void callback(Object *object) {
    (**(void (**)(Object *))((s32)object + 0x14))(object); /* offset */
    (*((void (**)(Object *))object + 5))(object); /* offset */
}
s32 row_of_numbers(Object *object) {
    return *(*((s32 (**)[4])object + 5))[0]; /* offset */
}

s32 number_in_variable(Object *object) {
    s32 place = 5;

    return (&object->type)[place]; /* offset */
}

s32 behind_the_end(void) {
    return *(D_80068EA0 + 8)->first->unk_08 + D_80068EA0[8].type; /* offset */
}
s32 through_the_end(void) {
    return (&D_80068EA0[8])->type; /* offset */
}

void *two_structs_behind(ObjectList *list) {
    return (Object *)((ObjectList *)((Object *)list + 1) + 1); /* casts, offset */
}

s32 five_numbers(s32 *numbers) {
    return numbers[0] + numbers[1] + numbers[2] + numbers[3] + numbers[4]; /* index */
}

void start_port(void) {
    *(volatile u8 *)0x1F802041 = 1; /* hardware, volatile */
}

s32 number_for_a_library_macro(Object *object, s32 count) {
    LONG_AT(object, 20) = count;
    return HALF_AT(object, SPEED_PLACE);
}

extern s32 D_80061B00[4];
s32 behind_through_a_variable(void) {
    s32 *behind = &D_80061B00[4]; /* offset */

    return *behind;
}
s32 behind_by_index(ObjectList *list) {
    s32 *behind;

    behind = D_80061B00 + 4; /* offset */
    return behind[list->type] + behind[0];
}

typedef struct {
    s32 offsets[1];
    s32 count;
} Header;
s32 behind_the_first_field(Header *header) {
    return header->offsets[2]; /* offset */
}

s32 *far_behind(void) {
    return &D_80061B00[7]; /* offset */
}
s32 value_behind(void) {
    s32 value = D_80061B00[4]; /* offset */

    return value;
}
extern s32 D_80061B20[4][6];
s32 *inside_the_next_row(void) {
    return &D_80061B20[4][3]; /* offset */
}

typedef struct {
    s32 count;
    s32 offsets[1];
} Places;
extern Places D_80061C00;
s32 before_the_last_field(Places *table) {
    return table->offsets[-1]; /* offset */
}
s32 behind_a_variable(void) {
    return D_80061C00.offsets[2]; /* offset */
}

#define UNK_14(object) (*(s32 *)((u8 *)(object) + 0x14))
s32 own_macro(Object *object) {
    return UNK_14(object); /* offset */
}

#define COLOR_PLACE() 12
s32 numbers_for_other_macros(Object *object) {
    s32 place = 20;

    return NUMBER_AT(object, 5) + COLOR_AT(object, place) + BYTE_AT(object, COLOR_PLACE());
}

typedef struct {
    s32 words[1];
} OnlyWords;
s32 struct_without_other_fields(OnlyWords *object) {
    return object->words[5]; /* offset */
}
typedef struct {
    s32 count;
    s32 offsets[2];
} Pair;
s32 behind_two(Pair *pair) {
    return pair->offsets[5]; /* offset */
}
s32 behind_rows(s32 index) {
    return D_80061B20[4][index]; /* offset */
}
s32 *further_than_the_end(void) {
    s32 *behind = &D_80061B00[4]; /* offset */

    return &behind[2]; /* index */
}

typedef union { /* union */
    u16 pixels[2];
    s32 words[1];
} Both;
s32 union_without_other_fields(Both *both) {
    return both->words[5]; /* offset */
}
extern Object D_80061D00[8];
Object **field_behind_the_end(void) {
    Object *end = &D_80061D00[8]; /* offset */

    return &end->next->children;
}
