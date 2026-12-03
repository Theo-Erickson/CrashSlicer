#include "SplashPreviewPanel.hpp"
#include "SplashCompose.hpp"
#include "SplashSources.hpp"

#include <wx/brush.h>
#include <wx/dcbuffer.h>
#include <wx/graphics.h>

#include <memory>

#include "../BitmapCache.hpp"
#include "../GUI_App.hpp"
#include "../I18N.hpp"

namespace Slic3r {
namespace GUI {

SplashPreviewPanel::SplashPreviewPanel(wxWindow* parent, const std::string& key) : wxPanel(parent, wxID_ANY), m_timer(this)
{
    SetBackgroundStyle(wxBG_STYLE_PAINT); // the paint handler covers every pixel

    // Two thirds of the real splash, same 4:3 shape.
    const wxSize size = FromDIP(wxSize(SPLASH_W * 2 / 3, SPLASH_H * 2 / 3));
    SetMinSize(size);
    SetSize(size);

    // Rasterised at the size it is drawn at in the preview, so it stays sharp.
    const wxSize logo_px = FromDIP(wxSize(160 * 2 / 3, 160 * 2 / 3));
    BitmapCache  cache;
    if (wxBitmap* bmp = cache.load_svg("splash_logo_dark", logo_px.GetWidth(), logo_px.GetHeight()))
        m_logo = *bmp;
    m_version  = GUI_App::format_display_version();
    m_app_name = splash_app_name();

    set_key(key);

    Bind(wxEVT_PAINT, &SplashPreviewPanel::on_paint, this);
    // Repaint only while the preview is on screen: the dialog keeps it on a hidden tab page too.
    Bind(wxEVT_TIMER, [this](wxTimerEvent&) {
        if (IsShownOnScreen())
            Refresh(false);
    });
    m_watch.Start();
    m_timer.Start(33);
}

SplashPreviewPanel::~SplashPreviewPanel() { m_timer.Stop(); }

void SplashPreviewPanel::set_key(const std::string& key)
{
    // Decoded at the preview's size, so it is scaled once, here.
    const SplashSource source = splash_source(key);
    m_gif                     = SplashGif();
    if (!source.gif_path.empty())
        m_gif.load(source.gif_path, GetClientSize(), source.darken);
    m_watch.Start(); // play the GIF from its first frame
    Refresh(false);
}

void SplashPreviewPanel::on_paint(wxPaintEvent&)
{
    wxAutoBufferedPaintDC dc(this);
    const wxSize size = GetClientSize();

    if (m_gif.empty()) {
        dc.SetBackground(wxBrush(wxColour(20, 20, 24)));
        dc.Clear();
        dc.SetTextForeground(wxColour(150, 150, 155));
        dc.DrawLabel(_L("Classic splash screen\n(no animation)"), wxRect(size), wxALIGN_CENTER);
        return;
    }

    dc.SetBackground(*wxBLACK_BRUSH);
    dc.Clear();
    if (size.GetWidth() <= 0 || size.GetHeight() <= 0)
        return;
    std::unique_ptr<wxGraphicsContext> gc(wxGraphicsContext::Create(dc));
    if (!gc)
        return;
    gc->Scale(size.GetWidth() / double(SPLASH_W), size.GetHeight() / double(SPLASH_H));

    const long el = m_watch.Time();
    SplashComposeInput in;
    in.background    = m_gif.frame_at(el);
    in.logo          = m_logo.IsOk() ? &m_logo : nullptr;
    in.version       = m_version;
    in.app_name      = m_app_name;
    in.status        = _L("Loading configuration") + dots;
    in.progress      = 40; // a sample value, so the progress bar shows
    in.font_version  = splash_version_font();
    in.font_app_name = splash_app_name_font();
    in.font_status   = splash_status_font();
    draw_splash(gc.get(), in);
}

} // namespace GUI
} // namespace Slic3r
