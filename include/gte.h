#ifndef GTE_H
#define GTE_H

/* the numbers that DMPSX inserts */
#define gte_rtps() __asm__ volatile("nop; nop; cop2 0x0180001")
#define gte_rtpt() __asm__ volatile("nop; nop; cop2 0x0280030")

/* not from Sony, one instruction each */
#define set_xy0(value) __asm__ volatile("mtc2 %0, $0" : : "r"(value))
#define set_z0(value) __asm__ volatile("mtc2 %0, $1" : : "r"(value))
#define set_xy1(value) __asm__ volatile("mtc2 %0, $2" : : "r"(value))
#define set_z1(value) __asm__ volatile("mtc2 %0, $3" : : "r"(value))
#define set_xy2(value) __asm__ volatile("mtc2 %0, $4" : : "r"(value))
#define set_z2(value) __asm__ volatile("mtc2 %0, $5" : : "r"(value))
#define get_flags(value) __asm__ volatile("cfc2 %0, $31" : "=r"(value))
#define get_sz1(value) __asm__ volatile("mfc2 %0, $17" : "=r"(value))
#define get_sz2(value) __asm__ volatile("mfc2 %0, $18" : "=r"(value))
#define get_sz3(value) __asm__ volatile("mfc2 %0, $19" : "=r"(value))
#define store_sxy0(place) __asm__ volatile("swc2 $12, %0" : "=m"(place))
#define store_sxy1(place) __asm__ volatile("swc2 $13, %0" : "=m"(place))
#define store_sxy2(place) __asm__ volatile("swc2 $14, %0" : "=m"(place))

#endif
