#pragma once
// Composes one frame of the animated splash screen.
//
// draw_splash() is the single place that lays out a frame: the GIF background, the logo, the version, app name and
// status lines and the progress bar. The startup splash on every platform and the preview in Preferences all draw
// through it, so they cannot drift apart. Everything is laid out in a SPLASH_W x SPLASH_H logical space that the caller
// scales to its window.

#include <wx/bitmap.h>
#include <wx/font.h>
#include <wx/string.h>

class wxGraphicsContext;

namespace Slic3r {
namespace GUI {

// The splash's logical size, the size of the bundled GIFs.
constexpr int SPLASH_W = 480;
constexpr int SPLASH_H = 360;

struct SplashComposeInput
{
    const wxBitmap* background = nullptr; // the current GIF frame, SPLASH_W x SPLASH_H; null draws black
    const wxBitmap* logo       = nullptr; // drawn at 160x160 logical pixels; may be null
    wxString        version;
    wxString        app_name;
    wxString        status;               // the current loading step; empty draws none
    int             progress   = -1;      // loading progress 0..100; negative draws no progress bar
    wxFont          font_version;
    wxFont          font_app_name;
    wxFont          font_status;
};

// Draws a frame on `gc`, in the SPLASH_W x SPLASH_H logical space.
void draw_splash(wxGraphicsContext* gc, const SplashComposeInput& in);

// Where the status line and progress bar sit, in logical pixels. The Windows splash draws those two live over
// pre-rendered frames (see NativeSplash.cpp), so it needs the same positions.
constexpr double SPLASH_STATUS_Y   = 282.0;
constexpr double SPLASH_PROGRESS_Y = 302.0;
constexpr double SPLASH_PROGRESS_W = 200.0;
constexpr double SPLASH_PROGRESS_H = 2.0;

// The colours of the text and progress bar: light, as every splash background is dark or dimmed.
struct SplashRGBA
{
    unsigned char r, g, b, a;
};
constexpr SplashRGBA SPLASH_VERSION_COLOR  = {255, 255, 255, 255};
constexpr SplashRGBA SPLASH_APP_NAME_COLOR = {200, 200, 200, 255};
constexpr SplashRGBA SPLASH_STATUS_COLOR   = {215, 215, 215, 255};
constexpr SplashRGBA SPLASH_TRACK_COLOR    = {255, 255, 255, 70};  // the progress bar's track
constexpr SplashRGBA SPLASH_FILL_COLOR     = {255, 255, 255, 230}; // the progress bar's fill

// The fonts the frames use, sized for the logical space. Pre-rendered frames and live frames must agree on them.
wxFont splash_version_font();
wxFont splash_app_name_font();
wxFont splash_status_font();

// The app name shown under the version.
wxString splash_app_name();

} // namespace GUI
} // namespace Slic3r
