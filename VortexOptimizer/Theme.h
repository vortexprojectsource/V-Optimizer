#pragma once
#include <windows.h>
#include <d2d1.h>
#include <d2d1helper.h>
#include <algorithm>

namespace VortexTheme {
    // Elegant, sophisticated dark mode palette (Modern Linear / Raycast style)
    constexpr UINT32 BackgroundHex       = 0x0C0C0E; // Clean deep obsidian
    constexpr UINT32 SurfaceHex          = 0x121216; // Sidebar / Card surface
    constexpr UINT32 CardBgHex           = 0x16161B; // Elevated card surface
    constexpr UINT32 TopBarHex           = 0x0F0F12; // Sleek header
    constexpr UINT32 LogPanelHex         = 0x0E0E11; // Right console
    constexpr UINT32 InputBgHex          = 0x16161B; // Dark input box
    constexpr UINT32 BorderHex           = 0x222228; // Subtle 1px boundary
    constexpr UINT32 BorderHoverHex      = 0x32323C; // Border highlight
    constexpr UINT32 BorderFocusedHex    = 0x8B5CF6; // Focus purple
    constexpr UINT32 AccentPurpleHex     = 0x8B5CF6; // Modern vibrant violet
    constexpr UINT32 AccentPurpleDarkHex = 0x7C3AED; // Solid button purple
    constexpr UINT32 AccentPurpleHover   = 0x9333EA; // Button hover purple
    constexpr UINT32 TextPrimaryHex      = 0xF4F4F6; // Pure bright text
    constexpr UINT32 TextSecondaryHex    = 0xA1A1AA; // Subtle secondary text
    constexpr UINT32 TextMutedHex        = 0x666672; // Category headers
    constexpr UINT32 StatusGreenHex      = 0x22C55E; // Clean online indicator
    constexpr UINT32 CloseRedHoverHex    = 0xE81123; // Standard sleek Windows close red

    inline D2D1_COLOR_F Color(UINT32 hex, float alpha = 1.0f) {
        float r = ((hex >> 16) & 0xFF) / 255.0f;
        float g = ((hex >> 8) & 0xFF) / 255.0f;
        float b = (hex & 0xFF) / 255.0f;
        return D2D1::ColorF(r * alpha, g * alpha, b * alpha, alpha);
    }

    inline UINT32 LerpColor(UINT32 c1, UINT32 c2, float t) {
        t = std::clamp(t, 0.0f, 1.0f);
        int r1 = (c1 >> 16) & 0xFF, g1 = (c1 >> 8) & 0xFF, b1 = c1 & 0xFF;
        int r2 = (c2 >> 16) & 0xFF, g2 = (c2 >> 8) & 0xFF, b2 = c2 & 0xFF;
        int r = static_cast<int>(r1 + (r2 - r1) * t);
        int g = static_cast<int>(g1 + (g2 - g1) * t);
        int b = static_cast<int>(b1 + (b2 - b1) * t);
        return (r << 16) | (g << 8) | b;
    }
}
