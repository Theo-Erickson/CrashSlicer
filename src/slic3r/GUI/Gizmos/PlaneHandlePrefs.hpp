#pragma once
// ORCA: CrashSlicer plane handle visual preferences.

#include "GizmoEnums.hpp"

namespace Slic3r {
namespace GUI {

// ---------------------------------------------------------------------------
// Plane handle visual preferences
// ---------------------------------------------------------------------------

struct PlaneHandlePrefs
{
    // --- Plane handle ---
    bool                enabled           { true };
    PlaneHandlePosition position           { PlaneHandlePosition::AtArrowEnd };
    PlaneHandleShape    shape              { PlaneHandleShape::Square };
    float               size_pct          { 100.0f };
    float               drag_plane_opacity{ 0.10f  };

    static PlaneHandlePrefs load();
    void save() const;

    bool operator==(const PlaneHandlePrefs& o) const
    {
        return enabled             == o.enabled
            && position            == o.position
            && shape               == o.shape
            && size_pct            == o.size_pct
            && drag_plane_opacity  == o.drag_plane_opacity;
    }
    bool operator!=(const PlaneHandlePrefs& o) const { return !(*this == o); }
};

} // namespace GUI
} // namespace Slic3r