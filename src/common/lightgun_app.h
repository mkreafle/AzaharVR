// Copyright 2026 AzaharVR contributors
// Licensed under GPLv3 or any later version
// Refer to the license.txt file included.

// Azahar Lightgun: this fork's own names, beside Azahar VR's in frame_app.h, so that both can be
// installed. The packaged scripts get the same names from steam-frame/release/brand.sh.

#pragma once

#include "common/frame_app.h"

namespace Common::FrameApp {

inline Identity Lightgun() {
    Identity i;
    i.name = "Azahar Lightgun";
    i.long_name = "Azahar Lightgun";
    i.short_name = "Azahar Lightgun";
    i.id = "azaharlightgun";
    i.desktop_comment = "Light gun games, 3DS, DS and GBA in VR, a fork of Azahar for Frame";
    i.qt_application = "Azahar Lightgun";
    i.switch_folder = "AzaharLightgun";
    i.data_folder = "AzaharLightgun";
    i.reports_folder = "Azahar Lightgun Reports";
    i.project_url = "https://github.com/mkreafle/AzaharVR";
    i.update_repo = "mkreafle/AzaharVR";
    i.desktop_archive = "azaharlightgun";
    // The address built in is Azahar VR's developer's, who did not write what this fork adds
    i.send_reports = false;
    return i;
}

} // namespace Common::FrameApp
