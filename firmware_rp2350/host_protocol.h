// SPDX-License-Identifier: MIT
#pragma once

// РџСЂРѕС‚РѕРєРѕР» СЃ С…РѕСЃС‚РѕРј, РІРµСЂСЃРёСЏ 2: РїР»Р°С‚Р° РєРѕРјР°РЅРґСѓРµС‚, С…РѕСЃС‚ РёСЃРїРѕР»РЅСЏРµС‚.
//
// Р§РёСЃС‚Р°СЏ Р»РѕРіРёРєР° Р±РµР· РѕР±СЂР°С‰РµРЅРёР№ Рє Р¶РµР»РµР·Сѓ: С„РёР·РёС‡РµСЃРєРёР№ СѓСЂРѕРІРµРЅСЊ (hostlink РЅР°
// РїР»Р°С‚Рµ) С‚РѕР»СЊРєРѕ РїРµСЂРµРєР»Р°РґС‹РІР°РµС‚ Р±Р°Р№С‚С‹, PC-С‚РµСЃС‚С‹ РіРѕРЅСЏСЋС‚ СЌС‚РѕС‚ РєР»Р°СЃСЃ РЅР°РїСЂСЏРјСѓСЋ.
//
// РЎРєРѕР»СЊРєРѕ Р±Р°Р№С‚ С…РѕСЃС‚ РїСЂРѕС‡РёС‚Р°Р», РїСЂРѕС‚РѕРєРѕР» РЅРµ СЃС‡РёС‚Р°РµС‚. РљРѕРјР°РЅРґР° СЃС‚РѕРёС‚
// РІС‹СЃС‚Р°РІР»РµРЅРЅРѕР№, РїРѕРєР° С…РѕСЃС‚ РЅРµ СЃРєР°Р¶РµС‚ "РІС‹РїРѕР»РЅРµРЅРѕ"; РїРµСЂРµС‡РёС‚Р°С‚СЊ РєР°РґСЂ РјРѕР¶РЅРѕ
// РІ Р»СЋР±РѕР№ РјРѕРјРµРЅС‚, С‚РµРј Р¶Рµ РІС‹СЃС‚Р°РІР»РµРЅРёРµРј.

#include <cstdint>

namespace machine::protocol {

// РЎРѕСЃС‚РѕСЏРЅРёРµ РІРѕСЃРїСЂРѕРёР·РІРµРґРµРЅРёСЏ РґР»СЏ РЅРёР¶РЅРµР№ СЃС‚СЂРѕРєРё С…РѕСЃС‚Р°: С‚СЂРµС‚РёР№ Р±Р°Р№С‚ РєР°РґСЂР°
// РїРѕР·РёС†РёРё (kStPosition).
enum class PlaybackState : uint8_t {
    Loading = 0, // РёРґС‘С‚ Р·Р°РіСЂСѓР·РєР°, Р·РІСѓРєР° РµС‰С‘ РЅРµС‚
    Playing = 1,
    Ended   = 2,
    Failed  = 3, // С„Р°Р№Р» РЅРµ РїСЂРёРЅСЏС‚: РЅРµ СЂР°Р·РѕР±СЂР°РЅ РёР»Рё РЅРµ РїРѕРјРµСЃС‚РёР»СЃСЏ
};

// РЎС‚Р°СЂС€РёРµ Р±РёС‚С‹ С‚РѕРіРѕ Р¶Рµ Р±Р°Р№С‚Р°: СЃРѕСЃС‚РѕСЏРЅРёРµ Р·Р°РЅРёРјР°РµС‚ РјР»Р°РґС€РёРµ РґРІР°, РѕСЃС‚Р°Р»СЊРЅРѕРµ -
// РїСЂРёР·РЅР°РєРё СѓРїСЂР°РІР»РµРЅРёСЏ. РҐРѕСЃС‚ РѕР±СЏР·Р°РЅ Р±СЂР°С‚СЊ СЃРѕСЃС‚РѕСЏРЅРёРµ РјР°СЃРєРѕР№, РёРЅР°С‡Рµ РїР°СѓР·Р°
// РїСЂРѕС‡С‚С‘С‚СЃСЏ РєР°Рє РЅРµРёР·РІРµСЃС‚РЅРѕРµ СЃРѕСЃС‚РѕСЏРЅРёРµ.
inline constexpr uint8_t kStateMask     = 0x03u;
inline constexpr uint8_t kStatePaused   = 0x04u; // РІРѕСЃРїСЂРѕРёР·РІРµРґРµРЅРёРµ РѕСЃС‚Р°РЅРѕРІР»РµРЅРѕ
inline constexpr uint8_t kStateSeekable = 0x08u; // РїРµСЂРµРјРѕС‚РєР° РґРѕСЃС‚СѓРїРЅР°
inline constexpr uint8_t kStateAutoVol  = 0x10u; // Р°РІС‚РѕСЂРµРіСѓР»РёСЂРѕРІРєР° РіСЂРѕРјРєРѕСЃС‚Рё СЂР°Р±РѕС‚Р°РµС‚
inline constexpr uint8_t kStateStarved  = 0x20u; // РґР°РЅРЅС‹Рµ С„Р°Р№Р»Р° РЅРµ РїСЂРёС…РѕРґСЏС‚: Р·РІСѓРє Р¶РґС‘С‚, С‡Р°СЃС‹ СЃС‚РѕСЏС‚

// Р§С‚Рѕ С…РѕСЃС‚ РїСЂРѕСЃРёС‚ СЃРґРµР»Р°С‚СЊ СЃ РІРѕСЃРїСЂРѕРёР·РІРµРґРµРЅРёРµРј (kHcTransport).
enum class TransportOp : uint8_t {
    None         = 0,
    PauseToggle  = 1,
    SeekForward  = 2,
    SeekBackward = 3,
};
// Р“СЂРѕРјРєРѕСЃС‚СЊ С‚СЂРµРєР° С‚РµРј Р¶Рµ kHcTransport: kVolumeOp | kVolumeAutoBit (AUTO
// VOLUME) | С€Р°Рі 1..7 (5, 10, 20, 35, 50, 70, 100%); РґРµР№СЃС‚РІСѓРµС‚ РґРѕ РІС‹РєР»СЋС‡РµРЅРёСЏ
// РїР»Р°С‚С‹.
inline constexpr uint8_t kVolumeOp       = 0x40u;
inline constexpr uint8_t kVolumeAutoBit  = 0x08u;
inline constexpr uint8_t kVolumeStepMask = 0x07u;

// Р§РµРј РєРѕРЅС‡Р°РµС‚СЃСЏ СЂР°Р±РѕС‚Р° РєРѕРЅС„РёРіСѓСЂР°С‚РѕСЂР° (kHcConfigExit).
enum class ConfigExit : uint8_t {
    None    = 0,
    Discard = 1, // РІС‹Р№С‚Рё РІ РѕР±С‹С‡РЅС‹Р№ СЂРµР¶РёРј, РЅР°СЃС‚СЂРѕР№РєРё РЅРµ СЃРѕС…СЂР°РЅСЏС‚СЊ
    Save    = 2, // СЃРѕС…СЂР°РЅРёС‚СЊ Рё РІС‹Р№С‚Рё РІ РѕР±С‹С‡РЅС‹Р№ СЂРµР¶РёРј
    Reenter = 3, // РїРµСЂРµР·Р°РіСЂСѓР·РёС‚СЊСЃСЏ СЃРЅРѕРІР° РІ РєРѕРЅС„РёРіСѓСЂР°С‚РѕСЂ
};

class HostProtocol {
public:
    static constexpr uint16_t kDataBufferBytes = 4096;
    // РљР°РґСЂРѕРІ С‚РµР»РµРјРµС‚СЂРёРё РјРµР¶РґСѓ РѕРєРЅР°РјРё РґР°РЅРЅС‹С…: VU Рё СЃРїРµРєС‚СЂ.
    static constexpr uint8_t kTelemetryPerWindow = 2;

    // РљР°РґСЂ Р°СЂРіСѓРјРµРЅС‚РѕРІ РЅР° РїР»Р°С‚Рµ. РҐРѕСЃС‚ С‡РёС‚Р°РµС‚ РєР°РґСЂ РІ Р±СѓС„РµСЂ РЅР° 19 Р±Р°Р№С‚ (18
    // РїРѕР»РµР·РЅС‹С… Рё РєРѕРЅС‚СЂРѕР»СЊРЅС‹Р№): РїРѕР»РµР·РЅР°СЏ С‡Р°СЃС‚СЊ РґР»РёРЅРЅРµРµ 18 Р±Р°Р№С‚ С‚СЂРµР±СѓРµС‚ РїСЂР°РІРєРё
    // Рё РїР»Р°РіРёРЅР°.
    // kMaxPayload РЅР° Р±Р°Р№С‚ РјРµРЅСЊС€Рµ: РєРѕРЅС‚СЂРѕР»СЊРЅС‹Р№ Р±Р°Р№С‚ РµСЃС‚СЊ Сѓ РІСЃРµС… РєРѕРјР°РЅРґ.
    static constexpr uint8_t kArgBytes     = 20;
    static constexpr uint8_t kMaxPayload   = kArgBytes - 1;
    static constexpr uint8_t kCommandBytes = 8;

    // --- РљРѕРјР°РЅРґС‹ РїР»Р°С‚С‹ (Р·РЅР°С‡РµРЅРёСЏ СЃС‚Р°С‚СѓСЃР°) ---
    // 0x00 Рё 0xFF - "РєРѕРјР°РЅРґС‹ РЅРµС‚". 0xFF - С‚Рѕ, С‡С‚Рѕ Z80 С‡РёС‚Р°РµС‚ СЃ
    // РЅРµРїРѕРґРІРµРґС‘РЅРЅРѕР№ С€РёРЅС‹, РїРѕСЌС‚РѕРјСѓ РЅРµСѓРґР°С‡РЅРѕРµ С‡С‚РµРЅРёРµ СЃС‚Р°С‚СѓСЃР° Р±РµР·РІСЂРµРґРЅРѕ.
    static constexpr uint8_t kStNone         = 0x00;
    static constexpr uint8_t kStNoneAlt      = 0xff;
    static constexpr uint8_t kStResetDone    = 0x11; // РёРјСЏ РїР»Р°С‚С‹ + РІРµСЂСЃРёСЏ
    static constexpr uint8_t kStReadFast     = 0x12; // 4096 Р±Р°Р№С‚ РѕРґРЅРёРј РїРѕС‚РѕРєРѕРј
    static constexpr uint8_t kStReadSlow     = 0x13; // СЂРѕРІРЅРѕ len Р±Р°Р№С‚ РїРѕР±Р°Р№С‚РЅРѕ
    static constexpr uint8_t kStSessionReady = 0x14;
    static constexpr uint8_t kStFileInfo     = 0x15;
    static constexpr uint8_t kStPosition     = 0x16;
    static constexpr uint8_t kStVu           = 0x17;
    static constexpr uint8_t kStSpectrum     = 0x18;
    static constexpr uint8_t kStPsramStats   = 0x19;
    static constexpr uint8_t kStEngineLoad   = 0x1a; // СЃСЂРµРґРЅСЏСЏ РїРѕР»РёС„РѕРЅРёСЏ Рё Р·Р°РіСЂСѓР·РєР° СЏРґСЂР°
    static constexpr uint8_t kStTrackMeta    = 0x1b;
    static constexpr uint8_t kStSyncTick     = 0x1c;
    static constexpr uint8_t kStJpgReady     = 0x20;
    static constexpr uint8_t kStJpgError = 0x21;
    static constexpr uint8_t kStJpgNeedBus = 0x28; // РјРµС‚Р°РґР°РЅРЅС‹Рµ С‚СЂРµРєР°: С„РѕСЂРјР°С‚, С‡РёРїС‹, С‚РµРіРё
    // РљРѕРґС‹ 0x15-0x34 - С‚РµР»РµРјРµС‚СЂРёСЏ: РІРёРґ k РѕС‚РІРµС‡Р°РµС‚ РєРѕРґРѕРј kStFileInfo + k,
    // РјРµСЃС‚Рѕ РЅР° 32 РІРёРґР°. Р”Рѕ kInternalBase - СЂРµР·РµСЂРІ РїСѓР±Р»РёС‡РЅРѕРіРѕ API.
    static constexpr uint8_t kTelemetryKindsMax = 32;
    // РЎ СЌС‚РѕРіРѕ РєРѕРґР° Рё РєРѕРјР°РЅРґС‹ - РІРЅСѓС‚СЂРµРЅРЅРёР№ РѕР±РјРµРЅ СЃ РЅР°С€РёРјРё РџР—РЈ (РєРѕРЅС„РёРіСѓСЂР°С‚РѕСЂ),
    // РІ РїСѓР±Р»РёС‡РЅСѓСЋ РґРѕРєСѓРјРµРЅС‚Р°С†РёСЋ РЅРµ РІС…РѕРґРёС‚.
    static constexpr uint8_t kInternalBase = 0x70;

    // --- РљРѕРјР°РЅРґС‹ С…РѕСЃС‚Р° (Р·Р°РїРёСЃСЊ РІ РїРѕСЂС‚ СЃС‚Р°С‚СѓСЃР°) ---
    static constexpr uint8_t kHcReset = 0x01;
    static constexpr uint8_t kHcStart = 0x02;
    static constexpr uint8_t kHcDone  = 0x03;
    static constexpr uint8_t kHcNak   = 0x04;
    static constexpr uint8_t kHcTrace = 0x05;
    // РЈРїСЂР°РІР»РµРЅРёРµ РІРѕСЃРїСЂРѕРёР·РІРµРґРµРЅРёРµРј: arg0 - TransportOp. РћР±РјРµРЅ РЅРµ РјРµРЅСЏРµС‚, РєР°Рє
    // Рё TRACE: РЅРµРїРѕРґС‚РІРµСЂР¶РґС‘РЅРЅР°СЏ РєРѕРјР°РЅРґР° РїР»Р°С‚С‹ РІРѕР·РІСЂР°С‰Р°РµС‚СЃСЏ РЅР° С€РёРЅСѓ.
    static constexpr uint8_t kHcTransport    = 0x06;
    static constexpr uint8_t kHcLocalCluster = 0x07;
    static constexpr uint8_t kHcLocalOffset  = 0x08;
    static constexpr uint8_t kHcJpgInit      = 0x10;
    static constexpr uint8_t kHcJpgData      = 0x11;
    static constexpr uint8_t kHcJpgConvert = 0x12;
    static constexpr uint8_t kHcJpgLocal = 0x13;
    // РљРѕРЅС„РёРіСѓСЂР°С‚РѕСЂ: СѓР№С‚Рё РІ РїРµСЂРµР·Р°РіСЂСѓР·РєСѓ. arg0 - ConfigExit.
    static constexpr uint8_t kHcConfigExit = kInternalBase;

    // Р’РёРґ С‚РµР»РµРјРµС‚СЂРёРё - РЅРѕРјРµСЂ k: С„Р»Р°Рі РІ РїРѕР»РµР·РЅРѕР№ С‡Р°СЃС‚Рё kHcStart - Р±РёС‚ 1 << k,
    // РєРѕРґ РѕС‚РІРµС‚Р° - kStFileInfo + k. РќР° СЌС‚РѕРј РґРµСЂР¶РёС‚СЃСЏ РѕР±С…РѕРґ РІ try_arm_telemetry.
    static constexpr uint8_t kTelemetryFileInfoLsb   = 0;
    static constexpr uint8_t kTelemetryPositionLsb   = 1;
    static constexpr uint8_t kTelemetryVuLsb         = 2;
    static constexpr uint8_t kTelemetrySpectrumLsb   = 3;
    static constexpr uint8_t kTelemetryPsramStatsLsb = 4;
    static constexpr uint8_t kTelemetryEngineLoadLsb = 5;
    static constexpr uint8_t kTelemetryTrackMetaLsb  = 6;
    static constexpr uint8_t kTelemetrySyncTickLsb   = 7;
    static constexpr uint8_t kTelemetryKindCount     = 8;
    static constexpr uint8_t kTelemetryFileInfo      = 1u << kTelemetryFileInfoLsb;
    static constexpr uint8_t kTelemetryPosition      = 1u << kTelemetryPositionLsb;
    static constexpr uint8_t kTelemetryVu            = 1u << kTelemetryVuLsb;
    static constexpr uint8_t kTelemetrySpectrum      = 1u << kTelemetrySpectrumLsb;
    static constexpr uint8_t kTelemetryPsramStats    = 1u << kTelemetryPsramStatsLsb;
    static constexpr uint8_t kTelemetryEngineLoad    = 1u << kTelemetryEngineLoadLsb;
    static constexpr uint8_t kTelemetryTrackMeta     = 1u << kTelemetryTrackMetaLsb;
    static constexpr uint8_t kTelemetrySyncTick      = 1u << kTelemetrySyncTickLsb;

    // РљР°РґСЂ РјРµС‚Р°РґР°РЅРЅС‹С…: С‚РёРї (Р±РёС‚ 7 - РїРѕСЃР»РµРґРЅРёР№ РєР°РґСЂ РјРµС‚Р°РґР°РЅРЅС‹С…),
    // РЅРѕРјРµСЂ Р±Р»РѕРєР° << 4 | РґР»РёРЅР° - 1, 16 Р±Р°Р№С‚ Р±Р»РѕРєР° СЃ С…РІРѕСЃС‚РѕРј РЅСѓР»СЏРјРё.
    static constexpr uint8_t kTrackMetaBytes = 18;
    static constexpr uint8_t kTrackMetaLast  = 0x80;
    // РџРѕСЃС‚Р°РІС‰РёРє РєР°РґСЂРѕРІ РјРµС‚Р°РґР°РЅРЅС‹С…: РєР°РґСЂ РЅРѕРјРµСЂ frame РІ out. false - С‚Р°РєРѕРіРѕ
    // РєР°РґСЂР° РЅРµС‚. РџРѕСЃР»РµРґРЅРёР№ РєР°РґСЂ РјРµС‚Р°РґР°РЅРЅС‹С… РЅРµСЃС‘С‚ kTrackMetaLast.
    using TrackMetaFn = bool (*)(void* user, uint8_t frame, uint8_t (&out)[kTrackMetaBytes]);

    // РЎРєРѕР»СЊРєРѕ СЂР°Р· РїРѕРґСЂСЏРґ РїСЂРёРЅРёРјР°РµС‚СЃСЏ "РЅРµ РїРѕРЅСЏР»" РЅР° РѕРґРЅСѓ РєРѕРјР°РЅРґСѓ. Р‘РµР·
    // РїСЂРµРґРµР»Р° С„РёР·РёС‡РµСЃРєРё РЅРµС‡РёС‚Р°РµРјРѕРµ РјРµСЃС‚Рѕ РґР°РІР°Р»Рѕ Р±С‹ РІРµС‡РЅС‹Р№ С†РёРєР».
    static constexpr uint8_t kMaxNak = 3;

    struct Callbacks {
        void* user = nullptr;

        void (*on_session_start)(void* user, uint32_t sector_size_bytes, uint32_t file_length, uint8_t telemetry_flags, uint8_t load_order) = nullptr;

        void (*on_reset)(void* user) = nullptr;
    };

    // Р’С‹СЃС‚Р°РІР»РµРЅРёРµ РґРµР»Р°РµС‚ РїР»Р°С‚С„РѕСЂРјР°: РєРѕРґРёСЂСѓРµС‚ СЃР»РѕРІР° РѕС‚РІРµС‚Р° Рё РїСѓР±Р»РёРєСѓРµС‚ СЃС‚Р°С‚СѓСЃ
    // РїРѕСЃР»РµРґРЅРёРј РґРµР№СЃС‚РІРёРµРј. РљРѕРЅС‚СЂРѕР»СЊРЅС‹Р№ Р±Р°Р№С‚ СѓР¶Рµ РІРєР»СЋС‡С‘РЅ РІ args/n: РµРіРѕ
    // СЃС‡РёС‚Р°РµС‚ РїСЂРѕС‚РѕРєРѕР», С‡С‚РѕР±С‹ СЃС‚РѕСЂРѕРЅС‹ РЅРµ СЂР°Р·РѕС€Р»РёСЃСЊ РІ С‚РѕРј, С‡С‚Рѕ СЃСѓРјРјРёСЂСѓРµС‚СЃСЏ.
    using ArmFn = void (*)(void* user, uint8_t code, const uint8_t* args, uint8_t n);
    // РЎРЅСЏС‚СЊ СЃС‚Р°С‚СѓСЃ, РЅРµ С‚СЂРѕРіР°СЏ СЃР»РѕРІР° Р°СЂРіСѓРјРµРЅС‚РѕРІ: Р±Р°Р№С‚ РєРѕРјР°РЅРґС‹ С…РѕСЃС‚Р° РїСЂРёС€С‘Р» РІРѕ
    // РІСЂРµРјСЏ РІС‹СЃС‚Р°РІР»РµРЅРёСЏ (poll).
    using HideFn = void (*)(void* user);

    HostProtocol() { reset(); }

    void set_callbacks(const Callbacks& cb) { callbacks_ = cb; }
    using DatWriteFn = void (*)(uint8_t port, uint8_t val); void set_jpg_psram(uint8_t* base, DatWriteFn fn = nullptr) { jpg_psram_base_ = base; jpg_dat_fn_ = fn; }
    bool jpg_tx_active() const { return jpg_tx_active_; }
    uint8_t jpg_tx_next_byte();
    bool take_local_jpg(uint32_t& c, uint32_t& s);
    void finish_local_jpg(bool ok, bool nb = false);
    void set_arm(ArmFn fn, void* user, HideFn hide = nullptr) {
        arm_fn_   = fn;
        arm_user_ = user;
        hide_fn_  = hide;
    }

    // --- Р¤РёР·РёС‡РµСЃРєРёР№ СѓСЂРѕРІРµРЅСЊ (РІС‹Р·С‹РІР°РµС‚СЃСЏ РёР· ISR Р·Р°РїРёСЃРё) ---
    //
    // Р”РІРµ С‚РѕС‡РєРё РІС…РѕРґР°, РѕР±Рµ - РїСЂРёС‘Рј. Р§С‚РµРЅРёСЏ РїСЂРѕС‚РѕРєРѕР» РЅРµ РІРёРґРёС‚: РїР»Р°С‚С„РѕСЂРјР°
    // РґРІРёРіР°РµС‚ РёРЅРґРµРєСЃ РїРѕ РіРѕС‚РѕРІС‹Рј СЃР»РѕРІР°Рј СЃР°РјР°.
    void on_command_byte(uint8_t byte);
    void on_data_byte(uint8_t byte);

    // --- РћСЃРЅРѕРІРЅРѕР№ РїРѕС‚РѕРє ---
    //
    // Р Р°Р·РѕР±СЂР°С‚СЊ РїСЂРёС€РµРґС€СѓСЋ РєРѕРјР°РЅРґСѓ С…РѕСЃС‚Р° Рё, РµСЃР»Рё РЅРёС‡РµРіРѕ РЅРµ РІС‹СЃС‚Р°РІР»РµРЅРѕ,
    // РІС‹СЃС‚Р°РІРёС‚СЊ СЃР»РµРґСѓСЋС‰СѓСЋ. Р—РІР°С‚СЊ РјРѕР¶РЅРѕ СЃРєРѕР»СЊ СѓРіРѕРґРЅРѕ С‡Р°СЃС‚Рѕ.
    void poll();

    void reset();

    // РЎРµСЃСЃРёСЋ Р·Р°РєСЂС‹РІР°РµС‚ РІС‹Р·С‹РІР°СЋС‰РёР№, Р° РЅРµ РєРѕРјР°РЅРґР° С…РѕСЃС‚Р° (Р·Р°РіСЂСѓР·РєР° РЅРµ
    // СѓРґР°Р»Р°СЃСЊ): СЃР±СЂРѕСЃРёС‚СЊ Р·Р°РїСЂРѕСЃ Рё РіРѕС‚РѕРІРЅРѕСЃС‚СЊ. РљР°РґСЂ РєРѕРјР°РЅРґС‹ С…РѕСЃС‚Р°,
    // РїРѕРґС‚РІРµСЂР¶РґРµРЅРёРµ Рё СЃС‡С‘С‚С‡РёРє NAK РЅРµ С‚СЂРѕРіР°СЋС‚СЃСЏ - РєРѕРјР°РЅРґР° РЅР° С€РёРЅРµ РѕСЃС‚Р°С‘С‚СЃСЏ
    // РґРµР»РѕРј С…РѕСЃС‚Р°.
    void end_session();

    // Р—Р°РїСЂРѕСЃ РєСѓСЃРєР° С„Р°Р№Р»Р° РѕС‚ Р»РѕРіРёРєРё РїР»Р°С‚С‹. РћС‡РµСЂРµРґСЊ РёР· РѕРґРЅРѕРіРѕ СЌР»РµРјРµРЅС‚Р°,
    // РІС‹СЃС‚Р°РІР»СЏРµС‚СЃСЏ, РєРѕРіРґР° РѕСЃРІРѕР±РѕРґРёС‚СЃСЏ СЃС‚Р°С‚СѓСЃ. Р—Р°РїСЂРѕСЃ РІ РїРѕР»С‘С‚Рµ РѕРґРёРЅ: РѕРєРЅРѕ
    // РѕС‚РЅРѕСЃРёС‚СЃСЏ Рє СЃРјРµС‰РµРЅРёСЋ РїРѕСЃР»РµРґРЅРµРіРѕ Р·Р°РїСЂРѕСЃР° РІС‹Р·С‹РІР°СЋС‰РµРіРѕ.
    void request_file_chunk(uint32_t offset, uint16_t length);
    void mark_session_ready();

    // true РѕРґРёРЅ СЂР°Р· РїРѕСЃР»Рµ DONE (length - РїСЂРёРЅСЏС‚Р°СЏ РґР»РёРЅР°) РёР»Рё РїРѕСЃР»Рµ СЃРґР°С‡Рё
    // Р·Р°РїСЂРѕСЃР° РїРѕ NAK (length 0). РќРѕРІС‹Р№ Р·Р°РїСЂРѕСЃ Рё СЃР±СЂРѕСЃ РіР°СЃСЏС‚ РїСЂРёР·РЅР°Рє.
    bool take_received(uint16_t& length);
    // РћРєРЅРѕ - Р±СѓС„РµСЂ РїСЂРёС‘РјР°; РіРѕРґРЅРѕ РґРѕ СЃР»РµРґСѓСЋС‰РµРіРѕ request_file_chunk.
    const uint8_t* data_buffer() const { return data_buf_; }

    // РЎС‚РµРїРµРЅСЊ РґРІРѕР№РєРё; 0 - СЃРµСЃСЃРёРё РЅРµС‚.
    uint32_t sector_size_bytes() const { return sector_size_bytes_; }

    // РЎРєРѕР»СЊРєРѕ СЂР°Р· С…РѕСЃС‚ СЃРѕРѕР±С‰РёР», С‡С‚Рѕ РЅРµ СЂР°Р·РѕР±СЂР°Р» Р°СЂРіСѓРјРµРЅС‚С‹, Рё СЃРєРѕР»СЊРєРѕ РєРѕРјР°РЅРґ
    // СЃРґР°РЅРѕ РїРѕСЃР»Рµ РёСЃС‡РµСЂРїР°РЅРёСЏ РїРѕРїС‹С‚РѕРє. РќР° РёСЃРїСЂР°РІРЅРѕР№ СЃРІСЏР·РєРµ РЅРѕР»СЊ; СЂРѕСЃС‚ РїРµСЂРІРѕРіРѕ
    // - РµРґРёРЅСЃС‚РІРµРЅРЅС‹Р№ РІРЅРµС€РЅРёР№ РїСЂРёР·РЅР°Рє, С‡С‚Рѕ РєР°РґСЂ Р°СЂРіСѓРјРµРЅС‚РѕРІ РїРѕСЂС‚РёС‚СЃСЏ РїРѕ РґРѕСЂРѕРіРµ.
    uint32_t nak_total() const { return cnt_.naks; }
    uint32_t nak_giveups() const { return cnt_.nak_giveups; }
    // РљРѕРјР°РЅРґ С…РѕСЃС‚Р° СЃ РЅРµРёР·РІРµСЃС‚РЅС‹Рј РєРѕРґРѕРј: РЅР° РёСЃРїСЂР°РІРЅРѕР№ СЃРІСЏР·РєРµ РЅРѕР»СЊ, СЂРѕСЃС‚ -
    // СЃРґРІРёРі РєР°РґСЂР° РєРѕРјР°РЅРґ.
    uint32_t unknown_commands() const { return cnt_.unknown; }
    // РљР°РґСЂРѕРІ РєРѕРјР°РЅРґ, РѕС‚Р±СЂРѕС€РµРЅРЅС‹С… РїСЂРё РїРѕР»РЅРѕРј РєРѕР»СЊС†Рµ: С…РѕСЃС‚ РїСЂРёСЃР»Р°Р» С‚СЂРё, РїРѕРєР°
    // poll() РЅРµ Р·РІР°Р»Рё.
    uint32_t cmd_overruns() const { return cmd_overruns_; }
    // РћРєРѕРЅ, РіРґРµ Р±Р°Р№С‚ РїРѕС‚РµСЂСЏРЅ (СЃС‡С‘С‚ ISR РјРµРЅСЊС€Рµ РїРѕРґС‚РІРµСЂР¶РґС‘РЅРЅРѕРіРѕ), Рё РѕРєРѕРЅ,
    // РїРѕРґС‚РІРµСЂР¶РґС‘РЅРЅС‹С… РєРѕСЂРѕС‡Рµ Р·Р°РїСЂРѕСЃР°. РќР° РёСЃРїСЂР°РІРЅРѕР№ СЃРІСЏР·РєРµ РЅРѕР»СЊ, РєСЂРѕРјРµ С…РІРѕСЃС‚Р°
    // С„Р°Р№Р»Р° Сѓ РІС‚РѕСЂРѕРіРѕ.
    uint32_t data_short() const { return cnt_.data_short; }
    uint32_t short_done() const { return cnt_.short_done; }

    // РћС‚СЃРµС‡С‘РЅРЅРѕРµ РѕР±РѕРёРјРё Р±СѓС„РµСЂР°РјРё СЃС‡РёС‚Р°РµС‚СЃСЏ: РёРЅР°С‡Рµ РїРѕСЂС‡Р° РЅРµ РІРёРґРЅР°.
    //
    // data_overflow - Р±Р°Р№С‚ РІ РїРѕСЂС‚ РґР°РЅРЅС‹С… СЃРІРµСЂС… РѕРєРЅР° (РїРёС€РµС‚ ISR), done_overflow -
    // РґР»РёРЅР° РІ DONE Р±РѕР»СЊС€Рµ РѕРєРЅР° (РїРёС€РµС‚ poll). РќР° РёСЃРїСЂР°РІРЅРѕР№ СЃРІСЏР·РєРµ РѕР±Р° РЅРѕР»СЊ: С…РѕСЃС‚
    // С€Р»С‘С‚ РЅРµ Р±РѕР»СЊС€Рµ kDataBufferBytes.
    // arg_overflow - РІС‹СЃС‚Р°РІР»РµРЅРёРµ СЃ РїРѕР»РµР·РЅРѕР№ С‡Р°СЃС‚СЊСЋ РґР»РёРЅРЅРµРµ kMaxPayload.
    // РћС€РёР±РєР° РЅР°С€РµРіРѕ РєРѕРґР°: РїРѕСЏРІРёР»Р°СЃСЊ РєРѕРјР°РЅРґР°, РїРѕРґ РєРѕС‚РѕСЂСѓСЋ РЅРµ СѓРІРµР»РёС‡РёР»Рё
    // kArgBytes.
    uint32_t data_overflow() const { return cnt_.data_overflow; }
    uint32_t done_overflow() const { return cnt_.done_overflow; }
    uint32_t arg_overflow() const { return cnt_.arg_overflow; }
    // РЎРѕР±С‹С‚РёР№ Р¶СѓСЂРЅР°Р»Р°, РїРѕС‚РµСЂСЏРЅРЅС‹С… РїСЂРё РїРѕР»РЅРѕРј РєРѕР»СЊС†Рµ: СЂР°Р·Р±РѕСЂ РЅРµ СѓСЃРїРµРІР°Р».
    uint32_t debug_events_lost() const { return cnt_.events_lost; }

    // РЎС‡С‘С‚С‡РёРєРё СЃР±РѕРµРІ СЃРІСЏР·Рё СЂР°Р·РѕРј. Р’СЃРµ РЅР°РєРѕРїРёС‚РµР»СЊРЅС‹Рµ СЃ РІРєР»СЋС‡РµРЅРёСЏ; СЂР°Р·РЅРѕСЃС‚СЊ
    // РїСЂРѕС‚РёРІ СЃРЅРёРјРєР° РЅР° СЃС‚Р°СЂС‚Рµ СЃРµСЃСЃРёРё (kHcStart) - СЃР±РѕРё СЌС‚РѕР№ Р·Р°РіСЂСѓР·РєРё.
    struct Counters {
        uint32_t naks          = 0;
        uint32_t nak_giveups   = 0;
        uint32_t data_overflow = 0;
        uint32_t done_overflow = 0;
        uint32_t arg_overflow  = 0;
        uint32_t events_lost   = 0;
        uint32_t unknown       = 0;
        uint32_t data_short    = 0;
        uint32_t short_done    = 0;
    };
    Counters counters() const { return cnt_; }
    // РЎР±РѕРё СЃ РїРѕСЃР»РµРґРЅРµРіРѕ kHcStart.
    Counters session_counters() const;
    // РЎР±РѕРё РїСЂРѕС€Р»РѕР№ СЃРµСЃСЃРёРё - РјРµР¶РґСѓ РґРІСѓРјСЏ РїРѕСЃР»РµРґРЅРёРјРё kHcStart: РёС‚РѕРі СЃРµСЃСЃРёРё,
    // РєРѕС‚РѕСЂСѓСЋ СЃРјРµРЅРёР»Рё РґРѕ РєРѕРЅС†Р° РµС‘ РїР»Р°РЅР°, РїРµС‡Р°С‚Р°РµС‚СЃСЏ СѓР¶Рµ РЅР° СЃС‚Р°СЂС‚Рµ СЃР»РµРґСѓСЋС‰РµР№.
    Counters previous_session_counters() const { return prev_session_; }

    // РљС‚Рѕ РєРѕРіРѕ Р¶РґС‘С‚ - РґР»СЏ СЃС‚СЂРѕРєРё Р¶СѓСЂРЅР°Р»Р° РїСЂРё Р·Р°Р»РёРїР°РЅРёРё: С…РѕСЃС‚ РЅРµ РѕРїСЂР°С€РёРІР°РµС‚
    // (РІС‹СЃС‚Р°РІР»РµРЅРѕ, РЅРµ РїРѕРґС‚РІРµСЂР¶РґРµРЅРѕ), РїР»Р°С‚Р° Р¶РґС‘С‚ РѕРєРЅР° (awaiting_data) РёР»Рё
    // РІС‹СЃС‚Р°РІР»СЏС‚СЊ РЅРµС‡РµРіРѕ (РІСЃС‘ РїРѕ РЅСѓР»СЏРј).
    struct StateSnapshot {
        uint8_t armed_code        = 0;
        bool awaiting_ack         = false;
        uint8_t readiness         = 0; // Readiness: 0 РЅРµ РіРѕС‚РѕРІР°, 1 РіРѕС‚РѕРІР°, 2 РѕР±СЉСЏРІР»РµРЅР°
        bool queued_request       = false;
        bool awaiting_data        = false;
        uint8_t telemetry_dirty   = 0;
        uint16_t data_pos         = 0;
        uint32_t cmd_overruns     = 0;
        uint32_t unknown_commands = 0;
        uint32_t data_short       = 0;
        uint32_t short_done       = 0;
    };
    StateSnapshot state_snapshot() const;

    // --- РўРµР»РµРјРµС‚СЂРёСЏ ---
    // Р”Р»РёС‚РµР»СЊРЅРѕСЃС‚СЊ РЅРµРёР·РІРµСЃС‚РЅР° (РїСЂРѕС…РѕРґ РґР»РёС‚РµР»СЊРЅРѕСЃС‚Рё РЅРµ РІР»РµР· РІ РїР°РјСЏС‚СЊ С‚СЂРµРєР°) -
    // kTimeUnknown РІ РјРёРЅСѓС‚Р°С… Рё СЃРµРєСѓРЅРґР°С…: С…РѕСЃС‚ СЂРёСЃСѓРµС‚ РїСЂРѕС‡РµСЂРєРё.
    static constexpr uint8_t kTimeUnknown = 0xff;
    void set_file_info(uint8_t minutes, uint8_t seconds, uint16_t num_samples, uint16_t num_patterns, uint16_t num_instruments);
    // flags - kStatePaused/kStateSeekable/kStateAutoVol РїРѕРІРµСЂС… СЃРѕСЃС‚РѕСЏРЅРёСЏ.
    void set_position(uint8_t minutes, uint8_t seconds, PlaybackState state, uint8_t flags = 0);

    // Р—Р°РїСЂРѕСЃ СѓРїСЂР°РІР»РµРЅРёСЏ РѕС‚ С…РѕСЃС‚Р°; Р·Р°Р±РёСЂР°РµС‚ РµРіРѕ Рё РѕР±РЅСѓР»СЏРµС‚. Р—РѕРІС‘С‚ СЃРµР°РЅСЃ.
    TransportOp take_transport_request();
    // Р—Р°РїСЂРѕСЃ РіСЂРѕРјРєРѕСЃС‚Рё (Р±Р°Р№С‚ kVolumeOp...); 0 - РЅРµ Р±С‹Р»Рѕ. РЎРІРѕСЏ СЏС‡РµР№РєР°: РїР°СѓР·Р°
    // Рё РіСЂРѕРјРєРѕСЃС‚СЊ РїРѕРґСЂСЏРґ РЅРµ Р·Р°С‚РёСЂР°СЋС‚ РґСЂСѓРі РґСЂСѓРіР°.
    uint8_t take_volume_request() {
        const uint8_t v = volume_request_;
        volume_request_ = 0;
        return v;
    }

    // Р§РµРј РєРѕРЅС„РёРіСѓСЂР°С‚РѕСЂ РїСЂРѕСЃРёС‚ РєРѕРЅС‡РёС‚СЊ; None - РЅРµ РїСЂРѕСЃРёР». РЎРЅРёРјР°РµС‚СЃСЏ С‡С‚РµРЅРёРµРј.
    ConfigExit take_config_exit();
    void set_vu(uint8_t left, uint8_t right);
    void set_spectrum(const uint8_t bands16[16]);
    void set_psram_stats(uint16_t total_samples, uint16_t queued, uint16_t loaded);

    // Р—Р° РїРµСЂРёРѕРґ РѕРїСЂРѕСЃР°: typical_voices - РєРІР°РґСЂР°С‚РёС‡РЅРѕРµ СЃСЂРµРґРЅРµРµ РіРѕР»РѕСЃРѕРІ (РІРІРµСЂС…),
    // peak_voices - РјР°РєСЃРёРјСѓРј, cpu_percent - РґРѕР»СЏ Core0 РЅР° Р·РІСѓРє 0..100,
    // cull_level 0..3 - РЅР°СЃРєРѕР»СЊРєРѕ РґРІРёР¶РѕРє СЂРµР¶РµС‚ РіРѕР»РѕСЃР° РїСЂРё РїРµСЂРµРіСЂСѓР·РєРµ.
    void set_engine_load(uint8_t typical_voices, uint8_t peak_voices, uint8_t cpu_percent, uint8_t cull_level);
    void set_sync_tick(uint16_t mp3_frame);
    bool has_local_mp3() const { return has_local_mp3_; }
    bool take_local_mp3(uint8_t& owner, uint32_t& start_cluster, uint32_t& mp3_offset);
    // РњРµС‚Р°РґР°РЅРЅС‹Рµ С‚СЂРµРєР°: СЃ РєР°РґСЂР° 0, РѕРґРёРЅ СЂР°Р·, РїРѕСЃР»Рµ РєР°РґСЂР° 0x15. nullptr -
    // РјРµС‚Р°РґР°РЅРЅС‹С… РЅРµС‚, РЅРµРґРѕСЃР»Р°РЅРЅРѕРµ Р±СЂРѕСЃР°РµС‚СЃСЏ. РџРѕСЃС‚Р°РІС‰РёРє Р¶РёРІС‘С‚, РїРѕРєР° РµРіРѕ РЅРµ
    // СЃРјРµРЅСЏС‚.
    void set_track_meta(TrackMetaFn fn, void* user);

    // --- Р”РёР°РіРЅРѕСЃС‚РёРєР° ---
    enum class DebugEventKind : uint8_t {
        Reset,
        SessionStart, // arg0=С„Р»Р°РіРё, arg1=СЂР°Р·РјРµСЂ СЃРµРєС‚РѕСЂР° | РїРѕСЂСЏРґРѕРє Р·Р°РіСЂСѓР·РєРё << 12, arg2=РґР»РёРЅР° С„Р°Р№Р»Р°
        SessionReady,
        Nak,             // arg0=РєРѕРґ РєРѕРјР°РЅРґС‹, arg1=СЃРєРѕР»СЊРєРѕ РїРѕРґСЂСЏРґ
        NakGiveup,       // arg0=РєРѕРґ РєРѕРјР°РЅРґС‹
        PluginTrace,     // arg0=РєРѕРґ С‚РѕС‡РєРё, arg1=A, arg2=B
        SessionRejected, // arg0=РЅРѕРјРµСЂ СЂР°Р·РјРµСЂР° СЃРµРєС‚РѕСЂР° РІРЅРµ 0..3
        EndedDelivered,  // С…РѕСЃС‚ РїРѕРґС‚РІРµСЂРґРёР» РєР°РґСЂ РїРѕР·РёС†РёРё СЃ Ended; arg0=РјРёРЅСѓС‚С‹, arg1=СЃРµРєСѓРЅРґС‹ (BCD)
        Transport,       // С…РѕСЃС‚ РїРѕРїСЂРѕСЃРёР» СѓРїСЂР°РІР»РµРЅРёРµ; arg0=TransportOp
    };
    struct DebugEvent {
        DebugEventKind kind;
        uint8_t arg0;
        uint16_t arg1;
        uint32_t arg2;
    };
    static constexpr uint8_t kDebugEventCapacity = 32;
    // РРЅРґРµРєСЃС‹ РєРѕР»СЊС†Р° - СЃРІРѕР±РѕРґРЅРѕ Р±РµРіСѓС‰РёРµ uint8_t, СЏС‡РµР№РєР° - РёРЅРґРµРєСЃ РїРѕ РјРѕРґСѓР»СЋ
    // С‘РјРєРѕСЃС‚Рё: РІРµСЂРЅРѕ, С‚РѕР»СЊРєРѕ РµСЃР»Рё С‘РјРєРѕСЃС‚СЊ РґРµР»РёС‚ 256.
    static_assert(256 % kDebugEventCapacity == 0, "the event ring capacity must divide 256");
    bool try_pop_debug_event(DebugEvent& out);

private:
    void dispatch_host_command();
    void start_session();
    // kHcStart: РїСЂРѕС€Р»Р°СЏ СЃРµСЃСЃРёСЏ - РІ prev_session_, РѕС‚СЃС‡С‘С‚ РЅРѕРІРѕР№ - СЃ СЌС‚РѕР№ С‚РѕС‡РєРё.
    void rotate_session_counters();
    // РџРѕР·РёС†РёСЏ Р±РµР· СЃСЂР°РІРЅРµРЅРёСЏ СЃ РїСЂРµР¶РЅРµР№: РЅРѕРІРѕР№ СЃРµСЃСЃРёРё РєР°РґСЂ РЅСѓР¶РµРЅ РІСЃРµРіРґР°.
    void store_position(uint8_t minutes_bcd, uint8_t seconds_bcd, uint8_t state);
    // РљР°РґСЂ РІРёРґР° bit (kTelemetry*): РЅРѕРІРѕРµ Р·РЅР°С‡РµРЅРёРµ - РІ dst Рё РІ РѕС‚РїСЂР°РІРєСѓ,
    // РїСЂРµР¶РЅРµРµ РїРѕРІС‚РѕСЂРЅРѕ РЅРµ С€Р»С‘С‚СЃСЏ.
    void update_kind(uint8_t* dst, const uint8_t* next, uint8_t n, uint8_t bit);
    void arm_next();
    void arm(uint8_t code, const uint8_t* payload, uint8_t payload_len);
    void rearm();
    // NAK РёР»Рё РЅРµРёР·РІРµСЃС‚РЅР°СЏ РєРѕРјР°РЅРґР°: РІРµСЂРЅСѓС‚СЊ РЅРµРїРѕРґС‚РІРµСЂР¶РґС‘РЅРЅСѓСЋ РєРѕРјР°РЅРґСѓ, РїРѕСЃР»Рµ
    // kMaxNak РїРѕРїС‹С‚РѕРє СЃРґР°С‚СЊСЃСЏ.
    void retry_armed();
    void try_arm_telemetry();
    void arm_track_meta();
    void handle_done();
    void push_debug_event(DebugEventKind kind, uint8_t arg0, uint16_t arg1, uint32_t arg2);

    Callbacks callbacks_;
    ArmFn arm_fn_   = nullptr;
    HideFn hide_fn_ = nullptr;
    void* arm_user_ = nullptr;

    // РљРѕРјР°РЅРґР° СЃРїСЂСЏС‚Р°РЅР°: Р±Р°Р№С‚ РєРѕРјР°РЅРґС‹ С…РѕСЃС‚Р° РїСЂРёС€С‘Р» РІРѕ РІСЂРµРјСЏ РµС‘ РІС‹СЃС‚Р°РІР»РµРЅРёСЏ.
    // Р’РѕР·РІСЂР°С‰Р°РµС‚СЃСЏ, РєРѕРіРґР° РєР°РґСЂ С…РѕСЃС‚Р° СЂР°Р·РѕР±СЂР°РЅ (poll). published_ - Р·Р°
    // С‚РµРєСѓС‰РёР№ РІС‹Р·РѕРІ poll РєРѕРјР°РЅРґР° СѓР¶Рµ РІС‹СЃС‚Р°РІР»РµРЅР° (arm РёР»Рё rearm).
    bool status_hidden_ = false;
    bool published_     = false;

    // РљРѕРјР°РЅРґР° С…РѕСЃС‚Р°: РєРѕРїРёСЋ СЃР»РѕС‚Р° РєР»Р°РґС‘С‚ poll, С‡РёС‚Р°РµС‚ РѕСЃРЅРѕРІРЅРѕР№ РїРѕС‚РѕРє.
    uint8_t cmd_[kCommandBytes] = {}; // СЂР°Р·Р±РёСЂР°РµРјС‹Р№ РєР°РґСЂ, РєРѕРїРёСЏ СЃР»РѕС‚Р°
    // РљРѕР»СЊС†Рѕ РєР°РґСЂРѕРІ РєРѕРјР°РЅРґ: РїРёС€РµС‚ ISR (СЃР»РѕС‚С‹, cmd_head_, cmd_pos_,
    // cmd_drop_), С‡РёС‚Р°РµС‚ poll() (cmd_tail_).
    uint8_t cmd_slots_[2][kCommandBytes] = {};
    volatile uint8_t cmd_head_           = 0;
    volatile uint8_t cmd_tail_           = 0;
    uint8_t cmd_pos_                     = 0;
    bool cmd_drop_                       = false;
    uint32_t cmd_overruns_               = 0;

    // РљРѕРјР°РЅРґР° РІС‹СЃС‚Р°РІР»РµРЅР° Рё РµС‰С‘ РЅРµ РїРѕРґС‚РІРµСЂР¶РґРµРЅР°. РЎС‚Р°С‚СѓСЃ РЅР° С€РёРЅРµ СЃРЅРёРјР°РµС‚
    // РїР»Р°С‚С„РѕСЂРјР° РЅР° РїРµСЂРІРѕРј Р±Р°Р№С‚Рµ РєРѕРјР°РЅРґС‹ С…РѕСЃС‚Р°, Р° СЌС‚РѕС‚ С„Р»Р°Рі - С‚РѕР»СЊРєРѕ
    // РїРѕРґС‚РІРµСЂР¶РґРµРЅРёРµ. РџРѕРєР° РѕРЅ РІР·РІРµРґС‘РЅ, РІС‹СЃС‚Р°РІР»СЏС‚СЊ РЅРѕРІРѕРµ РЅРµР»СЊР·СЏ, РёРЅР°С‡Рµ
    // РїРѕРґС‚РІРµСЂР¶РґРµРЅРёРµ РґРѕСЃС‚Р°РЅРµС‚СЃСЏ РЅРµ С‚РѕР№ РєРѕРјР°РЅРґРµ (poll()), Рё РІРѕР·РІСЂР°С‰Р°С‚СЊ РїРѕ
    // NAK РёР»Рё TRACE РјРѕР¶РЅРѕ С‚РѕР»СЊРєРѕ С‚Р°РєСѓСЋ РєРѕРјР°РЅРґСѓ (retry_armed).
    bool awaiting_ack_ = false;

    // РџРѕСЃР»РµРґРЅСЏСЏ РІС‹СЃС‚Р°РІР»РµРЅРЅР°СЏ РєРѕРјР°РЅРґР° - РґР»СЏ РїРµСЂРµРІС‹СЃС‚Р°РІР»РµРЅРёСЏ РїРѕ "РЅРµ РїРѕРЅСЏР»".
    uint8_t armed_code_            = kStNone;
    uint8_t armed_args_[kArgBytes] = {};
    uint8_t armed_len_             = 0;
    uint8_t nak_streak_            = 0;
    uint8_t short_streak_          = 0;
    Counters cnt_{};          // data_overflow РїРёС€РµС‚ ISR Р·Р°РїРёСЃРё, РѕСЃС‚Р°Р»СЊРЅРѕРµ - poll
    Counters session_base_{}; // counters() РЅР° РїРѕСЃР»РµРґРЅРµРј kHcStart
    Counters prev_session_{}; // session_counters() РЅР° РїРѕСЃР»РµРґРЅРµРј kHcStart

    // Р“РѕС‚РѕРІР° - mark_session_ready, РѕР±СЉСЏРІР»РµРЅР° С…РѕСЃС‚Сѓ - arm_next, РѕРґРёРЅ СЂР°Р·.
    enum class Readiness : uint8_t { NotReady = 0, Ready = 1, Announced = 2 };
    Readiness readiness_        = Readiness::NotReady;
    uint32_t sector_size_bytes_ = 0;
    uint32_t file_length_       = 0;
    uint8_t telemetry_flags_    = 0;

    // Р”Р°РЅРЅС‹Рµ РѕС‚ С…РѕСЃС‚Р°.
    uint8_t data_buf_[kDataBufferBytes] = {};
    uint16_t data_pos_                  = 0;
    bool awaiting_data_                 = false;
    uint32_t request_offset_            = 0;
    uint16_t request_length_            = 0;
    // РћРєРЅРѕ РїСЂРёРЅСЏС‚Рѕ (РёР»Рё Р·Р°РїСЂРѕСЃ СЃРґР°РЅ) Рё РµС‰С‘ РЅРµ Р·Р°Р±СЂР°РЅРѕ take_received.
    bool received_         = false;
    uint16_t received_len_ = 0;

    bool has_queued_request_ = false;
    uint32_t queued_offset_  = 0;
    uint16_t queued_length_  = 0;

    // РўРµР»РµРјРµС‚СЂРёСЏ: РїРѕСЃР»РµРґРЅРёРµ Р·РЅР°С‡РµРЅРёСЏ Рё РјР°СЃРєР° "РёР·РјРµРЅРёР»РѕСЃСЊ, РµС‰С‘ РЅРµ РѕС‚РїСЂР°РІР»РµРЅРѕ"
    // (Р±РёС‚С‹ kTelemetry*).
    uint8_t file_info_[8] = {};
    uint8_t position_[3]  = {};
    // РџРѕСЃР»РµРґРЅРёР№ Р·Р°РїСЂРѕСЃ СѓРїСЂР°РІР»РµРЅРёСЏ РѕС‚ С…РѕСЃС‚Р°; РїРёС€РµС‚ poll, СЃРµР°РЅСЃ Р·Р°Р±РёСЂР°РµС‚.
    TransportOp transport_request_  = TransportOp::None;
    uint8_t volume_request_         = 0;
    ConfigExit config_exit_request_ = ConfigExit::None;
    uint8_t vu_[2]                  = {};
    uint8_t spectrum_[16]           = {};
    uint8_t psram_[6]               = {};
    uint8_t engine_load_[4]         = {};
    uint8_t sync_tick_[2]           = {};
    bool has_local_mp3_             = false;
    uint8_t local_owner_            = 0;
    uint32_t local_cluster_         = 0;
    uint32_t local_offset_          = 0;
    static_assert(sizeof(file_info_) <= kMaxPayload && sizeof(spectrum_) <= kMaxPayload && sizeof(psram_) <= kMaxPayload, "the telemetry kind fits the frame");
    uint8_t telemetry_dirty_     = 0;
    uint8_t telemetry_cursor_    = 0; // РІРёРґ, СЃ РєРѕС‚РѕСЂРѕРіРѕ РЅР°С‡РЅС‘С‚СЃСЏ СЃР»РµРґСѓСЋС‰РёР№ РѕР±С…РѕРґ
    uint8_t telemetry_credit_    = 0; // СЃРєРѕР»СЊРєРѕ РєР°РґСЂРѕРІ С‚РµР»РµРјРµС‚СЂРёРё РµС‰С‘ РјРѕР¶РЅРѕ РІРїРµСЂРµРґРё Р¶РґСѓС‰РµРіРѕ РѕРєРЅР°
    TrackMetaFn track_meta_fn_   = nullptr;
    void* track_meta_user_       = nullptr;
    uint8_t track_meta_frame_    = 0; // СЃР»РµРґСѓСЋС‰РёР№ РєР°РґСЂ РјРµС‚Р°РґР°РЅРЅС‹С…
    uint32_t track_meta_giveups_ = 0; // cnt_.nak_giveups РЅР° РІС‹СЃС‚Р°РІР»РµРЅРёРё РїСЂРѕС€Р»РѕРіРѕ РєР°РґСЂР°

    // РџРёС€РµС‚ poll, С‡РёС‚Р°РµС‚ try_pop_debug_event - РѕРґРёРЅ РїРѕС‚РѕРє Core1.
    DebugEvent debug_events_[kDebugEventCapacity] = {};
    uint8_t debug_head_                           = 0;
    uint8_t debug_tail_                           = 0;

    uint8_t* jpg_psram_base_   = nullptr; DatWriteFn jpg_dat_fn_ = nullptr;
    bool jpg_rx_active_        = false;
    uint32_t jpg_rx_pos_       = 0;
    bool jpg_convert_pending_  = false;
    bool jpg_force_decode_          = false;
    uint8_t jpg_mode_          = 0;
    int16_t jpg_pan_x_         = 0;
    int16_t jpg_pan_y_         = 0;
    bool jpg_tx_active_        = false;
    uint32_t jpg_tx_pos_ = 0;
    bool jpg_local_pending_ = false;
    uint32_t jpg_local_clust_ = 0;
    uint32_t jpg_local_size_ = 0;
    uint8_t jpg_tx_buf_[64] = {};
};

} // namespace machine::protocol
