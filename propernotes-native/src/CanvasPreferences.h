// SPDX-License-Identifier: GPL-3.0-only
#pragma once

namespace propernotes {

// Shared by all document tabs. These are reader options, never PDF content
// and never part of a saved pen or selection preset.
struct CanvasPreferences {
    bool wheelZoom = false;
    bool ctrlInverts = true;
    bool zoomAtPointer = true;
    bool middleLasso = false;
    bool zoomLocked = false;
    bool showAnnotations = true;
    int inkSmoothing = 0;
    bool immediateInk = false;
    bool operator==(const CanvasPreferences&) const = default;
};

} // namespace propernotes
