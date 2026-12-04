#include "SplashCompose.hpp"

#include <wx/brush.h>
#include <wx/colour.h>
#include <wx/graphics.h>
#include <wx/pen.h>

#include <algorithm>

#include "libslic3r/libslic3r.h"
// CrashSlicer: builds with the branding rename the app in this header (it overrides SLIC3R_APP_FULL_NAME), so the splash
// shows the name the build carries. It must come after the other includes.
#if __has_include("libslic3r/CrashSlicerName.hpp")
#include "libslic3r/CrashSlicerName.hpp"
#endif

namespace Slic3r {
namespace GUI {

namespace {

wxColour col(const SplashRGBA& c) { return wxColour(c.r, c.g, c.b, c.a); }

void draw_centered(wxGraphicsContext* gc, const wxFont& font, const wxColour& colour, const wxString& text, double y)
{
    if (text.empty())
        return;
    gc->SetFont(font, colour);
    wxDouble tw = 0, th = 0;
    gc->GetTextExtent(text, &tw, &th);
    gc->DrawText(text, (SPLASH_W - tw) / 2.0, y);
}

// A thin bar under the status line: a faint track and a fill.
void draw_progress(wxGraphicsContext* gc, int progress)
{
    const double x = (SPLASH_W - SPLASH_PROGRESS_W) / 2.0;
    gc->SetPen(*wxTRANSPARENT_PEN);
    gc->SetBrush(wxBrush(col(SPLASH_TRACK_COLOR)));
    gc->DrawRectangle(x, SPLASH_PROGRESS_Y, SPLASH_PROGRESS_W, SPLASH_PROGRESS_H);
    const double fill = SPLASH_PROGRESS_W * std::clamp(progress, 0, 100) / 100.0;
    if (fill > 0.0) {
        gc->SetBrush(wxBrush(col(SPLASH_FILL_COLOR)));
        gc->DrawRectangle(x, SPLASH_PROGRESS_Y, fill, SPLASH_PROGRESS_H);
    }
}

} // namespace

wxFont splash_version_font() { return wxFontInfo(11).Bold(); }
wxFont splash_app_name_font() { return wxFontInfo(7); }
wxFont splash_status_font() { return wxFontInfo(8); }

wxString splash_app_name() { return wxString::FromUTF8(SLIC3R_APP_FULL_NAME); }

void draw_splash(wxGraphicsContext* gc, const SplashComposeInput& in)
{
    // The background fills the splash; black where there is none.
    if (in.background != nullptr && in.background->IsOk()) {
        gc->DrawBitmap(*in.background, 0, 0, SPLASH_W, SPLASH_H);
    } else {
        gc->SetPen(*wxTRANSPARENT_PEN);
        gc->SetBrush(*wxBLACK_BRUSH);
        gc->DrawRectangle(0, 0, SPLASH_W, SPLASH_H);
    }

    // The logo, centred a little above the middle. The bundled GIFs have a glow drawn behind this spot.
    const double logo_size = 160.0;
    if (in.logo != nullptr && in.logo->IsOk())
        gc->DrawBitmap(*in.logo, (SPLASH_W - logo_size) / 2.0, 71.0, logo_size, logo_size);

    // The text under the logo.
    draw_centered(gc, in.font_version, col(SPLASH_VERSION_COLOR), in.version, 236.0);
    draw_centered(gc, in.font_app_name, col(SPLASH_APP_NAME_COLOR), in.app_name, 258.0);
    draw_centered(gc, in.font_status, col(SPLASH_STATUS_COLOR), in.status, SPLASH_STATUS_Y);
    if (in.progress >= 0)
        draw_progress(gc, in.progress);
}

} // namespace GUI
} // namespace Slic3r
