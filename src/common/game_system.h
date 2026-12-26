// Copyright 2026 AzaharVR contributors
// Licensed under GPLv3 or any later version
// Refer to the license.txt file included.

#pragma once

namespace Common {

/// What the game lists call a game's system (a DSi game is a DS game there).
enum class GameSystem { N3DS, DS, GBA, GB, GBC, NES, Genesis, SegaCD, Arcade, SNES };

/// The systems the lists can be narrowed to; Game Boy covers Game Boy Color too. The light gun games
/// are a switch of their own, beside it.
enum class SystemFilter { All = 0, N3DS, DS, GBA, GB, NES, SNES, Genesis, SegaCD, Arcade };
inline constexpr int kSystemFilters = 10;

/// Whether a game of `system` shows under `filter`.
constexpr bool FilterMatches(SystemFilter filter, GameSystem system) {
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
    case SystemFilter::SNES:
        return system == GameSystem::SNES;
    case SystemFilter::Genesis:
        return system == GameSystem::Genesis;
    case SystemFilter::SegaCD:
        return system == GameSystem::SegaCD;
    case SystemFilter::Arcade:
        return system == GameSystem::Arcade;
    default:
        return true;
    }
}

} // namespace Common
