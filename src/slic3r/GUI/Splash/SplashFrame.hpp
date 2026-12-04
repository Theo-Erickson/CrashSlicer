#pragma once
// The animated splash as a wx window.
//
// A borderless frame that redraws itself from a ~30 FPS timer through draw_splash(). During startup the wx event loop
// is not running yet, so the timer only fires while GUI_App::on_init_inner() yields between its steps: the animation
// advances in steps rather than smoothly. Windows avoids that with NativeSplash; this frame is the splash on macOS and
// Linux.
//
// Unlike Orca's SplashScreen it is a plain wxFrame, not a wxSplashScreen, so it installs no event filter: a click or
// key press during startup cannot close it, and only its owner destroys it.

#include <wx/bitmap.h>
#include <wx/font.h>
#include <wx/frame.h>
#include <wx/stopwatch.h>
#include <wx/string.h>
#include <wx/timer.h>

#include "SplashGif.hpp"

namespace Slic3r {
namespace GUI {

class SplashFrame : public wxFrame
{
public:
    // Plays `gif`, whose frames are SPLASH_W x SPLASH_H. `pos` is a point on the display to show the splash on, or
    // wxDefaultPosition for the primary display. The splash is centred on that display.
    SplashFrame(const SplashGif& gif, const wxPoint& pos);
    ~SplashFrame() override;

    // Shows `text` as the current loading step and `progress` (0..100) on the progress bar. Progress never goes back.
    void SetText(const wxString& text, int progress);

private:
    void on_paint(wxPaintEvent& evt);

    SplashGif   m_gif;
    wxTimer     m_timer;
    wxStopWatch m_watch;

    wxBitmap  m_logo;
    wxString  m_version;
    wxString  m_app_name;
    wxString  m_status;
    int       m_progress = 0;
};

} // namespace GUI
} // namespace Slic3r
