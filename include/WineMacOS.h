// WineMacOS.h - macOS kernel access for Windows code running under Wine on macOS
//
// SPDX-FileCopyrightText: 2026 Ostap Brehin <osbre/at/protonmail.com>
// SPDX-License-Identifier: GPL-2.0-or-later

#ifndef LMMS_WINE_MACOS_H
#define LMMS_WINE_MACOS_H

// Wine on macOS doesn't intercept syscalls, letting 64-bit Windows code call them directly.

#include <cstdint>

namespace lmms::wine_macos {

//! Makes the calling thread real-time for the given audio period, or else gives it Wine's highest priority
void setCurrentThreadRealtime(std::uint32_t periodNs) noexcept;

} // namespace lmms::wine_macos

#endif // LMMS_WINE_MACOS_H
