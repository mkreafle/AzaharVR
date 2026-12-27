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

/// Only for games with a light gun: one that is not known waits in the theater's lobby.
inline Common::AltCore::PlaySpace PlaySpaceOf(std::string_view name) {
    using Common::AltCore::PlaySpace;
    using List = std::pair<std::string_view, PlaySpace>;
    // An arcade game's zip has a short name, and its other versions begin with it: "opwolf3u"
    static constexpr std::array kZips = std::to_array<List>({
        {"pc_duckh", PlaySpace::DuckHunt}, {"claypign", PlaySpace::DuckHunt},
        {"pc_wgnmn", PlaySpace::OldWest},  {"le2", PlaySpace::OldWest},
        {"cheyenne", PlaySpace::OldWest},  {"showdown", PlaySpace::OldWest},
        {"crossbow", PlaySpace::OldWest}, // it begins in a desert
        {"term2", PlaySpace::FutureWar},   {"sgunner", PlaySpace::FutureWar},
        {"gdfs", PlaySpace::FutureWar},    {"nstocker", PlaySpace::FutureWar},
        {"spacegun", PlaySpace::Space},    {"pc_hgaly", PlaySpace::City},
        {"hogalley", PlaySpace::City},     {"vsgshoe", PlaySpace::City},
        {"lethalen", PlaySpace::City},     {"gunbustr", PlaySpace::City},
        {"golgo13", PlaySpace::City},      {"lockload", PlaySpace::City},
        {"luckywld", PlaySpace::City},     {"nycaptor", PlaySpace::City},
        {"policetr", PlaySpace::City},     {"undrfir", PlaySpace::City},
        {"cyclshtg", PlaySpace::City},     {"tshoot", PlaySpace::City},
        {"zombraid", PlaySpace::Zombies},  {"bbusters", PlaySpace::Zombies},
        {"chiller", PlaySpace::Zombies},   {"cryptklr", PlaySpace::Zombies},
        {"lghost", PlaySpace::Zombies},    {"whodunit", PlaySpace::Zombies},
        {"dragngun", PlaySpace::Zombies},  {"ptblank", PlaySpace::Fair},
        {"carnevil", PlaySpace::Fair},     {"bang", PlaySpace::Fair},
        {"greatgun", PlaySpace::Fair},     {"hitnmiss", PlaySpace::Fair},
        {"lethalj", PlaySpace::Fair},      {"oneshot", PlaySpace::Fair},
        {"sshooter", PlaySpace::Fair},     {"targeth", PlaySpace::Fair},
        {"tickee", PlaySpace::Fair},       {"zeropnt", PlaySpace::Fair},
        {"alien3", PlaySpace::Hangar},     {"area51", PlaySpace::Hangar},
        {"a51mxr3k", PlaySpace::Hangar},   {"revx", PlaySpace::Concert},
        {"opwolf", PlaySpace::Jungle},     {"othunder", PlaySpace::Jungle},
        {"mechatt", PlaySpace::Jungle},    {"loffire", PlaySpace::Jungle},
        {"maxforce", PlaySpace::Jungle},   {"combat", PlaySpace::Jungle},
        {"jpark", PlaySpace::Jungle},
    });
    // The others by a part of their title
    static constexpr std::array kTitles = std::to_array<List>({
        {"duckhunt", PlaySpace::DuckHunt},
        {"babyboomer", PlaySpace::DuckHunt},
        {"yoshissafari", PlaySpace::DuckHunt},
        {"wildgunman", PlaySpace::OldWest},
        {"maddog", PlaySpace::OldWest}, // Mad Dog McCree, and II
        {"lethalenforcersii", PlaySpace::OldWest},
        {"lethalenforcers2", PlaySpace::OldWest},
        {"tinstar", PlaySpace::OldWest},
        {"loneranger", PlaySpace::OldWest},
        {"t2thearcade", PlaySpace::FutureWar},
        {"t2arcade", PlaySpace::FutureWar},
        {"terminator2thearcade", PlaySpace::FutureWar}, // not the platform game, Judgment Day
        {"battleclash", PlaySpace::FutureWar},
        {"metalcombat", PlaySpace::FutureWar},
        {"bazookablitzkrieg", PlaySpace::FutureWar},
        {"bodycount", PlaySpace::FutureWar},
        {"xzone", PlaySpace::Space},
        {"totheearth", PlaySpace::Space},
        {"hogansalley", PlaySpace::City},
        {"lethalenforcers", PlaySpace::City}, // the first one; II is above
        {"crimepatrol", PlaySpace::City},
        {"whoshotjohnny", PlaySpace::City},
        {"gumshoe", PlaySpace::City},
        {"snatcher", PlaySpace::City},
        {"freedomforce", PlaySpace::City},
        {"gotchathesport", PlaySpace::City},
        {"corpsekiller", PlaySpace::Zombies},
        {"zombieraid", PlaySpace::Zombies},
        {"pointblank", PlaySpace::Fair},
        {"barkerbill", PlaySpace::Fair},
        {"shootingrange", PlaySpace::Fair},
        {"menacer6", PlaySpace::Fair},
        {"superscope6", PlaySpace::Fair},
        {"area51", PlaySpace::Hangar},
        {"revolutionx", PlaySpace::Concert},
        {"operationwolf", PlaySpace::Jungle},
        {"operationthunderbolt", PlaySpace::Jungle},
        {"mechanizedattack", PlaySpace::Jungle},
        {"laserinvasion", PlaySpace::Jungle},
        {"bayoubilly", PlaySpace::Jungle},
    });
    for (const auto& [zip, space] : kZips) {
        if (name.starts_with(zip)) {
            return space;
        }
    }
    std::string plain; // letters and digits only, lower case
    for (const char c : name) {
        if (c >= 'A' && c <= 'Z') {
            plain += static_cast<char>(c - 'A' + 'a');
        } else if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9')) {
            plain += c;
        }
    }
    for (const auto& [part, space] : kTitles) {
        if (plain.find(part) != std::string::npos) {
            return space;
        }
    }
    return PlaySpace::Lobby;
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
