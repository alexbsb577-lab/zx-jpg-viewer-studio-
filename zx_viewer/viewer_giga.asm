        DEVICE ZXSPECTRUM128

PORT_CMD        EQU #63
PORT_DAT        EQU #67

HC_JPG_INIT     EQU #10
HC_JPG_DATA     EQU #11
HC_JPG_CONVERT EQU #12
HC_JPG_LOCAL EQU #13
HC_JPG_CHUNK    EQU #14
ST_JPG_READY    EQU #20
ST_JPG_ERROR EQU #21
ST_JPG_NEED_BUS EQU #28

FAT_MOUNT       EQU #6018
FAT_OPEN_ROOT   EQU #6020
FAT_OPEN_DIR    EQU #6028
FAT_READ_DIR    EQU #6030
FAT_CLUST_LBA   EQU #6038
FAT_NEXT_CLUST  EQU #6040
FAT_DEV_INIT    EQU #6048
FAT_DEV_SEL     EQU #6050
FAT_READ_SEC    EQU #6058

DRV_SEC_PER_CL  EQU #B2C6
DRV_CUR_CLUST   EQU #B2D4
DRV_CUR_LBA     EQU #B2D8
DRV_DIR_ATTR    EQU #B2F0
DRV_DIR_CLUST   EQU #B2F1
DRV_DIR_SIZE    EQU #B2F5
DRV_DIR_NAME    EQU #B2F9

        ORG #6000
        INCBIN "D:/ZX-JPG-Viewer/new_build/fat_drv.bin"

        ORG #8000
START_COLD:
        DI
        LD IY, #5C3A
        LD HL, #B300
        LD DE, #B301
        LD BC, 256
        LD (HL), #B4
        LDIR
        LD A, #FB               ; EI
        LD (#B4B4), A
        LD A, #C9               ; RET
        LD (#B4B5), A
        LD A, #B3
        LD I, A
        IM 2
        LD A, #10
        LD BC, #7FFD
        OUT (C), A
        XOR A
        LD (VAR_IN_DIR), A
        LD (VAR_DIR_DEPTH), A
        LD (VAR_CURSOR), A
        LD (VAR_SCROLL), A

MAIN_MENU:
        DI
        LD IY, #5C3A
        LD HL, #B300
        LD DE, #B301
        LD BC, 256
        LD (HL), #B4
        LDIR
        LD A, #FB               ; EI
        LD (#B4B4), A
        LD A, #C9               ; RET
        LD (#B4B5), A
        LD A, #B3
        LD I, A
        IM 2
        LD A, #10
        LD BC, #7FFD
        OUT (C), A
        CALL BUILD_LIST

REDRAW_MENU:
        DI
        LD IY, #5C3A
        LD HL, #B300
        LD DE, #B301
        LD BC, 256
        LD (HL), #B4
        LDIR
        LD A, #FB               ; EI
        LD (#B4B4), A
        LD A, #C9               ; RET
        LD (#B4B5), A
        LD A, #B3
        LD I, A
        IM 2
        LD A, #10
        LD BC, #7FFD
        OUT (C), A
        CALL CLS_SCREEN
        CALL DRAW_HEADER
        CALL DRAW_LIST

NAV_LOOP:
        DI
        LD BC, #0600
.deb_w: DEC BC
        LD A, B
        OR C
        JR NZ, .deb_w
        CALL SCAN_INPUT
        OR A
        JP Z, NAV_LOOP
        CP 1
        JP Z, NAV_UP
        CP 2
        JP Z, NAV_DOWN
        CP 3
        JP Z, NAV_ENTER
        CP 4
        JP Z, NAV_BACK
        CP 5
        JP Z, NAV_PGUP
        CP 6
        JP Z, NAV_PGDN
        JP NAV_LOOP

RESTORE_FAT_DRV:
        LD A, #10
        LD BC, #7FFD
        OUT (C), A
        LD HL, #C000
        LD DE, #6000
        LD BC, 3072
        LDIR
        RET

NAV_UP:
        LD A, (VAR_CURSOR)
        OR A
        JP Z, NAV_LOOP
        DEC A
        LD (VAR_CURSOR), A
        LD HL, VAR_SCROLL
        CP (HL)
        JP NC, .r
        LD (HL), A
.r:     CALL DRAW_LIST
        JP NAV_LOOP

NAV_DOWN:
        LD A, (VAR_CURSOR)
        INC A
        LD B, A
        LD A, (VAR_COUNT)
        CP B
        JP Z, NAV_LOOP
        JP C, NAV_LOOP
        LD A, B
        LD (VAR_CURSOR), A
        LD HL, VAR_SCROLL
        SUB (HL)
        CP 20
        JP C, .r
        INC (HL)
.r:     CALL DRAW_LIST
        JP NAV_LOOP

NAV_PGUP:
        LD A, (VAR_CURSOR)
        SUB 10
        JP NC, .ok
        XOR A
.ok:    LD (VAR_CURSOR), A
        LD HL, VAR_SCROLL
        CP (HL)
        JP NC, .r
        LD (HL), A
.r:     CALL DRAW_LIST
        JP NAV_LOOP

NAV_PGDN:
        LD A, (VAR_COUNT)
        OR A
        JP Z, NAV_LOOP
        LD A, (VAR_CURSOR)
        ADD A, 10
        LD B, A
        LD A, (VAR_COUNT)
        DEC A
        CP B
        JP NC, .ok
        LD B, A
.ok:    LD A, B
        LD (VAR_CURSOR), A
        LD HL, VAR_SCROLL
        SUB (HL)
        CP 20
        JP C, .r
        LD A, (VAR_CURSOR)
        SUB 19
        LD (HL), A
.r:     CALL DRAW_LIST
        JP NAV_LOOP

NAV_ENTER:
        LD A, (VAR_IN_DIR)
        OR A
        JP NZ, .open_item

        LD A, (VAR_CURSOR)
        LD (VAR_DEV), A
        CALL FAT_DEV_SEL
        CALL FAT_DEV_INIT
        JP C, .disk_err
        CALL FAT_MOUNT
        JP C, .disk_err
        CALL FAT_OPEN_ROOT
        JP C, .disk_err

        LD A, 1
        LD (VAR_IN_DIR), A
        XOR A
        LD (VAR_DIR_DEPTH), A
        LD (VAR_CURSOR), A
        LD (VAR_SCROLL), A
        JP MAIN_MENU

.disk_err:
        LD HL, STR_ERR_DISK
        CALL DRAW_STATUS_MSG
        JP NAV_LOOP

.open_item:
        LD A, (VAR_COUNT)
        OR A
        JP Z, NAV_LOOP
        CALL GET_CUR_ITEM
        LD A, (HL)
        BIT 4, A
        JP Z, .is_file

        INC HL
        LD A, (HL)
        INC HL
        OR (HL)
        INC HL
        OR (HL)
        INC HL
        OR (HL)
        JP Z, NAV_BACK

        DEC HL
        DEC HL
        DEC HL
        LD DE, DRV_CUR_CLUST
        LD BC, 4
        LDIR
        LD A, (VAR_DEV)
        CALL FAT_OPEN_DIR
        LD HL, VAR_DIR_DEPTH
        INC (HL)
        XOR A
        LD (VAR_CURSOR), A
        LD (VAR_SCROLL), A
        JP MAIN_MENU

.is_file:
        INC HL
        LD DE, FILE_CLUST
        LD BC, 8
        LDIR
        CALL LOAD_AND_VIEW_JPG
        LD A, (VIEW_ACTION)
        CP 1
        JP Z, .next_jpg
        CP 3
        JP Z, .prev_jpg
        LD A, 4
        LD (LAST_KEY), A
        JP REDRAW_MENU

.next_jpg:
        LD A, (VAR_CURSOR)
        LD C, A
.nxt_l: INC C
        LD A, (VAR_COUNT)
        CP C
        JP Z, .end_list
        JP C, .end_list
        LD A, C
        LD (VAR_CURSOR), A
        CALL GET_CUR_ITEM
        LD A, (HL)
        BIT 4, A
        JP NZ, .nxt_l
        PUSH HL
        LD HL, VAR_SCROLL
        LD A, (VAR_CURSOR)
        SUB (HL)
        POP HL
        CP 20
        JP C, .is_file
        PUSH HL
        LD A, (VAR_CURSOR)
        SUB 19
        LD (VAR_SCROLL), A
        POP HL
        JP .is_file

.prev_jpg:
        LD A, (VAR_CURSOR)
        OR A
        JP Z, .end_list
        LD C, A
.prv_l: DEC C
        LD A, C
        LD (VAR_CURSOR), A
        CALL GET_CUR_ITEM
        LD A, (HL)
        BIT 4, A
        JP Z, .found_p
        LD A, C
        OR A
        JP NZ, .prv_l
        JP .end_list
.found_p:
        PUSH HL
        LD HL, VAR_SCROLL
        LD A, (VAR_CURSOR)
        CP (HL)
        POP HL
        JP NC, .is_file
        LD (VAR_SCROLL), A
        JP .is_file

.end_list:
        LD A, 3
        LD (LAST_KEY), A
        JP REDRAW_MENU

NAV_BACK:
        LD A, (VAR_IN_DIR)
        OR A
        JP Z, NAV_LOOP
        LD A, (VAR_DIR_DEPTH)
        OR A
        JP Z, .to_main
        XOR A
        LD (VAR_DIR_DEPTH), A
        LD (VAR_CURSOR), A
        LD (VAR_SCROLL), A
        LD A, (VAR_DEV)
        CALL FAT_OPEN_ROOT
        JP MAIN_MENU
.to_main:
        XOR A
        LD (VAR_IN_DIR), A
        LD (VAR_DIR_DEPTH), A
        LD (VAR_CURSOR), A
        LD (VAR_SCROLL), A
        JP MAIN_MENU

BUILD_LIST:
        LD A, (VAR_IN_DIR)
        OR A
        JP NZ, .read_dir

        LD A, 3
        LD (VAR_COUNT), A
        LD DE, FILE_LIST
        LD HL, STR_DEV0
        CALL .copy_dev
        LD HL, STR_DEV1
        CALL .copy_dev
        LD HL, STR_DEV2
        CALL .copy_dev
        RET

.copy_dev:
        LD A, #10
        LD (DE), A
        INC DE
        XOR A
        LD B, 8
.z8:    LD (DE), A
        INC DE
        DJNZ .z8
        LD B, 39
.c39:   LD A, (HL)
        OR A
        JP Z, .p39
        LD (DE), A
        INC HL
        INC DE
        DJNZ .c39
        RET
.p39:   LD A, ' '
        LD (DE), A
        INC DE
        DJNZ .p39
        RET

.read_dir:
        XOR A
        LD (VAR_COUNT), A
        LD DE, FILE_LIST
        LD A, #10
        LD (DE), A
        INC DE
        XOR A
        LD B, 8
.ddz:   LD (DE), A
        INC DE
        DJNZ .ddz
        LD A, '.'
        LD (DE), A
        INC DE
        LD (DE), A
        INC DE
        XOR A
        LD (DE), A
        LD HL, FILE_LIST + 48
        LD (VAR_LIST_PTR), HL
        LD A, 1
        LD (VAR_COUNT), A

.rd_loop:
        LD A, (VAR_COUNT)
        CP 64
        RET NC

        LD A, (VAR_DEV)
        CALL FAT_READ_DIR
        RET C
        OR A
        RET Z

        LD A, (DRV_DIR_NAME)
        OR A
        RET Z

        LD A, (DRV_DIR_ATTR)
        AND #06
        JP NZ, .rd_loop

        LD A, (DRV_DIR_ATTR)
        BIT 4, A
        JP Z, .chk_file

        LD A, (DRV_DIR_NAME)
        CP '.'
        JP NZ, .add_ent
        LD A, (DRV_DIR_NAME+1)
        OR A
        JP Z, .rd_loop
        CP ' '
        JP Z, .rd_loop
        JP .add_ent

.chk_file:
        LD A, (DRV_DIR_SIZE+3)
        OR A
        JP NZ, .rd_loop
        LD A, (DRV_DIR_SIZE+2)
        CP ST_JPG_READY
        JP NC, .rd_loop
        LD HL, (DRV_DIR_SIZE)
        LD A, H
        OR L
        LD HL, (DRV_DIR_SIZE+2)
        OR H
        OR L
        JP Z, .rd_loop

        LD HL, DRV_DIR_NAME
        CALL CHECK_JPG_EXT
        JP NZ, .rd_loop

.add_ent:
        LD DE, (VAR_LIST_PTR)
        LD A, (DRV_DIR_ATTR)
        AND #DF
        LD (DE), A
        INC DE
        LD HL, DRV_DIR_CLUST
        LD BC, 8
        LDIR

        PUSH DE
        LD HL, DRV_DIR_NAME
        LD B, 36
.nm_cp: LD A, (HL)
        LD (DE), A
        INC HL
        INC DE
        OR A
        JP Z, .nm_ok
        DJNZ .nm_cp
        XOR A
        LD (DE), A
.nm_ok: POP HL
        LD DE, 39
        ADD HL, DE
        LD (VAR_LIST_PTR), HL

        LD HL, VAR_COUNT
        INC (HL)
        JP .rd_loop

CHECK_JPG_EXT:
        LD B, 0
.len:   LD A, (HL)
        OR A
        JP Z, .chk
        INC HL
        INC B
        JP .len
.chk:   LD A, B
        CP 5
        JP C, .no
        DEC HL
        LD A, (HL)
        AND #DF
        CP 'G'
        JP NZ, .jpeg
        DEC HL
        LD A, (HL)
        AND #DF
        CP 'P'
        JP NZ, .no
        DEC HL
        LD A, (HL)
        AND #DF
        CP 'J'
        JP NZ, .no
        DEC HL
        LD A, (HL)
        CP '.'
        RET
.jpeg:  LD A, B
        CP 6
        JP C, .no
        LD A, (HL)
        AND #DF
        CP 'G'
        JP NZ, .no
        DEC HL
        LD A, (HL)
        AND #DF
        CP 'E'
        JP NZ, .no
        DEC HL
        LD A, (HL)
        AND #DF
        CP 'P'
        JP NZ, .no
        DEC HL
        LD A, (HL)
        AND #DF
        CP 'J'
        JP NZ, .no
        DEC HL
        LD A, (HL)
        CP '.'
        RET
.no:    OR 1
        RET
LOAD_AND_VIEW_JPG:
        DI
        LD HL, #B300
        LD DE, #B301
        LD BC, 256
        LD (HL), #B4
        LDIR
        LD A, #FB
        LD (#B4B4), A
        LD A, #C9
        LD (#B4B5), A
        LD A, #B3
        LD I, A
        IM 2
 LD IY, #5C3A
 LD A, #10
 LD BC, #7FFD
 OUT (C), A
 CALL CLS_SCREEN
 CALL DRAW_HEADER
 LD HL, STR_LOADING
 CALL DRAW_STATUS_MSG
 XOR A
 LD (#B2C5), A
 IN A, (PORT_DAT)
 LD A, HC_JPG_LOCAL
 OUT (PORT_CMD), A
 LD A, (FILE_CLUST)
 OUT (PORT_CMD), A
 LD A, (FILE_CLUST+1)
 OUT (PORT_CMD), A
 LD A, (FILE_CLUST+2)
 OUT (PORT_CMD), A
 LD A, (FILE_SIZE)
 OUT (PORT_CMD), A
 LD A, (FILE_SIZE+1)
 OUT (PORT_CMD), A
 LD A, (FILE_SIZE+2)
 OUT (PORT_CMD), A
 LD A, (FILE_SIZE+3)
 OUT (PORT_CMD), A
 LD BC, 3000
.lw: DEC BC
 LD A, B
 OR C
 JP NZ, .lw
.lwait: IN A, (PORT_CMD)
 CP ST_JPG_READY
 JP Z, .recv
 CP ST_JPG_NEED_BUS
 JP Z, .bus_fb
 CP ST_JPG_ERROR
 JP NC, .load_err
 JP .lwait
.bus_fb: LD A, HC_JPG_INIT
 CALL SEND_CMD_SIMPLE
 LD BC, 2000
.wi: DEC BC
 LD A, B
 OR C
 JP NZ, .wi
 LD HL, FILE_CLUST
 LD DE, DRV_CUR_CLUST
 LD BC, 4
 LDIR
 LD HL, FILE_SIZE
 LD DE, REM_BYTES
 LD BC, 4
 LDIR

.cl_loop:
        CALL IS_REM_ZERO
        JP Z, .do_convert
        LD A, (VAR_DEV)
        CALL FAT_CLUST_LBA
        LD A, (DRV_SEC_PER_CL)
        LD (SEC_LEFT), A

.sec_loop:
        CALL IS_REM_ZERO
        JP Z, .do_convert
        LD HL, (DRV_CUR_LBA)
        LD DE, (DRV_CUR_LBA+2)
        LD IX, SEC_BUF
        LD A, (VAR_DEV)
        CALL FAT_READ_SEC
        JP C, .err_sd

        CALL CALC_CHUNK_LEN
        PUSH BC
        LD A, HC_JPG_DATA
        CALL SEND_CMD_SIMPLE
        POP BC

        PUSH BC
        LD HL, SEC_BUF
.tx:    LD A, (HL)
        OUT (PORT_DAT), A
        INC HL
        NOP
        NOP
        NOP
        NOP
        DEC BC
        LD A, B
        OR C
        JP NZ, .tx
        POP BC

        PUSH BC
        LD BC, 120
.fl:    DEC BC
        LD A, B
        OR C
        JP NZ, .fl
        POP BC

        CALL SUB_REM_BYTES
        CALL INC_CUR_LBA
        LD HL, SEC_LEFT
        DEC (HL)
        JP NZ, .sec_loop

        LD A, (VAR_DEV)
        CALL FAT_NEXT_CLUST
        JP NC, .cl_loop

.do_convert:
        LD HL, STR_DECODING
        CALL DRAW_STATUS_MSG
        XOR A
        LD (JPG_MODE), A
        LD HL, 0
        LD (JPG_PAN_X), HL
        LD (JPG_PAN_Y), HL

        CALL SEND_CONVERT_CMD
        LD BC, 3000
.cw:    DEC BC
        LD A, B
        OR C
        JP NZ, .cw

.wait:  IN A, (PORT_CMD)
        CP ST_JPG_READY
        JP Z, .recv
        CP ST_JPG_ERROR
        JP NC, .load_err
        JP .wait

.recv:
        DI
        LD A, #15
        LD BC, #7FFD
        OUT (C), A
        LD HL, #C000
        LD BC, 6912
        CALL READ_PORT_SYNC
        LD A, #17
        LD BC, #7FFD
        OUT (C), A
        LD HL, #C000
        LD BC, 6912
        CALL READ_PORT_SYNC
        LD A, #10
        LD BC, #7FFD
        OUT (C), A
        CALL VIEW_GIGASCREEN
        RET


.err_sd:
        LD HL, STR_ERR_DISK
        CALL DRAW_STATUS_MSG
        JP .ew
.load_err:
        PUSH AF
        RRA
        RRA
        RRA
        RRA
        AND #0F
        ADD A, '0'
        CP '9'+1
        JP C, .h1
        ADD A, 7
.h1:    LD (STR_ERR_CODE), A
        POP AF
        AND #0F
        ADD A, '0'
        CP '9'+1
        JP C, .h2
        ADD A, 7
.h2:    LD (STR_ERR_CODE+1), A
        LD HL, STR_ERR_JPG
        CALL DRAW_STATUS_MSG
.ew:    LD B, 100
.p:     EI
        HALT
        DEC B
        JP NZ, .p
        DI
        RET

READ_PORT_SYNC:
        IN A, (PORT_DAT)
        LD (HL), A
        INC HL
        NOP
        DEC BC
        LD A, B
        OR C
        JP NZ, READ_PORT_SYNC
        RET

G_CHUNK_IDX: DB 0

READ_CHUNKS_256:
.blk:   PUSH BC
        LD A, (G_CHUNK_IDX)
        LD C, A
        AND 1
        OR #40
        LD E, A
        LD A, HC_JPG_CHUNK
        OUT (PORT_CMD), A
        LD A, C
        OUT (PORT_CMD), A
        XOR A
        OUT (PORT_CMD), A
        OUT (PORT_CMD), A
        OUT (PORT_CMD), A
        OUT (PORT_CMD), A
        OUT (PORT_CMD), A
        OUT (PORT_CMD), A
.waitc: IN A, (PORT_CMD)
        CP E
        JP NZ, .waitc
        LD B, 0
.byte:  IN A, (PORT_DAT)
        LD (HL), A
        INC HL
        DJNZ .byte
        LD A, (G_CHUNK_IDX)
        INC A
        LD (G_CHUNK_IDX), A
        POP BC
        DJNZ .blk
        RET


VIEW_GIGASCREEN:
        DI
        LD HL, #B300
        LD DE, #B301
        LD BC, 256
        LD (HL), #B4
        LDIR
        LD A, #FB               ; EI
        LD (#B4B4), A
        LD A, #C9               ; RET
        LD (#B4B5), A
        LD A, #B3
        LD I, A
        IM 2
        XOR A
        OUT (#FE), A
        LD (CUR_FRAME), A
        LD (VIEW_ACTION), A

.loop:
 EI
 HALT
 DI
 LD A, (CUR_FRAME)
 XOR 1
 LD (CUR_FRAME), A
 LD A, #10
 JP Z, .sw
 LD A, #18
.sw: LD BC, #7FFD
 OUT (C), A
.after_frame:
        LD A, (CUR_FRAME)
        OR A
        LD A, #10
        JP Z, .rst7
        LD A, #18
.rst7:  LD BC, #7FFD
        OUT (C), A

        CALL POLL_VIEW_KEYS
        LD A, (VIEW_ACTION)
        OR A
        JP Z, .loop

        LD A, #10
        LD BC, #7FFD
        OUT (C), A
.rel:   LD A, #7F
        IN A, (#FE)
        BIT 0, A
        JP Z, .rel
        LD A, #BF
        IN A, (#FE)
        BIT 0, A
        JP Z, .rel
        LD A, #EF
        IN A, (#FE)
        AND #19
        CP #19
        JP NZ, .rel
        LD A, #FD
        IN A, (#FE)
        BIT 0, A
        JP Z, .rel
        LD A, #FB
        IN A, (#FE)
        BIT 0, A
        JP Z, .rel
        RET

WAIT_TOP_BORDER:
        LD BC, 729
.w:     DEC BC
        LD A, B
        OR C
        JP NZ, .w
        RET

POLL_VIEW_KEYS:
        LD A, #7F
        IN A, (#FE)
        BIT 0, A
        JP Z, .exit

        LD A, #BF
        IN A, (#FE)
        BIT 0, A
        JP Z, .next

        LD A, #EF
        IN A, (#FE)
        BIT 4, A
        JP Z, .next
        BIT 0, A
        JP Z, .next
        BIT 3, A
        JP Z, .prev

        LD A, #FD
        IN A, (#FE)
        BIT 0, A
        JP Z, .next

        LD A, #FB
        IN A, (#FE)
        BIT 0, A
        JP Z, .prev

        IN A, (#1F)
        CP #FF
        JP Z, .none
        BIT 2, A
        JP NZ, .next
        BIT 3, A
        JP NZ, .prev

.none:  XOR A
        LD (VIEW_ACTION), A
        RET
.next:  LD A, 1
        LD (VIEW_ACTION), A
        RET
.prev:  LD A, 3
        LD (VIEW_ACTION), A
        RET
.exit:  LD A, 2
        LD (VIEW_ACTION), A
        RET

SEND_CMD_SIMPLE:
        OUT (PORT_CMD), A
        XOR A
        LD B, 7
.z:     OUT (PORT_CMD), A
        DEC B
        JP NZ, .z
        LD BC, 300
.w:     DEC BC
        LD A, B
        OR C
        JP NZ, .w
        RET

SEND_CONVERT_CMD:
        LD A, HC_JPG_CONVERT
        OUT (PORT_CMD), A
        LD A, (JPG_MODE)
        OUT (PORT_CMD), A
        LD A, (JPG_PAN_X)
        OUT (PORT_CMD), A
        LD A, (JPG_PAN_X+1)
        OUT (PORT_CMD), A
        LD A, (JPG_PAN_Y)
        OUT (PORT_CMD), A
        LD A, (JPG_PAN_Y+1)
        OUT (PORT_CMD), A
        XOR A
        OUT (PORT_CMD), A
        OUT (PORT_CMD), A
        RET

IS_REM_ZERO:
        LD HL, REM_BYTES
        LD A, (HL)
        INC HL
        OR (HL)
        INC HL
        OR (HL)
        INC HL
        OR (HL)
        RET

CALC_CHUNK_LEN:
        LD A, (REM_BYTES+2)
        LD HL, REM_BYTES+3
        OR (HL)
        JP NZ, .f512
        LD HL, (REM_BYTES)
        LD DE, 512
        OR A
        SBC HL, DE
        JP NC, .f512
        LD BC, (REM_BYTES)
        RET
.f512:  LD BC, 512
        RET

SUB_REM_BYTES:
        LD HL, (REM_BYTES)
        OR A
        SBC HL, BC
        LD (REM_BYTES), HL
        RET NC
        LD HL, (REM_BYTES+2)
        DEC HL
        LD (REM_BYTES+2), HL
        RET

INC_CUR_LBA:
        LD HL, (DRV_CUR_LBA)
        INC HL
        LD (DRV_CUR_LBA), HL
        LD A, H
        OR L
        RET NZ
        LD HL, (DRV_CUR_LBA+2)
        INC HL
        LD (DRV_CUR_LBA+2), HL
        RET

GET_CUR_ITEM:
        LD A, (VAR_CURSOR)
        LD L, A
        LD H, 0
        ADD HL, HL
        ADD HL, HL
        ADD HL, HL
        ADD HL, HL
        LD D, H
        LD E, L
        ADD HL, HL
        ADD HL, DE
        LD DE, FILE_LIST
        ADD HL, DE
        RET
CLS_SCREEN:
        LD A, 1
        OUT (#FE), A
        LD HL, #4000
        LD DE, #4001
        LD BC, 6143
        LD (HL), 0
        LDIR
        LD HL, #5800
        LD DE, #5801
        LD BC, 767
        LD (HL), #0F
        LDIR
        RET

DRAW_HEADER:
        LD HL, #5800
        LD DE, #5801
        LD BC, 31
        LD (HL), #28
        LDIR
        LD BC, #0006
        LD HL, STR_TITLE
        JP PRINT_STR_8X6

DRAW_STATUS_MSG:
        PUSH HL
        LD HL, #5AE0
        LD DE, #5AE1
        LD BC, 31
        LD (HL), #16
        LDIR
        LD B, 23
        CALL CLEAR_CHAR_LINE
        POP HL
        LD BC, #1706
        JP PRINT_STR_8X6

DRAW_LIST:
        LD B, 1
.clr:   PUSH BC
        CALL CLEAR_CHAR_LINE
        POP BC
        INC B
        LD A, B
        CP 22
        JP NZ, .clr
        LD A, (VAR_COUNT)
        OR A
        RET Z
        LD A, (VAR_SCROLL)
        LD C, A
        LD B, 2
.row:   LD A, (VAR_COUNT)
        CP C
        RET Z
        RET C
        PUSH BC
        LD L, C
        LD H, 0
        ADD HL, HL
        ADD HL, HL
        ADD HL, HL
        ADD HL, HL
        LD D, H
        LD E, L
        ADD HL, HL
        ADD HL, DE
        LD DE, FILE_LIST
        ADD HL, DE
        LD A, (VAR_CURSOR)
        CP C
        LD A, #0F
        JP NZ, .attr
        LD A, #30
.attr:  PUSH BC
        PUSH HL
        CALL SET_LINE_ATTR
        POP HL
        POP BC
        LD DE, 9
        ADD HL, DE
        LD C, 6
        CALL PRINT_STR_8X6
        POP BC
        INC C
        INC B
        LD A, B
        CP 22
        JP NZ, .row
        RET

CLEAR_CHAR_LINE:
        LD A, B
        AND #18
        OR #40
        LD H, A
        LD A, B
        AND #07
        RRCA
        RRCA
        RRCA
        LD L, A
        LD B, 8
.l:     PUSH BC
        PUSH HL
        LD D, H
        LD E, L
        INC DE
        LD BC, 31
        LD (HL), 0
        LDIR
        POP HL
        INC H
        POP BC
        DEC B
        JP NZ, .l
        RET

SET_LINE_ATTR:
        LD L, B
        LD H, 0
        ADD HL, HL
        ADD HL, HL
        ADD HL, HL
        ADD HL, HL
        ADD HL, HL
        LD DE, #5800
        ADD HL, DE
        LD D, H
        LD E, L
        INC DE
        LD BC, 31
        LD (HL), A
        LDIR
        RET

PRINT_STR_8X6:
.ch:    LD A, (HL)
        OR A
        RET Z
        INC HL
        CP 32
        JP Z, .space
        JP NC, .ok_ch
        LD A, 32
.ok_ch: PUSH HL
        PUSH BC

        LD L, A
        LD H, 0
        ADD HL, HL
        ADD HL, HL
        ADD HL, HL
        LD DE, FONT_DATA
        ADD HL, DE
        EX DE, HL

        LD A, B
        AND #18
        OR #40
        LD H, A
        LD A, B
        AND #07
        RRCA
        RRCA
        RRCA
        LD B, A
        LD A, C
        SRL A
        SRL A
        SRL A
        OR B
        LD L, A

        LD A, C
        AND 7
        LD C, A

        LD B, 8
.px:    PUSH BC
        LD A, (DE)
        INC DE
        OR A
        JP Z, .skip_px
        PUSH DE
        LD D, A
        LD E, 0
        LD A, C
        OR A
        JP Z, .no_sh
.sh:    SRL D
        RR E
        DEC A
        JP NZ, .sh
.no_sh: LD A, (HL)
        OR D
        LD (HL), A
        LD A, E
        OR A
        JP Z, .no_r
        INC L
        LD A, (HL)
        OR E
        LD (HL), A
        DEC L
.no_r:  POP DE
.skip_px:
        POP BC
        INC H
        DEC B
        JP NZ, .px

        POP BC
        POP HL
.space: LD A, C
        ADD A, 6
        LD C, A
        CP 247
        JP C, .ch
        RET

SCAN_INPUT:
        IN A, (#1F)
        CP #FF
        JP Z, .kbd
        BIT 3, A
        LD B, 1
        JP NZ, .deb
        BIT 2, A
        LD B, 2
        JP NZ, .deb
        BIT 1, A
        LD B, 5
        JP NZ, .deb
        BIT 0, A
        LD B, 6
        JP NZ, .deb
        BIT 4, A
        LD B, 3
        JP NZ, .deb
.kbd:   LD A, #F7
        IN A, (#FE)
        BIT 4, A
        LD B, 5
        JP Z, .deb
        LD A, #EF
        IN A, (#FE)
        BIT 4, A
        LD B, 2
        JP Z, .deb
        BIT 3, A
        LD B, 1
        JP Z, .deb
        BIT 2, A
        LD B, 6
        JP Z, .deb
        BIT 0, A
        LD B, 3
        JP Z, .deb
        LD A, #FB
        IN A, (#FE)
        BIT 0, A
        LD B, 1
        JP Z, .deb
        LD A, #FD
        IN A, (#FE)
        BIT 0, A
        LD B, 2
        JP Z, .deb
        LD A, #BF
        IN A, (#FE)
        BIT 0, A
        LD B, 3
        JP Z, .deb
        LD A, #7F
        IN A, (#FE)
        BIT 0, A
        LD B, 4
        JP Z, .deb
        XOR A
        LD (LAST_KEY), A
        RET
.deb:   LD A, (LAST_KEY)
        CP B
        LD A, 0
        RET Z
        LD A, B
        LD (LAST_KEY), A
        RET

STR_TITLE:      DB "PI-MUSICA JPG VIEWER (102-COLOR GIGA)", 0
STR_DEV0:       DB "1. Z-Controller SD", 0
STR_DEV1:       DB "2. DivMMC Master SD", 0
STR_DEV2:       DB "3. DivMMC Slave SD", 0
STR_ERR_DISK:   DB "Drive Init / Mount Error!", 0
STR_LOADING:    DB "Loading JPG from SD...", 0
STR_DECODING:   DB "Decoding on RP2350B...", 0
STR_ERR_JPG:    DB "JPEG Error: "
STR_ERR_CODE:   DB "00", 0

VAR_IN_DIR:     DB 0
VAR_DIR_DEPTH:  DB 0
VAR_DEV:        DB 0
VAR_COUNT:      DB 0
VAR_CURSOR:     DB 0
VAR_SCROLL:     DB 0
VAR_LIST_PTR:   DW 0
LAST_KEY:       DB 0
VIEW_ACTION:    DB 0

FILE_CLUST:     DS 4
FILE_SIZE:      DS 4
REM_BYTES:      DS 4
SEC_LEFT:       DB 0

JPG_MODE:       DB 0
JPG_PAN_X:      DW 0
JPG_PAN_Y:      DW 0
CUR_FRAME:      DB 0

        ASSERT $ <= #9800
        ORG #9800
FONT_DATA:
        INCBIN "D:/EMUL/pentevo/zx-evo-master/pentevo/test/font6x8.bin"

        ORG #A000
SEC_BUF:
        DS 512

        ORG #A200
FILE_LIST:
        DS 3072
        ASSERT $ <= #B100

        PAGE 0
 SAVEBIN "D:/ZX-JPG-Viewer/v4_gigascreen/viewer_giga.bin", #6000, #5200
 EMPTYTAP "D:/ZX-JPG-Viewer/v4_gigascreen/viewer_giga.tap"
 SAVETAP "D:/ZX-JPG-Viewer/v4_gigascreen/viewer_giga.tap", CODE, "jpgview", #6000, #5200, START_COLD
 SAVESNA "D:/ZX-JPG-Viewer/v4_gigascreen/viewer_giga.sna", START_COLD



