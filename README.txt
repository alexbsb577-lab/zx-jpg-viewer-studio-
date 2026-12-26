ZX-JPG Gigascreen Viewer & Converter — Полный комплект проекта (2026-12-26 13:19:12)

1. \firmware_rp2350\
   - soundsinth_firmware_jpg.uf2 : Актуальная прошивка для контроллера Pi-Musica (RP2350B).
   - jpg_gigascreen.h / .cpp     : Декодер Baseline JPEG (с автоделителем 1:1..1:8) и квантователь в 102-цветный Gigascreen.
   - Активный пресет             : mode=0; dither=26%; sat=83%; gamma=0.95; contrast=135%; gray=12; flicker=3; brightOnly=0.
   - Разметка 4 МБ PSRAM         : Out=0x080000 (13824 Б), Work=0x090000, Raw=0x0D0000 (до 1 МБ), RGB=0x1D0000 (лимит 0x1A0000).

2. \zx_viewer\
   - viewer_giga.sna / .tap      : Снапшот и ленточный образ вьювера для ZX Spectrum 128K (Bank 5 & Bank 7, 50 Гц IM 2).
   - viewer_giga.asm             : Исходный код для sjasmplus (прямая загрузка JPG с SD/USB по команде HC_JPG_LOCAL = 0x13).

3. \windows_studio\
   - ZX_GigaStudio.exe           : Автономная утилита для Windows (вкладка 1: пакетный конвертер в Baseline JPG; вкладка 2: лаборатория Gigascreen 2x).
