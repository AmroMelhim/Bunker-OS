#pragma once

#include <stdint.h>

namespace theme {

constexpr uint16_t rgb(uint32_t hex)
{
    return static_cast<uint16_t>(((hex >> 8) & 0xF800) | ((hex >> 5) & 0x07E0) |
                                 ((hex >> 3) & 0x001F));
}

// Saturated orange on black, to match the printed case. Everything else is a shade of it.
constexpr uint16_t kBackground = rgb(0x000000);
constexpr uint16_t kDeepBlack = rgb(0x080300);
constexpr uint16_t kOrange = rgb(0xFF5A00);
constexpr uint16_t kAmber = rgb(0xFFA040);     // Highlights on the orange
constexpr uint16_t kPanel = rgb(0x2A0E00);
constexpr uint16_t kPanelAlt = rgb(0x421800);
constexpr uint16_t kSelection = rgb(0x5C2000);
constexpr uint16_t kBorder = rgb(0x6A2600);
constexpr uint16_t kText = rgb(0xFFE2C8);
constexpr uint16_t kTextDim = rgb(0xF08038);
constexpr uint16_t kTextMuted = rgb(0xA04A10);
constexpr uint16_t kRed = rgb(0xE8102C);
constexpr uint16_t kGreen = rgb(0x5DB560);

// alpha 0 gives under, 1 gives over
inline uint16_t mix(uint16_t over, uint16_t under, float alpha)
{
    const int a = static_cast<int>(alpha * 32.0f);
    const int r = ((over >> 11) * a + (under >> 11) * (32 - a)) >> 5;
    const int g = (((over >> 5) & 63) * a + ((under >> 5) & 63) * (32 - a)) >> 5;
    const int b = ((over & 31) * a + (under & 31) * (32 - a)) >> 5;
    return static_cast<uint16_t>((r << 11) | (g << 5) | b);
}

constexpr int kWidth = 320;
constexpr int kHeight = 170;
constexpr int kBarHeight = 22;  // Status bar, only in the menu and the settings

}  // namespace theme
