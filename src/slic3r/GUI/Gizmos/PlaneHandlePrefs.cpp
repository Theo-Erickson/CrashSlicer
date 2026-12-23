#include "PlaneHandlePrefs.hpp"
#include "slic3r/GUI/GUI_App.hpp"
#include "slic3r/GUI/Camera.hpp"
#include "slic3r/GUI/Plater.hpp"
#include "slic3r/GUI/GLCanvas3D.hpp"
#include "libslic3r/AppConfig.hpp"

#include <glad/gl.h>
#include <wx/utils.h>

namespace Slic3r {
namespace GUI {

// ---------------------------------------------------------------------------
// AppConfig key names
// ---------------------------------------------------------------------------
static constexpr const char* K_ENABLED          = "plane_handles_enabled";
static constexpr const char* K_POSITION         = "plane_handle_position";
static constexpr const char* K_SHAPE            = "plane_handle_shape";
static constexpr const char* K_SIZE_PCT         = "plane_handle_size_pct";
static constexpr const char* K_PLANE_ALPHA      = "plane_handle_drag_opacity";

// ---------------------------------------------------------------------------
// Helpers
// ---------------------------------------------------------------------------

static float cfg_float(AppConfig* cfg, const char* key, float def)
{
    const std::string v = cfg->get(key);
    if (v.empty()) return def;
    try { return std::stof(v); } catch (...) { return def; }
}

// ---------------------------------------------------------------------------
// load
// ---------------------------------------------------------------------------

PlaneHandlePrefs PlaneHandlePrefs::load()
{
    PlaneHandlePrefs p;
    AppConfig* cfg = wxGetApp().app_config;
    if (!cfg) return p;

    // Plane handle
    p.enabled = cfg->get(K_ENABLED).empty() || cfg->get_bool(K_ENABLED);

    const std::string pos = cfg->get(K_POSITION);
    if      (pos == "intersection") p.position = PlaneHandlePosition::AtIntersection;
    else if (pos == "midpoint")     p.position = PlaneHandlePosition::Midpoint;
    else                            p.position = PlaneHandlePosition::AtArrowEnd;

    p.shape = (cfg->get(K_SHAPE) == "circle")
              ? PlaneHandleShape::Circle : PlaneHandleShape::Square;

    p.size_pct = std::max(0.0f, std::min(500.0f,
                     cfg_float(cfg, K_SIZE_PCT, 100.0f)));

    {   // Opacity: stored as 0-100 int, loaded as 0-1 float
        const std::string a = cfg->get(K_PLANE_ALPHA);
        if (!a.empty()) {
            try {
                float v = std::stof(a);
                if (v > 1.0f) v /= 100.0f;
                p.drag_plane_opacity = std::max(0.0f, std::min(1.0f, v));
            } catch (...) {}
        }
    }

    return p;
}

// ---------------------------------------------------------------------------
// save
// ---------------------------------------------------------------------------

void PlaneHandlePrefs::save() const
{
    AppConfig* cfg = wxGetApp().app_config;
    if (!cfg) return;

    // Plane handle
    cfg->set_bool(K_ENABLED, enabled);
    switch (position) {
    case PlaneHandlePosition::AtIntersection: cfg->set(K_POSITION, "intersection"); break;
    case PlaneHandlePosition::Midpoint:       cfg->set(K_POSITION, "midpoint");     break;
    default:                                  cfg->set(K_POSITION, "at_arrow_end"); break;
    }
    cfg->set(K_SHAPE,       shape == PlaneHandleShape::Circle ? "circle" : "square");
    cfg->set(K_SIZE_PCT,    std::to_string(size_pct));
    cfg->set(K_PLANE_ALPHA, std::to_string(drag_plane_opacity));
}

} // namespace GUI
} // namespace Slic3r