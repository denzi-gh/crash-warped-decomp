#include "../compiler/common.h"
#include "include/graphics.h"

extern s32 width, *table;
s32 two_declarators(s32 count) {
    return width + table[count];
}

extern s32 lengths[];
s32 lengths[4] = { 1, 2, 3, 4 };
s32 array_size(s32 count) {
    return lengths[count];
}

typedef struct {
    s32 type;
    void (*update)(); /* prototype */
} Action;
void callback_without_list(Action *action) {
    action->update(action); /* prototype */
}

void empty_list() { /* prototype */
    func_8003C2F0(5);
}

s32 missing_return(ObjectList *list, s32 count) {
    if (list->type) {
        return func_8003C2F0(count);
    }
} /* warning */

s32 sign_compare(ObjectList *list, u32 count) {
    s32 i;
    s32 total = 0;

    for (i = 0; i < count; i++) {
        total += list[i].type;
    }
    return total;
}

typedef enum { WAIT, WALK, JUMP } State;
s32 enum_switch(State state) {
    switch (state) {
    case WAIT:
        return 1;
    case WALK:
        return 5;
    }
    return 0;
}

u32 pack(u32 red, u32 green, u32 blue) {
    return (red << 0) | (green << 8) | (blue << 16);
}

#define WIDTH 3
s32 trace(s32 *cells) {
    return cells[0 * WIDTH + 0] + cells[1 * WIDTH + 1] + cells[2 * WIDTH + 2]; /* index */
}

typedef struct {
    volatile u8 index; /* volatile */
    volatile u8 command; /* volatile */
} Drive;
void reset(Drive *drive) {
    drive->index = 0;
    drive->command = 1;
    drive->command = 2;
}

void label_at_end(ObjectList *list, s32 count) {
    while (count--) {
        if (list[count].type == 5) {
            goto next; /* goto */
        }
        list[count].type = 0;
next: ;
    }
}

s32 return_break(s32 count) {
    switch (count) {
    case 1:
        return 5;
        break;
    case 2:
        return 7;
        break;
    }
    return 0;
}

#define SCRATCH ((s32 *)0x1F800000)
s32 scratch(void) {
    return SCRATCH[3]; /* index */
}

#define getScratchAddr(offset) ((s32 *)(0x1f800000+(offset)*4))
s32 scratch_sony(void) {
    return *getScratchAddr(3);
}

s32 for_double(ObjectList *list) {
    s32 scale;

    for (scale = 1; scale <= 2; scale *= 2) {
        list->type += func_8003C2F0(scale);
    }
    return list->type;
}

s32 mask(s32 flags) {
    return flags & 0x80100000;
}

extern struct Object *head;
extern Object *head;
s32 struct_text(void) {
    return head->type;
}

void static_counter(ObjectList *list) {
    static s32 calls = 0; /* unread */

    calls++;
    list->type = 5;
}

typedef struct {
    u8 kind;
    s32 amount;
} __attribute__((packed)) Packed; /* extension */
s32 attribute(Packed *packed) {
    return packed->amount;
}

s32 natural_names(s32 temp_max, s32 local_add) {
    return temp_max + local_add;
}

#define DEBUG 0
void report(s32 count);
s32 debug_switch(s32 count) {
    if (DEBUG) { /* option */
        report(count);
    }
    return count + 1;
}

#define TEXT(name) #name
char *string_macro(void) {
    return TEXT(crash);
}

s32 elided(s32 count) {
    s32 total = count ?: 5; /* extension */

    count ? func_8003C2F0(total) : func_8003C364(total);
    return total;
}

typedef struct {
    s16 x;
    s16 y;
} Point;
void cast_readable(Point *point, s32 x, s32 y) {
    point->x = (s16)x;
    point->y = (s16)y;
}

s32 else_if_nothing(ObjectList *list, s32 count) {
    if (count == 3) {
        /* nothing to do */
    } else {
        list->type = 3;
    }
    return count;
}

typedef struct {
    s32 padLeft;
    s32 padRight;
    s32 paddle;
    s32 padStart;
} Input;
s32 pad_names(Input *input) {
    return input->padLeft;
}

typedef struct {
    u32 tag;
    u8 r, g, b, code;
} Primitive;
#define addOne(ot, p) (p)->tag = ((p)->tag & 0xff000000) | (*(ot) & 0xffffff), *(ot) = (*(ot) & 0xff000000) | ((u32)(p) & 0xffffff)
void prim(Primitive *prim, u32 *ot) {
    addOne(ot, prim);
}

extern volatile s32 ticks; /* volatile */
void wait(void) {
    s32 start = ticks;

    while (ticks == start) {
    }
}

extern volatile s32 status; /* volatile */
void wait_once(void) {
    status;
}

#define FOR_EACH(object, list) for (object = (list)->first; object != NULL; object = object->next)
s32 loop_macro(ObjectList *list) {
    Object *object;
    s32 total = 0;

    FOR_EACH(object, list) {
        total += object->type;
    }
    return total;
}

#define MAX(a, b) ((a) > (b) ? (a) : (b))
s32 min_max(s32 count) {
    return MAX(count, 0) + MAX(count, count - 5);
}

#define RGB(r, g, b) ((r) | (g) << 8 | (b) << 16)
s32 rgb(s32 count) {
    return RGB(0, count, 0) + RGB(count, 0, 0);
}

s32 first(s32 *list), second(s16 *list);
s32 two_typed(s32 *list) {
    return first(list);
}

extern const s32 limits[4]; /* const */
s32 const_table(s32 *list) {
    return limits[list[0]];
}

s32 else_if_same(ObjectList *list, s32 count) {
    if (count == 3) {
        list->type = 3;
    } else if (count == 4) {
        list->type = 3;
    }
    return count;
}

s32 empty_body(char *text, s32 count) {
    while (*text++) ;
    for (; text[count]; count++) ;
    return count;
}

static s32 helper(s32 count) {
    return count * 3;
}
s32 static_function_only(ObjectList *list, s32 count) {
    return helper(count) + list->type;
}

enum { STEP = 4 };
s32 enum_constant(ObjectList *list, s32 count) {
    s32 offset = STEP;

    list->type = count + offset;
    return count;
}

s32 two_sets(ObjectList *list, s32 count) {
    s32 first = count, second = 3;

    list->type = first + second;
    return first + second;
}

void print(char *text, s32 count);
s32 natural_debug(ObjectList *list, s32 count) {
    char *name = "crash";

    print(name, count);
    list->type = count;
    return list->type;
}

s32 order_only(ObjectList *list, s32 count) {
    s32 second, first;

    first = count * 3; second = count * 5;
    return first + second + list->type;
}

#define TRACE()
s32 empty_macro_call(ObjectList *list, s32 count) {
    TRACE();
    list->type = count;
    return count;
}

#define ASSERT(test)
s32 assert_macro(ObjectList *list, s32 count) {
    ASSERT(list != NULL);
    list->type = count;
    return count;
}

void draw(LINE_F2 *line, u32 *ot, s32 x) {
    setLineF2(line);
    setRGB0(line, 128, 128, 128);
    setXY2(line, x, 0, x + 5, 10);
    addPrim(ot, line);
}

typedef struct {
    u32 tag;
    s32 rest[3];
} Tile;
extern u8 *D_80060A90;
void draw_next(void) {
    Tile *tile = (Tile *)D_80060A90;

    tile->tag = 0;
    D_80060A90 = (u8 *)(tile + 1);
}

typedef struct Block {
    struct Block *next;
    s32 size;
} Block;
Block *split(Block *block, s32 size) {
    Block *rest = (Block *)((u8 *)(block + 1) + size); /* pointer */

    rest->size = block->size - size - sizeof(Block);
    return rest;
}

void *align(void *place) {
    return (void *)(((u32)place + 3) & ~3); /* pointer */
}

int main() { /* prototype */
    while (1) {
        func_8003C2F0(5);
    }
    return 0; /* superfluous */
}

s32 two_views(s32 count) {
    s32 values[2];
    s16 *halves = (s16 *)values;

    values[0] = count;
    values[1] = count * 3;
    return halves[1] + halves[3]; /* index */
}

#define PAIR(first, one, second, other) do { first = one; second = other; } while (0)
s32 pair_macro(ObjectList *list, s32 count) {
    s32 total;

    PAIR(total, count * 3, list->type, 5);
    return total;
}

s32 high_letter(char *text) {
    if (text[0] >= 0x80) {
        return 5;
    }
    return 3;
}

void either(s32 count) {
    s32 is_odd = count & 1;

    is_odd ? func_8003C2F0(1) : func_8003C364(2);
}

void local_declaration(s32 count) {
    extern s32 speed;

    speed = count;
}

void write_by_index(ObjectList *list, s32 count) {
    s32 *place = &list->type;
    s32 value = count * 3;

    place[0] = value;
}

Object *no_object(s32 count) {
    func_8003C2F0(count);
    return (Object *)0;
}

typedef struct {
    s32 count;
} Header;
s16 *behind_header(Header *header) {
    return (s16 *)((u8 *)header + sizeof(Header)); /* pointer */
}

typedef struct {
    s32 count;
    s16 sizes[1];
} Sizes;
s32 open_end(Sizes *table) {
    return table->sizes[0] + table->sizes[1];
}

typedef struct {
    s32 type;
    s32 unk_04, unk_08;
} HalfKnown;
s32 half_known(HalfKnown *object) {
    return object->type;
}

s32 two_types(s32 *words, s16 *halves) {
    if (words[0]) {
        halves[0] = 0;
        if (words[0]) {
            return 5;
        }
    }
    return 3;
}

s32 late_check(ObjectList *list, s32 count) {
    s32 type = list->type;

    if (list == NULL) {
        return count;
    }
    return type;
}

void end_of_function(ObjectList *list) {
    list->type = 5;
    return;
}

extern volatile s32 ticks; /* volatile */
s32 waiting(s32 count) {
    return ticks + count - ticks;
}

s32 unsigned_letters(u8 *text, s8 *distance) {
    return (text[0] < 0x90) + (distance[0] < -5);
}

s32 table_of_numbers(s32 count) {
    switch (count) {
    case 0:
        return 3;
    case 1:
        return 9;
    case 2:
        return 4;
    case 3:
        return 8;
    case 4:
        return 5;
    }
    return 0;
}

char *table_of_names(s32 count) {
    switch (count) {
    case 0:
        return "crash";
    case 1:
        return "coco";
    case 2:
        return "cortex";
    case 3:
        return "tiny";
    }
    return "none";
}

#define itob(i) ((((i) / 10) * 16) + ((i) % 10))
u8 seconds_of(s32 sector) {
    return itob(sector / 75 % 60);
}

s32 local_table(s32 count) {
    s32 values[4];
    s32 i;

    for (i = 0; i < 4; i++) {
        values[i] = func_8003C2F0(i);
    }
    return values[count];
}

typedef struct {
    u32 size;
    s16 type;
} Chunk;
Chunk *next_chunk(Chunk *chunk) {
    return (Chunk *)((u32)chunk + chunk->size + 4); /* pointer */
}

typedef struct Machine {
    void (*updates[2])(struct Machine *);
    void (*const *steps)(void); /* const */
} Machine;
extern void (*actions[4])(s32);
static void (*const updates[])(Machine *) = {NULL, NULL};
extern s32 (*tables[4])[3];
s32 run_machine(Machine *machine, s32 count) {
    extern void func_80010000(Machine *machine);

    func_80010000(machine);
    machine->updates[count](machine);
    machine->steps[count]();
    updates[count](machine);
    actions[count](count);
    return (*tables[count])[2];
}

void clear_lists(void) {
    ObjectList *list;

    for (list = D_80068EA0; list < &D_80068EA0[8]; list++) {
        list->type = 0;
    }
}

extern s32 D_80061A90[10];
void clear_backwards(void) {
    s32 i = 10;

    while (i > 0) {
        i--;
        D_80061A90[i] = 0;
    }
}

#define DMA_CONTROL(channel) (*(volatile u32 *)(0x1F801080 + (channel) * 16 + 8))
void start_channel(s32 channel) {
    DMA_CONTROL(channel) = 0x01000201; /* pointer, volatile */
}

void draw_page(DrawPage *page, s32 number) {
    setDrawTPage(page, number);
}

#define PICK(on, one, other) ((on) ? (one) : (other))
s32 picked(s32 count) {
    return PICK(1, count, count * 3);
}

#define TRACE(text) ((void)0)
s32 traced(s32 count) {
    TRACE("count");
    return count * 3;
}

s32 first_code(DrawPage *page) {
    return FIRST_CODE(page) + RED_OF(page);
}

enum { FILE_MODEL, FILE_SOUND, FILE_TEXT };
typedef struct {
    s32 count;
    s32 offsets[1];
} Archive;
typedef struct {
    s16 width, height;
    union { /* union */
        u16 pixels[1];
        s32 words[0];
    } u;
} Picture;
typedef struct {
    Archive archive;
} File;
s32 only_field(File *file) {
    return file->archive.offsets[FILE_TEXT];
}
s32 last_field(Archive *archive, Picture *picture, s32 color) {
    s32 width = 320;

    picture->u.pixels[width] = color;
    return archive->offsets[FILE_TEXT] + picture->u.words[FILE_TEXT];
}

#define ROWS 4
extern s32 D_80061B40[ROWS][6];
s32 end_of_rows(void) {
    s32 *place, *last = &D_80061B40[ROWS][0];
    s32 total = last[-1]; /* index */

    for (place = D_80061B40[0]; place < D_80061B40[ROWS]; place++) {
        total += *place;
    }
    return total;
}

s32 next_number(s32 place) {
    s32 number = D_80061A90[place];

    place = 12;
    func_8003C2F0(place);
    return number + place;
}

s32 backwards_from_the_end(void) {
    s32 *place = &D_80061A90[10];
    s32 total = 0;

    while (place > D_80061A90) {
        place--;
        total += *place;
    }
    return total;
}

s32 sum_of_the_last(s32 count) {
    s32 *end = &D_80061A90[10];
    s32 i, total = 0;

    for (i = 1; i <= count; i++) {
        total += end[-i];
    }
    return total;
}

typedef struct {
    s32 type;
    struct {
        s32 x, y;
    } start;
} Line;
extern Line D_80061D00[8];
void func_8003D2A0(void *first, void *last);
void clear_lines(s32 count) {
    Line *end = &D_80061D00[8];

    func_8003D2A0(&end[-count], end);
    func_8003D2A0(&D_80061D00[count].start.y, &end->start.y);
}

s32 one_of_two(ObjectList *list, s32 count) {
    if (count & 1 && !(list->type == 20 || list->type == 21)) {
        return func_8003C364(count);
    }
    return count;
}
