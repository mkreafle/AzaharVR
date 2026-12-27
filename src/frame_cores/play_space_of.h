// Copyright 2026 AzaharVR contributors
// Licensed under GPLv3 or any later version
// Refer to the license.txt file included.

// Which scenery a light gun game has around the screen (Common::AltCore::PlaySpace), by its file's
// name: "Duck Hunt (World)", "Super Mario Bros. + Duck Hunt", "mad_dog_ii"; and whether it draws a
// sight of its own. Pure: unit tested.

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
    static constexpr std::array<std::pair<std::string_view, PlaySpace>, 29> kGames{{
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
        {"battleclash", PlaySpace::FutureWar},
        {"metalcombat", PlaySpace::FutureWar},
        {"bazookablitzkrieg", PlaySpace::FutureWar},
        {"hogansalley", PlaySpace::City},
        {"lethalen", PlaySpace::City}, // the first one, and the arcade's zip; II is above
        {"crimepatrol", PlaySpace::City},
        {"whoshotjohnny", PlaySpace::City},
        {"gumshoe", PlaySpace::City},
        {"snatcher", PlaySpace::City},
        {"corpsekiller", PlaySpace::Zombies},
        {"zombraid", PlaySpace::Zombies},
        {"zombieraid", PlaySpace::Zombies},
        {"ptblank", PlaySpace::Fair},
        {"pointblank", PlaySpace::Fair},
        {"barkerbill", PlaySpace::Fair},
        {"shootingrange", PlaySpace::Fair},
    }};
    for (const auto& [part, space] : kGames) {
        if (plain.find(part) != std::string::npos) {
            return space;
        }
    }
    return PlaySpace::None;
}

/// The game draws a sight that follows the gun without a shot, so Laser Line starts off in it. By
/// the arcade zip's name, measured: two runs that differ only in the aim, the added crosshair of
/// MAME 2003-Plus off. Not those that move it only with a shot (the Super Scope's games).
inline bool HasOwnSight(std::string_view name) {
    static constexpr std::array<std::string_view, 11> kArcade{
        "alien3",  "dragngun", "gdfs", "gunbustr", "jpark", "luckywld",
        "opwolf3", "opwolf3u", "revx", "sgunner2", "term2"};
    for (const std::string_view zip : kArcade) {
        if (name == zip) {
            return true;
        }
    }
    return name.starts_with("Corpse Killer");
}

/// The arcade cabinet has a pedal beside its gun (the core's AUX_A, BtnB), by the zip's name.
inline bool HasGunPedal(std::string_view name) {
    return name == "timecris" || name == "timecrisa" || name == "timecrisj";
}

} // namespace FrameCores
