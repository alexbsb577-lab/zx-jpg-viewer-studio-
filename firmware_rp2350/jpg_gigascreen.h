#pragma once
#include <cstdint>

namespace machine::protocol::jpg {

// Карта 8 МБ PSRAM (0x000000 .. 0x7FFFFF):
// 0x080000 .. 0x17FFFF (1 МБ)   - сжатый JPG файл (до 1 МБ)
// 0x180000 .. 0x77FFFF (6 МБ)   - распакованный RGB буфер (до ~1600x1280)
// 0x780000 .. 0x7CFFFF (320 КБ) - рабочие структуры декодера и палитра
// 0x7D0000 .. 0x7D47FF (18 КБ)  - готовый пакет 8x2 Gigascreen (18 432 Б)
inline constexpr uint32_t kPsramRawOffset   = 0x0D0000u;
inline constexpr uint32_t kPsramRawMaxBytes = 1024u * 1024u;
inline constexpr uint32_t kPsramRgbOffset   = 0x1D0000u;
inline constexpr uint32_t kPsramRgbMaxBytes = 0x1A0000u;
inline constexpr uint32_t kPsramWorkOffset  = 0x090000u;
inline constexpr uint32_t kPsramOutOffset   = 0x080000u;

inline constexpr uint32_t kScreenW          = 256u;
inline constexpr uint32_t kScreenH          = 192u;
inline constexpr uint32_t kFramePixelsBytes = 6144u;
inline constexpr uint32_t kFrameAttrsBytes  = 768u;
inline constexpr uint32_t kFrameTotalBytes  = 6912u;
inline constexpr uint32_t kPacketTotalBytes = 13824u;
inline constexpr uint32_t kTotalChunks256   = 54u;

struct ConvertParams {
    uint8_t mode  = 0;
    int16_t pan_x = 0;
    int16_t pan_y = 0;
};

uint8_t last_error_code();
bool process_jpeg(uint8_t* psram_base, uint32_t raw_size, bool force_decode, const ConvertParams& params);
bool load_local_jpg_from_fat(uint8_t* psram_base, uint32_t start_cluster, uint32_t file_size, const ConvertParams& params, bool& need_bus_out);

} // namespace machine::protocol::jpg
