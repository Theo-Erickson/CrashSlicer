#include "PathPreviewExportPlan.hpp"

#include "PathPreviewPlayback.hpp"

#include <algorithm>
#include <cmath>

namespace Slic3r {
namespace GUI {

PathPreviewExportPlan::PathPreviewExportPlan(const Input& in)
    : m_first_layer(in.first_layer), m_last_layer(std::max(in.first_layer, in.last_layer)), m_fps(in.fps)
{
    const double seconds_per_layer = in.mode == PathPreviewPlayback::Mode::Moves ? PathPreviewPlayback::MovesSecondsPerLayer :
                                                                                   PathPreviewPlayback::LayersSecondsPerLayer;
    const double seconds_at_1x = double(m_last_layer - m_first_layer + 1) * seconds_per_layer;

    if (in.seconds) {
        m_seconds = *in.seconds;
        m_frames  = *in.seconds * m_fps;
        // The print finishes half a frame before the end, so rounding can't leave the last frame a move short.
        m_playback_speed = seconds_at_1x / (m_seconds - 0.5 / m_fps);
    } else {
        m_seconds        = seconds_at_1x / in.speed;
        m_playback_speed = in.speed;
        m_camera_speed   = in.speed;
        // One frame past the last whole one, for the same reason. The margin keeps a length that is a whole number
        // of frames from losing one to rounding.
        m_frames = int(std::floor(m_seconds * m_fps + 1e-6)) + 1;
    }
}

} // namespace GUI
} // namespace Slic3r
