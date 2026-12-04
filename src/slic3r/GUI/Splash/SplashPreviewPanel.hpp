#pragma once
// A live preview of the splash screen a "splash_theme" value shows, for the Preferences dialog.
//
// It draws through draw_splash(), as the startup splash does, so the preview is what the next start shows. Inside the
// dialog's event loop its timer runs freely, so the preview animates smoothly on every platform.

#include <wx/bitmap.h>
#include <wx/panel.h>
#include <wx/stopwatch.h>
#include <wx/string.h>
#include <wx/timer.h>

#include <string>

#include "SplashGif.hpp"

namespace Slic3r {
namespace GUI {

class SplashPreviewPanel : public wxPanel
{
public:
    // Previews `key`, a "splash_theme" value (see SplashSources.hpp).
    SplashPreviewPanel(wxWindow* parent, const std::string& key);
    ~SplashPreviewPanel() override;

    // Previews `key`. The classic splash, or a GIF that cannot be loaded, shows a placeholder: that is the static splash
    // startup shows then.
    void set_key(const std::string& key);

private:
    void on_paint(wxPaintEvent& evt);

    SplashGif   m_gif; // empty for the classic splash
    wxTimer     m_timer;
    wxStopWatch m_watch;
    wxBitmap    m_logo;
    wxString    m_version;
    wxString    m_app_name;
};

} // namespace GUI
} // namespace Slic3r
