.ifndef .L_GTE_MACRO_INC
.L_GTE_MACRO_INC:

.macro cop2op fake_op, op, gbg = 0, sf = 1, mx = 0, v = 0, cv = 0, lm = 0
    cop2 \fake_op << 20 | \gbg << 20 | \sf << 19 | \mx << 17 | \v << 15 | \cv << 13 | \lm << 10 | \op
.endm

.macro rtps
    cop2op 0x01, 0x01
.endm

.macro rtpt
    cop2op 0x02, 0x30
.endm

.macro dpcl
    cop2op 0x06, 0x29
.endm

.macro dpcs
    cop2op 0x07, 0x10
.endm

.macro dpct
    cop2op 0x0F, 0x2A
.endm

.macro intpl
    cop2op 0x09, 0x11
.endm

.macro ncs
    cop2op 0x0C, 0x1E, lm = 1
.endm

.macro nct
    cop2op 0x0D, 0x20, lm = 1
.endm

.macro ncds
    cop2op 0x0E, 0x13, lm = 1
.endm

.macro ncdt
    cop2op 0x0F, 0x16, lm = 1
.endm

.macro nccs
    cop2op 0x10, 0x1B, lm = 1
.endm

.macro ncct
    cop2op 0x11, 0x3F, lm = 1
.endm

.macro cdp
    cop2op 0x12, 0x14, lm = 1
.endm

.macro cc
    cop2op 0x13, 0x1C, lm = 1
.endm

.macro nclip
    cop2op 0x14, 0x06, sf = 0
.endm

.macro avsz3
    cop2op 0x15, 0x2D
.endm

.macro avsz4
    cop2op 0x16, 0x2E
.endm

.macro mvmva sf, mx, v, cv, lm
    cop2op 0x04, 0x12, sf = \sf, mx = \mx, v = \v, cv = \cv, lm = \lm
.endm

.macro sqr sf
    cop2op 0x0A, 0x28, sf = \sf, lm = 1
.endm

.macro op sf
    cop2op 0x17, 0x0C, sf = \sf
.endm

.macro gpf sf
    cop2op 0x19, 0x3D, sf = \sf
.endm

.macro gpl sf
    cop2op 0x1A, 0x3E, sf = \sf
.endm

.macro rtv0
    mvmva       1, 0, 0, 3, 0
.endm

.macro rtv1
    mvmva       1, 0, 1, 3, 0
.endm

.macro rtv2
    mvmva       1, 0, 2, 3, 0
.endm

.macro rtir12
    mvmva       1, 0, 3, 3, 0
.endm

.macro rtir0
    mvmva       0, 0, 3, 3, 0
.endm

.macro rtv0tr
    mvmva       1, 0, 0, 0, 0
.endm

.macro rtv1tr
    mvmva       1, 0, 1, 0, 0
.endm

.macro rtv2tr
    mvmva       1, 0, 2, 0, 0
.endm

.macro rtirtr
    mvmva       1, 0, 3, 0, 0
.endm

.macro rtv0bk
    mvmva       1, 0, 0, 1, 0
.endm

.macro rtv1bk
    mvmva       1, 0, 1, 1, 0
.endm

.macro rtv2bk
    mvmva       1, 0, 2, 1, 0
.endm

.macro rtirbk
    mvmva       1, 0, 3, 1, 0
.endm

.macro ll
    mvmva       1, 1, 0, 3, 1
.endm

.macro llv0
    mvmva       1, 1, 0, 3, 0
.endm

.macro llv1
    mvmva       1, 1, 1, 3, 0
.endm

.macro llv2
    mvmva       1, 1, 2, 3, 0
.endm

.macro llvir
    mvmva       1, 1, 3, 3, 0
.endm

.macro llv0tr
    mvmva       1, 1, 0, 0, 0
.endm

.macro llv1tr
    mvmva       1, 1, 1, 0, 0
.endm

.macro llv2tr
    mvmva       1, 1, 2, 0, 0
.endm

.macro llirtr
    mvmva       1, 1, 3, 0, 0
.endm

.macro llv0bk
    mvmva       1, 1, 0, 1, 0
.endm

.macro llv1bk
    mvmva       1, 1, 1, 1, 0
.endm

.macro llv2bk
    mvmva       1, 1, 2, 1, 0
.endm

.macro llirbk
    mvmva       1, 1, 3, 1, 0
.endm

.macro lc
    mvmva       1, 2, 3, 1, 1
.endm

.macro lcv0
    mvmva       1, 2, 0, 3, 0
.endm

.macro lcv1
    mvmva       1, 2, 1, 3, 0
.endm

.macro lcv2
    mvmva       1, 2, 2, 3, 0
.endm

.macro lcvir
    mvmva       1, 2, 3, 3, 0
.endm

.macro lcv0tr
    mvmva       1, 2, 0, 0, 0
.endm

.macro lcv1tr
    mvmva       1, 2, 1, 0, 0
.endm

.macro lcv2tr
    mvmva       1, 2, 2, 0, 0
.endm

.macro lcirtr
    mvmva       1, 2, 3, 0, 0
.endm

.macro lev0bk
    mvmva       1, 2, 0, 1, 0
.endm

.macro lev1bk
    mvmva       1, 2, 1, 1, 0
.endm

.macro lev2bk
    mvmva       1, 2, 2, 1, 0
.endm

.macro leirbk
    mvmva       1, 2, 3, 1, 0
.endm

.macro op12
    op          1
.endm

.macro op0
    op          0
.endm

.macro gpf12
    gpf         1
.endm

.macro gpf0
    gpf         0
.endm

.macro gpl12
    gpl         1
.endm

.macro gpl0
    gpl         0
.endm

.endif
