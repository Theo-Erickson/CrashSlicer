#include "SnapTickPrefs.hpp"
#include "slic3r/GUI/GUI_App.hpp"
#include "libslic3r/AppConfig.hpp"

#include <algorithm>
#include <string>

namespace Slic3r {
namespace GUI {

// Snap ticks global
static constexpr const char* K_TICKS_ON         = "gizmo_snap_ticks_enabled";
static constexpr const char* K_TICK_STYLE       = "gizmo_snap_tick_style";
// Axis ticks
static constexpr const char* K_AXIS_ON          = "snap_axis_ticks_enabled";
static constexpr const char* K_AXIS_X           = "snap_axis_tick_x";
static constexpr const char* K_AXIS_Y           = "snap_axis_tick_y";
static constexpr const char* K_AXIS_Z           = "snap_axis_tick_z";
static constexpr const char* K_AXIS_DISPLAY     = "snap_axis_tick_display";
static constexpr const char* K_AXIS_START       = "snap_axis_tick_start";
static constexpr const char* K_AXIS_INCREMENT   = "snap_axis_tick_increment";
static constexpr const char* K_AXIS_COUNT       = "snap_axis_tick_count";
static constexpr const char* K_AXIS_OPACITY     = "snap_axis_tick_opacity";
// Plate ticks
static constexpr const char* K_PLATE_ON         = "snap_plate_ticks_enabled";
static constexpr const char* K_PLATE_X_EDGES    = "snap_plate_tick_x_edges";
static constexpr const char* K_PLATE_Y_EDGES    = "snap_plate_tick_y_edges";
static constexpr const char* K_PLATE_ORIGIN     = "snap_plate_tick_origin";
static constexpr const char* K_PLATE_DISPLAY    = "snap_plate_tick_display";
static constexpr const char* K_PLATE_DIVISIONS  = "snap_plate_divisions";
static constexpr const char* K_PLATE_OPACITY    = "snap_plate_tick_opacity";

static bool cfg_bool(AppConfig* cfg, const char* key, bool def)
{
    const std::string v = cfg->get(key);
    if (v.empty()) return def;
    return !(v == "0" || v == "false");
}

static float cfg_float(AppConfig* cfg, const char* key, float def)
{
    const std::string v = cfg->get(key);
    if (v.empty()) return def;
    try { return std::stof(v); } catch (...) { return def; }
}

static int cfg_int(AppConfig* cfg, const char* key, int def)
{
    const std::string v = cfg->get(key);
    if (v.empty()) return def;
    try { return std::stoi(v); } catch (...) { return def; }
}

SnapTickPrefs SnapTickPrefs::load()
{
    SnapTickPrefs p;
    AppConfig* cfg = wxGetApp().app_config;
    if (!cfg) return p;

    // Snap ticks global
    p.ticks_enabled = cfg_bool(cfg, K_TICKS_ON, false);
    p.tick_style    = (cfg->get(K_TICK_STYLE) == "floating")
                      ? TickStyle::FloatingLabel : TickStyle::OnArrow;

    // Axis ticks
    p.axis_ticks_enabled  = cfg_bool (cfg, K_AXIS_ON,        true);
    p.axis_tick_x         = cfg_bool (cfg, K_AXIS_X,         true);
    p.axis_tick_y         = cfg_bool (cfg, K_AXIS_Y,         true);
    p.axis_tick_z         = cfg_bool (cfg, K_AXIS_Z,         true);
    p.axis_tick_display   = (cfg->get(K_AXIS_DISPLAY) == "on_plate")
                            ? TickDisplayMode::OnPlate
                            : TickDisplayMode::InlineWithObject;
    p.axis_tick_start     = std::max(0.1f, cfg_float(cfg, K_AXIS_START,     1.0f));
    // Increment stored as integer x10 by the spinctrl (e.g. 5 = 0.5x)
    {
        const int inc_i = cfg_int(cfg, K_AXIS_INCREMENT, 10);
        p.axis_tick_increment = std::max(0.1f, static_cast<float>(inc_i) / 10.0f);
    }
    p.axis_tick_count     = std::max(1, std::min(20, cfg_int(cfg, K_AXIS_COUNT, 5)));
    p.axis_tick_opacity   = std::max(0.0f, std::min(1.0f,
                                cfg_int(cfg, K_AXIS_OPACITY, 100) / 100.0f));

    // Plate ticks
    p.plate_ticks_enabled = cfg_bool(cfg, K_PLATE_ON,       true);
    p.plate_tick_x_edges  = cfg_bool(cfg, K_PLATE_X_EDGES,  true);
    p.plate_tick_y_edges  = cfg_bool(cfg, K_PLATE_Y_EDGES,  true);
    p.plate_tick_origin   = cfg_bool(cfg, K_PLATE_ORIGIN,   true);
    p.plate_tick_display  = (cfg->get(K_PLATE_DISPLAY) == "on_plate")
                            ? TickDisplayMode::OnPlate
                            : TickDisplayMode::InlineWithObject;
    p.plate_divisions     = std::max(0, std::min(10, cfg_int(cfg, K_PLATE_DIVISIONS, 2)));
    p.plate_tick_opacity  = std::max(0.0f, std::min(1.0f,
                                cfg_int(cfg, K_PLATE_OPACITY, 100) / 100.0f));

    return p;
}

} // namespace GUI
} // namespace Slic3r
