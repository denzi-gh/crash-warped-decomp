#include "../compiler/common.h"

typedef struct {
    s32 type;
    s32 unk_04;
    s32 unk_08;
    u8 unk_0C[4];
    s32 count;
    s32 unk_1234;
} Known;

typedef struct { /* name */
    s32 type;
} astruct_5;
extern astruct_5 PTR_DAT_80012345; /* name */

typedef struct { /* unknown */
    s32 unk_00;
    s32 unk_04;
    s32 field_8;
    s32 type;
} Unknown;

s32 func_80010000(s32 param_1, s32 arg0); /* name */

s32 named(s32 arg0, s32 a1) { /* name, number */
    s32 iVar1 = arg0 + a1; /* name */
    s32 local_18 = iVar1 * 2; /* name */
    s32 temp_v0 = local_18 * 3; /* name */
    s32 var_s1 = temp_v0 * 5; /* name */
    s32 new_var = var_s1 * 7; /* name */
    s32 sp10 = new_var * 9; /* name */
    s32 v1 = sp10 * 11; /* number */
    s32 dword_80012345 = v1 * 13; /* name */
    s32 unk_80012345 = dword_80012345 * 14; /* name */
    s32 phi_a0 = unk_80012345 * 15; /* name */
    s32 uStack_24 = phi_a0 * 17; /* name */
    s32 iVar1_00 = uStack_24 * 19; /* name */
    s32 local_res10 = iVar1_00 * 21; /* name */
    s32 local_10_1 = local_res10 * 23; /* name */
    s32 param_1_00 = local_10_1 * 25; /* name */
    s32 register0x00000074 = param_1_00 * 27; /* name */
    s32 temp_cond = register0x00000074 * 29; /* name */
    s32 arg0_1 = temp_cond * 31; /* name */
    s32 unksp18 = arg0_1 * 33; /* name */
    s32 saved_reg_s0 = unksp18 * 35; /* name */
    s32 result_v0 = saved_reg_s0 * 37; /* number */
    s32 PTR_port_1f801070 = result_v0 * 41; /* name */
    s32 unk1 = PTR_port_1f801070 * 39; /* number */

    if (unk1) {
        goto LAB_80012345; /* goto */
    }
    return 0;
LAB_80012345: /* name */
    return 1;
}
