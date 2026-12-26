// SPDX-License-Identifier: MIT
// РџСЂРѕС€РёРІРєР° РїР»Р°С‚С‹. Р Р°СЃРєР»Р°РґРєР° РїРѕ СЏРґСЂР°Рј:
//
//   Core1 - С€РёРЅР° Z80 Р±РµР· РћРЎ: PIO+DMA+IRQ, HostProtocol, С†РёРєР» СЃРµР°РЅСЃР°
//   (Р·Р°РіСЂСѓР·РєР° С‚СЂРµРєР°, С‚РµР»РµРјРµС‚СЂРёСЏ). Р—Р°РїСѓСЃРєР°РµС‚СЃСЏ РёР· main() РѕРґРЅРѕР№ Р»СЏРјР±РґРѕР№ Рё
//   РЅРµ РІРѕР·РІСЂР°С‰Р°РµС‚СЃСЏ.
//
//   Core0 - main() РґРµР»Р°РµС‚ СЂР°РЅРЅСЋСЋ РёРЅРёС†РёР°Р»РёР·Р°С†РёСЋ (GPIO, PSRAM, С‚Р°РєС‚С‹),
//   Р·Р°РїСѓСЃРєР°РµС‚ Core1 Рё СЃС‚Р°РЅРѕРІРёС‚СЃСЏ СЏРґСЂРѕРј FreeRTOS СЃ Р·Р°РґР°С‡Р°РјРё app_task
//   (Р·РІСѓРєРѕРІР°СЏ С†РµРїРѕС‡РєР° РїР»РµРµСЂР°) Рё log_task. РЎР°РјСѓ С†РµРїРѕС‡РєСѓ РїРѕСЂС‚ РЅРµ СЃС‚СЂРѕРёС‚: РѕРЅ
//   РґР°С‘С‚ РµР№ РІС‹РІРѕРґ Рё Р·Р°РІРѕРґРёС‚ Р·Р°РґР°С‡Сѓ.
//
// Р—Р°РіСЂСѓР·РєР° Рё СЂР°Р·Р±РѕСЂ С„Р°Р№Р»Р° С†РµР»РёРєРѕРј РЅР° Core1: РёР· ISR Р·Р°РїРёСЃРё РїРѕСЂС‚Р° РёРґСѓС‚
// С‚РѕР»СЊРєРѕ Р±Р°Р№С‚С‹ РєРѕРјР°РЅРґ Рё РґР°РЅРЅС‹С…, СЃРµСЃСЃРёСЋ Рё СЃР±СЂРѕСЃ Р·РѕРІС‘С‚ РѕСЃРЅРѕРІРЅРѕР№ РїРѕС‚РѕРє, РѕРєРЅРѕ
// BusByteSource Р¶РґС‘С‚, РѕР±СЃР»СѓР¶РёРІР°СЏ С€РёРЅСѓ Рё РєР°СЂС‚Сѓ. РљСЂРѕСЃСЃ-СЏРґРµСЂРЅРѕР№ Р±Р»РѕРєРёСЂСѓСЋС‰РµР№
// СЃРёРЅС…СЂРѕРЅРёР·Р°С†РёРё РЅРµС‚: Core0 СѓР·РЅР°С‘С‚ Рѕ РіРѕС‚РѕРІРѕРј С‚СЂРµРєРµ РїРѕ РЅРѕРјРµСЂСѓ РїРѕРєРѕР»РµРЅРёСЏ РїРµСЃРЅРё
// Рё СЃС‚СЂРѕРёС‚ TrackerEngine РїРѕРІРµСЂС… РїРµСЃРЅРё Рё Р°СЂРµРЅС‹ С‚СЂРµРєР°.
//
// HostProtocol РЅРµ РїРѕС‚РѕРєРѕР±РµР·РѕРїР°СЃРµРЅ: РІРµСЃСЊ РґРѕСЃС‚СѓРї Рє РЅРµРјСѓ (РѕР±СЂР°Р±РѕС‚С‡РёРєРё С€РёРЅС‹ Рё
// С†РёРєР» СЃРµР°РЅСЃР°) РЅР° Core1.

#include "net/hal/net.h"
#include "net/vdisk/vdisk.h"
#include "net/zxart/zxart.h"

#include <cinttypes>
#include <cstdio>
#include <cstring>
#include <iterator> // std::size
#include <new>

#include "hardware/clocks.h"
#include "hardware/dma.h"
#include "hardware/gpio.h"
#include "hardware/irq.h"
#include "hardware/structs/m33.h"
#include "hardware/structs/powman.h"
#include "hardware/structs/qmi.h"
#include "hardware/structs/scb.h"
#include "hardware/structs/sio.h"
#include "hardware/structs/systick.h"
#include "hardware/structs/watchdog.h"
#include "hardware/sync.h"
#include "hardware/uart.h"
#include "hardware/vreg.h"
#include "hardware/watchdog.h"
#include "pico/multicore.h"
#include "pico/stdio_uart.h"
#include "pico/stdlib.h"
#include "FreeRTOS.h"
#include "task.h"

#include "platform/board_info.h"
#include "platform/boot_mode.h"
#include "platform/compiler.h"
#include "platform/config_flash.h"
#include "platform/debug_ring.h"
#include "platform/log.h"
#include "platform/log_rings.h"
#include "platform/memory.h"
#include "platform/mono_time.h"
#include "platform/psram_tune.h"
#include "platform/usb_host.h"
#include "util/log_history.h"

#include "core/memory/track_memory.h"

#include "devices/storage/storage.h"
#include "devices/divmmc_card/divmmc_card.h"
#include "devices/zcontroller/zcontroller.h"
#include "devices/bdi/bdi.h"

#include "player/config/config_page.h"
#include "player/config/config_service.h"
#include "player/config/config_store.h"
#include "player/config/rom_areas.h"
#include "player/audio/audio_chain.h"
#include "player/bank/banks.h"
#include "player/base/config.h"
#include "player/state/playback.h"
#include "player/state/track.h"

#include "machine/config/config_apply.h"
#include "machine/gs/gs_bridge.h"
#include "machine/hal/host_link.h"
#include "machine/live/ay_midi_tap.h"
#include "machine/live/machine_sound.h"
#include "machine/nav/nav.h"
#include "machine/protocol/host_protocol.h"
#include "machine/session/session.h"

#include "setup/config_mode.h"
#include "setup/config_term_service.h"

#include "wifi/esp_link.h"
#include "audio/i2s_sink.h"
#include "firmware_config.h"
#include "hal/boot_save.h"
#include "hal/host_signals.h"
#include "hostlink/bus.h"
#include "hostlink/divmmc.h"
#include "hostlink/hostlink.h"
#include "log.h"
#include "psram/psram_driver.h"
#include "psram/psram_pins.h"
#include "rtos/ticks.h"
#include "stack_paint.h"
#include "usb/usb_host.h"

namespace {

// Р¤РёР·РёС‡РµСЃРєРёР№ UART РѕС‚Р»Р°РґРєРё: РїРёРЅС‹ Рё СЃРєРѕСЂРѕСЃС‚СЊ РїРµСЂРµС…РѕРґРЅРёРєР°.
constexpr int kDebugUartTxPin         = 32;
constexpr int kDebugUartRxPin         = 33;
constexpr uint32_t kDebugUartBaudRate = 115200;

using rp2350::kSysClockKhz;

// РџР°СѓР·С‹ Р·Р°РїСѓСЃРєР°: РЅР°РїСЂСЏР¶РµРЅРёРµ СЏРґСЂР° РґРѕ СЃРјРµРЅС‹ С‡Р°СЃС‚РѕС‚С‹ Рё С‡Р°СЃС‚РѕС‚Р° РґРѕ РЅР°СЃС‚СЂРѕР№РєРё
// clk_peri.
constexpr uint32_t kVregSettleMs     = 20;
constexpr uint32_t kSysClockSettleMs = 20;

// clk_peri (UART Рё SPI) - РѕС‚ clk_sys СЃ С†РµР»С‹Рј РґРµР»РёС‚РµР»РµРј 1..4: 150 РњР“С†. Р”РµР»РёС‚РµР»СЊ
// SPI РІСЃРµРіРґР° С‡С‘С‚РЅС‹Р№: РєР°СЂС‚Р° РїРѕР»СѓС‡Р°РµС‚ 37.5, 25, 18.75, 15, 12.5 РњР“С† РґРµР»РёС‚РµР»СЏРјРё
// 4..12 (РїСЂРё РґРІСѓС… С‚Р°РєС‚Р°С… РЅР° Р±РёС‚ РѕРєРѕР»Рѕ 1% СЃРµРєС‚РѕСЂРѕРІ СЃРЅРёРјР°РµС‚СЃСЏ РїРѕРІС‚РѕСЂРѕРј CRC).
// РќР° 300 РњР“С† UART РјРѕРґСѓР»СЏ Wi-Fi РЅРµ СЂР°Р±РѕС‚Р°РµС‚.
constexpr uint32_t kPeriClockDiv = 2;

machine::protocol::HostProtocol s_protocol;

// Р“Р»РѕР±Р°Р»СЊРЅС‹Р№ РѕР±СЉРµРєС‚, Р° РЅРµ static РІРЅСѓС‚СЂРё main(): Р»РѕРєР°Р»СЊРЅС‹Р№ static СЃ
// РЅРµС‚СЂРёРІРёР°Р»СЊРЅС‹Рј РєРѕРЅСЃС‚СЂСѓРєС‚РѕСЂРѕРј РґР°С‘С‚ guard-РєРѕРґ РЅР° Р°С‚РѕРјРёРєР°С… Рё WFE, Рё РІРјРµСЃС‚Рµ СЃ
// СЂР°Р±РѕС‚Р°СЋС‰РёРј FreeRTOS РІРµС€Р°РµС‚ Р·Р°РіСЂСѓР·РєСѓ РјРѕР»С‡Р°. РџРѕСЂСЏРґРѕРє РёРЅРёС†РёР°Р»РёР·Р°С†РёРё РІ РѕРґРЅРѕР№
// РµРґРёРЅРёС†Рµ С‚СЂР°РЅСЃР»СЏС†РёРё Р·Р°РґР°РЅ РїРѕСЂСЏРґРєРѕРј РѕР±СЉСЏРІР»РµРЅРёСЏ: s_protocol СЂР°РЅСЊС€Рµ s_orch.
machine::SessionOrchestrator s_orch(s_protocol);

// Р Р°СЃРєР»Р°РґРєР° PSRAM РІ СЏРґСЂРµ (СЏРґСЂРѕ СЃРѕР±РёСЂР°РµС‚СЃСЏ Рё РЅР° РџРљ) СЂР°СЃСЃС‡РёС‚Р°РЅР° РЅР°
// С‡РёРї РїР»Р°С‚С‹.
static_assert(rp2350::psram::kSizeBytes == soundsinth::memory::kPsramChipBytes, "The board PSRAM (PICO_PSRAM_SIZE_BYTES) disagrees with kPsramChipBytes");

bool s_boot_held = false; // РјР°С€РёРЅР° СѓРґРµСЂР¶Р°РЅР° РІ СЃР±СЂРѕСЃРµ СЃ РЅР°С‡Р°Р»Р° Р·Р°РіСЂСѓР·РєРё
bool s_bdi       = false; // Beta Disk РїР»Р°С‚С‹: СЂРµС€Р°РµС‚ Р·Р°РіСЂСѓР·РєР°, РїРѕРґРЅРёРјР°РµС‚ Core1

// РќР°СЃС‚СЂРѕР№РєРё РёР· Р±Р»РѕРєР° С„Р»РµС€Р°, Р±РµР· РєР°СЂС‚С‹: РґРѕ РёС… СЂР°Р·Р±РѕСЂР°, РЅР° СЃР°РјРѕР№ Р·Р°РіСЂСѓР·РєРµ.
player::config::Settings flash_settings() {
    player::config::Settings s;
    const uint8_t* const page0 = platform::config_flash_view(0);
    const uint8_t* const page1 = platform::config_flash_view(1);
    const int cur              = player::config::store_pick(page0, page1);
    if (cur >= 0) player::config::page_read(cur == 0 ? page0 : page1, s);
    player::config::settings_clamp(s);
    return s;
}

// Р”РµСЂР¶Р°С‚СЊ Р»Рё РјР°С€РёРЅСѓ РІ СЃР±СЂРѕСЃРµ РЅР° Р·Р°РіСЂСѓР·РєРµ. Р РµС€Р°РµС‚СЃСЏ РґРѕ СЂР°Р·Р±РѕСЂР° РЅР°СЃС‚СЂРѕРµРє, РїРѕ
// Р·Р°РїСЂРѕСЃСѓ РїСЂРѕС€Р»РѕР№ Р·Р°РіСЂСѓР·РєРё, РїРµСЂРµРјС‹С‡РєРµ Рё Р±Р»РѕРєСѓ С„Р»РµС€Р°: РЅР°СЃС‚СЂРѕР№РєРё СЃ РєР°СЂС‚С‹ РЅРµ
// РІР»РёСЏСЋС‚. RESET_SIGNAL=0 - РЅРµ РґРµСЂР¶Р°С‚СЊ, РєСЂРѕРјРµ РІС…РѕРґР° РІ РєРѕРЅС„РёРіСѓСЂР°С‚РѕСЂ.
bool boot_holds_host() {
    platform::BootRequest req;
    if (platform::boot_request_peek(req) && req.configurator) return true;
    if (platform::boot_jumper_closed()) return true;
    return flash_settings().reset_signal != 0;
}

platform::PsramTiming psram_timing_of(const player::config::Settings& s) {
    return {player::config::psram_clkdiv_of(s), player::config::psram_rxdelay_of(s, clock_get_hz(clk_sys))};
}

void reserved_pins_safe_init() {
    // RP2350 Errata E9: РїР»Р°РІР°СЋС‰РёР№ РІС…РѕРґ (РґР°Р¶Рµ Р±РµР· РїРѕРґС‚СЏР¶РµРє) РјРѕР¶РµС‚ Р·Р°С‰С‘Р»РєРЅСѓС‚СЊСЃСЏ
    // РЅР° РїСЂРѕРјРµР¶СѓС‚РѕС‡РЅРѕРј РЅР°РїСЂСЏР¶РµРЅРёРё Рё С‚СЏРЅСѓС‚СЊ С‚РѕРє. РћР±С…РѕРґ РѕС‚ Raspberry Pi - РІС…РѕРґРЅРѕР№
    // Р±СѓС„РµСЂ (IE) РІС‹РєР»СЋС‡РµРЅ Рё РІРєР»СЋС‡Р°РµС‚СЃСЏ С‚РѕР»СЊРєРѕ РїРµСЂРµРґ С‡С‚РµРЅРёРµРј. Р­С‚Рё РїРёРЅС‹ РЅРµ
    // С‡РёС‚Р°СЋС‚СЃСЏ РІРѕРІСЃРµ.
    for (uint pin : rp2350::hostlink::RESERVED_PINS) {
        gpio_init(pin);
        gpio_set_dir(pin, GPIO_IN);
        gpio_disable_pulls(pin);
        gpio_set_input_enabled(pin, false);
    }

    // Р‘Р»РѕРєРёСЂРѕРІРєР° РџР—РЈ - РІС‹С…РѕРґ РІ РЅРµР°РєС‚РёРІРЅРѕРј СЃРѕСЃС‚РѕСЏРЅРёРё РґРѕ РІС‹С…РѕРґР° С…РѕСЃС‚Р° РёР· СЃР±СЂРѕСЃР°,
    // РёРЅР°С‡Рµ РїРµСЂРІР°СЏ РІС‹Р±РѕСЂРєР° РєРѕРјР°РЅРґС‹ РїРѕРїР°РґС‘С‚ РІ РїРѕРіР°С€РµРЅРЅРѕРµ РџР—РЈ. РџР»Р°РІР°СЋС‰РёРј РІС…РѕРґРѕРј
    // (РІ RESERVED_PINS) РґРµСЂР¶Р°С‚СЊ РЅРµР»СЊР·СЏ: РЅР° Р»РёРЅРёРё РїРµСЂРµРјС‹С‡РєР° РґРѕ РїР»Р°С‚С‹.

    // Р—РЅР°С‡РµРЅРёРµ РїРµСЂРІС‹Рј: gpio_init РѕР±РЅСѓР»СЏРµС‚ РІС‹С…РѕРґРЅРѕР№ СЂРµРіРёСЃС‚СЂ, Рё РѕР±СЂР°С‚РЅС‹Р№ РїРѕСЂСЏРґРѕРє
    // РІС‹РґР°Р» Р±С‹ РЅРѕР»СЊ, С‚Рѕ РµСЃС‚СЊ РїРѕРіР°СЃРёР» РџР—РЈ СЂР°Р±РѕС‚Р°СЋС‰РµР№ РјР°С€РёРЅС‹.
    gpio_init(rp2350::hostlink::PIN_ROM_BLK_N);
    rp2350::hostlink::release_host_rom();
    gpio_set_dir(rp2350::hostlink::PIN_ROM_BLK_N, GPIO_OUT);

    // РџСЂРёР·РЅР°Рє РџР—РЈ TR-DOS - РІС…РѕРґ СЃ РїРѕРґС‚СЏР¶РєРѕР№: РІС‹С…РѕРґРѕРј РµРіРѕ РґРµР»Р°РµС‚ С‚РѕР»СЊРєРѕ
    // Р°РІС‚РѕРјР°С‚ DOS СЂРµР¶РёРјР° TRDOS (setup_dos_drive). РЈ РјР°С€РёРЅС‹ СЃРѕ СЃРІРѕРёРј Beta Disk
    // Р»РёРЅРёСЋ РІРµРґС‘С‚ РµС‘ С‚СЂРёРіРіРµСЂ, Рё РІС‹С…РѕРґ РїР»Р°С‚С‹ СЃРїРѕСЂРёР» Р±С‹ СЃ РЅРёРј.
    gpio_init(rp2350::hostlink::PIN_DOS_N);
    gpio_pull_up(rp2350::hostlink::PIN_DOS_N);

    // РҐРѕСЃС‚ РґРµСЂР¶РёС‚СЃСЏ РІ СЃР±СЂРѕСЃРµ РІСЃСЋ Р·Р°РіСЂСѓР·РєСѓ РњРљ: RP2350 СЃС‚Р°СЂС‚СѓРµС‚ РґРѕР»СЊС€Рµ С…РѕСЃС‚Р°, Рё
    // С…РѕСЃС‚ РЅР°С‡Р°Р» Р±С‹ РѕР±СЂР°С‰Р°С‚СЊСЃСЏ Рє С€РёРЅРµ РґРѕ РµС‘ РіРѕС‚РѕРІРЅРѕСЃС‚Рё. rp2350::hostlink::release_host_reset()
    // Р·РѕРІС‘С‚ session_orchestrator_run(), РєРѕРіРґР° PIO/DMA/IRQ С€РёРЅС‹ РЅР°СЃС‚СЂРѕРµРЅС‹.
    // Р—РЅР°С‡РµРЅРёРµ РґРѕ РЅР°РїСЂР°РІР»РµРЅРёСЏ, РєР°Рє Сѓ ROM_BLK_N: РёРЅР°С‡Рµ РїРѕСЃР»Рµ gpio_init РїРёРЅ
    // РЅРµСЃРєРѕР»СЊРєРѕ С‚Р°РєС‚РѕРІ РІС‹РґР°РІР°Р» Р±С‹ 0, С‚Рѕ РµСЃС‚СЊ РѕС‚РїСѓСЃРєР°Р» СЃР±СЂРѕСЃ.
    // РџСЂРё RESET_SIGNAL=0 РјР°С€РёРЅР° РЅРµ РґРµСЂР¶РёС‚СЃСЏ: СЂР°Р±РѕС‚Р°РµС‚, РїРѕРєР° РїР»Р°С‚Р° РіСЂСѓР·РёС‚СЃСЏ.
    gpio_init(rp2350::hostlink::PIN_RESET_N);
    s_boot_held = boot_holds_host();
    if (s_boot_held) {
        rp2350::hostlink::assert_host_reset();
    } else {
        rp2350::hostlink::release_host_reset();
    }
    gpio_set_dir(rp2350::hostlink::PIN_RESET_N, GPIO_OUT);

    // NMI - РІС…РѕРґ, Р»РёРЅРёСЋ РІРµРґС‘С‚ РјР°С€РёРЅР°. Р’С‹С…РѕРґ РІ РµРґРёРЅРёС†Рµ СЂР°Р±РѕС‚Р°РµС‚ РІСЃС‚СЂРµС‡РЅРѕ: РІ
    // СЂРµР¶РёРјРµ СЌРјСѓР»СЏС†РёРё РџР—РЈ 30-40 С‚С‹СЃСЏС‡ РІС…РѕРґРѕРІ РІ 0x0066 РІ СЃРµРєСѓРЅРґСѓ. Р’С…РѕРґРЅРѕР№
    // Р±СѓС„РµСЂ РїРѕРіР°С€РµРЅ (Errata E9).
    gpio_init(rp2350::hostlink::PIN_NMI_N);
    gpio_set_dir(rp2350::hostlink::PIN_NMI_N, GPIO_IN);
    gpio_disable_pulls(rp2350::hostlink::PIN_NMI_N);
    gpio_set_input_enabled(rp2350::hostlink::PIN_NMI_N, false);
}

} // namespace

// РћР±СЏР·Р°С‚РµР»СЊРЅС‹Р№ С…СѓРє FreeRTOS (configCHECK_FOR_STACK_OVERFLOW=2): Р±РµР· РЅРµРіРѕ
// СЃСЃС‹Р»РєР° РЅРµ СЂР°Р·СЂРµС€Р°РµС‚СЃСЏ РїСЂРё Р»РёРЅРєРѕРІРєРµ. РћР±СЂР°Р±РѕС‚РєР° РјРёРЅРёРјР°Р»СЊРЅР°СЏ:
// configASSERT -> СЃС‚СЂРѕРєР° -> bkpt. РҐСѓРєР° РѕС‚РєР°Р·Р° РІС‹РґРµР»РµРЅРёСЏ РЅРµС‚: РЅРµС‚ РєСѓС‡Рё.
extern "C" void vApplicationStackOverflowHook(TaskHandle_t, char*) {
    configASSERT(0);
}

// configASSERT СЏРґСЂР° FreeRTOS, os_freertos Рё С…СѓРєРё РІС‹С€Рµ. Р‘РµР· СЃС‚СЂРѕРєРё assert
// РѕСЃС‚Р°С‘С‚СЃСЏ РіРѕР»С‹Р№ bkpt: РїСЂРё C_DEBUGEN = 0 - HARDFAULT СЃ hfsr DEBUGEVT Р±РµР·
// РјРµСЃС‚Р°, РїСЂРё 1 - СЏРґСЂРѕ РІСЃС‚Р°С‘С‚ РјРѕР»С‡Р°. pc - Р°РґСЂРµСЃ РІРѕР·РІСЂР°С‚Р° РёР· РјРµСЃС‚Р° assert.
extern "C" SOUNDSINTH_NOINLINE void soundsinth_assert_failed(int line) {
    char m[80];
    snprintf(m, sizeof(m), "\n*** ASSERT core=%u line=%d pc=%08" PRIxPTR " ***\n", static_cast<unsigned>(get_core_num()), line,
             reinterpret_cast<uintptr_t>(__builtin_return_address(0)));
    platform::log_go_direct();
    platform::log_put_blocking(m);
    pico_default_asm_volatile("bkpt #0");
}

namespace {

// Р’СЂРµРјСЏ РІС…РѕРґР° РІ main, РґР»СЏ РѕС‚РјРµС‚РѕРє t= РІ СЃС‚СЂРѕРєР°С… Р·Р°РіСЂСѓР·РєРё.
uint32_t s_boot_start_us;

} // namespace

// РџРµС‡Р°С‚Р°РµС‚ СЂРµРіРёСЃС‚СЂС‹ РѕС‚РєР°Р·Р° РЅР°РїСЂСЏРјСѓСЋ РІ UART, С‡С‚РѕР±С‹ СЃР±РѕР№ РЅРµ СЂР°Р·Р±РёСЂР°С‚СЊ РІСЃР»РµРїСѓСЋ.
extern "C" void hardfault_handler_c(uint32_t* stacked, uint32_t exc_return) {
    uint32_t primask;
    pico_default_asm_volatile("mrs %0, primask" : "=r"(primask));

    const uint32_t cfsr = scb_hw->cfsr;
    const uint32_t hfsr = scb_hw->hfsr;
    // РћС‚ 64-Р±РёС‚РЅРѕРіРѕ СЃС‡С‘С‚С‡РёРєР°, РєР°Рє t= РІ СЃС‚СЂРѕРєР°С… СЂР°Р±РѕС‚С‹: time_us_32() С‡РµСЂРµР·
    // 71.6 РјРёРЅСѓС‚С‹ Р·Р°РІРѕСЂР°С‡РёРІР°РµС‚СЃСЏ.
    const uint32_t t_ms = to_ms_since_boot(get_absolute_time());
    const uint32_t core = get_core_num();
    // РђРґСЂРµСЃР° РѕС‚РєР°Р·Р° РіРѕРґРЅС‹ С‚РѕР»СЊРєРѕ РїСЂРё СЃРІРѕРёС… Р±РёС‚Р°С… CFSR.
    constexpr uint32_t kCfsrMmarValid = 1u << 7;
    const uint32_t bfar               = (cfsr & M33_CFSR_BFSR_BFARVALID_BITS) ? scb_hw->bfar : 0u;
    const uint32_t mmfar              = (cfsr & kCfsrMmarValid) ? scb_hw->mmfar : 0u;

    platform::log_go_direct();
    // РћС‚РєР°Р· С€РёРЅС‹ РІ РѕРєРЅРµ PSRAM: Р·Р°РїРёСЃСЊ РёСЃС‚РѕСЂРёРё РІ РїРµС‡Р°С‚Рё РЅРёР¶Рµ РґР°Р»Р° Р±С‹ РІР»РѕР¶РµРЅРЅС‹Р№
    // РѕС‚РєР°Р·.
    if ((bfar >> 28) == 1u) util::log_history_attach(nullptr, 0);

    char msg[192];
    // РљР°РґСЂ РёСЃРєР»СЋС‡РµРЅРёСЏ ARM Cortex-M.
    enum { kR0, kR1, kR2, kR3, kR12, kLr, kPc, kXpsr };
    snprintf(msg, sizeof(msg),
             "\n*** HARDFAULT core=%" PRIu32 " primask=%" PRIu32 " t=%" PRIu32 "ms *** "
             "pc=%08" PRIx32 " lr=%08" PRIx32 " r0=%08" PRIx32 " r3=%08" PRIx32 " r12=%08" PRIx32 " "
             "xpsr=%08" PRIx32 " cfsr=%08" PRIx32 " hfsr=%08" PRIx32 "\n",
             core, primask, t_ms, stacked[kPc], stacked[kLr], stacked[kR0], stacked[kR3], stacked[kR12], stacked[kXpsr], cfsr, hfsr);
    platform::log_put_blocking(msg);
    // Р—Р°РґР°С‡Р° FreeRTOS - С‚РѕР»СЊРєРѕ РЅР° Core0 Рё С‚РѕР»СЊРєРѕ РїРѕСЃР»Рµ СЃС‚Р°СЂС‚Р° РїР»Р°РЅРёСЂРѕРІС‰РёРєР°.
    const TaskHandle_t task = (core == 0) ? xTaskGetCurrentTaskHandle() : nullptr;
    snprintf(msg, sizeof(msg),
             "*** r1=%08" PRIx32 " r2=%08" PRIx32 " sp=%08" PRIx32 " exc_return=%08" PRIx32 " bfar=%08" PRIx32 " mmfar=%08" PRIx32 " task=%s ***\n",
             stacked[kR1], stacked[kR2], static_cast<uint32_t>(reinterpret_cast<uintptr_t>(stacked)), exc_return, bfar, mmfar,
             task ? pcTaskGetName(task) : "-");
    platform::log_put_blocking(msg);
    // РћС‚РєР°Р· РЅР° Core0: Р·Р°РґР°С‡Р° Р»РѕРіРіРµСЂР° Р±РѕР»СЊС€Рµ РЅРµ РІС‹РїРѕР»РЅРёС‚СЃСЏ - РІС‹РіСЂСѓР·РёС‚СЊ С‚Рѕ, С‡С‚Рѕ
    // РѕР±Р° СЏРґСЂР° РїРѕР»РѕР¶РёР»Рё РІ РєРѕР»СЊС†Р° РїРµСЂРµРґ РѕС‚РєР°Р·РѕРј; СЂРµРіРёСЃС‚СЂС‹ СѓР¶Рµ РЅР°РїРµС‡Р°С‚Р°РЅС‹. РљРѕР»СЊС†Р°
    // РІ PSRAM: РѕС‚РєР°Р· С€РёРЅС‹ РІ РѕРєРЅРµ XIP РїРѕРІС‚РѕСЂРёР»СЃСЏ Р±С‹ РЅР° С‡С‚РµРЅРёРё РєРѕР»РµС†. РќР° Core1
    // РІС‹РіСЂСѓР·РєСѓ РїСЂРѕРґРѕР»Р¶Р°РµС‚ log_task.
    if (core == 0 && (bfar >> 28) != 1u) platform::log_flush_blocking();
    while (true) {
        tight_loop_contents();
    }
}

// РҐРІРѕСЃС‚ SRAM Р·Р° .bss: РѕС‚ __end__ РґРѕ РєРѕРЅС†Р° РѕСЃРЅРѕРІРЅРѕРіРѕ SRAM (__HeapLimit),
// СЃС‚РµРєРё СЏРґРµСЂ РІС‹С€Рµ (SCRATCH_X Рё SCRATCH_Y). РљСѓС‡Рё РЅРµС‚ (PICO_HEAP_SIZE=0) -
// СЌС‚Рѕ СЃРІРѕР±РѕРґРЅР°СЏ SRAM.
extern "C" char __end__;
extern "C" char __HeapLimit;
// РљРѕРЅРµС† РѕР±СЂР°Р·Р° РІРѕ С„Р»РµС€Рµ: РѕР±СЂР°Р·, РґРѕСЂРѕСЃС€РёР№ РґРѕ РѕР±Р»Р°СЃС‚РµР№ РџР—РЈ, СЃС‚С‘СЂ Р±С‹ СЃРІРѕР№ РєРѕРґ
// РїРµСЂРІРѕР№ Р¶Рµ Р·Р°РїРёСЃСЊСЋ РџР—РЈ, Р° СЃРІРµСЂРєР° Р·Р°РїРёСЃРё СЌС‚РѕРіРѕ РЅРµ Р·Р°РјРµС‚РёС‚.
extern "C" char __flash_binary_end;

// РЎС‚РµРєРё РІРЅРµ Р·Р°РґР°С‡ FreeRTOS, РёС… РЅРёРєС‚Рѕ РЅРµ СЃС‚РµСЂРµР¶С‘С‚: Core1 (SCRATCH_X) Рё MSP
// Core0 (SCRATCH_Y) - main РґРѕ РїР»Р°РЅРёСЂРѕРІС‰РёРєР°, РїРѕС‚РѕРј РїСЂРµСЂС‹РІР°РЅРёСЏ.
extern "C" uint32_t __StackOneBottom, __StackOneTop, __StackBottom, __StackTop;
extern "C" uint8_t __busmem_start__[], __busmem_end__[];
extern "C" uint8_t __bdi_code_start__[], __bdi_code_end__[], __bdi_code_source__[];

// РџРµСЂРµС…РІР°С‚ HardFault: РїРµСЂРµРѕРїСЂРµРґРµР»СЏРµС‚ СЃР»Р°Р±С‹Р№ isr_hardfault РёР· crt0.S (С‚Р°Рј
// bkpt). РљР°РґСЂ РёСЃРєР»СЋС‡РµРЅРёСЏ Р±РµСЂС‘С‚СЃСЏ СЃ MSP РёР»Рё PSP РїРѕ Р±РёС‚Сѓ 2 LR.
extern "C" __attribute__((naked)) void isr_hardfault() {
    pico_default_asm_volatile("tst lr, #4 \n"
                              "ite eq \n"
                              "mrseq r0, msp \n"
                              "mrsne r0, psp \n"
                              "mov r1, lr \n" // EXC_RETURN - РІС‚РѕСЂС‹Рј Р°СЂРіСѓРјРµРЅС‚РѕРј
                              "b hardfault_handler_c \n");
}

namespace {

// РњРёР»Р»РёСЃРµРєСѓРЅРґС‹ РѕС‚ РІС…РѕРґР° РІ main(), РѕС‚РјРµС‚РєРё t= РІ СЃС‚СЂРѕРєР°С… Р·Р°РіСЂСѓР·РєРё.
uint32_t boot_ms() {
    return (time_us_32() - s_boot_start_us) / 1000u;
}

// РџРѕС‡РµРјСѓ РїР»Р°С‚Р° СЃС‚Р°СЂС‚РѕРІР°Р»Р° Рё РєР°РєРѕР№ СЌС‚Рѕ Р·Р°РїСѓСЃРє: СЃР°РјРѕРїСЂРѕРёР·РІРѕР»СЊРЅС‹Р№ РїРµСЂРµР·Р°РїСѓСЃРє
// РїРѕ РїРёС‚Р°РЅРёСЋ РёРЅР°С‡Рµ РІС‹РіР»СЏРґРёС‚ РєР°Рє СЃРІРµР¶Р°СЏ Р·Р°РіСЂСѓР·РєР°. РќРѕРјРµСЂ Р·Р°РїСѓСЃРєР° - РІ
// СЂРµРіРёСЃС‚СЂРµ СЃС‚РѕСЂРѕР¶Р° (scratch[0]), СЃР±СЂРѕСЃ РїРѕ РїРёС‚Р°РЅРёСЋ РµРіРѕ РѕР±РЅСѓР»СЏРµС‚;
// scratch[4..7] Р·Р°РЅРёРјР°РµС‚ watchdog_reboot. C_DEBUGEN = 1 - РѕС‚Р»Р°РґС‡РёРє РґРµСЂР¶РёС‚
// СЏРґСЂРѕ: bkpt РїСЂРё assert С‚РѕРіРґР° РѕСЃС‚Р°РЅР°РІР»РёРІР°РµС‚ РµРіРѕ РјРѕР»С‡Р°, Р±РµР· HARDFAULT.
void log_boot_reason() {
    struct ResetBit {
        uint32_t mask;
        const char* name;
    };
    static constexpr ResetBit kResetBits[] = {
        {POWMAN_CHIP_RESET_HAD_POR_BITS, "POR"},
        {POWMAN_CHIP_RESET_HAD_BOR_BITS, "BOR"},
        {POWMAN_CHIP_RESET_HAD_RUN_LOW_BITS, "RUN"},
        {POWMAN_CHIP_RESET_HAD_DP_RESET_REQ_BITS, "DP"},
        {POWMAN_CHIP_RESET_HAD_RESCUE_BITS, "RESCUE"},
        {POWMAN_CHIP_RESET_HAD_WATCHDOG_RESET_POWMAN_ASYNC_BITS, "WDT_POWMAN_ASYNC"},
        {POWMAN_CHIP_RESET_HAD_WATCHDOG_RESET_POWMAN_BITS, "WDT_POWMAN"},
        {POWMAN_CHIP_RESET_HAD_WATCHDOG_RESET_SWCORE_BITS, "WDT_SWCORE"},
        {POWMAN_CHIP_RESET_HAD_SWCORE_PD_BITS, "SWCORE_PD"},
        {POWMAN_CHIP_RESET_HAD_GLITCH_DETECT_BITS, "GLITCH"},
        {POWMAN_CHIP_RESET_HAD_HZD_SYS_RESET_REQ_BITS, "SYSRESETREQ"},
        {POWMAN_CHIP_RESET_HAD_WATCHDOG_RESET_PSM_BITS, "WDT_PSM"},
    };
    const uint32_t reset = powman_hw->chip_reset;
    char why[96];
    int off = 0;
    for (const ResetBit& b : kResetBits) {
        if ((reset & b.mask) != 0 && off < static_cast<int>(sizeof(why))) {
            off += snprintf(why + off, sizeof(why) - static_cast<size_t>(off), " %s", b.name);
        }
    }
    if (off == 0) snprintf(why, sizeof(why), " -");
    const uint32_t run = ++watchdog_hw->scratch[0];
    printf("boot: reset%s (0x%08" PRIx32 "), run %" PRIu32 ", C_DEBUGEN=%u\n", why, reset, run,
           static_cast<unsigned>(m33_hw->dhcsr & M33_DHCSR_C_DEBUGEN_BITS));
}

// РќР°СЃС‚СЂРѕР№РєРё: РѕС‚РєСѓРґР° РІР·СЏС‚С‹, С‡С‚Рѕ СЃРґРµР»Р°РЅРѕ СЃ РєР°СЂС‚РѕР№, РёС‚РѕРіРѕРІС‹Рµ Р·РЅР°С‡РµРЅРёСЏ.
void log_config_boot(const player::config::BootReport& r) {
    const player::config::Settings& s = player::config::settings();
    printf("boot: settings %s", r.flash_valid ? "from flash" : "DEFAULTS (no valid block in flash)");
    if (r.file_applied) {
        printf(", set_config.txt: applied %u, unknown %u, invalid %u", static_cast<unsigned>(r.applied), static_cast<unsigned>(r.unknown),
               static_cast<unsigned>(r.bad));
        if (r.file_kept) printf(", NOT RENAMED (applies again next boot)");
    }
    if (r.from_configurator) printf(", saved by the configurator");
    if (r.gui_invite) printf(", open.gui present");
    if (r.flash_written) {
        // РЎ РїСЂРёС‡РёРЅРѕР№: РЅР°СЃС‚СЂРѕР№РєРё С‚РµСЂСЏСЋС‚СЃСЏ РјРѕР»С‡Р°, Рё РїРѕ Р¶СѓСЂРЅР°Р»Сѓ РґРѕР»Р¶РЅРѕ Р±С‹С‚СЊ
        // РІРёРґРЅРѕ, РєС‚Рѕ РёС… РїРµСЂРµРїРёСЃР°Р».
        printf(", block %u written (%s)", static_cast<unsigned>(r.slot), r.file_applied ? "set_config.txt" : "no valid block");
    } else if (!r.flash_valid || r.applied != 0) {
        printf(", BLOCK WRITE FAILED");
    }
    if (r.file_saved) printf(", get_config.done saved");
    printf("\n");
    printf("boot: settings by step, ms: mount %u, read %u, flash %u, write %u, rename %u,"
           " unmount %u\n",
           static_cast<unsigned>(r.mount_ms), static_cast<unsigned>(r.set_ms), static_cast<unsigned>(r.flash_ms), static_cast<unsigned>(r.save_write_ms),
           static_cast<unsigned>(r.save_rename_ms), static_cast<unsigned>(r.unmount_ms));
    static const char* const kDiskSys[] = {"none", "divmmc", "trdos", "trdos ext bdi"};
    static_assert(std::size(kDiskSys) == static_cast<size_t>(player::config::DiskSys::TrDosExt) + 1u, "a name for every disk system");
    static const char* const kMedia[] = {"sd", "usb", "none"};
    static_assert(std::size(kMedia) == static_cast<size_t>(player::config::Media::None) + 1u, "a name for every medium");
    printf("boot: disk %s, divmmc cards %s %s, z-controller %s, gs %u, reset %u, wifi %u\n", kDiskSys[s.disksys], kMedia[s.divmmc_card1],
           kMedia[s.divmmc_card2], kMedia[s.zcontroller], static_cast<unsigned>(s.gs), static_cast<unsigned>(s.reset_signal), static_cast<unsigned>(s.wifi));
    printf("boot: keyboard %u, mouse %u (speed %u), gamepad %u\n", static_cast<unsigned>(s.keyboard_layout), static_cast<unsigned>(s.usb_mouse),
           static_cast<unsigned>(s.mouse_speed), static_cast<unsigned>(s.usb_gamepad));
}

// РўР°РєС‚С‹ С„Р»РµС€Р° Рё PSRAM - РёР· СЂРµРіРёСЃС‚СЂРѕРІ: РѕРєРЅРѕ m[0] (С„Р»РµС€, CS0) РЅР°СЃС‚СЂР°РёРІР°РµС‚
// boot2, m[1] (PSRAM, CS1) - РґСЂР°Р№РІРµСЂ РѕС‚ clock_get_hz(clk_sys). Р¤Р»РµС€ Рё PSRAM
// РґРµР»СЏС‚ РѕРґРёРЅ QMI, РїСЂРѕРјР°С… РєСЌС€Р° XIP С‚РµРј РґРѕСЂРѕР¶Рµ, С‡РµРј РјРµРґР»РµРЅРЅРµРµ С„Р»РµС€.
void log_boot_clocks() {
    const uint32_t sys_hz = clock_get_hz(clk_sys);
    const uint32_t d0     = (qmi_hw->m[0].timing & QMI_M0_TIMING_CLKDIV_BITS) >> QMI_M0_TIMING_CLKDIV_LSB;
    const uint32_t d1     = (qmi_hw->m[1].timing & QMI_M1_TIMING_CLKDIV_BITS) >> QMI_M1_TIMING_CLKDIV_LSB;
    const uint32_t r0     = (qmi_hw->m[0].timing & QMI_M0_TIMING_RXDELAY_BITS) >> QMI_M0_TIMING_RXDELAY_LSB;
    printf("boot: QMI sys %" PRIu32 " MHz | flash div %" PRIu32 " -> %" PRIu32 " MHz (rxdelay %" PRIu32 ")"
           " | PSRAM div %" PRIu32 " -> %" PRIu32 " MHz | clk_peri %" PRIu32 " MHz\n",
           sys_hz / 1000000u, d0, d0 ? sys_hz / d0 / 1000000u : 0u, r0, d1, d1 ? sys_hz / d1 / 1000000u : 0u, clock_get_hz(clk_peri) / 1000000u);
    // Р’СЃРµ РїРѕР»СЏ РѕРєРЅР° PSRAM: РёС… РїРѕРґР±РёСЂР°СЋС‚ РїРѕ РѕРґРЅРѕРјСѓ РЅР° РїСЂРѕС€РёРІРєСѓ.
    const uint32_t t1 = qmi_hw->m[1].timing;
    const auto f      = [t1](uint32_t bits, uint32_t lsb) { return (t1 & bits) >> lsb; };
    printf("boot: PSRAM timing 0x%08" PRIx32 ": rxdelay %" PRIu32 ", max_select %" PRIu32 ", min_deselect %" PRIu32 ", cooldown %" PRIu32 ", pagebreak %" PRIu32
           ", select_setup %" PRIu32 ", select_hold %" PRIu32 "\n",
           t1, f(QMI_M1_TIMING_RXDELAY_BITS, QMI_M1_TIMING_RXDELAY_LSB), f(QMI_M1_TIMING_MAX_SELECT_BITS, QMI_M1_TIMING_MAX_SELECT_LSB),
           f(QMI_M1_TIMING_MIN_DESELECT_BITS, QMI_M1_TIMING_MIN_DESELECT_LSB), f(QMI_M1_TIMING_COOLDOWN_BITS, QMI_M1_TIMING_COOLDOWN_LSB),
           f(QMI_M1_TIMING_PAGEBREAK_BITS, QMI_M1_TIMING_PAGEBREAK_LSB), f(QMI_M1_TIMING_SELECT_SETUP_BITS, QMI_M1_TIMING_SELECT_SETUP_LSB),
           f(QMI_M1_TIMING_SELECT_HOLD_BITS, QMI_M1_TIMING_SELECT_HOLD_LSB));
}

// Р­С‚Р°РїС‹ Р·Р°РіСЂСѓР·РєРё. РљР°Р¶РґС‹Р№ Р·РѕРІС‘С‚СЃСЏ РёР· main() РѕРґРёРЅ СЂР°Р· Рё СЃС‚СЂРѕРіРѕ РїРѕ РїРѕСЂСЏРґРєСѓ:
// РїРѕСЂСЏРґРѕРє Р·Р°РґР°РЅ Р¶РµР»РµР·РѕРј (Р±СѓС„РµСЂ С€РёРЅС‹, С‡Р°СЃС‚РѕС‚Р°, PSRAM, РєР°СЂС‚Р°, РЅР°СЃС‚СЂРѕР№РєРё,
// СЂРµР¶РёРј С€РёРЅС‹, РІС‚РѕСЂРѕРµ СЏРґСЂРѕ).

// РљРѕРЅС„РёРіСѓСЂР°С‚РѕСЂ: СЂРµС€Р°РµС‚СЃСЏ РїРѕСЃР»Рµ РЅР°СЃС‚СЂРѕРµРє, РґР°Р»СЊС€Рµ РїРѕ РЅРµРјСѓ РІС‹Р±РёСЂР°СЋС‚СЃСЏ
// РїРѕСЃС‚РѕСЏРЅРЅС‹Рµ Р±Р»РѕРєРё, СЂРµР¶РёРј С€РёРЅС‹ Рё Р·Р°РґР°С‡Рё Core0.
bool s_want_config = false;

// РџРёРЅС‹ РІ Р±РµР·РѕРїР°СЃРЅРѕРµ СЃРѕСЃС‚РѕСЏРЅРёРµ, РЅР°РїСЂСЏР¶РµРЅРёРµ СЏРґСЂР°, С‡Р°СЃС‚РѕС‚С‹ Рё UART РѕС‚Р»Р°РґРєРё.
void clocks_init() {
    gpio_set_dir_in_masked64((1ull << NUM_BANK0_GPIOS) - 1u); // РІСЃРµ GPIO РІРѕ РІС…РѕРґ

    // Р‘СѓС„РµСЂ С€РёРЅС‹ РІС‹РєР»СЋС‡РµРЅ (OE_N = 1). Р—РЅР°С‡РµРЅРёРµ РґРѕ РЅР°РїСЂР°РІР»РµРЅРёСЏ: РїРѕСЃР»Рµ gpio_init
    // РІС‹С…РѕРґРЅРѕР№ СЂРµРіРёСЃС‚СЂ РЅРѕР»СЊ, Рё РѕР±СЂР°С‚РЅС‹Р№ РїРѕСЂСЏРґРѕРє РЅР° РјРёРі РІРєР»СЋС‡РёР» Р±С‹ Р±СѓС„РµСЂ.
    gpio_init(rp2350::hostlink::PIN_BUFF_OE_N);
    gpio_put(rp2350::hostlink::PIN_BUFF_OE_N, 1);
    gpio_set_dir(rp2350::hostlink::PIN_BUFF_OE_N, GPIO_OUT);

    // РЎР±СЂРѕСЃ С…РѕСЃС‚Р°, NMI, Р±Р»РѕРєРёСЂРѕРІРєР° РџР—РЈ, РЅРµРёСЃРїРѕР»СЊР·СѓРµРјС‹Рµ РїРёРЅС‹.
    reserved_pins_safe_init();

    vreg_disable_voltage_limit();
    vreg_set_voltage(VREG_VOLTAGE_1_30);
    sleep_ms(kVregSettleMs);
    // РЎРёСЃС‚РµРјРЅР°СЏ С‡Р°СЃС‚РѕС‚Р° 300 РњР“С†, РІС‹С€Рµ РЅРµ РёРґС‚Рё. PIO С€РёРЅС‹ СЂР°Р±РѕС‚Р°РµС‚ РЅР° РїРѕР»РЅРѕР№
    // sysclk (clkdiv 1.0), РґРµР»РёС‚РµР»Рё PSRAM Рё I2S СЃС‡РёС‚Р°СЋС‚СЃСЏ РѕС‚
    // clock_get_hz(clk_sys). Р”РµР»РёС‚РµР»СЊ С„Р»РµС€Р° РѕС‚ boot2 РїСЂРё СЃРјРµРЅРµ С‡Р°СЃС‚РѕС‚С‹ РЅРµ
    // РјРµРЅСЏРµС‚СЃСЏ, Рё С‡Р°СЃС‚РѕС‚Р° С„Р»РµС€Р° СЂР°СЃС‚С‘С‚ РІРјРµСЃС‚Рµ СЃ СЃРёСЃС‚РµРјРЅРѕР№: РЅР° 300 РњР“С†
    // РґРµР»РёС‚РµР»СЊ 3, С‚Рѕ РµСЃС‚СЊ 100 РњР“С†.
    set_sys_clock_khz(kSysClockKhz, true);
    sleep_ms(kSysClockSettleMs);
    // Р”Рѕ UART: РµРіРѕ РґРµР»РёС‚РµР»СЊ СЃС‡РёС‚Р°РµС‚СЃСЏ РѕС‚ С‚РµРєСѓС‰РµР№ С‡Р°СЃС‚РѕС‚С‹ clk_peri.
    clock_configure_int_divider(clk_peri, 0, CLOCKS_CLK_PERI_CTRL_AUXSRC_VALUE_CLK_SYS, clock_get_hz(clk_sys), kPeriClockDiv);

    stdio_uart_init_full(uart0, kDebugUartBaudRate, kDebugUartTxPin, kDebugUartRxPin);
    rp2350::log_stdio_to_history();
    // stdio_uart_init_full() РІРєР»СЋС‡Р°РµС‚ RX-РїСЂРµСЂС‹РІР°РЅРёРµ UART0_IRQ РЅР° СЌС‚РѕРј СЏРґСЂРµ
    // (Core0). UART С‚РѕР»СЊРєРѕ РЅР° РІС‹РІРѕРґ, РїСЂРµСЂС‹РІР°РЅРёРµ РіР°СЃРёС‚СЃСЏ: Р»РёС€РЅРёР№ РёСЃС‚РѕС‡РЅРёРє
    // РїСЂРµСЂС‹РІР°РЅРёР№ РЅРµ РЅСѓР¶РµРЅ.
    uart_set_irq_enables(uart0, false, false);
    irq_set_enabled(UART0_IRQ, false);
    // printf() РґРѕРїСѓСЃС‚РёРј, С‚РѕР»СЊРєРѕ РїРѕРєР° Core1 РЅРµ Р·Р°РїСѓС‰РµРЅ, РґР°Р»СЊС€Рµ РїРµС‡Р°С‚СЊ С‡РµСЂРµР·
    // debug_log().
    printf("boot: stdio_init_all + UART(GPIO32/33 @ 115200) done t=%" PRIu32 "ms\n", boot_ms());
    printf("boot: gpio failsafe done t=%" PRIu32 "ms\n", boot_ms());
}

// PSRAM СЃ С‚Р°Р№РјРёРЅРіРѕРј РёР· Р±Р»РѕРєР° С„Р»РµС€Р°, СЃС‚РѕСЂРѕР¶ СЂР°СЃРєР»Р°РґРєРё С„Р»РµС€Р°, РїСЂРѕРІРµСЂРєР°
// PSRAM Рё РёСЃС‚РѕСЂРёСЏ Р¶СѓСЂРЅР°Р»Р° РІ РµС‘ С…РІРѕСЃС‚Рµ.
void psram_init_and_log() {
    // Р”Рѕ Р»СЋР±С‹С… РїСЂРѕРіСЂР°РјРј РІ Р±Р»РѕРєРµ Р·РІСѓРєР°: РїРѕР·Р¶Рµ Р±Р°Р·Р° РЅРµ СЃС‚Р°РІРёС‚СЃСЏ, Р° Р±Р»РѕРє СЃ
    // Р·Р°РіСЂСѓР·РєРё РґРµР»РёС‚ С€РёРЅР°.
    rp2350::audio::i2s_sink_set_block_base();
    log_boot_reason();
#if SOUNDSINTH_DIVMMC_TRACE
    // 128 СЃС‚СЂРѕРє РЅР° 115200 - 440 РјСЃ, Рё РїРµС‡Р°С‚СЊ РґРѕ РїР»Р°РЅРёСЂРѕРІС‰РёРєР° Р±Р»РѕРєРёСЂСѓСЋС‰Р°СЏ.
    rp2350::hostlink::divmmc_trace_report();
#endif

    // Р”Рѕ Р·Р°РїСѓСЃРєР° Core1: Core1 (session_orchestrator_run) РґРѕР»Р¶РµРЅ СѓРІРёРґРµС‚СЊ
    // РіРѕС‚РѕРІСѓСЋ PSRAM.
    platform::board_flash_id_read();
    {
        const platform::PsramTiming t = psram_timing_of(flash_settings());
        rp2350::psram::psram_init(t.clkdiv, t.rxdelay); s_protocol.set_jpg_psram(reinterpret_cast<uint8_t*>(rp2350::psram::kXipBase + (XIP_NOCACHE_NOALLOC_BASE - XIP_BASE)), rp2350::hostlink::port_set_read);
    }
    printf("boot: psram_init done t=%" PRIu32 "ms, flash id %06" PRIX32 "\n", boot_ms(), platform::board_info().flash_id);

    log_boot_clocks();
    // РҐРІРѕСЃС‚ SRAM Р·Р° .bss, РєСѓС‡Рё РЅРµС‚.
    printf("boot: SRAM past .bss %u B\n", static_cast<unsigned>(&__HeapLimit - &__end__));

    // РћР±СЂР°Р· РѕР±СЏР·Р°РЅ РєРѕРЅС‡Р°С‚СЊСЃСЏ РЅРёР¶Рµ РѕР±Р»Р°СЃС‚РµР№ РџР—РЈ (Р·Р° РЅРёРјРё РЅР°СЃС‚СЂРѕР№РєРё); Р·Р°РїР°СЃ -
    // РІ Р¶СѓСЂРЅР°Р».
    {
        const char* end  = &__flash_binary_end;
        const char* roms = reinterpret_cast<const char*>(XIP_BASE + SOUNDSINTH_ROM_INDEX_FLASH_OFFSET);
        if (end > roms) panic("the image grew into the ROM areas: writing a ROM would erase its own code");
        printf("boot: flash before the ROM areas %u B\n", static_cast<unsigned>(roms - end));
    }

    // 256 Р±Р°Р№С‚ РїРѕРґСЂСЏРґ, РЅРµ РІРµСЃСЊ С‡РёРї: РІРѕРїСЂРѕСЃ РѕРґРёРЅ - РґРµСЂР¶РёС‚ Р»Рё PSRAM РґР°РЅРЅС‹Рµ РЅР°
    // С‚РµРєСѓС‰РµР№ С‡Р°СЃС‚РѕС‚Рµ (РїРѕ СѓРјРѕР»С‡Р°РЅРёСЋ SCK 100 РњР“С†, РїРѕ РЅР°СЃС‚СЂРѕР№РєРµ 150 РїСЂРё
    // РїР°СЃРїРѕСЂС‚РЅС‹С… 109). Р Р°Р·РІРѕРґРєСѓ РѕРЅ РЅРµ РїСЂРѕРІРµСЂСЏРµС‚ Рё РЅРµ РґРѕР»Р¶РµРЅ: Р·Р°РіСЂСѓР·РєР° РїР»Р°С‚С‹
    // Рё Р±РµР· С‚РѕРіРѕ РґРѕР»РіР°СЏ.
    const uint32_t psram_errors = rp2350::psram::psram_selftest();
    printf("boot: psram_selftest %s (errors=%" PRIu32 "/%" PRIu32 " words) t=%" PRIu32 "ms\n", psram_errors == 0 ? "PASS" : "FAIL", psram_errors,
           rp2350::psram::kSelftestWords, boot_ms());
    // LOG=0 - Р¶СѓСЂРЅР°Р» С‚РѕР»СЊРєРѕ РІ РёСЃС‚РѕСЂРёСЋ РІ РїР°РјСЏС‚Рё, UART РјРѕР»С‡РёС‚.
    rp2350::log_uart_enable(flash_settings().log != 0);
    // РСЃС‚РѕСЂРёСЏ Р¶СѓСЂРЅР°Р»Р° - С…РІРѕСЃС‚ PSRAM РјРёРјРѕ РєСЌС€Р°: РїРµСЂРµР¶РёРІР°РµС‚ РїРµСЂРµР·Р°РіСЂСѓР·РєСѓ РїР»Р°С‚С‹
    // (РІС…РѕРґ РІ РєРѕРЅС„РёРіСѓСЂР°С‚РѕСЂ, РѕС‚РєР°Р·), РµС‘ СЃРѕС…СЂР°РЅСЏРµС‚ TOOLS.
    if (psram_errors == 0) {
        // Р—РѕРЅР° РѕР±СЂР°Р·РѕРІ РџР—РЈ - С‚РѕР¶Рµ РјРёРјРѕ РєСЌС€Р°: РєРѕРЅС„РёРіСѓСЂР°С‚РѕСЂ РїРёС€РµС‚, Р·Р°РіСЂСѓР·РєР°
        // РїРѕСЃР»Рµ РїРµСЂРµР·Р°РіСЂСѓР·РєРё С‡РёС‚Р°РµС‚.
        player::config::rom_stage_attach(reinterpret_cast<uint8_t*>(rp2350::psram::kXipBase + (XIP_NOCACHE_NOALLOC_BASE - XIP_BASE)) +
                                         soundsinth::memory::kRomStageOffset);
        const bool kept              = util::log_history_attach(reinterpret_cast<uint8_t*>(rp2350::psram::kXipBase + (XIP_NOCACHE_NOALLOC_BASE - XIP_BASE)) +
                                                                    soundsinth::memory::kLogHistoryOffset,
                                                                soundsinth::memory::kLogHistoryBytes);
        const util::LogHistoryInfo h = util::log_history_info();
        debug_logf("boot: ==== board start; log history %s: %" PRIu32 " KB of text in %" PRIu32 " blocks, next block %" PRIu32 ", lost %" PRIu32 " B\n",
                   kept ? "kept" : "new", h.text / 1024u, h.blocks, h.seq, h.lost);
    }
}

// РђСЂРµРЅР° С‚СЂРµРєР° Рё РїРµСЂРІРѕРµ РѕР±СЂР°С‰РµРЅРёРµ Рє РЅРѕСЃРёС‚РµР»СЋ.
void memory_and_storage_init() {
    // РђСЂРµРЅР° С‚СЂРµРєР° - РґРѕ Р·Р°РїСѓСЃРєР° Core1 Рё РґРѕ РІСЃРµС…, РєС‚Рѕ Р±РµСЂС‘С‚ РІСЂРµРјРµРЅРЅС‹Р№ Р±СѓС„РµСЂ:
    // Р±РµР· РЅРµС‘ Р±СѓС„РµСЂ РЅРµ РІС‹РґР°С‘С‚СЃСЏ (nullptr).
    soundsinth::memory::track_memory_create(player::state::g_track_memory);
    printf("boot: track_memory_create done t=%" PRIu32 "ms\n", boot_ms());

    // РќРѕСЃРёС‚РµР»СЊ РЅСѓР¶РµРЅ Рё Z-Controller, Рё DivMMC. РќР° Core0 РґРѕ
    // multicore_launch_core1: РµРґРёРЅСЃС‚РІРµРЅРЅРѕРµ РѕР±СЂР°С‰РµРЅРёРµ Core0 Рє РЅРѕСЃРёС‚РµР»СЋ.
    // Р”Р°Р»СЊС€Рµ РёРј РІР»Р°РґРµРµС‚ С†РёРєР» Core1; Р°СЂР±РёС‚СЂ РѕРґРЅРѕРїРѕС‚РѕС‡РЅС‹Р№, Р±РµР· Р±Р»РѕРєРёСЂРѕРІРѕРє,
    // С‚СЂРѕРіР°С‚СЊ РєР°СЂС‚Сѓ СЃ РґРІСѓС… СЏРґРµСЂ РЅРµР»СЊР·СЏ.
    //
    // Р‘СѓС„РµСЂ СЃРµРєС‚РѕСЂР° РЅРµ РЅР° СЃС‚РµРєРµ: СЃС‚РµРє Core0 РґРѕ РїР»Р°РЅРёСЂРѕРІС‰РёРєР° 4 РљР‘
    // (PICO_STACK_SIZE). Р‘СѓС„РµСЂ СѓРїР°РєРѕРІРєРё РїР°С‚С‚РµСЂРЅРѕРІ С‚СЂРµРєР° РґРѕ РїРµСЂРІРѕР№ Р·Р°РіСЂСѓР·РєРё
    // СЃРІРѕР±РѕРґРµРЅ, Р° Р°СЂРµРЅР° РїСѓСЃС‚Р° - РјРµСЃС‚Рѕ РЅР° СЃРµРєС‚РѕСЂ РµСЃС‚СЊ Р·Р°РІРµРґРѕРјРѕ.
    uint8_t* const sector =
        soundsinth::memory::scratch_take(player::state::g_track_memory.scratch, soundsinth::memory::Scratch::BootSector, devices::storage::kSectorBytes);
    static_assert(devices::storage::kSectorBytes <= soundsinth::memory::kBootSectorBytes);
    devices::storage::storage_boot_check(sector);
    soundsinth::memory::scratch_leave(player::state::g_track_memory.scratch, soundsinth::memory::Scratch::BootSector);
    printf(" t=%" PRIu32 "ms\n", boot_ms());
}

// РќР°СЃС‚СЂРѕР№РєРё: РґРІР° Р±Р»РѕРєР° С„Р»РµС€Р° РїР»СЋСЃ С„Р°Р№Р»С‹ РЅР° РєР°СЂС‚Рµ. Р”Рѕ Р±Р°РЅРєР°, РїРѕС‚РѕРјСѓ С‡С‚Рѕ
// Р±Р°РЅРє РјРѕРЅС‚РёСЂСѓРµС‚ С‚РѕРј РґР»СЏ СЃРµР±СЏ Рё РґРµСЂР¶РёС‚ РµРіРѕ РѕС‚РєСЂС‹С‚С‹Рј, Р° Р·Р°РїРёСЃРё РЅР° РєР°СЂС‚Сѓ
// РЅР°СЃС‚СЂРѕР№РєР°Рј РЅСѓР¶РЅС‹ СЃРІРѕРё. Р”Рѕ РїРѕРґСЉС‘РјР° С€РёРЅС‹ Рё РІС‚РѕСЂРѕРіРѕ СЏРґСЂР°: Р·Р°РїРёСЃСЊ РІРѕ
// С„Р»РµС€ РЅР° РІСЂРµРјСЏ СЃС‚РёСЂР°РЅРёСЏ РѕС‚РЅРёРјР°РµС‚ XIP.
player::config::BootReport settings_boot() {
    const player::config::BootReport boot = player::config::config_boot(player::state::g_track_memory.scratch);
    log_config_boot(boot);
    // РќР°СЃС‚СЂРѕР№РєРё СЃ РєР°СЂС‚С‹ РјРѕРіР»Рё СЃРјРµРЅРёС‚СЊ С‚Р°Р№РјРёРЅРі PSRAM: РІС‚РѕСЂРѕРµ СЏРґСЂРѕ РµС‰С‘ РЅРµ
    // РїРѕРґРЅСЏС‚Рѕ, С‡РёС‚Р°С‚СЊ РµС‘ РЅРµРєРѕРјСѓ.
    if (const platform::PsramTiming t = psram_timing_of(player::config::settings()); !(t == platform::psram_timing())) {
        platform::psram_timing_set(t);
        printf("boot: PSRAM timing from the card settings: clkdiv %u, rxdelay %u\n", static_cast<unsigned>(t.clkdiv), static_cast<unsigned>(t.rxdelay));
    }
    return boot;
}

// РџРѕСЃС‚РѕСЏРЅРЅС‹Рµ Р±Р»РѕРєРё. Р’ РєРѕРЅС„РёРіСѓСЂР°С‚РѕСЂРµ - РЅР°С‡Р°Р»Рѕ Р°СЂРµРЅС‹: С‚СЂРµРєРѕРІ РІ РЅС‘Рј РЅРµС‚, Рё
// РјРµРЅСЋ СЂР°Р±РѕС‚Р°РµС‚ РїСЂРё РЅРµРёСЃРїСЂР°РІРЅРѕР№ PSRAM.
uint8_t* boot_take(uint32_t bytes) {
    if (!s_want_config) return soundsinth::memory::psram_take_permanent(player::state::g_track_memory.psram, bytes);
    return static_cast<uint8_t*>(soundsinth::memory::arena_keep(player::state::g_track_memory.resident, bytes, soundsinth::memory::kArenaBaseAlign));
}

// Р‘Р»РѕРєРё PSRAM СЂР°Р±РѕС‡РµРіРѕ СЂРµР¶РёРјР°: РєСЌС€ РЅРѕСЃРёС‚РµР»РµР№ Рё РєРѕР»СЊС†Рѕ РїСЂРёС‘РјР° Wi-Fi.
void work_blocks_reserve() {
    // Р‘Р»РѕС‡РЅС‹Р№ РєСЌС€ РЅРѕСЃРёС‚РµР»РµР№ - РІ PSRAM: РѕР±СЂР°С‰РµРЅРёР№ Рє РЅРµРјСѓ РЅР° РїРѕСЂСЏРґРєРё
    // РјРµРЅСЊС€Рµ, С‡РµРј Рє СЃСЌРјРїР»Р°Рј, Р° SRAM РґРѕСЂРѕР¶Рµ. Р‘РµСЂС‘С‚СЃСЏ РґРѕ РїРµСЂРІРѕРіРѕ С‚СЂРµРєР°,
    // С‡С‚РѕР±С‹ Р»РµС‡СЊ СЃ РєСЂР°СЋ С‡РёРїР° Рё РЅРµ СЂР°Р·СЂРµР·Р°С‚СЊ СЃРµСЂРµРґРёРЅСѓ. РљРѕРЅС„РёРіСѓСЂР°С‚РѕСЂСѓ
    // СЃРєРѕСЂРѕСЃС‚СЊ РЅРµ РЅСѓР¶РЅР°, Рё Р·Р°РїРёСЃСЊ РЅР° РєР°СЂС‚Сѓ РЅРµ РёРґС‘С‚ С‡РµСЂРµР· PSRAM.
    uint8_t* const blocks = soundsinth::memory::psram_take_permanent(player::state::g_track_memory.psram, devices::storage::kBlockCacheBytes);
    devices::storage::storage_attach_block_cache(blocks, devices::storage::kBlockCacheBytes, &platform::psram_write_alias);
    printf("boot: block cache %" PRIu32 " KB in PSRAM: %s\n", devices::storage::kBlockCacheBytes / 1024u, blocks != nullptr ? "yes" : "NO ROOM");

    // РљРѕР»СЊС†Рѕ РїСЂРёС‘РјР° Wi-Fi: РјРѕРґСѓР»СЊ С€Р»С‘С‚ РѕС‚РІРµС‚ Р±РµР· РѕР¶РёРґР°РЅРёСЏ.

    // РљРѕР»СЊС†Рѕ РїСЂРёС‘РјР° Wi-Fi: РјРѕРґСѓР»СЊ С€Р»С‘С‚ РѕС‚РІРµС‚ Р±РµР· РѕР¶РёРґР°РЅРёСЏ.
    if (player::config::settings().wifi != 0) {
        uint8_t* const ring = soundsinth::memory::psram_take_permanent(player::state::g_track_memory.psram, rp2350::wifi::kLinkBlockBytes);
        rp2350::wifi::esp_link_attach(ring, rp2350::wifi::kBodyRingBytes);
        printf("boot: wifi receive ring %" PRIu32 " KB in PSRAM: %s\n", rp2350::wifi::kBodyRingBytes / 1024u, ring != nullptr ? "yes" : "no");

        // Р’РёСЂС‚СѓР°Р»СЊРЅС‹Р№ РґРёСЃРє ZX-Art (FAT32 + РєСЌС€ СЂРµР»РёР·РѕРІ РІ PSRAM).
        static uint8_t s_zxart_state[net::zxart::kStateBytes] alignas(8);
        uint8_t* const vdisk_mem   = soundsinth::memory::psram_take_permanent(player::state::g_track_memory.psram, net::vdisk::kMemoryBytes);
        uint8_t* const zxart_cache = soundsinth::memory::psram_take_permanent(player::state::g_track_memory.psram, net::zxart::kCacheBytes);
        if (vdisk_mem != nullptr && net::vdisk::vdisk_init(vdisk_mem, net::vdisk::kMemoryBytes, &platform::psram_write_alias)) {
            net::zxart::zxart_init(&net::hal::net_http_get, &net::hal::net_http_cancel, s_zxart_state, zxart_cache,
                                   zxart_cache != nullptr ? &platform::psram_write_alias : nullptr);
            printf("boot: zxart vdisk ready in PSRAM\n");
        }
    }

//    if (player::config::settings().wifi != 0) {
//        uint8_t* const ring = soundsinth::memory::psram_take_permanent(player::state::g_track_memory.psram, rp2350::wifi::kLinkBlockBytes);
//        rp2350::wifi::esp_link_attach(ring, rp2350::wifi::kBodyRingBytes);
//        printf("boot: wifi receive ring %" PRIu32 " KB in PSRAM: %s\n", rp2350::wifi::kBodyRingBytes / 1024u, ring != nullptr ? "yes" : "no");
//    }
}

// РљРѕРЅС„РёРіСѓСЂР°С‚РѕСЂ: РїР°РјСЏС‚СЊ РјРµРЅСЋ, СѓС‚РёР»РёС‚ Рё С‚РµСЂРјРёРЅР°Р»Р° AT, РјР°С€РёРЅР° РІ СЃР±СЂРѕСЃ.
void configurator_reserve(const player::config::BootReport& boot, bool jumper) {
    debug_logf("boot: configurator (%s)\n", boot.configurator ? "key" : (jumper ? "jumper" : "open.gui"));
    // Р’С‹Р±СЂР°РЅРЅРѕРµ РІ РїСЂРѕС€Р»РѕРј Р·Р°С…РѕРґРµ Р±РµР· СЃРѕС…СЂР°РЅРµРЅРёСЏ РЅРµ РїСЂРѕС€РёРІР°РµС‚СЃСЏ.
    player::config::rom_stage_drop();
    // РњРµРЅСЋ РєРѕРЅС„РёРіСѓСЂР°С‚РѕСЂР° РЅР° РїР»Р°С‚Рµ - С‚РѕР¶Рµ С‚РѕР»СЊРєРѕ Р·РґРµСЃСЊ.
    setup::config_term_reserve(boot_take(setup::config_term_mem_bytes()));
    // РЈС‚РёР»РёС‚Р° USB HID TEST: РєРѕРїРёРё РґРµСЃРєСЂРёРїС‚РѕСЂРѕРІ Рё РѕС‚С‡С‘С‚РѕРІ - С‚РѕР»СЊРєРѕ Р·РґРµСЃСЊ.
    rp2350::usb::hid_diag_attach(boot_take(rp2350::usb::hid_diag_bytes()));
    // РўРµСЂРјРёРЅР°Р» AT РґРµСЂР¶РёС‚ СЃРІРѕС‘ РІ РєРѕР»СЊС†Рµ РїСЂРёС‘РјР°: Рє СЃРµС‚Рё РјРѕРґСѓР»СЊ РІ СЌС‚РѕРј
    // СЂРµР¶РёРјРµ РЅРµ С…РѕРґРёС‚.
    rp2350::wifi::esp_link_attach(boot_take(rp2350::wifi::kToolsBlockBytes), rp2350::wifi::kToolsRingBytes);
    // РЎР±СЂРѕСЃ РјР°С€РёРЅС‹ - Рё РїСЂРё RESET_SIGNAL=0: Р±РµР· РЅРµРіРѕ РІ РєРѕРЅС„РёРіСѓСЂР°С‚РѕСЂ РЅРµ РІРѕР№С‚Рё.
    // РџСЂРёРіР»Р°С€РµРЅРёРµ СЃ РєР°СЂС‚С‹ РёР·РІРµСЃС‚РЅРѕ С‚РѕР»СЊРєРѕ Р·РґРµСЃСЊ - РјР°С€РёРЅСѓ РґРµСЂР¶РёРј СЃ СЌС‚РѕРіРѕ РјРµСЃС‚Р°.
    rp2350::hal::host_signals_allow_reset(true);
    rp2350::hostlink::assert_host_reset();
}

// РќР°СЃС‚СЂРѕР№РєРё - СѓСЃС‚СЂРѕР№СЃС‚РІР°Рј; СЂРµР¶РёРј РєРѕРЅС„РёРіСѓСЂР°С‚РѕСЂР° РёР»Рё СЃР±СЂРѕСЃ РјР°С€РёРЅС‹ РїРѕРґ DivMMC.
void settings_apply(const player::config::BootReport& boot, bool jumper) {
    // РџСЂРёР·РЅР°Рє РєРѕРЅС„РёРіСѓСЂР°С‚РѕСЂР° - РґРѕ РїСЂРёРјРµРЅРµРЅРёСЏ РЅР°СЃС‚СЂРѕРµРє: config_apply РїРѕ РЅРµРјСѓ
    // Р±РµСЂС‘С‚ РіРµР№РјРїР°Рґ Рё РјС‹С€СЊ РїСЂРё Р»СЋР±С‹С… USB_GAMEPAD Рё USB_MOUSE.
    if (s_want_config) rp2350::hostlink::config_rom_set_enabled(true);
    machine::config::config_apply(player::config::settings());
    // /WAIT С‡РµСЂРµР· SIO - С‚РѕР»СЊРєРѕ РїСЂРё Wi-Fi; РІ TR-DOS РІС‹РІРѕРґ Р±РµСЂС‘С‚ Р°РІС‚РѕРјР°С‚
    // port_join_hold.
    if (player::config::settings().wifi != 0) rp2350::hostlink::wait_line_init();
    // РЎР±СЂРѕСЃ РїРѕ F12 Рё Ctrl+Alt+Del - С‚РѕР»СЊРєРѕ РїСЂРё RESET_SIGNAL != 0.
    rp2350::hal::host_signals_allow_reset(player::config::settings().reset_signal != 0);
    if (s_want_config) {
        configurator_reserve(boot, jumper);
    } else if (!s_boot_held && player::config::divmmc_selected(player::config::settings())) {
        // DivMMC РІС‹Р±СЂР°РЅ С„Р°Р№Р»РѕРј СЃ РєР°СЂС‚С‹, Р° РїРѕ Р±Р»РѕРєСѓ С„Р»РµС€Р° РјР°С€РёРЅСѓ РЅРµ РґРµСЂР¶Р°Р»Рё:
        // Р±РµР· СЃР±СЂРѕСЃР° РѕРЅР° СѓР¶Рµ СЃС‚РѕРёС‚ РІ СЃРІРѕС‘Рј РџР—РЈ, Рё СЌРјСѓР»СЏС†РёСЏ РІСЃС‚Р°Р»Р° Р±С‹ РїРѕРґ
        // СЂР°Р±РѕС‚Р°СЋС‰СѓСЋ РјР°С€РёРЅСѓ. RESET_SIGNAL РїСЂРё DivMMC РІСЃРµРіРґР° 1.
        debug_log("boot: settings from the card need a machine reset (DISKSYS=DIVMMC), holding it\n");
        rp2350::hostlink::assert_host_reset();
    }

    // РљР°СЂС‚С‹ HID - С‚РѕР»СЊРєРѕ РєРѕРіРґР° С…РѕСЃС‚ Р±СѓРґРµС‚ РїРѕРґРЅСЏС‚.
    if (s_want_config || player::config::usb_host_used(player::config::settings())) {
        rp2350::usb::maps_attach(boot_take(rp2350::usb::maps_bytes()));
    }
}

// Р РµР¶РёРј С€РёРЅС‹ - РґРѕ РїРѕРґСЉС‘РјР° Core1: РѕРЅ СЂРµС€Р°РµС‚, РєС‚Рѕ Р·Р°С…РІР°С‚С‹РІР°РµС‚ Р°РІС‚РѕРјР°С‚С‹ PIO.
void bus_mode_select() {
    const uint8_t disksys = player::config::settings().disksys;
    const bool trdos      = player::config::trdos_selected(player::config::settings());
    // EXT BDI: DOS_N РІРµРґС‘С‚ С‚СЂРёРіРіРµСЂ Beta Disk РјР°С€РёРЅС‹, РІС‹РІРѕРґ РїР»Р°С‚С‹ - РІС…РѕРґ.
    const bool ext = disksys == static_cast<uint8_t>(player::config::DiskSys::TrDosExt);
    // DivMMC - С‚РѕР»СЊРєРѕ СЃ РїСЂРѕС€РёС‚С‹Рј РџР—РЈ: РІСЃС‚СЂРѕРµРЅРЅРѕРіРѕ РЅРµС‚, Р±РµР· РЅРµРіРѕ РјР°С€РёРЅР° РёРґС‘С‚
    // СЃРІРѕРёРј РџР—РЈ.
    const bool divmmc     = disksys == static_cast<uint8_t>(player::config::DiskSys::DivMmc);
    const bool divmmc_rom = divmmc && player::config::rom_image(platform::RomArea::Divmmc) != nullptr;
    if (divmmc && !divmmc_rom) printf("boot: DISKSYS=DIVMMC, but no DivMMC ROM is flashed (configurator, ROM IMAGES) - DivMMC off\n");
    // РљРѕРЅС„РёРіСѓСЂР°С‚РѕСЂСѓ СЌРјСѓР»СЏС†РёСЏ РџР—РЈ РЅСѓР¶РЅР° РїСЂРё Р»СЋР±РѕРј DISKSYS.
    rp2350::hostlink::rom_emu_set_enabled(s_want_config || divmmc_rom);
    // РЎРІРѕС‘ РџР—РЈ - РёР· РѕР±Р»Р°СЃС‚Рё С„Р»РµС€Р°, РїСѓСЃС‚Р°СЏ РѕР±Р»Р°СЃС‚СЊ РѕСЃС‚Р°РІР»СЏРµС‚ РџР—РЈ РјР°С€РёРЅС‹.
    // DOS Сѓ РЅРµРіРѕ СЃРІРѕР№, С‚СЂРёРіРіРµСЂ TR-DOS РЅРµ РЅСѓР¶РµРЅ.
    bool pentagon = false;
    if (const uint32_t slot = player::config::custom_rom_slot(player::config::settings()); slot != 0u && !rp2350::hostlink::rom_emu_enabled()) {
        static_assert(rp2350::hostlink::kPentagonRomBytes == platform::kRomSlotBytes, "a custom ROM is one flash slot");
        const uint8_t* image = player::config::rom_image(static_cast<platform::RomArea>(static_cast<uint32_t>(platform::RomArea::Slot1) + slot - 1u));
        pentagon             = image != nullptr && rp2350::hostlink::pentagon_rom_load(image);
        printf("boot: ROM slot %u: %s\n", static_cast<unsigned>(slot), pentagon ? "loaded" : "empty, the machine ROM stays");
    }
    // Beta Disk РїР»Р°С‚С‹: РІ РєРѕРЅС„РёРіСѓСЂР°С‚РѕСЂРµ РЅРµ РїРѕРґРЅРёРјР°РµС‚СЃСЏ; СЃРѕ СЃРІРѕРёРј РџР—РЈ РїРѕРєР°
    // С‚РѕР¶Рµ - /WAIT РґРµСЂР¶РёС‚ С‚РѕР»СЊРєРѕ Р°РІС‚РѕРјР°С‚ РїРѕСЂС‚РѕРІ СЂРµР¶РёРјР° TR-DOS. PSRAM
    // РґРёСЃРєРѕРІРѕРґРѕРІ Рё РЅР°РІРёРіР°С‚РѕСЂР° - РґРѕ С‚СЂРµРєРѕРІ.
    const bool bdi_wanted = !s_want_config && trdos;
    if (bdi_wanted && pentagon) printf("boot: beta disk needs ROM=BOARD for now, off\n");
    const auto psram = [](uint32_t bytes) { return soundsinth::memory::psram_take_permanent(player::state::g_track_memory.psram, bytes); };
    s_bdi            = bdi_wanted && !pentagon && devices::bdi::bdi_reserve(psram) && machine::nav::nav_reserve(psram);
    if (bdi_wanted && !pentagon && !s_bdi) printf("boot: bdi - no PSRAM for the drives\n");
    rp2350::hostlink::pentagon_rom_set_enabled(pentagon, trdos && !ext);
    // Beta Disk РїР»Р°С‚С‹ Р±РµСЂС‘С‚ DOS РѕС‚ С‚РѕРіРѕ Р¶Рµ С‚СЂРёРіРіРµСЂР°: РѕРЅ Р¶Рµ РІРєР»СЋС‡Р°РµС‚ РџР—РЈ TR-DOS
    // РјР°С€РёРЅС‹, РєРѕРіРґР° СЃРІРѕРµРіРѕ РџР—РЈ РЅРµС‚.
    rp2350::hostlink::trdos_set_enabled(!s_want_config && trdos && !pentagon, ext);
    devices::bdi::bdi_set_ext(ext);
    rp2350::hostlink::nav_set_enabled(s_bdi);
    // РЎС‚РѕСЂРѕР¶ СЃР±СЂРѕСЃР° РїРѕ С‚РёС€РёРЅРµ РЅР° M1 - РїСЂРё Р»СЋР±РѕР№ РЅР°СЃС‚СЂРѕР№РєРµ СЃР±СЂРѕСЃР°, С‚РѕР»СЊРєРѕ РІ
    // СЂРµР¶РёРјРµ РѕРґРЅРёС… РїРѕСЂС‚РѕРІ: СЃ DivMMC pio0 Р·Р°РЅСЏС‚, СЃРІРѕС‘ РџР—РЈ Рё TR-DOS СЃС‡РёС‚Р°СЋС‚ M1
    // РЅР° PWM СЃР°РјРё.
    rp2350::hostlink::reset_watch_set_enabled(!rp2350::hostlink::rom_emu_enabled() && !pentagon && !rp2350::hostlink::trdos_enabled());
}

// РќР° РєРѕР»СЊС†Р° Р»РѕРіР° - РґРѕ Р·Р°РїСѓСЃРєР° Core1: РёРЅР°С‡Рµ РґРѕ СЃС‚Р°СЂС‚Р° РїР»Р°РЅРёСЂРѕРІС‰РёРєР° РѕР±Р° СЏРґСЂР°
// РїРµС‡Р°С‚Р°Р»Рё Р±С‹ РЅР°РїСЂСЏРјСѓСЋ Рё СЃС‚СЂРѕРєРё РїРµСЂРµРјРµС€РёРІР°Р»РёСЃСЊ. РЎС‚СЂРѕРєРё РєРѕРїСЏС‚СЃСЏ РІ РєРѕР»СЊС†Рµ РґРѕ
// РїРѕСЏРІР»РµРЅРёСЏ РїРѕС‚СЂРµР±РёС‚РµР»СЏ.
void log_rings_start() {
    printf("boot: main stack free %" PRIu32 " of %u B\n", rp2350::stack_unpainted_bytes(&__StackBottom, &__StackTop),
           static_cast<unsigned>((&__StackTop - &__StackBottom) * sizeof(uint32_t)));

    // РљРѕР»СЊС†Р° - РІ PSRAM: 16 РљР‘ SRAM СЂР°Р±РѕС‡РµР№ РїСЂРѕС€РёРІРєРµ РЅСѓР¶РЅРµРµ. Р’ РєРѕРЅС„РёРіСѓСЂР°С‚РѕСЂРµ - РІ Р°СЂРµРЅРµ.
    platform::log_rings_attach(boot_take(2u * platform::debug_ring::kRingBytes), platform::debug_ring::kRingBytes);
    platform::log_use_rings();
    if (s_want_config) {
        debug_logf("boot: configurator memory %u B at the arena start, PSRAM unused\n", static_cast<unsigned>(player::state::g_track_memory.resident.keep));
    }
}

// Core1: СЃС‚СЂР°РЅРёС†Р° РєРѕРЅС„РёРіСѓСЂР°С‚РѕСЂР° РґРѕ РІС‹С…РѕРґР° РјР°С€РёРЅС‹ РёР· СЃР±СЂРѕСЃР°.
void core1_config_page() {
    // РЎС‚СЂР°РЅРёС†Р° РЅР°СЃС‚СЂРѕРµРє Р·Р°РїРѕР»РЅСЏРµС‚СЃСЏ РґРѕ С‚РѕРіРѕ, РєР°Рє РјР°С€РёРЅР° РІС‹Р№РґРµС‚ РёР·
    // СЃР±СЂРѕСЃР°: РџР—РЈ СЃС‚Р°СЂС‚СѓРµС‚ СЂР°РЅСЊС€Рµ, С‡РµРј РїР»Р°С‚Р° СѓСЃРїРµР»Р° Р±С‹ РѕС‚РІРµС‚РёС‚СЊ РЅР°
    // РєРѕРјР°РЅРґСѓ, Рё РѕС‚РґРµР»СЊРЅРѕР№ РєРѕРјР°РЅРґС‹ "РїСЂРѕС‡РёС‚Р°С‚СЊ" РїРѕСЌС‚РѕРјСѓ РЅРµС‚.
    if (rp2350::hostlink::config_rom_enabled() && setup::config_term_begin(rp2350::hostlink::config_rom_page())) {
        debug_log("config: terminal page, the menu runs on the board\n");
    } else if (rp2350::hostlink::config_rom_enabled()) {
        // Р‘РµР· РїР°РјСЏС‚Рё РјРµРЅСЋ РџР—РЈ РЅРµ РґРѕР¶РґС‘С‚СЃСЏ СЃС‚СЂР°РЅРёС†С‹ Рё СЃРєР°Р¶РµС‚, С‡С‚Рѕ РїР»Р°С‚Р° РјРѕР»С‡РёС‚.
        debug_log("config: no memory for the menu\n");
    }
}

// Core1: СѓСЃС‚СЂРѕР№СЃС‚РІР° РјР°С€РёРЅС‹ РЅР° РїРѕСЂС‚Р°С… С€РёРЅС‹ - РєР°СЂС‚С‹, Beta Disk, Р¶РёРІС‹Рµ С‡РёРїС‹, GS.
void core1_devices_init() {
    // РђРІС‚РѕРјР°С‚ РєР°СЂС‚С‹ СЃРІРѕР№ Сѓ РєР°Р¶РґРѕР№ СЃС‚РѕСЂРѕРЅС‹, РѕР±С‰РёР№ С‚РѕР»СЊРєРѕ РЅРѕСЃРёС‚РµР»СЊ.
    //
    // Р’С‹РєР»СЋС‡РµРЅРЅС‹Рµ РЅР°СЃС‚СЂРѕР№РєР°РјРё РєР°СЂС‚С‹ DivMMC Рё Z-Controller РїРѕСЂС‚РѕРІ РЅРµ
    // Р·Р°РЅРёРјР°СЋС‚: РЅР° РјР°С€РёРЅРµ СЃРѕ СЃРІРѕРёРј РёРЅС‚РµСЂС„РµР№СЃРѕРј РєР°СЂС‚С‹ РґРІР° СѓСЃС‚СЂРѕР№СЃС‚РІР° РЅР°
    // РѕРґРЅРѕРј С‡С‚РµРЅРёРё РґР°Р»Рё Р±С‹ СЃС‚РѕР»РєРЅРѕРІРµРЅРёРµ РЅР° С€РёРЅРµ. РџСЂРё DISKSYS=DIVMMC
    // РѕРґРЅР° РёР· РєР°СЂС‚ РІРєР»СЋС‡РµРЅР° РІСЃРµРіРґР°.
    const player::config::Settings& cfg = player::config::settings();
    const bool card1                    = player::config::device_on(cfg.divmmc_card1);
    const bool card2                    = player::config::device_on(cfg.divmmc_card2);
    if (card1 || card2) {
        devices::divmmc_card::divmmc_card_init(card1, card2);
        debug_logf("core1: divmmc cards %u %u on 0xE7/0xEB\n", static_cast<unsigned>(card1), static_cast<unsigned>(card2));
    }
    if (player::config::device_on(cfg.zcontroller)) {
        devices::zcontroller::zcontroller_init();
        debug_log("core1: z-controller on 0x57/0x77\n");
    } else {
        debug_log("core1: z-controller disabled by settings\n");
    }
    // Beta Disk: РєРѕРґ Р°РІС‚РѕРјР°С‚Р° Р’Р“93 Рё РѕР±СЂР°Р±РѕС‚С‡РёРєРѕРІ - РёР· С„Р»РµС€Р° РІ Р±Р°РЅРєРё 8-15
    // РћР—РЈ DivMMC (Р±РµР· DivMMC СЃРІРѕР±РѕРґРЅС‹), Р·Р° РЅРёРј BdiHost.
    if (s_bdi) {
        const auto code = static_cast<size_t>(__bdi_code_end__ - __bdi_code_start__);
        std::memcpy(__bdi_code_start__, __bdi_code_source__, code);
        // РљРѕРґ Р·Р°РїРёСЃР°РЅ РґР°РЅРЅС‹РјРё: РІС‹Р±РѕСЂРєР° РєРѕРјР°РЅРґ - С‚РѕР»СЊРєРѕ РїРѕСЃР»Рµ Р·Р°РїРёСЃРё.
        __dsb();
        __isb();
        uint8_t* const free_at = __bdi_code_end__;
        const bool ok          = devices::bdi::bdi_start(free_at, static_cast<size_t>(&bus_divmmc_ram[0][0] + sizeof(bus_divmmc_ram) - free_at));
        debug_logf("core1: beta disk %s, code %u B in banks\n", ok ? "on" : "FAILED", static_cast<unsigned>(code));
    }
    // Р–РёРІРѕР№ AY/YM: РІРєР»СЋС‡Р°РµС‚СЃСЏ РґРѕ РїРµСЂРІРѕР№ Р·Р°РїРёСЃРё РІ РїРѕСЂС‚, РЅР° С€РёРЅСѓ РЅРµ
    // РѕС‚РІРµС‡Р°РµС‚ - С‚РѕР»СЊРєРѕ СЃР»СѓС€Р°РµС‚.
    machine::live::live_chips_configure(true);
    // General Sound РЅР° РїРѕСЂС‚Р°С… 0xBB/0xB3; РІС‹РєР»СЋС‡РµРЅРЅС‹Р№ РЅР°СЃС‚СЂРѕР№РєРѕР№ РїРѕСЂС‚РѕРІ РЅРµ
    // Р·Р°РЅРёРјР°РµС‚. Р’ РєРѕРЅС„РёРіСѓСЂР°С‚РѕСЂРµ РЅРµ РЅСѓР¶РµРЅ: РјР°С€РёРЅР° РІ РЅР°С€РµРј РџР—РЈ.
    if (platform::config_rom_active()) {
        debug_log("gs: not in the configurator\n");
    } else if (player::config::settings().gs != 0) {
        machine::gs::bridge_init(&machine::serve_without_wait);
    } else {
        debug_log("gs: disabled by settings\n");
    }
}

// Core1: USB-С…РѕСЃС‚ Рё Р±Р°РЅРє .mid.
void core1_usb_and_banks() {
    // USB-С…РѕСЃС‚ - РїРѕСЃР»Рµ С€РёРЅС‹: РїСЂРµСЂС‹РІР°РЅРёРµ СЃС‚Р°РІРёС‚СЃСЏ РЅР° СЌС‚РѕРј СЏРґСЂРµ РЅРёР¶Рµ С€РёРЅРЅС‹С…. Р’
    // РєРѕРЅС„РёРіСѓСЂР°С‚РѕСЂРµ - РІСЃРµРіРґР° (СѓРїСЂР°РІР»РµРЅРёРµ РєР»Р°РІРёР°С‚СѓСЂРѕР№ USB), РёРЅР°С‡Рµ - С‚РѕР»СЊРєРѕ РєРѕРіРґР°
    // USB РЅСѓР¶РµРЅ РЅР°СЃС‚СЂРѕР№РєР°Рј: РІРёС‚РѕРє СЃС‚РµРєР° Р·Р°РЅРёРјР°РµС‚ С†РёРєР» Core1.
    if (platform::config_rom_active() || player::config::usb_host_used(player::config::settings())) {
        rp2350::usb::host_init();
    } else {
        debug_log("usb: host not started - no USB consumer in settings\n");
    }

    // Р‘Р°РЅРє .mid: С„Р°Р№Р» РЅР° РєР°СЂС‚Рµ (РґРѕ 113 РњР‘), РёРЅР°С‡Рµ РѕР±Р»Р°СЃС‚СЊ С„Р»РµС€Р° (15 РњР‘, XIP).
    // Р—РґРµСЃСЊ, Р° РЅРµ РЅР° Core0: С‡С‚РµРЅРёРµ С‚Р°Р±Р»РёС† СЃ РєР°СЂС‚С‹ - СЃРѕС‚РЅРё РјСЃ, РїРµСЂРµС‡РёСЃР»РµРЅРёРµ USB
    // РёРґС‘С‚ РјРµР¶РґСѓ РєСѓСЃРєР°РјРё С‡С‚РµРЅРёСЏ. Р’ РєРѕРЅС„РёРіСѓСЂР°С‚РѕСЂРµ С‚СЂРµРєРѕРІ РЅРµС‚.
    if (!platform::config_rom_active()) {
        debug_logf("core1: opening banks t=%" PRIu32 " ms\n", platform::mono_ms());
        // Р”РѕР»РіРѕРµ С‡С‚РµРЅРёРµ Р±Р°РЅРєР° СЃ РєР°СЂС‚С‹: Z-Controller РЅРµ Р¶РґС‘С‚.
        player::bank::banks_set_service(&devices::zcontroller::zcontroller_tick);
        player::bank::banks_open(reinterpret_cast<const uint8_t*>(XIP_BASE + SOUNDSINTH_BANK_FLASH_OFFSET),
                                 PICO_FLASH_SIZE_BYTES - SOUNDSINTH_BANK_FLASH_OFFSET);
        debug_logf("core1: banks opened t=%" PRIu32 " ms\n", platform::mono_ms());
    }
}

// Core1 - С€РёРЅР° С†РµР»РёРєРѕРј. РќРµ РІРѕР·РІСЂР°С‰Р°РµС‚СЃСЏ.
void core1_main() {
    rp2350::stack_paint_below_sp(&__StackOneBottom);
    // Р­РјСѓР»СЏС†РёСЏ РџР—РЈ РїРѕРґРЅРёРјР°РµС‚СЃСЏ РїРµСЂРІРѕР№: РѕРЅР° Р·Р°С…РІР°С‚С‹РІР°РµС‚ Р°РІС‚РѕРјР°С‚С‹ PIO РїРѕ СЏРІРЅС‹Рј
    // РЅРѕРјРµСЂР°Рј, С€РёРЅР° РїР»Р°РіРёРЅР° Р±РµСЂС‘С‚ СЃРІРѕРё СЃР»РµРґРѕРј.
    if (rp2350::hostlink::rom_emu_enabled()) {
        rp2350::hostlink::rom_emu_init();
        debug_log("core1: DivMMC on, ROM emulated\n");
    }
    core1_config_page();
    rp2350::hostlink::init(s_protocol, machine::session_orchestrator_callbacks(s_orch));
    core1_devices_init();
    core1_usb_and_banks();
    // Р‘СѓРґРёР»СЊРЅРёРє С…РѕР»РѕСЃС‚РѕРіРѕ РІРёС‚РєР° - РґРѕ СЃРµР°РЅСЃР°: РµРіРѕ Р·Р°С…РІР°С‚ РіР°СЃРёС‚
    // РїСЂРµСЂС‹РІР°РЅРёСЏ, Р° РґР°Р»СЊС€Рµ С€РёРЅР° СѓР¶Рµ Р¶РёРІР°СЏ.
    machine::hal::idle_wait_init();
    debug_log("core1: bus PIO/DMA/IRQ ready, entering session_orchestrator_run\n");
    machine::session_set_config_mode(&setup::config_mode_serve);
    machine::session_orchestrator_run(s_orch);
}

// Core0 СЃ СЌС‚РѕР№ С‚РѕС‡РєРё - СЏРґСЂРѕ FreeRTOS СЃРёРЅС‚РµР·Р°С‚РѕСЂР°. РќРµ РІРѕР·РІСЂР°С‰Р°РµС‚СЃСЏ.
void core0_scheduler_run() {
    // log_task - РµРґРёРЅСЃС‚РІРµРЅРЅС‹Р№ РїРёСЃР°С‚РµР»СЊ UART РїРѕСЃР»Рµ СЃС‚Р°СЂС‚Р° РїР»Р°РЅРёСЂРѕРІС‰РёРєР°,
    // РїСЂРёРѕСЂРёС‚РµС‚ РЅРёР¶Рµ СЂРµРЅРґРµСЂР°. РЎС‚РµРєРё СЃС‚Р°С‚РёС‡РµСЃРєРёРµ: РєСѓС‡Рё Сѓ СЏРґСЂР° РЅРµС‚. Р¦РёРєР» Р·РІСѓРєР°
    // С‚СЂРѕРіР°РµС‚ РґРѕ 1696 Р‘ РёР· 4 РљР‘, Р¶СѓСЂРЅР°Р» - РґРѕ 1390 Р‘ РёР· 3 РљР‘ (РїСѓС‚СЊ configASSERT).
    static StackType_t s_log_stack[640];
    static StaticTask_t s_log_tcb;
    static StackType_t s_app_stack[1024];
    static StaticTask_t s_app_tcb;
    xTaskCreateStatic(rp2350::log_task, "log_task", std::size(s_log_stack), nullptr, tskIDLE_PRIORITY + 1, s_log_stack, &s_log_tcb);
    // Р—РІСѓРє РјР°С€РёРЅС‹ РЅР° С€РёРЅРµ - СЂСЏРґРѕРј СЃ С‚СЂРµРєРѕРј: СЌС„С„РµРєС‚С‹ GS Рё Р¶РёРІС‹Рµ С‡РёРїС‹.
    player::audio::audio_chain_set_machine(machine::live::bus_machine_sound());
#if SOUNDSINTH_WITH_MIDI
    // Р–РёРІРѕР№ MIDI - СЃ РїРѕСЂС‚Р° A AY, РѕС‚РІРѕРґРѕРј Р·Р°РїРёСЃРµР№ С€РёРЅС‹.
    player::live::set_input(machine::live::ay_tap_input());
#endif
    TaskHandle_t app =
        xTaskCreateStatic(player::audio::audio_chain_task, "app_task", std::size(s_app_stack), nullptr, tskIDLE_PRIORITY + 1, s_app_stack, &s_app_tcb);
    rp2350::log_task_set_app_handle(app);
    // Wi-Fi: РїСЂРёС‘Рј UART1 Рё Р·Р°РґР°С‡Р° СЃРІСЏР·Рё, С‚РѕР¶Рµ РЅР° Core0.
    // Р’ РєРѕРЅС„РёРіСѓСЂР°С‚РѕСЂРµ Р·Р°РґР°С‡Р° РјРѕРґСѓР»СЏ РІРµРґС‘С‚ РµРіРѕ РёРЅСЃС‚СЂСѓРјРµРЅС‚С‹ Рё Рє СЃРµС‚Рё РЅРµ
    // РїРѕРґРєР»СЋС‡Р°РµС‚СЃСЏ.
    if (s_want_config) {
        rp2350::wifi::esp_link_start_tools();
    } else if (player::config::settings().wifi != 0) {
        rp2350::wifi::esp_link_start(player::config::settings());
    }
    debug_log("boot: app_task created, entering FreeRTOS scheduler (Core0)\n");
    vTaskStartScheduler(); // РЅРёРєРѕРіРґР° РЅРµ РІРѕР·РІСЂР°С‰Р°РµС‚СЃСЏ
}

} // namespace

int main() {
    // РџРµСЂРІС‹Рј РґРµР№СЃС‚РІРёРµРј: СЃС‚РѕСЂРѕР¶ РјРѕРі РІРєР»СЋС‡РёС‚СЊ boot ROM, Р·Р°РіСЂСѓР·С‡РёРє РёР»Рё
    // РѕС‚Р»Р°РґРѕС‡РЅР°СЏ СЃРµСЃСЃРёСЏ; СЃР°РјРё РјС‹ watchdog_enable() РЅРµ РІС‹Р·С‹РІР°РµРј. РЎРЅРёРјР°РµС‚СЃСЏ
    // Р±РµР·СѓСЃР»РѕРІРЅРѕ.
    watchdog_disable();
    // РџР°РјСЏС‚СЊ С€РёРЅС‹ РІРЅРµ .bss, crt0 РµС‘ РЅРµ РѕР±РЅСѓР»СЏРµС‚; РЅСѓР»РµРІР°СЏ Р·Р°РїРёСЃСЊ С‚Р°Р±Р»РёС†С‹
    // РїРѕСЂС‚РѕРІ Р·РЅР°С‡РёС‚ "РїРѕСЂС‚ РЅРµ РЅР°С€".
    std::memset(__busmem_start__, 0, static_cast<size_t>(__busmem_end__ - __busmem_start__));
    // РЈР·РѕСЂ РЅР° СЃС‚РµРє Core0 РЅРёР¶Рµ main - Р·Р°РїР°СЃ РІ СЃС‚СЂРѕРєР°С… "boot: main stack free" Рё "stack free:".
    rp2350::stack_paint_below_sp(&__StackBottom);
    s_boot_start_us = time_us_32();
    systick_hw->csr = 0; // FreeRTOS РїРµСЂРµРїСЂРѕРіСЂР°РјРјРёСЂСѓРµС‚ РµРіРѕ РЅР° Core0 СЃР°РјР°
    // РЎРЅСЏС‚СЊ СѓРЅР°СЃР»РµРґРѕРІР°РЅРЅС‹Рµ РѕС‚ Р±СѓС‚СЂРѕРјР° PendSV Рё SysTick pending, РµСЃР»Рё РµСЃС‚СЊ.
    scb_hw->icsr = M33_ICSR_PENDSVCLR_BITS | M33_ICSR_PENDSTCLR_BITS;

    clocks_init();
    psram_init_and_log();
    memory_and_storage_init();
    const player::config::BootReport boot = settings_boot();

    // РљРѕРЅС„РёРіСѓСЂР°С‚РѕСЂ РЅР°СЃС‚СЂРѕРµРє - СЂРµР¶РёРј Р·Р°РіСЂСѓР·РєРё, Рё СЂРµС€Р°РµС‚СЃСЏ РѕРЅ Р·РґРµСЃСЊ, РґРѕ
    // РІС‹Р±РѕСЂР° СЂРµР¶РёРјР° С€РёРЅС‹. Р’С…РѕРґР° С‚СЂРё: Р·Р°РїСЂРѕСЃ РѕС‚ РєР»Р°РІРёС€ Win+F12, РїРµСЂРµРјС‹С‡РєР° РЅР°
    // РїР»Р°С‚Рµ Рё С„Р°Р№Р»-РїСЂРёРіР»Р°С€РµРЅРёРµ РЅР° РєР°СЂС‚Рµ.
    const bool jumper = platform::boot_jumper_closed();
    s_want_config     = boot.configurator || jumper || boot.gui_invite;
    if (!s_want_config) work_blocks_reserve();
    printf("boot: settings parsed t=%" PRIu32 "ms\n", boot_ms());

    settings_apply(boot, jumper);
    bus_mode_select();
    log_rings_start();

    // Core1 - С€РёРЅР° С†РµР»РёРєРѕРј: irq_set_exclusive_handler()/irq_set_enabled()
    // СЂРµРіРёСЃС‚СЂРёСЂСѓСЋС‚ РїСЂРµСЂС‹РІР°РЅРёСЏ PIO РЅР° РІС‹Р·С‹РІР°СЋС‰РµРј СЏРґСЂРµ, РїРѕСЌС‚РѕРјСѓ С€РёРЅР°
    // РїРѕРґРЅРёРјР°РµС‚СЃСЏ РѕС‚СЃСЋРґР°, Рё РЅРµ СЂР°РЅСЊС€Рµ psram_init(): РІ РїСЂСЏРјРѕРј СЂРµР¶РёРјРµ QMI С„Р»РµС€
    // XIP РЅРµРґРѕСЃС‚СѓРїРµРЅ, Р° СЃ РЅРёРј РєРѕРґ РѕР±СЂР°Р±РѕС‚С‡РёРєРѕРІ РІРѕ С„Р»РµС€Рµ.
    rp2350::hal::boot_save_init();
    multicore_launch_core1(&core1_main);
    core0_scheduler_run();

    for (;;) {
    } // РЅРµРґРѕСЃС‚РёР¶РёРјРѕ
}
