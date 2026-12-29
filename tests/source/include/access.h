#define LONG_AT(p, place) (*(s32 *)((u8 *)(p) + (place))) /* offset */
#define HALF_AT(p, place) (*(s16 *)((u8 *)(p) + (place))) /* offset */
#define SPEED_PLACE 6
#define NUMBER_AT(p, number) (*(s32 *)((u8 *)(p) + (number) * 4)) /* offset */
#define BYTE_AT(p, place) (*((u8 *)(p) + (place))) /* offset */
#define COLOR_AT(p, place) (*(u32 *)((u8 *)(p) + (place))) /* offset */
#define IS_FULL(list) ((list)->type == 20 || (list)->type == 21)
#define IS_USED(page) ((page)->state == 20 || (page)->state == 21)
#define CAN_FREE(list) (IS_FULL(list))
