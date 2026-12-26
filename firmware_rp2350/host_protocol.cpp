#include "pico/time.h"
// SPDX-License-Identifier: MIT
#include "machine/protocol/host_protocol.h"
#include "machine/protocol/jpg_gigascreen.h"

#include <atomic>
#include <cstring>

#include "platform/compiler.h"
#include "platform/hot_path.h"

// Р вЂ™ SRAM - РЎвЂљР С•, РЎвЂЎРЎвЂљР С• Р В·Р С•Р Р†РЎС“РЎвЂљ ISR Р В·Р В°Р С—Р С‘РЎРѓР С‘ Р С‘ РЎвЂ Р С‘Р С”Р В» Core1; РЎР‚Р ВµР Т‘Р С”Р С•Р Вµ - Р Р†Р С• РЎвЂћР В»Р ВµРЎв‚¬Р Вµ.
// Р В¤Р В»Р ВµРЎв‚¬ Р С‘ PSRAM Р Р…Р В° Р С•Р Т‘Р Р…Р С•Р С QMI: Р С—РЎР‚Р С•Р СР В°РЎвЂ¦ Р С”РЎРЊРЎв‚¬Р В° XIP Р Р†Р С• Р Р†РЎР‚Р ВµР СРЎРЏ Р Т‘Р С•Р С–РЎР‚РЎС“Р В·Р С”Р С‘ РЎРѓРЎРЊР СР С—Р В»Р С•Р Р† РЎРѓРЎвЂљР С•Р С‘РЎвЂљ Р СР С‘Р С”РЎР‚Р С•РЎРѓР ВµР С”РЎС“Р Р…Р Т‘.

namespace machine::protocol {

namespace {

// Р В Р В°Р В·Р СР ВµРЎР‚ РЎРѓР ВµР С”РЎвЂљР С•РЎР‚Р В° Р Р† START - Р Р…Р С•Р СР ВµРЎР‚ 0..3: kSectorBytesMin << Р Р…Р С•Р СР ВµРЎР‚.
constexpr uint8_t kSectorEnumCount = 4;
constexpr uint32_t kSectorBytesMin = 128;

// Р ВР СРЎРЏ Р С—Р В»Р В°РЎвЂљРЎвЂ№ РЎРѓ РЎвЂЎР С‘РЎРѓР В»Р В°Р СР С‘ Р Р†Р ВµРЎР‚РЎРѓР С‘Р С‘ РЎРѓР В±Р С•РЎР‚Р С”Р С‘ (Р В±Р ВµР В· РЎРѓРЎС“РЎвЂћРЎвЂћР С‘Р С”РЎРѓР В° -beta), РЎР‚Р С•Р Р†Р Р…Р С• 16 Р В±Р В°Р в„–РЎвЂљ
// Р В±Р ВµР В· Р Р…РЎС“Р В»РЎРЏ, Р Т‘Р С•Р В±Р С‘РЎвЂљР С• Р С—РЎР‚Р С•Р В±Р ВµР В»Р В°Р СР С‘: РЎРЊРЎвЂљР С• Р В±Р В°Р в„–РЎвЂљРЎвЂ№ Р Р…Р В° РЎв‚¬Р С‘Р Р…РЎС“, Р В° Р Р…Р Вµ C-РЎРѓРЎвЂљРЎР‚Р С•Р С”Р В°.
constexpr char kBoardText[]        = "PI-MUSICA V0.6+";
constexpr uint32_t kBoardNameBytes = 16;
static_assert(sizeof(kBoardText) - 1u <= kBoardNameBytes, "the board name with the version fits 16 characters");
struct BoardName {
    uint8_t bytes[kBoardNameBytes];
};
constexpr BoardName make_board_name() {
    BoardName n{};
    for (uint32_t i = 0; i < kBoardNameBytes; ++i) {
        n.bytes[i] = static_cast<uint8_t>(i < sizeof(kBoardText) - 1u ? kBoardText[i] : ' ');
    }
    return n;
}
constexpr BoardName kBoardName = make_board_name();
static_assert(sizeof(kBoardName.bytes) <= HostProtocol::kMaxPayload, "the board name fits the frame");

uint8_t SOUNDSINTH_HOT_PATH(to_bcd8)(uint8_t v) {
    return static_cast<uint8_t>(((v / 10) << 4) | (v % 10));
}

void SOUNDSINTH_HOT_PATH(put_u16)(uint8_t* out, uint16_t v) {
    out[0] = static_cast<uint8_t>(v & 0xffu);
    out[1] = static_cast<uint8_t>(v >> 8);
}

void SOUNDSINTH_HOT_PATH(put_u32)(uint8_t* out, uint32_t v) {
    put_u16(out, static_cast<uint16_t>(v));
    put_u16(out + 2, static_cast<uint16_t>(v >> 16));
}

uint16_t SOUNDSINTH_HOT_PATH(get_u16)(const uint8_t* in) {
    return static_cast<uint16_t>(in[0] | (in[1] << 8));
}

uint32_t SOUNDSINTH_HOT_PATH(get_u32)(const uint8_t* in) {
    return static_cast<uint32_t>(get_u16(in)) | (static_cast<uint32_t>(get_u16(in + 2)) << 16);
}

// Р С™Р В°Р Т‘РЎР‚ РЎвЂЎРЎвЂљР ВµР Р…Р С‘РЎРЏ: РЎРѓР СР ВµРЎвЂ°Р ВµР Р…Р С‘Р Вµ Р С‘ Р Т‘Р В»Р С‘Р Р…Р В°, Р В·Р В°РЎвЂљР ВµР С Р С‘РЎвЂ¦ Р С”Р С•Р С—Р С‘Р С‘ - Р Р†РЎвЂљР С•РЎР‚Р В°РЎРЏ Р С—РЎР‚Р С•Р Р†Р ВµРЎР‚Р С”Р В° РЎРѓР Р†Р ВµРЎР‚РЎвЂ¦
// РЎРѓРЎС“Р СР СРЎвЂ№: РЎвЂ¦Р С•РЎРѓРЎвЂљ РЎРѓР Р†Р ВµРЎР‚РЎРЏР ВµРЎвЂљ Р С”Р С•Р С—Р С‘Р С‘ Р С‘ Р С—РЎР‚Р С‘ РЎР‚Р В°РЎРѓРЎвЂ¦Р С•Р В¶Р Т‘Р ВµР Р…Р С‘Р С‘ РЎв‚¬Р В»РЎвЂРЎвЂљ NAK.
constexpr uint8_t kReadOffset     = 0;
constexpr uint8_t kReadLength     = 4;
constexpr uint8_t kReadOffsetCopy = 6;
constexpr uint8_t kReadLengthCopy = 10;
constexpr uint8_t kReadArgBytes   = 12;
static_assert(kReadArgBytes <= HostProtocol::kMaxPayload, "the read frame fits the status frame");

// Р вЂРЎвЂ№РЎРѓРЎвЂљРЎР‚РЎвЂ№Р в„– Р С—РЎС“РЎвЂљРЎРЉ: РЎвЂ¦Р С•РЎРѓРЎвЂљ РЎвЂЎР С‘РЎвЂљР В°Р ВµРЎвЂљ РЎвЂ Р ВµР В»РЎвЂ№Р СР С‘ РЎРѓР ВµР С”РЎвЂљР С•РЎР‚Р В°Р СР С‘ Р С‘ Р С•РЎвЂљР Т‘Р В°РЎвЂРЎвЂљ РЎР‚Р С•Р Р†Р Р…Р С• 4096 Р В±Р В°Р в„–РЎвЂљ, Р С—Р С•РЎРЊРЎвЂљР С•Р СРЎС“
// РЎРѓР СР ВµРЎвЂ°Р ВµР Р…Р С‘Р Вµ Р С”РЎР‚Р В°РЎвЂљР Р…Р С• РЎРѓР ВµР С”РЎвЂљР С•РЎР‚РЎС“ Р С‘ Р Р†РЎРѓР Вµ 4096 Р ВµРЎРѓРЎвЂљРЎРЉ Р Р† РЎвЂћР В°Р в„–Р В»Р Вµ, Р С‘Р Р…Р В°РЎвЂЎР Вµ РЎвЂ¦Р С•РЎРѓРЎвЂљ РЎвЂЎР С‘РЎвЂљР В°Р ВµРЎвЂљ Р В·Р В° Р С”Р С•Р Р…РЎвЂ Р С•Р С.
// Р С™Р С•РЎР‚Р С•РЎвЂЎР Вµ 4096 Р С—РЎР‚Р С•РЎРѓРЎРЏРЎвЂљ РЎвЂљР С•Р В»РЎРЉР С”Р С• РЎвЂ¦Р Р†Р С•РЎРѓРЎвЂљ РЎвЂћР В°Р в„–Р В»Р В°. Р СџР С•РЎР‚Р С•Р С– Р Т‘Р В»Р С‘Р Р…РЎвЂ№ Р В·Р В°Р Т‘Р В°Р Р… Р С—РЎР‚Р С•РЎвЂљР С•Р С”Р С•Р В»Р С•Р С.
constexpr uint16_t kFastReadMinBytes = 3072;

// Р С™Р В°Р Т‘РЎР‚ START: [1..4] Р Т‘Р В»Р С‘Р Р…Р В° РЎвЂћР В°Р в„–Р В»Р В°, [5] Р Р…Р С•Р СР ВµРЎР‚ РЎР‚Р В°Р В·Р СР ВµРЎР‚Р В° РЎРѓР ВµР С”РЎвЂљР С•РЎР‚Р В°, [6] РЎвЂћР В»Р В°Р С–Р С‘
// РЎвЂљР ВµР В»Р ВµР СР ВµРЎвЂљРЎР‚Р С‘Р С‘, [7] Р С—Р С•РЎР‚РЎРЏР Т‘Р С•Р С” Р В·Р В°Р С–РЎР‚РЎС“Р В·Р С”Р С‘.
constexpr uint8_t kStartFileLength = 1;
constexpr uint8_t kStartSectorEnum = 5;
constexpr uint8_t kStartTelemetry  = 6;
constexpr uint8_t kStartLoadOrder  = 7;

} // namespace

// Р СњР Вµ Р Р†РЎРѓРЎвЂљРЎР‚Р В°Р С‘Р Р†Р В°Р ВµРЎвЂљРЎРѓРЎРЏ: РЎРѓР В±РЎР‚Р С•РЎРѓ РЎР‚Р ВµР Т‘Р С”Р С‘Р в„–, Р С”Р С•Р С—Р С‘РЎРЏ Р Р† poll РЎвЂљР С•Р В»РЎРЉР С”Р С• РЎР‚Р В°Р В·Р Т‘РЎС“Р Р†Р В°Р В»Р В° Р В±РЎвЂ№ SRAM.
SOUNDSINTH_NOINLINE SOUNDSINTH_HOT_PATH_ATTR("hp_reset")
void HostProtocol::reset() {
    jpg_rx_active_       = false;
    jpg_tx_active_       = false;
    jpg_convert_pending_ = false;
    jpg_rx_pos_          = 0;
    jpg_tx_pos_          = 0;
    push_debug_event(DebugEventKind::Reset, 0, 0, 0);

    // Р С™Р С•Р В»РЎРЉРЎвЂ Р С• Р С”Р В°Р Т‘РЎР‚Р С•Р Р† Р С”Р С•Р СР В°Р Р…Р Т‘ (cmd_pos_, cmd_head_, cmd_tail_) Р Р…Р Вµ РЎвЂљРЎР‚Р С•Р С–Р В°Р ВµРЎвЂљРЎРѓРЎРЏ:
    // Р С—Р С‘РЎв‚¬Р ВµРЎвЂљ Р ВµР С–Р С• ISR, Р В° Р С”Р В°Р Т‘РЎР‚ RESET poll() РЎС“Р В¶Р Вµ Р В·Р В°Р В±РЎР‚Р В°Р В».
    awaiting_ack_  = false;
    status_hidden_ = false;

    armed_code_   = kStNone;
    armed_len_    = 0;
    nak_streak_   = 0;
    short_streak_ = 0;

    readiness_         = Readiness::NotReady;
    sector_size_bytes_ = 0;
    file_length_       = 0;
    telemetry_flags_   = 0;

    data_pos_       = 0;
    awaiting_data_  = false;
    request_offset_ = 0;
    request_length_ = 0;
    received_       = false;

    has_queued_request_ = false;

    telemetry_dirty_  = 0;
    telemetry_cursor_ = 0;

    if (callbacks_.on_reset) callbacks_.on_reset(callbacks_.user);
}

// --- Р В¤Р С‘Р В·Р С‘РЎвЂЎР ВµРЎРѓР С”Р С‘Р в„– РЎС“РЎР‚Р С•Р Р†Р ВµР Р…РЎРЉ ---

SOUNDSINTH_HOT_PATH_ATTR("hp_on_command_byte")
void HostProtocol::on_command_byte(uint8_t byte) {
    // Р РЋР В°Р СРЎС“ РЎРЏРЎвЂЎР ВµР в„–Р С”РЎС“ РЎРѓРЎвЂљР В°РЎвЂљРЎС“РЎРѓР В° Р С•Р В±Р Р…РЎС“Р В»РЎРЏР ВµРЎвЂљ Р С—Р В»Р В°РЎвЂљРЎвЂћР С•РЎР‚Р СР В°, Р С•Р Т‘Р Р…Р С•Р в„– Р В·Р В°Р С—Р С‘РЎРѓРЎРЉРЎР‹. Р В­РЎвЂљР С• Р Р…Р Вµ
    // "Р С”Р С•Р СР В°Р Р…Р Т‘Р В° Р В·Р В°Р С”РЎР‚РЎвЂ№РЎвЂљР В°": Р В·Р В°Р С”РЎР‚РЎвЂ№Р Р†Р В°Р ВµРЎвЂљ Р ВµРЎвЂ РЎвЂљР С•Р В»РЎРЉР С”Р С• Р С—Р С•Р Т‘РЎвЂљР Р†Р ВµРЎР‚Р В¶Р Т‘Р ВµР Р…Р С‘Р Вµ (awaiting_ack_).
    //
    // Р С™Р С•Р В»РЎРЉРЎвЂ Р С• Р Р…Р В° Р Т‘Р Р†Р В° Р С”Р В°Р Т‘РЎР‚Р В°: РЎвЂ¦Р С•РЎРѓРЎвЂљ РЎв‚¬Р В»РЎвЂРЎвЂљ Р С”Р С•Р СР В°Р Р…Р Т‘РЎвЂ№ Р С—Р В°РЎР‚Р В°Р СР С‘ РЎРѓ Р С—Р В°РЎС“Р В·Р С•Р в„– Р С•Р С”Р С•Р В»Р С• 1.1 Р СРЎРѓ,
    // Р В° Core1 Р В±РЎвЂ№Р Р†Р В°Р ВµРЎвЂљ Р Р…Р Вµ Р В·Р С•Р Р†РЎвЂРЎвЂљ poll() Р Т‘Р С•Р В»РЎРЉРЎв‚¬Р Вµ. Р В Р ВµРЎв‚¬Р ВµР Р…Р С‘Р Вµ Р С• Р С—РЎР‚Р С‘РЎвЂР СР Вµ - Р Р…Р В° Р С—Р ВµРЎР‚Р Р†Р С•Р С
    // Р В±Р В°Р в„–РЎвЂљР Вµ: Р С—РЎР‚Р С‘ Р С—Р С•Р В»Р Р…Р С•Р С Р С”Р С•Р В»РЎРЉРЎвЂ Р Вµ Р С”Р В°Р Т‘РЎР‚ Р Р…Р Вµ Р С—Р С‘РЎв‚¬Р ВµРЎвЂљРЎРѓРЎРЏ Р Р†Р С•Р Р†РЎРѓР Вµ, Р С‘Р Р…Р В°РЎвЂЎР Вµ Р ВµР С–Р С• Р В±Р В°Р в„–РЎвЂљРЎвЂ№ Р В»Р ВµР С–Р В»Р С‘
    // Р В±РЎвЂ№ Р С—Р С•Р Р†Р ВµРЎР‚РЎвЂ¦ Р ВµРЎвЂ°РЎвЂ Р Р…Р Вµ РЎР‚Р В°Р В·Р С•Р В±РЎР‚Р В°Р Р…Р Р…Р С•Р С–Р С•.
    if (cmd_pos_ == 0) {
        if (byte == kHcJpgInit) {
            jpg_rx_active_ = true;
            jpg_rx_pos_    = 0;
        } else if (byte == kHcJpgData) {
            jpg_rx_active_ = true;
        } else if (byte == kHcJpgConvert) {
            jpg_rx_active_ = false;
        }
        cmd_drop_ = static_cast<uint8_t>(cmd_head_ - cmd_tail_) >= 2u;
    }
    if (!cmd_drop_) cmd_slots_[cmd_head_ & 1u][cmd_pos_] = byte;
    if (++cmd_pos_ >= kCommandBytes) {
        cmd_pos_ = 0;
        if (cmd_drop_) {
            ++cmd_overruns_;
        } else {
            std::atomic_signal_fence(std::memory_order_release);
            cmd_head_ = static_cast<uint8_t>(cmd_head_ + 1u);
        }
    }
}

SOUNDSINTH_HOT_PATH_ATTR("hp_on_data_byte")
void HostProtocol::on_data_byte(uint8_t byte) {
    if (jpg_rx_active_) {
        if (jpg_psram_base_ != nullptr && jpg_rx_pos_ < jpg::kPsramRawMaxBytes) {
            jpg_psram_base_[jpg::kPsramRawOffset + jpg_rx_pos_] = byte;
            ++jpg_rx_pos_;
        }
        return;
    }
    // Р СџРЎР‚Р С•Р Р†Р ВµРЎР‚Р С”Р В° Р С—Р ВµРЎР‚Р ВµР С—Р С•Р В»Р Р…Р ВµР Р…Р С‘РЎРЏ - Р В·Р Т‘Р ВµРЎРѓРЎРЉ Р С‘ Р В±Р ВµР В·РЎС“РЎРѓР В»Р С•Р Р†Р Р…Р С•: РЎвЂЎР С‘РЎРѓР В»Р С•Р С Р В±Р В°Р в„–РЎвЂљ РЎРѓ РЎв‚¬Р С‘Р Р…РЎвЂ№
    // РЎР‚Р В°РЎРѓР С—Р С•РЎР‚РЎРЏР В¶Р В°Р ВµРЎвЂљРЎРѓРЎРЏ РЎвЂ¦Р С•РЎРѓРЎвЂљ, Р В±Р ВµР В· Р С—РЎР‚Р С•Р Р†Р ВµРЎР‚Р С”Р С‘ Р В·Р В°Р С—Р С‘РЎРѓРЎРЉ РЎС“РЎвЂ¦Р С•Р Т‘Р С‘РЎвЂљ Р В·Р В° Р В±РЎС“РЎвЂћР ВµРЎР‚. Р С›РЎвЂљРЎРѓР ВµРЎвЂЎРЎвЂР Р…Р Р…Р С•Р Вµ
    // РЎРѓРЎвЂЎР С‘РЎвЂљР В°Р ВµРЎвЂљРЎРѓРЎРЏ (data_overflow).
    if (data_pos_ >= kDataBufferBytes) {
        ++cnt_.data_overflow;
        return;
    }
    data_buf_[data_pos_] = byte;
    ++data_pos_;
}

// --- Р С›РЎРѓР Р…Р С•Р Р†Р Р…Р С•Р в„– Р С—Р С•РЎвЂљР С•Р С” ---

SOUNDSINTH_HOT_PATH_ATTR("hp_poll")
void HostProtocol::poll() {
    // Р РЋР Р…Р С‘Р СР С•Р С” Р С—РЎР‚Р С‘РЎвЂР СР В° Р С”Р С•Р СР В°Р Р…Р Т‘ РЎвЂ¦Р С•РЎРѓРЎвЂљР В° - Р Т‘Р С• Р С—Р С•РЎРѓР В»Р ВµР Т‘Р Р…Р ВµР в„– Р С—РЎР‚Р С•Р Р†Р ВµРЎР‚Р С”Р С‘ Р С”Р С•Р В»РЎРЉРЎвЂ Р В°: Р В±Р В°Р в„–РЎвЂљ,
    // Р С—РЎР‚Р С‘РЎв‚¬Р ВµР Т‘РЎв‚¬Р С‘Р в„– Р С—Р С•РЎРѓР В»Р Вµ Р Р…Р ВµРЎвЂ, Р С—Р С•Р С”Р В°Р В¶Р ВµРЎвЂљ РЎРѓР Р†Р ВµРЎР‚Р С”Р В° Р С—Р С•РЎРѓР В»Р Вµ Р Р†РЎвЂ№РЎРѓРЎвЂљР В°Р Р†Р В»Р ВµР Р…Р С‘РЎРЏ.
    const uint8_t head0   = cmd_head_;
    const uint8_t pos0    = *const_cast<volatile uint8_t*>(&cmd_pos_);
    const uint32_t drops0 = *const_cast<volatile uint32_t*>(&cmd_overruns_);
    published_            = false;
    while (cmd_tail_ != cmd_head_) {
        std::atomic_signal_fence(std::memory_order_acquire);
        std::memcpy(cmd_, cmd_slots_[cmd_tail_ & 1u], kCommandBytes);
        cmd_tail_ = static_cast<uint8_t>(cmd_tail_ + 1u); // РЎРѓР В»Р С•РЎвЂљ РЎРѓР Р†Р С•Р В±Р С•Р Т‘Р ВµР Р… Р Т‘Р С• РЎР‚Р В°Р В·Р В±Р С•РЎР‚Р В°
        dispatch_host_command();
    }
    // Р РЋР С—РЎР‚РЎРЏРЎвЂљР В°Р Р…Р Р…Р В°РЎРЏ Р С”Р С•Р СР В°Р Р…Р Т‘Р В° Р Р†Р С•Р В·Р Р†РЎР‚Р В°РЎвЂ°Р В°Р ВµРЎвЂљРЎРѓРЎРЏ, Р С”Р С•Р С–Р Т‘Р В° Р С”Р В°Р Т‘РЎР‚ РЎвЂ¦Р С•РЎРѓРЎвЂљР В°, Р С—РЎР‚Р С‘РЎв‚¬Р ВµР Т‘РЎв‚¬Р С‘Р в„– Р С—Р С•Р Р†Р ВµРЎР‚РЎвЂ¦
    // Р ВµРЎвЂ Р Р†РЎвЂ№РЎРѓРЎвЂљР В°Р Р†Р В»Р ВµР Р…Р С‘РЎРЏ, РЎР‚Р В°Р В·Р С•Р В±РЎР‚Р В°Р Р…: Р С”Р С•Р В»РЎРЉРЎвЂ Р С• Р С—РЎС“РЎРѓРЎвЂљР С• Р С‘ Р Р…Р С•Р Р†РЎвЂ№Р в„– Р С”Р В°Р Т‘РЎР‚ Р Р…Р Вµ Р Р…Р В°РЎвЂЎР В°РЎвЂљ. TRACE Р С‘
    // NAK Р Р†Р С•Р В·Р Р†РЎР‚Р В°РЎвЂ°Р В°РЎР‹РЎвЂљ Р ВµРЎвЂ РЎРѓР В°Р СР С‘; START, Р Р…Р В°Р С—РЎР‚Р С‘Р СР ВµРЎР‚, - Р Р…Р ВµРЎвЂљ.
    if (status_hidden_ && cmd_tail_ == cmd_head_ && *const_cast<volatile uint8_t*>(&cmd_pos_) == 0) {
        status_hidden_ = false;
        if (awaiting_ack_ && !published_) rearm();
    }
    // Р СћР С•Р В»РЎРЉР С”Р С• Р С—РЎР‚Р С‘ !awaiting_ack_: РЎРѓРЎвЂљР В°РЎвЂљРЎС“РЎРѓ РЎРѓР Р…РЎРЏРЎвЂљ Р Р…Р В° Р С—Р ВµРЎР‚Р Р†Р С•Р С Р В±Р В°Р в„–РЎвЂљР Вµ Р С”Р С•Р СР В°Р Р…Р Т‘РЎвЂ№ РЎвЂ¦Р С•РЎРѓРЎвЂљР В°, Р В°
    // РЎР‚Р В°Р В·Р С•Р В±РЎР‚Р В°Р Р…Р В° Р С•Р Р…Р В° Р С—Р С•РЎРѓР В»Р Вµ Р Р†Р С•РЎРѓРЎРЉР СР С•Р С–Р С•; Р Р†РЎвЂ№РЎРѓРЎвЂљР В°Р Р†Р В»Р ВµР Р…Р Р…Р С•Р Вµ Р Р† РЎРЊРЎвЂљРЎС“ РЎвЂ°Р ВµР В»РЎРЉ Р С—Р С•Р В»РЎС“РЎвЂЎР С‘РЎвЂљ РЎвЂЎРЎС“Р В¶Р С•Р Вµ
    // Р С—Р С•Р Т‘РЎвЂљР Р†Р ВµРЎР‚Р В¶Р Т‘Р ВµР Р…Р С‘Р Вµ.
        
    
    if (jpg_convert_pending_) {
        jpg_convert_pending_ = false;
        jpg::ConvertParams p{jpg_mode_, jpg_pan_x_, jpg_pan_y_};
        if (jpg::process_jpeg(jpg_psram_base_, jpg_rx_pos_, jpg_force_decode_, p)) {
            jpg_tx_pos_    = 0;
            jpg_tx_active_ = true;
            const uint8_t first_b = (jpg_psram_base_ != nullptr) ? jpg_psram_base_[jpg::kPsramOutOffset] : 0u;
            if (jpg_dat_fn_) jpg_dat_fn_(0x67, first_b);
            arm(kStJpgReady, nullptr, 0);
        } else {
            jpg_tx_active_ = false;
            arm(jpg::last_error_code(), nullptr, 0);
        }
        return;
    }
    if (awaiting_ack_) return;
    arm_next();
    // Р вЂР В°Р в„–РЎвЂљ Р С”Р С•Р СР В°Р Р…Р Т‘РЎвЂ№ РЎвЂ¦Р С•РЎРѓРЎвЂљР В° Р Р†Р С• Р Р†РЎР‚Р ВµР СРЎРЏ Р Р†РЎвЂ№РЎРѓРЎвЂљР В°Р Р†Р В»Р ВµР Р…Р С‘РЎРЏ: ISR РЎРѓР Р…РЎРЏР В» РЎРѓРЎвЂљР В°РЎвЂљРЎС“РЎРѓ РЎР‚Р В°Р Р…РЎРЉРЎв‚¬Р Вµ, РЎвЂЎР ВµР С
    // Р С—Р В»Р В°РЎвЂљРЎвЂћР С•РЎР‚Р СР В° Р Р†РЎвЂ№РЎРѓРЎвЂљР В°Р Р†Р С‘Р В»Р В° Р Р…Р С•Р Р†РЎвЂ№Р в„–, Р С‘ РЎвЂ¦Р С•РЎРѓРЎвЂљ РЎС“Р Р†Р С‘Р Т‘Р ВµР В» Р В±РЎвЂ№ Р С”Р С•Р СР В°Р Р…Р Т‘РЎС“ Р Т‘Р С• РЎР‚Р В°Р В·Р В±Р С•РЎР‚Р В° РЎРѓР Р†Р С•Р ВµР С–Р С•
    // Р С”Р В°Р Т‘РЎР‚Р В° (Р С‘РЎРѓР С—Р С•Р В»Р Р…Р С‘Р В» Р В±РЎвЂ№ Р ВµРЎвЂ Р Т‘Р Р†Р В°Р В¶Р Т‘РЎвЂ№ Р С‘Р В»Р С‘ Р С•РЎвЂљР Т‘Р В°Р В» Р С—Р С•Р Т‘РЎвЂљР Р†Р ВµРЎР‚Р В¶Р Т‘Р ВµР Р…Р С‘Р Вµ Р Р…Р Вµ РЎвЂљР С•Р в„–). Р РЋРЎвЂљР В°РЎвЂљРЎС“РЎРѓ
    // Р С—РЎР‚РЎРЏРЎвЂЎР ВµРЎвЂљРЎРѓРЎРЏ Р Т‘Р С• РЎР‚Р В°Р В·Р В±Р С•РЎР‚Р В° Р С”Р В°Р Т‘РЎР‚Р В°.
    std::atomic_signal_fence(std::memory_order_acquire);
    if (awaiting_ack_ &&
        (cmd_head_ != head0 || *const_cast<volatile uint8_t*>(&cmd_pos_) != pos0 || *const_cast<volatile uint32_t*>(&cmd_overruns_) != drops0)) {
        if (hide_fn_) hide_fn_(arm_user_);
        status_hidden_ = true;
    }
}

SOUNDSINTH_HOT_PATH_ATTR("hp_dispatch_host_command")
void HostProtocol::dispatch_host_command() {
    switch (cmd_[0]) {
        case kHcReset:
            reset();
            arm(kStResetDone, kBoardName.bytes, sizeof(kBoardName.bytes));
            return;

        case kHcStart:
            start_session();
            return;

        case kHcDone:
            // Р С™Р В°Р Т‘РЎР‚ Р С”Р С•Р Р…РЎвЂ Р В° РЎвЂљРЎР‚Р ВµР С”Р В° Р Т‘Р С•РЎв‚¬РЎвЂР В»: РЎвЂ Р ВµР С—Р С•РЎвЂЎР С”Р В° "РЎвЂљРЎР‚Р ВµР С” Р Т‘Р С•Р С‘Р С–РЎР‚Р В°Р В» - Ended Р Т‘Р С•РЎРѓРЎвЂљР В°Р Р†Р В»Р ВµР Р… -
            // РЎРѓР В±РЎР‚Р С•РЎРѓ" РЎвЂЎР С‘РЎвЂљР В°Р ВµРЎвЂљРЎРѓРЎРЏ Р С—Р С• Р В¶РЎС“РЎР‚Р Р…Р В°Р В»РЎС“.
            if (awaiting_ack_ && armed_code_ == kStPosition && (armed_args_[2] & kStateMask) == static_cast<uint8_t>(PlaybackState::Ended)) {
                push_debug_event(DebugEventKind::EndedDelivered, armed_args_[0], armed_args_[1], 0);
            }
            awaiting_ack_ = false;
            nak_streak_   = 0;
            handle_done();
            return;

        case kHcNak:
            ++cnt_.naks;
            push_debug_event(DebugEventKind::Nak, armed_code_, nak_streak_, awaiting_ack_ ? 1u : 0u);
            retry_armed();
            return;

        case kHcTransport:
            // Р вЂ”Р В°Р С—РЎР‚Р С•РЎРѓ Р В¶Р Т‘РЎвЂРЎвЂљ РЎРѓР ВµР В°Р Р…РЎРѓР В° Р Р† Р С•Р Т‘Р Р…Р С•Р в„– РЎРЏРЎвЂЎР ВµР в„–Р С”Р Вµ, РЎРѓР В»Р ВµР Т‘РЎС“РЎР‹РЎвЂ°Р С‘Р в„– Р В·Р В°РЎвЂљР С‘РЎР‚Р В°Р ВµРЎвЂљ Р С—РЎР‚Р ВµР В¶Р Р…Р С‘Р в„–. Р СњР ВµР С‘Р В·Р Р†Р ВµРЎРѓРЎвЂљР Р…РЎвЂ№Р в„–
            // Р С”Р С•Р Т‘ Р С•РЎвЂљР В±РЎР‚Р В°РЎРѓРЎвЂ№Р Р†Р В°Р ВµРЎвЂљРЎРѓРЎРЏ: Р С‘РЎРѓР С”Р В°Р В¶Р ВµР Р…Р С‘Р Вµ Р Р…Р В° РЎв‚¬Р С‘Р Р…Р Вµ Р Р…Р Вµ Р Т‘Р С•Р В»Р В¶Р Р…Р С• РЎРѓРЎвЂљР В°Р Р†Р С‘РЎвЂљРЎРЉ РЎвЂљРЎР‚Р ВµР С” Р Р…Р В° Р С—Р В°РЎС“Р В·РЎС“.
            if (cmd_[1] >= static_cast<uint8_t>(TransportOp::PauseToggle) && cmd_[1] <= static_cast<uint8_t>(TransportOp::SeekBackward)) {
                transport_request_ = static_cast<TransportOp>(cmd_[1]);
                push_debug_event(DebugEventKind::Transport, cmd_[1], 0, 0);
            } else if ((cmd_[1] & ~(kVolumeAutoBit | kVolumeStepMask)) == kVolumeOp && (cmd_[1] & kVolumeStepMask) != 0) {
                volume_request_ = cmd_[1];
            }
            // Р С™Р В°Р С” Р С‘ TRACE: Р С•Р В±Р СР ВµР Р… Р Р…Р Вµ Р СР ВµР Р…РЎРЏР ВµРЎвЂљ, РЎРѓР Р…РЎРЏРЎвЂљРЎС“РЎР‹ Р С”Р С•Р СР В°Р Р…Р Т‘РЎС“ Р Р†Р ВµРЎР‚Р Р…РЎС“РЎвЂљРЎРЉ.
            if (awaiting_ack_) rearm();
            return;

        case kHcConfigExit:
            if (cmd_[1] >= static_cast<uint8_t>(ConfigExit::Discard) && cmd_[1] <= static_cast<uint8_t>(ConfigExit::Reenter)) {
                config_exit_request_ = static_cast<ConfigExit>(cmd_[1]);
            }
            if (awaiting_ack_) rearm();
            return;

        case kHcLocalCluster:
            local_owner_   = 1;
            local_cluster_ = static_cast<uint32_t>(cmd_[1]) | (static_cast<uint32_t>(cmd_[2]) << 8) | (static_cast<uint32_t>(cmd_[3]) << 16);
            local_offset_  = get_u32(&cmd_[4]);
            has_local_mp3_ = (local_cluster_ >= 2u);
            if (awaiting_ack_) rearm();
            return;

        case kHcLocalOffset:
            local_offset_ = get_u32(&cmd_[1]);
            if (awaiting_ack_) rearm();
            return;

        case kHcTrace: {
            const uint16_t a = get_u16(&cmd_[2]);
            const uint16_t b = get_u16(&cmd_[4]);
            push_debug_event(DebugEventKind::PluginTrace, cmd_[1], a, b);
            // TRACE Р С•Р В±Р СР ВµР Р… Р Р…Р Вµ Р СР ВµР Р…РЎРЏР ВµРЎвЂљ: РЎРѓР Р…РЎРЏРЎвЂљРЎС“РЎР‹ РЎРѓ РЎв‚¬Р С‘Р Р…РЎвЂ№ Р Р…Р ВµР С—Р С•Р Т‘РЎвЂљР Р†Р ВµРЎР‚Р В¶Р Т‘РЎвЂР Р…Р Р…РЎС“РЎР‹ Р С”Р С•Р СР В°Р Р…Р Т‘РЎС“ Р Р†Р ВµРЎР‚Р Р…РЎС“РЎвЂљРЎРЉ.
            if (awaiting_ack_) rearm();
            return;
        }

        case kHcJpgLocal: jpg_rx_active_=false; jpg_tx_active_=false; jpg_convert_pending_=false; jpg_local_clust_=(uint32_t)cmd_[1]|((uint32_t)cmd_[2]<<8)|((uint32_t)cmd_[3]<<16); jpg_local_size_=get_u32(&cmd_[4]); jpg_local_pending_=true; awaiting_ack_=false; return;
case kHcJpgInit:
            jpg_rx_active_       = true;
            jpg_rx_pos_          = 0;
            jpg_tx_active_       = false;
            jpg_convert_pending_ = false;
            jpg_force_decode_    = true;
            awaiting_ack_        = false;
            return;

        case kHcJpgData:
            jpg_rx_active_ = true;
            return;

                case kHcJpgConvert:
            jpg_rx_active_       = false;
            jpg_mode_            = cmd_[1];
            jpg_pan_x_           = static_cast<int16_t>(get_u16(&cmd_[2]));
            jpg_pan_y_           = static_cast<int16_t>(get_u16(&cmd_[4]));
            jpg_convert_pending_ = true;
            awaiting_ack_        = false;
            return;

                

        default:
            // Р СњР ВµР С‘Р В·Р Р†Р ВµРЎРѓРЎвЂљР Р…Р В°РЎРЏ Р С”Р С•Р СР В°Р Р…Р Т‘Р В° (Р С‘РЎРѓР С”Р В°Р В¶РЎвЂР Р…Р Р…Р В°РЎРЏ Р Р…Р В° РЎв‚¬Р С‘Р Р…Р Вµ): Р ВµРЎвЂ Р С—Р ВµРЎР‚Р Р†РЎвЂ№Р в„– Р В±Р В°Р в„–РЎвЂљ РЎС“Р В¶Р Вµ
            // РЎРѓР Р…РЎРЏР В» РЎРѓРЎвЂљР В°РЎвЂљРЎС“РЎРѓ, Р С‘ Р Р…Р ВµР С—Р С•Р Т‘РЎвЂљР Р†Р ВµРЎР‚Р В¶Р Т‘РЎвЂР Р…Р Р…РЎС“РЎР‹ Р С”Р С•Р СР В°Р Р…Р Т‘РЎС“ Р С—Р В»Р В°РЎвЂљРЎвЂ№ РЎвЂ¦Р С•РЎРѓРЎвЂљ Р В±Р С•Р В»РЎРЉРЎв‚¬Р Вµ Р Р…Р Вµ
            // РЎС“Р Р†Р С‘Р Т‘Р С‘РЎвЂљ. Р вЂ™Р ВµРЎР‚Р Р…РЎС“РЎвЂљРЎРЉ, Р С”Р В°Р С” Р С—Р С• NAK, РЎРѓ РЎвЂљР ВµР С Р В¶Р Вµ Р С—РЎР‚Р ВµР Т‘Р ВµР В»Р С•Р С Р С—Р С•Р С—РЎвЂ№РЎвЂљР С•Р С”.
            // Р РЋРЎвЂЎРЎвЂРЎвЂљРЎвЂЎР С‘Р С” - Р ВµР Т‘Р С‘Р Р…РЎРѓРЎвЂљР Р†Р ВµР Р…Р Р…РЎвЂ№Р в„– Р С—РЎР‚Р С‘Р В·Р Р…Р В°Р С” РЎРѓР Т‘Р Р†Р С‘Р С–Р В° Р С”Р В°Р Т‘РЎР‚Р В° Р С”Р С•Р СР В°Р Р…Р Т‘.
            ++cnt_.unknown;
            retry_armed();
            return;
    }
}

void HostProtocol::end_session() {
    readiness_          = Readiness::NotReady;
    awaiting_data_      = false;
    has_queued_request_ = false;
    telemetry_dirty_    = 0;
}

SOUNDSINTH_HOT_PATH_ATTR("hp_retry_armed")
void HostProtocol::retry_armed() {
    // Р Р€Р В¶Р Вµ Р С—Р С•Р Т‘РЎвЂљР Р†Р ВµРЎР‚Р В¶Р Т‘РЎвЂР Р…Р Р…РЎС“РЎР‹ Р С”Р С•Р СР В°Р Р…Р Т‘РЎС“ Р Р…Р Вµ Р Р†Р С•Р В·Р Р†РЎР‚Р В°РЎвЂ°Р В°РЎвЂљРЎРЉ: poll() РЎвЂљРЎС“РЎвЂљ Р В¶Р Вµ Р Р†РЎвЂ№РЎРѓРЎвЂљР В°Р Р†Р С‘Р В» Р В±РЎвЂ№
    // Р С—Р С•Р Р†Р ВµРЎР‚РЎвЂ¦ Р Р…Р ВµРЎвЂ РЎРѓР В»Р ВµР Т‘РЎС“РЎР‹РЎвЂ°РЎС“РЎР‹, Р С‘ Р С—Р С•Р Т‘РЎвЂљР Р†Р ВµРЎР‚Р В¶Р Т‘Р ВµР Р…Р С‘Р Вµ РЎвЂ¦Р С•РЎРѓРЎвЂљР В° Р В·Р В° РЎРѓРЎвЂљР В°РЎР‚РЎС“РЎР‹ Р Т‘Р С•РЎРѓРЎвЂљР В°Р В»Р С•РЎРѓРЎРЉ Р В±РЎвЂ№
    // Р Р…Р С•Р Р†Р С•Р в„– (Р С•Р С”Р Р…Р С• РЎРѓ Р Т‘Р В»Р С‘Р Р…Р С•Р в„– 0 - Р С”Р С•РЎР‚Р С•РЎвЂљР С”Р С•Р Вµ РЎвЂЎРЎвЂљР ВµР Р…Р С‘Р Вµ, Р В·Р В°Р С—РЎР‚Р С•РЎРѓ Р С—Р С•РЎвЂљР ВµРЎР‚РЎРЏР Р…).
    if (!awaiting_ack_) return;
    ++nak_streak_;
    if (nak_streak_ < kMaxNak) {
        // Р СџР С•Р Р†РЎвЂљР С•РЎР‚ Р С•Р С”Р Р…Р В° Р В»Р С•Р В¶Р С‘РЎвЂљРЎРѓРЎРЏ РЎРѓ Р Р…Р В°РЎвЂЎР В°Р В»Р В°: РЎвЂ¦Р С•РЎРѓРЎвЂљ Р С—РЎР‚Р С‘ РЎРѓР В±Р С•Р Вµ Р С—Р С•РЎРѓРЎР‚Р ВµР Т‘Р С‘ Р С•Р С”Р Р…Р В° (Р С—РЎР‚РЎРЏР СР С•Р в„–
        // Р С—РЎР‚Р С•Р В±РЎР‚Р С•РЎРѓ РЎРѓ Р С”Р В°РЎР‚РЎвЂљРЎвЂ№) РЎв‚¬Р В»РЎвЂРЎвЂљ NAK Р С—Р С•Р Р†Р ВµРЎР‚РЎвЂ¦ РЎС“Р В¶Р Вµ Р С•РЎвЂљР Т‘Р В°Р Р…Р Р…РЎвЂ№РЎвЂ¦ Р В±Р В°Р в„–РЎвЂљ.
        if (awaiting_data_) data_pos_ = 0;
        rearm();
        return;
    }
    // Р РЋР Т‘Р В°РЎвЂљРЎРЉРЎРѓРЎРЏ.
    ++cnt_.nak_giveups;
    nak_streak_   = 0;
    awaiting_ack_ = false; // Р С”Р В°Р Т‘РЎР‚ Р В·Р В°Р С”РЎР‚РЎвЂ№РЎвЂљ, РЎвЂ¦Р С•РЎвЂљРЎРЉ Р С‘ Р В±Р ВµР В· РЎС“РЎРѓР С—Р ВµРЎвЂ¦Р В°
    push_debug_event(DebugEventKind::NakGiveup, armed_code_, 0, 0);
    // Р СџР С•Р В·Р С‘РЎвЂ Р С‘РЎРЏ РЎРѓ Ended Р Р…Р Вµ РЎвЂљР ВµРЎР‚РЎРЏР ВµРЎвЂљРЎРѓРЎРЏ: РЎвЂљР С•Р В»РЎРЉР С”Р С• Р С—Р С• Р Р…Р ВµР в„– РЎвЂ¦Р С•РЎРѓРЎвЂљ РЎС“РЎвЂ¦Р С•Р Т‘Р С‘РЎвЂљ Р Р…Р В° РЎРѓР В»Р ВµР Т‘РЎС“РЎР‹РЎвЂ°Р С‘Р в„–
    // РЎвЂћР В°Р в„–Р В», Р В° Р С—Р С•Р Р†РЎвЂљР С•РЎР‚Р Р…Р С•Р С–Р С• set_position РЎРѓ РЎвЂљР ВµР С Р В¶Р Вµ Р В·Р Р…Р В°РЎвЂЎР ВµР Р…Р С‘Р ВµР С Р Р…Р Вµ Р В±РЎС“Р Т‘Р ВµРЎвЂљ. Р С™Р В°Р Т‘РЎР‚
    // Р С—РЎР‚Р ВµР Т‘Р В»Р В°Р С–Р В°Р ВµРЎвЂљРЎРѓРЎРЏ РЎРѓР Р…Р С•Р Р†Р В°, Р С—Р С•Р С”Р В° РЎвЂ¦Р С•РЎРѓРЎвЂљ Р ВµР С–Р С• Р Р…Р Вµ Р В·Р В°Р В±Р ВµРЎР‚РЎвЂРЎвЂљ Р С‘Р В»Р С‘ Р Р…Р Вµ РЎРѓР В±РЎР‚Р С•РЎРѓР С‘РЎвЂљ РЎРѓР ВµРЎРѓРЎРѓР С‘РЎР‹.
    if (armed_code_ == kStPosition && (armed_args_[2] & kStateMask) == static_cast<uint8_t>(PlaybackState::Ended)) {
        telemetry_dirty_ |= kTelemetryPosition;
    }
    if (awaiting_data_) {
        // Р В¤Р В°Р в„–Р В»Р С•Р Р†РЎвЂ№Р в„– Р В·Р В°Р С—РЎР‚Р С•РЎРѓ РЎРѓР Т‘Р В°Р Р…: Р Р…Р В°Р Р†Р ВµРЎР‚РЎвЂ¦ РЎС“РЎвЂ¦Р С•Р Т‘Р С‘РЎвЂљ Р С”Р С•РЎР‚Р С•РЎвЂљР С”Р С•Р Вµ РЎвЂЎРЎвЂљР ВµР Р…Р С‘Р Вµ, Р С‘ Р В·Р В°Р С–РЎР‚РЎС“Р В·Р С”Р В°
        // Р С—РЎР‚Р С•Р Р†Р В°Р В»Р С‘Р Р†Р В°Р ВµРЎвЂљРЎРѓРЎРЏ Р В·Р В°Р СР ВµРЎвЂљР Р…Р С•, Р В° Р Р…Р Вµ Р Р†Р С‘РЎРѓР С‘РЎвЂљ Р Р† Р С•Р В¶Р С‘Р Т‘Р В°Р Р…Р С‘Р С‘ Р Т‘Р В°Р Р…Р Р…РЎвЂ№РЎвЂ¦, Р С”Р С•РЎвЂљР С•РЎР‚РЎвЂ№РЎвЂ¦ Р Р…Р Вµ
        // Р В±РЎС“Р Т‘Р ВµРЎвЂљ.
        awaiting_data_ = false;
        received_len_  = 0;
        received_      = true;
    }
}

SOUNDSINTH_HOT_PATH_ATTR("hp_handle_done")
void HostProtocol::handle_done() {
    if (!awaiting_data_) {
        // Р С™Р С•Р СР В°Р Р…Р Т‘Р В° Р В±Р ВµР В· Р Т‘Р В°Р Р…Р Р…РЎвЂ№РЎвЂ¦: Р С—Р С•Р Т‘РЎвЂљР Р†Р ВµРЎР‚Р В¶Р Т‘Р ВµР Р…Р С‘РЎРЏ Р Т‘Р С•РЎРѓРЎвЂљР В°РЎвЂљР С•РЎвЂЎР Р…Р С•.
        return;
    }
    awaiting_data_ = false;

    uint16_t written = get_u16(&cmd_[1]);

    // Р вЂќР В»Р С‘Р Р…Р В° Р С—РЎР‚Р С‘РЎв‚¬Р В»Р В° РЎРѓ РЎв‚¬Р С‘Р Р…РЎвЂ№ Р С‘ Р СР С•Р С–Р В»Р В° Р С‘РЎРѓР С”Р В°Р В·Р С‘РЎвЂљРЎРЉРЎРѓРЎРЏ. Р вЂР ВµР В· Р С•РЎвЂљРЎРѓР ВµРЎвЂЎР С”Р С‘ Р С‘РЎРѓР С—Р С•РЎР‚РЎвЂЎР ВµР Р…Р Р…РЎвЂ№Р в„–
    // Р В±Р В°Р в„–РЎвЂљ Р С•РЎвЂљР С—РЎР‚Р В°Р Р†Р С‘Р В» Р В±РЎвЂ№ РЎвЂЎРЎвЂљР ВµР Р…Р С‘Р Вµ Р В·Р В° Р В±РЎС“РЎвЂћР ВµРЎР‚; Р В±Р С•Р В»РЎРЉРЎв‚¬Р Вµ Р С•Р С”Р Р…Р В° РЎвЂ¦Р С•РЎРѓРЎвЂљ Р Р…Р Вµ Р С—РЎР‚Р С‘РЎРѓРЎвЂ№Р В»Р В°Р ВµРЎвЂљ.
    if (written > kDataBufferBytes) {
        ++cnt_.done_overflow;
        written = kDataBufferBytes;
    }

    // ISR Р Р…Р В°РЎРѓРЎвЂЎР С‘РЎвЂљР В°Р В» Р СР ВµР Р…РЎРЉРЎв‚¬Р Вµ, РЎвЂЎР ВµР С РЎвЂ¦Р С•РЎРѓРЎвЂљ Р С—Р С•Р Т‘РЎвЂљР Р†Р ВµРЎР‚Р Т‘Р С‘Р В»: Р В±Р В°Р в„–РЎвЂљ Р С•Р С”Р Р…Р В° Р С—Р С•РЎвЂљР ВµРЎР‚РЎРЏР Р… Р С—Р С• Р Т‘Р С•РЎР‚Р С•Р С–Р Вµ
    // (Р С—Р ВµРЎР‚Р ВµР С—Р С•Р В»Р Р…Р ВµР Р…Р С‘Р Вµ Р С•РЎвЂЎР ВµРЎР‚Р ВµР Т‘Р С‘ Р В·Р В°Р С—Р С‘РЎРѓР С‘), Р Т‘Р В°Р Р…Р Р…РЎвЂ№Р Вµ Р С—Р С•РЎРѓР В»Р Вµ Р Р…Р ВµР С–Р С• РЎРѓР Т‘Р Р†Р С‘Р Р…РЎС“РЎвЂљРЎвЂ№. Р С›Р С”Р Р…Р С•
    // Р С—РЎР‚Р С•РЎРѓР С‘РЎвЂљРЎРѓРЎРЏ РЎРѓР Р…Р С•Р Р†Р В°, Р Р…Р С• Р Р…Р Вµ Р В±Р С•Р В»РЎРЉРЎв‚¬Р Вµ kMaxNak РЎР‚Р В°Р В· Р С—Р С•Р Т‘РЎР‚РЎРЏР Т‘, - Р С—Р С•РЎвЂљР С•Р С Р С”Р С•РЎР‚Р С•РЎвЂљР С”Р С•Р Вµ
    // РЎвЂЎРЎвЂљР ВµР Р…Р С‘Р Вµ.
    uint16_t len = (written < request_length_) ? written : request_length_;
    if (data_pos_ < written) {
        ++cnt_.data_short;
        if (++short_streak_ < kMaxNak) {
            queued_offset_      = request_offset_;
            queued_length_      = request_length_;
            has_queued_request_ = true;
            return;
        }
        len = 0;
    }
    short_streak_ = 0;
    if (written < request_length_) ++cnt_.short_done;
    received_len_ = len;
    received_     = true;
}

SOUNDSINTH_HOT_PATH_ATTR("hp_take_received")
bool HostProtocol::take_received(uint16_t& length) {
    if (!received_) return false;
    received_ = false;
    length    = received_len_;
    return true;
}

// --- Р вЂ™РЎвЂ№РЎРѓРЎвЂљР В°Р Р†Р В»Р ВµР Р…Р С‘Р Вµ Р С”Р С•Р СР В°Р Р…Р Т‘РЎвЂ№ ---

// Р С›Р Т‘Р Р…Р В° Р С”Р С•Р С—Р С‘РЎРЏ Р Р…Р В° Р Р†РЎРѓР Вµ Р СР ВµРЎРѓРЎвЂљР В° Р Р†РЎвЂ№Р В·Р С•Р Р†Р В°: Р Р†РЎРѓРЎвЂљРЎР‚Р С•Р ВµР Р…Р Р…Р В°РЎРЏ РЎРѓРЎвЂљР С•Р С‘Р В»Р В° Р В±РЎвЂ№ SRAM.
SOUNDSINTH_NOINLINE SOUNDSINTH_HOT_PATH_ATTR("hp_arm")
void HostProtocol::arm(uint8_t code, const uint8_t* payload, uint8_t payload_len) {
    // Р вЂќР В»Р С‘Р Р…Р Р…Р ВµР Вµ kMaxPayload - Р С•РЎвЂљРЎРѓР ВµРЎвЂЎРЎРЉ (Р С‘Р Р…Р В°РЎвЂЎР Вµ Р В·Р В°РЎвЂљРЎР‚РЎвЂРЎвЂљ РЎРѓР С•РЎРѓР ВµР Т‘Р Р…Р С‘Р Вµ Р С—Р С•Р В»РЎРЏ) Р С‘ Р С—Р С•РЎРѓРЎвЂЎР С‘РЎвЂљР В°РЎвЂљРЎРЉ
    // Р Р† arg_overflow.
    if (payload_len > kMaxPayload) {
        ++cnt_.arg_overflow;
        payload_len = kMaxPayload;
    }

    uint8_t sum = 0;
    for (uint8_t i = 0; i < payload_len; ++i) {
        armed_args_[i] = payload[i];
        sum            = static_cast<uint8_t>(sum + payload[i]);
    }
    armed_args_[payload_len] = sum; // Р С”Р С•Р Р…РЎвЂљРЎР‚Р С•Р В»РЎРЉР Р…РЎвЂ№Р в„– Р В±Р В°Р в„–РЎвЂљ Р С—Р С•РЎРѓР В»Р ВµР Т‘Р Р…Р С‘Р С
    armed_len_               = static_cast<uint8_t>(payload_len + 1);
    awaiting_ack_            = true; // Р В·Р В°Р С”РЎР‚Р С•Р ВµРЎвЂљ РЎвЂљР С•Р В»РЎРЉР С”Р С• Р С—Р С•Р Т‘РЎвЂљР Р†Р ВµРЎР‚Р В¶Р Т‘Р ВµР Р…Р С‘Р Вµ
    armed_code_              = code;
    nak_streak_              = 0;
    published_               = true;

    if (arm_fn_) arm_fn_(arm_user_, code, armed_args_, armed_len_);
}

SOUNDSINTH_HOT_PATH_ATTR("hp_rearm")
void HostProtocol::rearm() {
    // Р В§Р ВµРЎР‚Р ВµР В· РЎвЂљР С•РЎвЂљ Р В¶Р Вµ arm_fn_, РЎвЂЎРЎвЂљР С• Р С‘ arm(), Р В° Р Р…Р Вµ Р С•РЎвЂљР Т‘Р ВµР В»РЎРЉР Р…РЎвЂ№Р С РЎРѓР В±РЎР‚Р С•РЎРѓР С•Р С Р С‘Р Р…Р Т‘Р ВµР С”РЎРѓР В° Р Р…Р В°
    // Р С—Р В»Р В°РЎвЂљРЎвЂћР С•РЎР‚Р СР Вµ: Р С”Р В°Р Т‘РЎР‚ Р С—РЎС“Р В±Р В»Р С‘Р С”РЎС“Р ВµРЎвЂљРЎРѓРЎРЏ Р С•Р Т‘Р Р…Р С‘Р С Р С—РЎС“РЎвЂљРЎвЂР С. Р РЋРЎС“Р СР СР В° РЎС“Р В¶Р Вµ Р Р† armed_args_.
    published_     = true;
    status_hidden_ = false;
    if (arm_fn_) arm_fn_(arm_user_, armed_code_, armed_args_, armed_len_);
}

SOUNDSINTH_HOT_PATH_ATTR("hp_start_session")
void HostProtocol::start_session() {
    const uint8_t sector_enum = cmd_[kStartSectorEnum];
    if (sector_enum >= kSectorEnumCount) {
        // Р СљРЎС“РЎРѓР С•РЎР‚Р Р…РЎвЂ№Р в„– РЎР‚Р В°Р В·Р СР ВµРЎР‚ РЎРѓР ВµР С”РЎвЂљР С•РЎР‚Р В° (РЎС“ Р С”Р С•Р СР В°Р Р…Р Т‘ РЎвЂ¦Р С•РЎРѓРЎвЂљР В° Р Р…Р ВµРЎвЂљ Р С”Р С•Р Р…РЎвЂљРЎР‚Р С•Р В»РЎРЉР Р…Р С•Р С–Р С• Р В±Р В°Р в„–РЎвЂљР В°):
        // РЎРѓР ВµРЎРѓРЎРѓР С‘РЎР‹ Р Р…Р Вµ Р Р…Р В°РЎвЂЎР С‘Р Р…Р В°РЎвЂљРЎРЉ, Р Р…Р С• РЎРѓР С”Р В°Р В·Р В°РЎвЂљРЎРЉ Р С•Р В± РЎРЊРЎвЂљР С•Р С.
        push_debug_event(DebugEventKind::SessionRejected, sector_enum, 0, 0);
        return;
    }
    sector_size_bytes_ = kSectorBytesMin << sector_enum;
    file_length_       = get_u32(&cmd_[kStartFileLength]);
    telemetry_flags_   = cmd_[kStartTelemetry];
    readiness_         = Readiness::NotReady;
    // Р СџР С•Р В·Р С‘РЎвЂ Р С‘РЎРЏ РЎРѓРЎвЂљР В°Р Р†Р С‘РЎвЂљРЎРѓРЎРЏ РЎРѓРЎР‚Р В°Р В·РЎС“: Р С—Р С•Р С”Р В° Р С‘Р Т‘РЎвЂРЎвЂљ Р В·Р В°Р С–РЎР‚РЎС“Р В·Р С”Р В°, РЎвЂ¦Р С•РЎРѓРЎвЂљРЎС“ Р ВµРЎРѓРЎвЂљРЎРЉ РЎвЂЎРЎвЂљР С• Р С—Р С•Р С”Р В°Р В·Р В°РЎвЂљРЎРЉ.
    store_position(to_bcd8(0), to_bcd8(0), static_cast<uint8_t>(PlaybackState::Loading));
    rotate_session_counters();
    // Р СџР С•РЎР‚РЎРЏР Т‘Р С•Р С” Р В·Р В°Р С–РЎР‚РЎС“Р В·Р С”Р С‘ - Р Р† РЎРѓРЎвЂљР В°РЎР‚РЎв‚¬Р С‘РЎвЂ¦ Р В±Р С‘РЎвЂљР В°РЎвЂ¦: Р С—Р С• Р Р…Р ВµР СРЎС“ Р Р†Р С‘Р Т‘Р Р…Р С•, Р С”Р В°Р С”Р С•Р в„– РЎвЂ¦Р С•РЎРѓРЎвЂљ Р С–Р С•Р Р†Р С•РЎР‚Р С‘РЎвЂљ
    // (Р С—Р В»Р В°Р С–Р С‘Р Р… РЎв‚¬Р В»РЎвЂРЎвЂљ 0, Ugly Player 1). Р РЋР ВµР С”РЎвЂљР С•РЎР‚ Р Р…Р Вµ Р В±Р С•Р В»РЎРЉРЎв‚¬Р Вµ 1024 - 11 Р В±Р С‘РЎвЂљ.
    push_debug_event(DebugEventKind::SessionStart, telemetry_flags_, static_cast<uint16_t>(sector_size_bytes_ | ((cmd_[kStartLoadOrder] & 0x0fu) << 12)),
                     file_length_);
    // Р вЂњР С•РЎвЂљР С•Р Р†Р В° РЎРѓР ВµРЎРѓРЎРѓР С‘РЎРЏ РЎвЂљР С•Р В»РЎРЉР С”Р С• Р С—Р С• mark_session_ready.
    if (callbacks_.on_session_start) {
        callbacks_.on_session_start(callbacks_.user, sector_size_bytes_, file_length_, telemetry_flags_, cmd_[kStartLoadOrder]);
    }
}

SOUNDSINTH_HOT_PATH_ATTR("hp_store_position")
void HostProtocol::store_position(uint8_t minutes_bcd, uint8_t seconds_bcd, uint8_t state) {
    position_[0]      = minutes_bcd;
    position_[1]      = seconds_bcd;
    position_[2]      = state;
    telemetry_dirty_ |= kTelemetryPosition;
}

SOUNDSINTH_HOT_PATH_ATTR("hp_arm_next")
void HostProtocol::arm_next() {
    // Р СџР С•РЎР‚РЎРЏР Т‘Р С•Р С” Р С‘ Р ВµРЎРѓРЎвЂљРЎРЉ Р С—РЎР‚Р С‘Р С•РЎР‚Р С‘РЎвЂљР ВµРЎвЂљ: Р Т‘Р В°Р Р…Р Р…РЎвЂ№Р Вµ Р Р†Р В°Р В¶Р Р…Р ВµР Вµ РЎвЂљР ВµР В»Р ВµР СР ВµРЎвЂљРЎР‚Р С‘Р С‘. Р СњР С• Р С—Р С•РЎРѓР В»Р Вµ Р С•Р С”Р Р…Р В°
    // Р Т‘Р В°Р Р…Р Р…РЎвЂ№РЎвЂ¦ - Р Т‘Р С• kTelemetryPerWindow Р С”Р В°Р Т‘РЎР‚Р С•Р Р† РЎвЂљР ВµР В»Р ВµР СР ВµРЎвЂљРЎР‚Р С‘Р С‘: Р Т‘Р С•Р С–РЎР‚РЎС“Р В·Р С”Р В° Р С‘Р Т‘РЎвЂРЎвЂљ Р С•Р С”Р Р…Р В°Р СР С‘
    // Р С—Р С•Р Т‘РЎР‚РЎРЏР Т‘, Р С‘ Р В±Р ВµР В· РЎРЊРЎвЂљР С•Р С–Р С• VU Р С‘ РЎРѓР С—Р ВµР С”РЎвЂљРЎР‚ РЎвЂ¦Р С•РЎРѓРЎвЂљР В° РЎРѓРЎвЂљР С•РЎРЏРЎвЂљ Р Т‘Р С• Р ВµРЎвЂ Р С”Р С•Р Р…РЎвЂ Р В°. Р С™Р В°Р Т‘РЎР‚
    // РЎвЂљР ВµР В»Р ВµР СР ВµРЎвЂљРЎР‚Р С‘Р С‘ - Р Т‘Р ВµРЎРѓРЎРЏРЎвЂљР С”Р С‘ Р В±Р В°Р в„–РЎвЂљ Р С—РЎР‚Р С•РЎвЂљР С‘Р Р† Р С•Р С”Р Р…Р В° Р Р† kDataBufferBytes.
    if (has_queued_request_ && telemetry_credit_ != 0 && (telemetry_dirty_ & telemetry_flags_) != 0) {
        try_arm_telemetry();
        return;
    }
    if (has_queued_request_) {
        has_queued_request_ = false;
        telemetry_credit_   = kTelemetryPerWindow;

        uint8_t a[kReadArgBytes];
        put_u32(&a[kReadOffset], queued_offset_);
        put_u16(&a[kReadLength], queued_length_);
        put_u32(&a[kReadOffsetCopy], queued_offset_);
        put_u16(&a[kReadLengthCopy], queued_length_);

        request_offset_ = queued_offset_;
        request_length_ = queued_length_;
        data_pos_       = 0;
        awaiting_data_  = true;

        const bool fits = (file_length_ >= queued_offset_) && (file_length_ - queued_offset_ >= kDataBufferBytes);
        const bool fast = (sector_size_bytes_ != 0) && (queued_offset_ & (sector_size_bytes_ - 1u)) == 0 && (queued_length_ >= kFastReadMinBytes) && fits;
        arm(fast ? kStReadFast : kStReadSlow, a, sizeof(a));
        return;
    }

    if (readiness_ == Readiness::Ready) {
        readiness_ = Readiness::Announced;
        arm(kStSessionReady, nullptr, 0);
        return;
    }

        try_arm_telemetry();
}

void HostProtocol::try_arm_telemetry() {
    const uint8_t pending = telemetry_dirty_ & telemetry_flags_;
    if (pending == 0) return;

    uint8_t kind = telemetry_cursor_;
    if ((pending & kTelemetrySyncTick) != 0) {
        kind = kTelemetrySyncTickLsb;
    } else {
        auto next_kind = [](uint8_t k) { return k + 1u == kTelemetryKindCount ? uint8_t{0} : static_cast<uint8_t>(k + 1u); };
        while ((pending & (1u << kind)) == 0) {
            kind = next_kind(kind);
        }
        telemetry_cursor_ = next_kind(kind);
    }
    telemetry_dirty_ = static_cast<uint8_t>(telemetry_dirty_ & ~(1u << kind));
    // Р вЂРЎС“РЎвЂћР ВµРЎР‚ Р С‘ Р Т‘Р В»Р С‘Р Р…Р В° - Р Р…Р ВµР С—Р С•РЎРѓРЎР‚Р ВµР Т‘РЎРѓРЎвЂљР Р†Р ВµР Р…Р Р…РЎвЂ№Р СР С‘ Р В·Р Р…Р В°РЎвЂЎР ВµР Р…Р С‘РЎРЏР СР С‘ Р Р† Р С”Р С•Р Т‘Р Вµ: РЎвЂљР В°Р В±Р В»Р С‘РЎвЂ Р В° Р В»Р ВµР С–Р В»Р В° Р В±РЎвЂ№
    // Р Р† .rodata Р Р†Р С• РЎвЂћР В»Р ВµРЎв‚¬, Р В° РЎвЂћРЎС“Р Р…Р С”РЎвЂ Р С‘РЎРЏ - Р Р† SRAM.
    const uint8_t* payload = file_info_;
    uint8_t len            = sizeof(file_info_);
    switch (kind) {
        case kTelemetryPositionLsb:
            payload = position_;
            len     = sizeof(position_);
            break;
        case kTelemetryVuLsb:
            payload = vu_;
            len     = sizeof(vu_);
            break;
        case kTelemetrySpectrumLsb:
            payload = spectrum_;
            len     = sizeof(spectrum_);
            break;
        case kTelemetryPsramStatsLsb:
            payload = psram_;
            len     = sizeof(psram_);
            break;
        case kTelemetryEngineLoadLsb:
            payload = engine_load_;
            len     = sizeof(engine_load_);
            break;
        case kTelemetryTrackMetaLsb:
            arm_track_meta();
            return;
        case kTelemetrySyncTickLsb:
            payload = sync_tick_;
            len     = sizeof(sync_tick_);
            break;

        case kHcJpgData:
            jpg_rx_active_ = true;
            return;

                case kHcJpgConvert:
            jpg_rx_active_       = false;
            jpg_mode_            = cmd_[1];
            jpg_pan_x_           = static_cast<int16_t>(get_u16(&cmd_[2]));
            jpg_pan_y_           = static_cast<int16_t>(get_u16(&cmd_[4]));
            jpg_convert_pending_ = true;
            awaiting_ack_        = false;
            return;

                

        default: // kTelemetryFileInfoLsb
            break;
    }
    arm(static_cast<uint8_t>(kStFileInfo + kind), payload, len);
}

// Р вЂ™Р С• РЎвЂћР В»Р ВµРЎв‚¬Р Вµ: Р С”Р В°Р Т‘РЎР‚ Р СР ВµРЎвЂљР В°Р Т‘Р В°Р Р…Р Р…РЎвЂ№РЎвЂ¦ - Р Р…Р ВµРЎРѓР С”Р С•Р В»РЎРЉР С”Р С• РЎР‚Р В°Р В· Р Р…Р В° РЎвЂљРЎР‚Р ВµР С”, Р В° SRAM Р Р…Р В° РЎРѓРЎвЂЎР ВµРЎвЂљРЎС“.
SOUNDSINTH_NOINLINE void HostProtocol::arm_track_meta() {
    // 0x15 - Р Р†Р С—Р ВµРЎР‚РЎвЂР Т‘ Р СР ВµРЎвЂљР В°Р Т‘Р В°Р Р…Р Р…РЎвЂ№РЎвЂ¦: Р С—Р С• Р Р…Р ВµР СРЎС“ РЎвЂ¦Р С•РЎРѓРЎвЂљ РЎРѓРЎвЂљР С‘РЎР‚Р В°Р ВµРЎвЂљ Р С—РЎР‚Р ВµР В¶Р Р…Р С‘Р Вµ.
    if ((telemetry_dirty_ & telemetry_flags_ & kTelemetryFileInfo) != 0) {
        telemetry_dirty_ = static_cast<uint8_t>((telemetry_dirty_ & ~kTelemetryFileInfo) | kTelemetryTrackMeta);
        arm(kStFileInfo, file_info_, sizeof(file_info_));
        return;
    }
    uint8_t frame[kTrackMetaBytes] = {};
    // Р С™Р В°Р Т‘РЎР‚, Р С—Р С•Р С”Р В° РЎв‚¬Р В»Р С‘ Р СР ВµРЎвЂљР В°Р Т‘Р В°Р Р…Р Р…РЎвЂ№Р Вµ, РЎРѓР Т‘Р В°Р Р… Р С—Р С•РЎРѓР В»Р Вµ kMaxNak Р С—Р С•Р С—РЎвЂ№РЎвЂљР С•Р С”: Р С•РЎРѓРЎвЂљР В°РЎвЂљР С•Р С” Р Р…Р Вµ
    // РЎв‚¬Р В»РЎвЂРЎвЂљРЎРѓРЎРЏ, РЎвЂ¦Р С•РЎРѓРЎвЂљ Р В±Р ВµР В· Р В±Р С‘РЎвЂљР В° Р С—Р С•РЎРѓР В»Р ВµР Т‘Р Р…Р ВµР С–Р С• Р С”Р В°Р Т‘РЎР‚Р В° Р Р†Р С‘Р Т‘Р С‘РЎвЂљ, РЎвЂЎРЎвЂљР С• Р СР ВµРЎвЂљР В°Р Т‘Р В°Р Р…Р Р…РЎвЂ№Р Вµ Р Р…Р ВµР С—Р С•Р В»Р Р…РЎвЂ№Р Вµ.
    const bool gave_up = track_meta_frame_ != 0 && cnt_.nak_giveups != track_meta_giveups_;
    if (track_meta_fn_ == nullptr || gave_up || !track_meta_fn_(track_meta_user_, track_meta_frame_, frame)) {
        track_meta_fn_ = nullptr;
        return;
    }
    track_meta_giveups_ = cnt_.nak_giveups;
    if ((frame[0] & kTrackMetaLast) != 0) {
        track_meta_fn_ = nullptr;
    } else {
        ++track_meta_frame_;
        telemetry_dirty_ |= kTelemetryTrackMeta;
    }
    arm(kStTrackMeta, frame, sizeof(frame));
}

void HostProtocol::set_track_meta(TrackMetaFn fn, void* user) {
    track_meta_fn_    = fn;
    track_meta_user_  = user;
    track_meta_frame_ = 0;
    telemetry_dirty_  = static_cast<uint8_t>(fn != nullptr ? telemetry_dirty_ | kTelemetryTrackMeta : telemetry_dirty_ & ~kTelemetryTrackMeta);
}

// --- Р Р€Р С—РЎР‚Р В°Р Р†Р В»Р ВµР Р…Р С‘Р Вµ Р С‘Р В·Р Р†Р Р…Р Вµ ---

SOUNDSINTH_HOT_PATH_ATTR("hp_request_file_chunk")
void HostProtocol::request_file_chunk(uint32_t offset, uint16_t length) {
    received_           = false; // Р С•Р С”Р Р…Р С• Р С—РЎР‚Р С•РЎв‚¬Р В»Р С•Р С–Р С• Р В·Р В°Р С—РЎР‚Р С•РЎРѓР В° Р В±Р С•Р В»РЎРЉРЎв‚¬Р Вµ Р Р…Р Вµ Р С•РЎвЂљР Т‘Р В°РЎвЂРЎвЂљРЎРѓРЎРЏ
    has_queued_request_ = true;
    queued_offset_      = offset;
    queued_length_      = length;
}

// Р В Р В°Р В· Р Р…Р В° РЎРѓР ВµРЎРѓРЎРѓР С‘РЎР‹, Р В·Р С•Р Р†РЎС“РЎвЂљ Р С‘Р В· РЎвЂћР В»Р ВµРЎв‚¬Р В°.
void HostProtocol::mark_session_ready() {
    readiness_ = Readiness::Ready;
    push_debug_event(DebugEventKind::SessionReady, 0, 0, 0);
}

HostProtocol::StateSnapshot HostProtocol::state_snapshot() const {
    StateSnapshot s;
    s.armed_code       = armed_code_;
    s.awaiting_ack     = awaiting_ack_;
    s.readiness        = static_cast<uint8_t>(readiness_);
    s.queued_request   = has_queued_request_;
    s.awaiting_data    = awaiting_data_;
    s.telemetry_dirty  = telemetry_dirty_;
    s.data_pos         = data_pos_;
    s.cmd_overruns     = cmd_overruns_;
    s.unknown_commands = cnt_.unknown;
    s.data_short       = cnt_.data_short;
    s.short_done       = cnt_.short_done;
    return s;
}

void HostProtocol::set_file_info(uint8_t minutes, uint8_t seconds, uint16_t num_samples, uint16_t num_patterns, uint16_t num_instruments) {
    // Р СњР ВµР С‘Р В·Р Р†Р ВµРЎРѓРЎвЂљР Р…Р С•Р Вµ Р Р†РЎР‚Р ВµР СРЎРЏ Р С‘Р Т‘РЎвЂРЎвЂљ Р С”Р В°Р С” Р ВµРЎРѓРЎвЂљРЎРЉ: 0xFF - Р Р…Р Вµ BCD Р Р…Р С‘ Р Р† Р С•Р Т‘Р Р…Р С•Р в„– РЎвЂљР ВµРЎвЂљРЎР‚Р В°Р Т‘Р Вµ, РЎРѓ
    // Р Р…Р В°РЎРѓРЎвЂљР С•РЎРЏРЎвЂ°Р С‘Р С Р В·Р Р…Р В°РЎвЂЎР ВµР Р…Р С‘Р ВµР С Р Р…Р Вµ РЎРѓР С—РЎС“РЎвЂљР В°РЎвЂљРЎРЉ.
    const bool unknown = minutes == kTimeUnknown;
    file_info_[0]      = unknown ? kTimeUnknown : to_bcd8(minutes);
    file_info_[1]      = unknown ? kTimeUnknown : to_bcd8(seconds);
    put_u16(&file_info_[2], num_samples);
    put_u16(&file_info_[4], num_patterns);
    put_u16(&file_info_[6], num_instruments);
    // Р вЂР ВµР В· РЎРѓРЎР‚Р В°Р Р†Р Р…Р ВµР Р…Р С‘РЎРЏ: reset() Р В·Р Р…Р В°РЎвЂЎР ВµР Р…Р С‘РЎРЏ Р Р…Р Вµ РЎРѓРЎвЂљР С‘РЎР‚Р В°Р ВµРЎвЂљ, Р С‘ Р Р†РЎвЂљР С•РЎР‚Р С•Р в„– РЎвЂљРЎР‚Р ВµР С” РЎРѓ РЎвЂљР С•Р в„– Р В¶Р Вµ
    // Р Т‘Р В»Р С‘РЎвЂљР ВµР В»РЎРЉР Р…Р С•РЎРѓРЎвЂљРЎРЉРЎР‹ Р С‘ РЎРѓРЎвЂЎРЎвЂРЎвЂљРЎвЂЎР С‘Р С”Р В°Р СР С‘ Р С•РЎРѓРЎвЂљР В°Р В»РЎРѓРЎРЏ Р В±РЎвЂ№ Р В±Р ВµР В· file_info.
    telemetry_dirty_ |= kTelemetryFileInfo;
    // Р СњР С•Р Р†РЎвЂ№Р в„– РЎвЂљРЎР‚Р ВµР С”: Р Р…Р ВµР Т‘Р С•РЎРѓР В»Р В°Р Р…Р Р…РЎвЂ№Р Вµ Р СР ВµРЎвЂљР В°Р Т‘Р В°Р Р…Р Р…РЎвЂ№Р Вµ Р С—РЎР‚Р С•РЎв‚¬Р В»Р С•Р С–Р С• Р В±РЎР‚Р С•РЎРѓР В°РЎР‹РЎвЂљРЎРѓРЎРЏ.
    set_track_meta(nullptr, nullptr);
}

void HostProtocol::set_position(uint8_t minutes, uint8_t seconds, PlaybackState state, uint8_t flags) {
    const uint8_t m  = to_bcd8(minutes);
    const uint8_t s  = to_bcd8(seconds);
    const uint8_t st = static_cast<uint8_t>((static_cast<uint8_t>(state) & kStateMask) | flags);
    if (position_[0] == m && position_[1] == s && position_[2] == st) return;
    store_position(m, s, st);
}

// Р вЂ™ SRAM: РЎвЂ Р С‘Р С”Р В» Core1 Р В·Р С•Р Р†РЎвЂРЎвЂљ Р Р…Р В° Р С”Р В°Р В¶Р Т‘Р С•Р С Р С•Р В±Р С•РЎР‚Р С•РЎвЂљР Вµ, Р С‘Р В· РЎвЂћР В»Р ВµРЎв‚¬Р В° РЎРѓРЎвЂљРЎР‚Р С•Р С”Р В° Р Р†РЎвЂ№РЎвЂљР ВµРЎРѓР Р…РЎРЏР В»Р В° Р В±РЎвЂ№ Р С‘Р В·
// Р С”РЎРЊРЎв‚¬Р В° XIP Р С”Р С•Р Т‘ Р В·Р Р†РЎС“Р С”Р В°.
SOUNDSINTH_HOT_PATH_ATTR("take_transport")
TransportOp HostProtocol::take_transport_request() {
    const TransportOp op = transport_request_;
    transport_request_   = TransportOp::None;
    return op;
}

ConfigExit HostProtocol::take_config_exit() {
    const ConfigExit op  = config_exit_request_;
    config_exit_request_ = ConfigExit::None;
    return op;
}

void HostProtocol::update_kind(uint8_t* dst, const uint8_t* next, uint8_t n, uint8_t bit) {
    if (std::memcmp(dst, next, n) == 0) return;
    std::memcpy(dst, next, n);
    telemetry_dirty_ |= bit;
}

void HostProtocol::set_vu(uint8_t left, uint8_t right) {
    const uint8_t next[] = {left, right};
    update_kind(vu_, next, sizeof(vu_), kTelemetryVu);
}

void HostProtocol::set_spectrum(const uint8_t bands16[16]) {
    update_kind(spectrum_, bands16, sizeof(spectrum_), kTelemetrySpectrum);
}

void HostProtocol::set_psram_stats(uint16_t total_samples, uint16_t queued, uint16_t loaded) {
    uint8_t next[6];
    put_u16(&next[0], total_samples);
    put_u16(&next[2], queued);
    put_u16(&next[4], loaded);
    update_kind(psram_, next, sizeof(psram_), kTelemetryPsramStats);
    // Р СћРЎР‚Р ВµР С” Р В±Р ВµР В· РЎРѓРЎРЊР СР С—Р В»Р С•Р Р† РЎв‚¬Р В»РЎвЂРЎвЂљ Р С”Р В°Р Т‘РЎР‚ Р С‘ Р С—РЎР‚Р С‘ Р С—РЎР‚Р ВµР В¶Р Р…Р С‘РЎвЂ¦ Р Р…РЎС“Р В»РЎРЏРЎвЂ¦: Р В±Р ВµР В· Р С”Р В°Р Т‘РЎР‚Р В° РЎвЂ¦Р С•РЎРѓРЎвЂљ Р Т‘Р ВµРЎР‚Р В¶Р С‘РЎвЂљ
    // РЎРѓРЎвЂљРЎР‚Р С•Р С”РЎС“ Р В·Р В°Р С–РЎР‚РЎС“Р В·Р С”Р С‘.
    if (total_samples == 0) telemetry_dirty_ |= kTelemetryPsramStats;
}

void HostProtocol::set_engine_load(uint8_t typical_voices, uint8_t peak_voices, uint8_t cpu_percent, uint8_t cull_level) {
    const uint8_t next[] = {typical_voices, peak_voices, cpu_percent, cull_level};
    update_kind(engine_load_, next, sizeof(engine_load_), kTelemetryEngineLoad);
}

void HostProtocol::set_sync_tick(uint16_t mp3_frame) {
    uint8_t next[2];
    put_u16(&next[0], mp3_frame);
    update_kind(sync_tick_, next, sizeof(sync_tick_), kTelemetrySyncTick);
}

bool HostProtocol::take_local_mp3(uint8_t& owner, uint32_t& start_cluster, uint32_t& mp3_offset) {
    if (!has_local_mp3_) return false;
    has_local_mp3_ = false;
    owner          = local_owner_;
    start_cluster  = local_cluster_;
    mp3_offset     = local_offset_;
    return true;
}

// --- Р вЂќР С‘Р В°Р С–Р Р…Р С•РЎРѓРЎвЂљР С‘Р С”Р В° ---

// Р вЂ™Р С• РЎвЂћР В»Р ВµРЎв‚¬Р Вµ: РЎР‚Р В°Р В· Р Р…Р В° РЎРѓР ВµРЎРѓРЎРѓР С‘РЎР‹, Р В° Р С”Р С•Р С—Р С‘Р С‘ РЎРѓРЎвЂЎРЎвЂРЎвЂљРЎвЂЎР С‘Р С”Р С•Р Р† Р Р† start_session РЎР‚Р В°Р В·Р Т‘РЎС“Р Р†Р В°Р В»Р С‘
// Р В±РЎвЂ№ SRAM.
SOUNDSINTH_NOINLINE void HostProtocol::rotate_session_counters() {
    prev_session_ = session_counters();
    session_base_ = cnt_;
}

HostProtocol::Counters HostProtocol::session_counters() const {
    const Counters& b = session_base_;
    Counters d;
    d.naks          = cnt_.naks - b.naks;
    d.nak_giveups   = cnt_.nak_giveups - b.nak_giveups;
    d.data_overflow = cnt_.data_overflow - b.data_overflow;
    d.done_overflow = cnt_.done_overflow - b.done_overflow;
    d.arg_overflow  = cnt_.arg_overflow - b.arg_overflow;
    d.events_lost   = cnt_.events_lost - b.events_lost;
    d.unknown       = cnt_.unknown - b.unknown;
    d.data_short    = cnt_.data_short - b.data_short;
    d.short_done    = cnt_.short_done - b.short_done;
    return d;
}

// Р СњР Вµ Р Р†РЎРѓРЎвЂљРЎР‚Р В°Р С‘Р Р†Р В°Р ВµРЎвЂљРЎРѓРЎРЏ: Р СР ВµРЎРѓРЎвЂљР В° Р Р†РЎвЂ№Р В·Р С•Р Р†Р В° РЎР‚Р ВµР Т‘Р С”Р С‘Р Вµ, Р С”Р С•Р С—Р С‘Р С‘ РЎР‚Р В°Р В·Р Т‘РЎС“Р Р†Р В°Р В»Р С‘ Р В±РЎвЂ№ SRAM.
SOUNDSINTH_NOINLINE SOUNDSINTH_HOT_PATH_ATTR("hp_push_debug_event")
void HostProtocol::push_debug_event(DebugEventKind kind, uint8_t arg0, uint16_t arg1, uint32_t arg2) {
    const uint8_t head = debug_head_;
    const uint8_t next = static_cast<uint8_t>(head + 1);
    if (static_cast<uint8_t>(next - debug_tail_) > kDebugEventCapacity) {
        ++cnt_.events_lost; // Р С—Р ВµРЎР‚Р ВµР С—Р С•Р В»Р Р…Р ВµР Р…Р С‘Р Вµ: Р Р…Р С•Р Р†Р С•Р Вµ РЎРѓР С•Р В±РЎвЂ№РЎвЂљР С‘Р Вµ РЎвЂљР ВµРЎР‚РЎРЏР ВµРЎвЂљРЎРѓРЎРЏ
        return;
    }
    debug_events_[head % kDebugEventCapacity] = DebugEvent{kind, arg0, arg1, arg2};
    debug_head_                               = next;
}

bool HostProtocol::try_pop_debug_event(DebugEvent& out) {
    if (debug_tail_ == debug_head_) return false;
    out         = debug_events_[debug_tail_ % kDebugEventCapacity];
    debug_tail_ = static_cast<uint8_t>(debug_tail_ + 1);
    return true;
}


uint8_t HostProtocol::jpg_tx_next_byte() {
    if (!jpg_tx_active_ || jpg_psram_base_ == nullptr) return 0u;
    ++jpg_tx_pos_;
    if (jpg_tx_pos_ >= jpg::kPacketTotalBytes) {
        jpg_tx_active_ = false;
        return 0u;
    }
    return jpg_psram_base_[jpg::kPsramOutOffset + jpg_tx_pos_];
}


} // namespace machine::protocol

namespace machine::protocol { bool HostProtocol::take_local_jpg(uint32_t& c, uint32_t& s){ if(!jpg_local_pending_)return false; jpg_local_pending_=false; c=jpg_local_clust_; s=jpg_local_size_; return true; } void HostProtocol::finish_local_jpg(bool ok, bool nb){ if(ok){ jpg_tx_pos_=0; jpg_tx_active_=true; uint8_t fb=jpg_psram_base_?jpg_psram_base_[jpg::kPsramOutOffset]:0; if(jpg_dat_fn_)jpg_dat_fn_(0x67,fb); arm(kStJpgReady,nullptr,0); }else if(nb){ jpg_tx_active_=false; arm(kStJpgNeedBus,nullptr,0); }else{ jpg_tx_active_=false; arm(jpg::last_error_code(),nullptr,0); } } }
