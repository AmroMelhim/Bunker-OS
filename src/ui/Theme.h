#pragma once

#include <stdint.h>

namespace theme {

constexpr uint16_t rgb(uint32_t hex)
{
    return static_cast<uint16_t>(((hex >> 8) & 0xF800) | ((hex >> 5) & 0x07E0) |
                                 ((hex >> 3) & 0x001F));
}

constexpr uint16_t kBackground = rgb(0x000000);
constexpr uint16_t kDeepBlack = rgb(0x090909);
constexpr uint16_t kPanel = rgb(0x242424);
constexpr uint16_t kPanelAlt = rgb(0x292929);
constexpr uint16_t kOrange = rgb(0xF58B32);
constexpr uint16_t kSelection = rgb(0x39291E);
constexpr uint16_t kText = rgb(0xEEEEEE);
constexpr uint16_t kTextDim = rgb(0xAAAAAA);
constexpr uint16_t kTextMuted = rgb(0x777777);
constexpr uint16_t kBorder = rgb(0x383838);
constexpr uint16_t kRed = rgb(0xE04038);
constexpr uint16_t kGreen = rgb(0x5DB560);

constexpr int kWidth = 320;
constexpr int kHeight = 170;
constexpr int kBarHeight = 22;  // Status bar and footer
constexpr int kContentTop = kBarHeight;
constexpr int kContentBottom = kHeight - kBarHeight;

}  // namespace theme
