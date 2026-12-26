// Copyright 2026 AzaharVR contributors
// Licensed under GPLv3 or any later version
// Refer to the license.txt file included.

// Which scenery a light gun game has around the screen (Common::AltCore::PlaySpace), by its file's
// name: "Duck Hunt (World)", "Super Mario Bros. + Duck Hunt", "mad_dog_ii". Pure: unit tested.

#pragma once

#include <array>
#include <string>
#include <string_view>
#include <utility>

#include "common/alt_core_types.h"

namespace FrameCores {

inline Common::AltCore::PlaySpace PlaySpaceOf(std::string_view name) {
    using Common::AltCore::PlaySpace;
    std::string plain; // letters and digits only, lower case
    for (const char c : name) {
        if (c >= 'A' && c <= 'Z') {
            plain += static_cast<char>(c - 'A' + 'a');
        } else if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9')) {
            plain += c;
        }
    }
    static constexpr std::array<std::pair<std::string_view, PlaySpace>, 13> kGames{{
        {"duckhunt", PlaySpace::DuckHunt},
        {"wildgunman", PlaySpace::OldWest},
        {"maddog", PlaySpace::OldWest}, // Mad Dog McCree, and II
        {"lethalenforcersii", PlaySpace::OldWest},
        {"lethalenforcers2", PlaySpace::OldWest},
        {"tinstar", PlaySpace::OldWest},
        {"t2thearcade", PlaySpace::FutureWar},
        {"t2arcade", PlaySpace::FutureWar},
        {"terminator2thearcade", PlaySpace::FutureWar}, // not the platform game, Judgment Day
        {"term2", PlaySpace::FutureWar},                // the arcade's zip
        {"xzone", PlaySpace::Space},
        {"totheearth", PlaySpace::Space},
        {"spacegun", PlaySpace::Space},
    }};
    for (const auto& [part, space] : kGames) {
        if (plain.find(part) != std::string::npos) {
            return space;
        }
    }
    return PlaySpace::None;
}

} // namespace FrameCores
