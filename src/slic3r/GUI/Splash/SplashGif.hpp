#pragma once
// A splash screen GIF, decoded into bitmaps that fill the splash.
//
// Every frame is composited by Orca's GIF decoder (for_each_gif_frame()), then scaled to cover the requested size,
// centred and cropped like a CSS "background-size: cover", so a GIF of any shape fills the splash without bars.
// Frames are scaled as they are decoded, so a large GIF never sits in memory at full size. A GIF made for the splash
// (one bundled in resources/splash) is already the splash's size and shape, and is used as it is.

#include <wx/bitmap.h>
#include <wx/gdicmn.h>

#include <string>
#include <vector>

namespace Slic3r {
namespace GUI {

class SplashGif
{
public:
    // Loads the GIF at `path` (UTF-8), its frames `size` pixels each. `darken` dims the frames so light text reads over
    // them, for a GIF that was not made for the splash. False, and nothing loaded, if it cannot be read.
    // Only the first MAX_FRAMES frames are kept, which bounds the memory and the start-up time a long GIF can take.
    bool load(const std::string& path, const wxSize& size, bool darken);

    bool   empty() const { return m_frames.empty(); }
    size_t frame_count() const { return m_frames.size(); }
    const wxBitmap& frame(size_t i) const { return m_frames[i]; }
    long   delay_ms(size_t i) const { return m_delays_ms[i]; }

    // The frame shown `el_ms` after the start, looping; null when nothing is loaded.
    const wxBitmap* frame_at(long el_ms) const;

    static constexpr size_t MAX_FRAMES = 120;

private:
    std::vector<wxBitmap> m_frames;
    std::vector<long>     m_delays_ms;
    long                  m_total_ms = 0;
};

} // namespace GUI
} // namespace Slic3r
