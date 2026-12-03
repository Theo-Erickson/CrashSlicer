#include "SplashGif.hpp"

#include <wx/image.h>

#include <algorithm>

#include <boost/log/trivial.hpp>
#include <boost/nowide/fstream.hpp>

#include "../AnimatedTexture.hpp"

namespace Slic3r {
namespace GUI {

namespace {

// A GIF larger than this is not loaded: decoding it would hold up the start for too long.
constexpr std::streamoff MAX_FILE_BYTES = 32 * 1024 * 1024;

// How much of a pixel's brightness a darkened frame keeps.
constexpr int DARKEN_KEEP_PERCENT = 65;

// `rgba` (`w` x `h`) scaled to cover `size` and cropped to it, centred. Transparent pixels become black, the splash
// background behind a GIF.
wxImage cover(const std::vector<unsigned char>& rgba, int w, int h, const wxSize& size, bool darken)
{
    wxImage img(w, h, false);
    unsigned char* rgb  = img.GetData();
    const int      keep = darken ? DARKEN_KEEP_PERCENT : 100;
    for (size_t i = 0, n = size_t(w) * size_t(h); i < n; ++i) {
        const bool opaque = rgba[i * 4 + 3] != 0;
        for (size_t c = 0; c < 3; ++c)
            rgb[i * 3 + c] = opaque ? (unsigned char) (rgba[i * 4 + c] * keep / 100) : 0;
    }
    if (img.GetSize() == size)
        return img;
    const double scale    = std::max(size.GetWidth() / double(w), size.GetHeight() / double(h));
    const int    scaled_w = std::max(size.GetWidth(), int(w * scale + 0.5));
    const int    scaled_h = std::max(size.GetHeight(), int(h * scale + 0.5));
    img.Rescale(scaled_w, scaled_h, wxIMAGE_QUALITY_HIGH);
    return img.GetSubImage(wxRect((scaled_w - size.GetWidth()) / 2, (scaled_h - size.GetHeight()) / 2,
                                  size.GetWidth(), size.GetHeight()));
}

} // namespace

bool SplashGif::load(const std::string& path, const wxSize& size, bool darken)
{
    m_frames.clear();
    m_delays_ms.clear();
    m_total_ms = 0;
    if (size.GetWidth() <= 0 || size.GetHeight() <= 0)
        return false;

    boost::nowide::ifstream file(path, std::ios::binary | std::ios::ate);
    if (!file || file.tellg() <= 0 || file.tellg() > MAX_FILE_BYTES) {
        BOOST_LOG_TRIVIAL(warning) << "Splash: cannot use GIF " << path << " (missing, empty or over 32 MB)";
        return false;
    }
    std::vector<unsigned char> bytes(size_t(file.tellg()));
    file.seekg(0);
    file.read(reinterpret_cast<char*>(bytes.data()), std::streamsize(bytes.size()));

    int        w = 0, h = 0;
    const bool decoded = for_each_gif_frame(bytes, w, h, [&](const std::vector<unsigned char>& rgba, double delay) {
        m_frames.emplace_back(cover(rgba, w, h, size, darken));
        m_delays_ms.push_back(std::max(10L, long(delay * 1000.0 + 0.5)));
        m_total_ms += m_delays_ms.back();
        return m_frames.size() < MAX_FRAMES;
    });
    if (!decoded || m_frames.empty()) {
        BOOST_LOG_TRIVIAL(warning) << "Splash: cannot decode GIF " << path;
        m_frames.clear();
        m_delays_ms.clear();
        m_total_ms = 0;
        return false;
    }
    return true;
}

const wxBitmap* SplashGif::frame_at(long el_ms) const
{
    if (m_frames.empty())
        return nullptr;
    long t = el_ms % m_total_ms;
    for (size_t i = 0; i < m_frames.size(); ++i) {
        if (t < m_delays_ms[i])
            return &m_frames[i];
        t -= m_delays_ms[i];
    }
    return &m_frames.back();
}

} // namespace GUI
} // namespace Slic3r
