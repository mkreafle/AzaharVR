// Copyright 2026 AzaharVR contributors
// Licensed under GPLv3 or any later version
// Refer to the license.txt file included.

#pragma once

namespace Common {

/// What the game lists call a game's system (a DSi game is a DS game there).
enum class GameSystem { N3DS, DS, GBA, GB, GBC, NES, Genesis, SegaCD, Arcade };

/// The lists' filter choices; Game Boy covers Game Boy Color too,
/// Genesis the Sega CD, and Light Gun the light gun games of every system.
enum class SystemFilter { All = 0, N3DS, DS, GBA, GB, NES, Genesis, LightGun };
inline constexpr int kSystemFilters = 8;

/// Whether a game of `system` (`light_gun`: that uses a light gun) shows under `filter`.
constexpr bool FilterMatches(SystemFilter filter, GameSystem system, bool light_gun = false) {
    switch (filter) {
    case SystemFilter::N3DS:
        return system == GameSystem::N3DS;
    case SystemFilter::DS:
        return system == GameSystem::DS;
    case SystemFilter::GBA:
        return system == GameSystem::GBA;
    case SystemFilter::GB:
        return system == GameSystem::GB || system == GameSystem::GBC;
    case SystemFilter::NES:
        return system == GameSystem::NES;
    case SystemFilter::Genesis:
        return system == GameSystem::Genesis || system == GameSystem::SegaCD;
    case SystemFilter::LightGun:
        return light_gun;
    default:
        return true;
    }
}

} // namespace Common
