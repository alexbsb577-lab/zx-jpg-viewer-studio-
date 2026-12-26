        DEVICE ZXSPECTRUM128

        ORG #8000
START:
        DI
        LD SP, #7F00
        IM 1
        XOR A
        OUT (#FE), A

        ; 1. ????????? Screen 0 (Bank 5, #4000..#5AFF) ?????? ?????? (??????? 0, ???????? #00)
        LD A, #10
        LD BC, #7FFD
        OUT (C), A
        LD HL, #4000
        LD DE, #4001
        LD BC, 6911
        LD (HL), #00
        LDIR

        ; 2. ????????? Screen 1 (Bank 7, #C000..#DAFF) ????? ?????? (??????? #FF, ???????? #3F)
        LD A, #17
        LD BC, #7FFD
        OUT (C), A
        LD HL, #C000
        LD DE, #C001
        LD BC, 6143
        LD (HL), #FF
        LDIR
        LD HL, #D800
        LD DE, #D801
        LD BC, 767
        LD (HL), #3F
        LDIR

        ; 3. ???? ???????????? Screen 0 (#10) <-> Screen 1 (#18) ?????? ???? (50 ??)
        XOR A
        LD (FRAME), A
LOOP:
        EI
        HALT
        DI
        LD A, (FRAME)
        XOR 1
        LD (FRAME), A
        LD A, #10
        JR Z, SET_PAGE
        LD A, #18
SET_PAGE:
        LD BC, #7FFD
        OUT (C), A

        ; ????? ?? SPACE
        LD A, #7F
        IN A, (#FE)
        BIT 0, A
        JR NZ, LOOP

        LD A, #10
        LD BC, #7FFD
        OUT (C), A
        EI
        RET

FRAME:  DB 0

        EMPTYTAP "D:/ZX-JPG-Viewer/v4_gigascreen/test_50hz.tap"
        SAVETAP "D:/ZX-JPG-Viewer/v4_gigascreen/test_50hz.tap", CODE, "t50hz", #8000, $ - START, START
        SAVESNA "D:/ZX-JPG-Viewer/v4_gigascreen/test_50hz.sna", START