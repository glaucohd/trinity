#pragma once

#include <citro2d.h>

// Blue indigo, near the shell of the handheld. The owner's choice over the slate of the visual kit.
namespace trinity::theme {

constexpr u32 rgb(u32 hex) { return C2D_Color32((hex >> 16) & 0xFF, (hex >> 8) & 0xFF, hex & 0xFF, 0xFF); }

constexpr u32 kBackground = rgb(0x1E2244);
constexpr u32 kBand = rgb(0x2A2F5E);  // header, and quiet surfaces
constexpr u32 kSelected = rgb(0x3E4691);
constexpr u32 kDivider = rgb(0x464D88);
constexpr u32 kText = rgb(0xE3E6F6);
constexpr u32 kTextSecondary = rgb(0xB2B8DD);
constexpr u32 kAccent = rgb(0x9BA8F2);
constexpr u32 kOnAccent = rgb(0x171A38);
constexpr u32 kWarning = rgb(0xD9AD6B);
constexpr u32 kDanger = rgb(0xC93A45);  // only for what cannot be undone, under white
constexpr u32 kOnDanger = rgb(0xFFFFFF);

}  // namespace trinity::theme
