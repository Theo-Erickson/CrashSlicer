#pragma once

#include "PathPreviewPlayback.hpp"

#include <cstdint>
#include <optional>

namespace Slic3r {
namespace GUI {

// The timing of a toolpath playback export: how many frames it has, when each is shown, and how fast playback
// and the camera go. Free of wx, ImGui and the viewer, like PathPreviewPlayback, so it can be tested on its own.
class PathPreviewExportPlan
{
public:
    // The longest export at playback speed: a tall print at 1x would play for the better part of an hour.
    static constexpr double MaxSeconds = 600.0;
    // How long the finished print stays on screen after the last frame.
    static constexpr int HoldSeconds = 1;

    struct Input
    {
        int                       first_layer = 0;
        int                       last_layer  = 0;
        PathPreviewPlayback::Mode mode        = PathPreviewPlayback::Mode::Moves;
        double                    speed       = 1.0; // the playback speed chosen in the menu
        int                       fps         = 30;
        std::optional<int>        seconds; // fits the print into this length; none plays it at `speed`
    };

    explicit PathPreviewExportPlan(const Input& in);

    int first_layer() const { return m_first_layer; }
    int last_layer() const { return m_last_layer; }
    int fps() const { return m_fps; }
    int frames() const { return m_frames; }
    // The last frame is written this many times more. A single late one would do for a player that goes by each
    // frame's time, but one that goes by the MP4's stated length would cut the hold off.
    int hold_frames() const { return HoldSeconds * m_fps; }
    // What each frame advances playback by. Every frame steps first and is drawn after, so the last one shows
    // the whole print.
    double step_seconds() const { return 1.0 / m_fps; }
    double playback_speed() const { return m_playback_speed; }
    // A fixed length moves the camera at its 1x rates: at the playback speed that squeezes a tall print into it,
    // the view would spin.
    double camera_speed() const { return m_camera_speed; }
    // The length without the hold at the end.
    double seconds() const { return m_seconds; }
    bool   too_long() const { return m_seconds > MaxSeconds; }

    int64_t frame_ms(int frame) const { return int64_t(frame) * 1000 / m_fps; }
    int64_t end_ms() const { return frame_ms(m_frames + hold_frames()); }

private:
    int    m_first_layer    = 0;
    int    m_last_layer     = 0;
    int    m_fps            = 30;
    int    m_frames         = 0;
    double m_playback_speed = 1.0;
    double m_camera_speed   = 1.0;
    double m_seconds        = 0.0;
};

} // namespace GUI
} // namespace Slic3r
