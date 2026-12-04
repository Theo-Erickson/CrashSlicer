#include "SplashFrame.hpp"
#include "SplashCompose.hpp"

#include <wx/brush.h>
#include <wx/dcbuffer.h>
#include <wx/graphics.h>

#include <algorithm>
#include <memory>

#include "../BitmapCache.hpp"
#include "../GUI_App.hpp"
#include "../I18N.hpp"
#ifdef __WXGTK__
#include "../LinuxDisplayBackend.hpp"
#endif

namespace Slic3r {
namespace GUI {

SplashFrame::SplashFrame(const SplashGif& gif, const wxPoint& pos)
    : wxFrame(nullptr, wxID_ANY, wxEmptyString, wxDefaultPosition, wxDefaultSize,
#ifdef __APPLE__
              // The same styles as Orca's SplashScreen, which stays on top only on macOS.
              wxBORDER_NONE | wxFRAME_NO_TASKBAR | wxFRAME_TOOL_WINDOW | wxSTAY_ON_TOP
#else
              wxBORDER_NONE | wxFRAME_NO_TASKBAR | wxFRAME_TOOL_WINDOW
#endif
              )
    , m_gif(gif)
    , m_timer(this)
{
#ifdef __WXGTK__
    // Some Wayland compositors draw a title bar on any toplevel; Orca's SplashScreen removes it the same way.
    remove_wayland_titlebar(this);
#endif
    SetBackgroundStyle(wxBG_STYLE_PAINT); // the paint handler covers every pixel
    SetClientSize(FromDIP(wxSize(SPLASH_W, SPLASH_H)));
    if (pos != wxDefaultPosition)
        SetPosition(pos);
    CenterOnScreen();

    // The splash is dark behind the logo, so it always uses the dark logo.
    const wxSize logo_px = FromDIP(wxSize(160, 160));
    BitmapCache  cache;
    if (wxBitmap* bmp = cache.load_svg("splash_logo_dark", logo_px.GetWidth(), logo_px.GetHeight()))
        m_logo = *bmp;

    m_version  = GUI_App::format_display_version();
    m_app_name = splash_app_name();

    Bind(wxEVT_PAINT, &SplashFrame::on_paint, this);
    Bind(wxEVT_TIMER, [this](wxTimerEvent&) { Refresh(false); });

    m_watch.Start();
    m_timer.Start(33);
}

SplashFrame::~SplashFrame() { m_timer.Stop(); }

void SplashFrame::SetText(const wxString& text, int progress)
{
    const int new_progress = std::max(m_progress, std::clamp(progress, 0, 100));
    if (text == m_status && new_progress == m_progress)
        return;
    m_status   = text;
    m_progress = new_progress;
    Refresh(false);
    Update();
#ifdef __WXOSX__
    // As in Orca's SplashScreen: without a yield the splash is not repainted on macOS.
    wxYield();
#endif
}

void SplashFrame::on_paint(wxPaintEvent&)
{
    wxAutoBufferedPaintDC dc(this);
    dc.SetBackground(*wxBLACK_BRUSH);
    dc.Clear();

    std::unique_ptr<wxGraphicsContext> gc(wxGraphicsContext::Create(dc));
    if (!gc)
        return;
    const wxSize size = GetClientSize();
    gc->Scale(size.GetWidth() / double(SPLASH_W), size.GetHeight() / double(SPLASH_H));

    const long el = m_watch.Time();
    SplashComposeInput in;
    in.background    = m_gif.frame_at(el);
    in.logo          = m_logo.IsOk() ? &m_logo : nullptr;
    in.version       = m_version;
    in.app_name      = m_app_name;
    in.status        = m_status;
    in.progress      = m_progress;
    in.font_version  = splash_version_font();
    in.font_app_name = splash_app_name_font();
    in.font_status   = splash_status_font();
    draw_splash(gc.get(), in);
}

} // namespace GUI
} // namespace Slic3r
