#include "PrintStatusIcon.hpp"

#include "slic3r/GUI/GUI.hpp"
#include "slic3r/GUI/GUI_App.hpp"
#include "slic3r/GUI/I18N.hpp"
#include "slic3r/GUI/Widgets/Label.hpp"
#include "libslic3r/AppConfig.hpp"

#include <wx/animate.h>
#include <wx/colour.h>
#include <wx/font.h>
#include <wx/menu.h>
#include <wx/sizer.h>
#include <wx/stattext.h>

#include <algorithm>
#include <initializer_list>

namespace Slic3r { namespace GUI {

namespace {

// The GIFs are drawn at their own size, 32 pixels.
constexpr int kGifSize = 32;

// The app config key of the chosen theme's id. Nothing stored means the default theme.
constexpr const char* kThemeKey = "print_status_theme";

wxString status_name(PrintStatus status)
{
    switch (status) {
    case PrintStatus::Offline: return _L("Offline");
    case PrintStatus::Idle: return _L("Idle");
    case PrintStatus::Slicing: return _L("Slicing");
    case PrintStatus::Sliced: return _L("Sliced");
    case PrintStatus::Preparing: return _L("Preparing");
    case PrintStatus::Heating: return _L("Heating");
    case PrintStatus::Leveling: return _L("Leveling");
    case PrintStatus::Calibrating: return _L("Calibrating");
    case PrintStatus::Printing: return _L("Printing");
    case PrintStatus::Paused: return _L("Paused");
    // Short names keep the label's reserved width small (see msw_rescale); the tooltip says more.
    // TRN The print status icon's label while the printer waits for a filament change.
    case PrintStatus::FilamentChange: return _L("Filament");
    // TRN The print status icon's label while the printer is paused by a fault.
    case PrintStatus::ErrorPause: return _L("Error - Pause");
    case PrintStatus::Finished: return _L("Finished");
    case PrintStatus::Failed: return _L("Failed");
    }
    return {};
}

// The label: the state's name, with the progress after it where the state has one.
wxString status_label(PrintStatus status, int progress)
{
    if (progress >= 0 && status == PrintStatus::Slicing)
        // TRN The print status icon's label while the plate is sliced. The number is the percentage done.
        return wxString::Format(_L("Slicing %d%%"), progress);
    if (progress >= 0 && status == PrintStatus::Printing)
        // TRN The print status icon's label while the printer prints. The number is the percentage done.
        return wxString::Format(_L("Printing %d%%"), progress);
    return status_name(status);
}

// Green while work goes on or is done, amber while it waits, red for faults, grey when there is nothing to report. The
// colours read on the tab bar in light and dark mode alike.
wxColour status_colour(PrintStatus status)
{
    switch (status) {
    case PrintStatus::Slicing:
    case PrintStatus::Printing:
    case PrintStatus::Leveling:
    case PrintStatus::Calibrating:
    case PrintStatus::Finished: return wxColour(80, 200, 160);
    case PrintStatus::Sliced: return wxColour(130, 200, 70);
    case PrintStatus::Preparing:
    case PrintStatus::Paused: return wxColour(240, 170, 60);
    case PrintStatus::Heating: return wxColour(240, 120, 40);
    case PrintStatus::FilamentChange: return wxColour(175, 160, 240);
    case PrintStatus::ErrorPause:
    case PrintStatus::Failed: return wxColour(240, 90, 90);
    default: return wxColour(150, 150, 150);
    }
}

} // namespace

PrintStatusIcon::PrintStatusIcon(wxWindow* parent) : wxPanel(parent, wxID_ANY, wxDefaultPosition, wxDefaultSize, wxBORDER_NONE)
{
    m_anim = new wxAnimationCtrl(this, wxID_ANY, wxNullAnimation, wxDefaultPosition, wxSize(kGifSize, kGifSize),
                                 wxAC_DEFAULT_STYLE | wxAC_NO_AUTORESIZE | wxBORDER_NONE);

    m_label = new wxStaticText(this, wxID_ANY, wxEmptyString);
    m_label->SetFont(Label::Body_12.Bold());
    SetBackgroundColour(parent->GetBackgroundColour());

    auto* sizer = new wxBoxSizer(wxHORIZONTAL);
    sizer->Add(m_anim, 0, wxALIGN_CENTER_VERTICAL);
    sizer->Add(m_label, 0, wxALIGN_CENTER_VERTICAL | wxLEFT, FromDIP(4));
    SetSizer(sizer);

    // The children would take the clicks for themselves.
    for (wxWindow* w : std::initializer_list<wxWindow*>{this, m_anim, m_label}) {
        w->SetCursor(wxCURSOR_HAND);
        w->Bind(wxEVT_LEFT_UP, &PrintStatusIcon::on_mouse, this);
        w->Bind(wxEVT_RIGHT_UP, &PrintStatusIcon::on_mouse, this);
    }

    msw_rescale();
    reload_theme();
}

void PrintStatusIcon::set_status(PrintStatus status, int progress, const wxString& tooltip)
{
    if (status != m_status) {
        m_status    = status;
        m_gif_shown = false;
    }
    m_progress = progress;

    if (!m_gif_shown)
        show_status_gif();
    update_label();
    for (wxWindow* w : std::initializer_list<wxWindow*>{this, m_anim, m_label})
        w->SetToolTip(tooltip);
}

void PrintStatusIcon::reload_theme()
{
    m_themes   = list_print_status_themes(bundled_print_status_themes_dir(), user_print_status_themes_dir());
    m_theme_id = wxGetApp().app_config->get(kThemeKey);
    if (m_theme_id.empty())
        m_theme_id = default_print_status_theme();
    show_status_gif();
}

bool PrintStatusIcon::Show(bool show)
{
    if (!show)
        m_anim->Stop();
    else if (m_anim->GetAnimation().IsOk())
        m_anim->Play();
    return wxPanel::Show(show);
}

bool PrintStatusIcon::SetBackgroundColour(const wxColour& colour)
{
    // The children are null if this is called before the constructor has made them.
    if (m_anim)
        m_anim->SetBackgroundColour(colour);
    if (m_label)
        m_label->SetBackgroundColour(colour);
    return wxPanel::SetBackgroundColour(colour);
}

void PrintStatusIcon::show_status_gif()
{
    // A GIF started before the main window is on screen, as it is while the window is built with the icon on, never
    // draws. Count it as not shown, so the next update starts it again.
    m_gif_shown = m_anim->IsShownOnScreen();
    m_anim->Stop();

    const boost::filesystem::path gif = print_status_icon_path(m_themes, m_theme_id, m_status);
    wxAnimation anim;
    if (!gif.empty() && anim.LoadFile(from_u8(gif.string()), wxANIMATION_TYPE_GIF)) {
        m_anim->SetAnimation(anim);
        m_anim->Play();
    } else {
        // A GIF that is missing or does not decode leaves the space empty rather than showing the previous state.
        m_anim->SetAnimation(wxNullAnimation);
    }
}

void PrintStatusIcon::update_label()
{
    m_label->SetLabel(status_label(m_status, m_progress));
    m_label->SetForegroundColour(status_colour(m_status));
    m_label->Refresh();
}

// The label keeps the width of the longest one it can show, so the tab bar does not move as the state changes.
void PrintStatusIcon::msw_rescale()
{
    int width = 0;
    for (PrintStatus status : all_print_statuses())
        width = std::max(width, m_label->GetTextExtent(status_label(status, 100)).GetWidth());
    m_label->SetMinSize(wxSize(width, -1));
    Layout();
}

void PrintStatusIcon::on_mouse(wxMouseEvent& event)
{
    if (event.GetEventType() == wxEVT_LEFT_UP) {
        if (m_on_click)
            m_on_click();
    } else {
        show_theme_menu();
    }
}

// The themes, the chosen one checked, then the way to the preferences. A theme folder added or removed since the last
// look is listed, as the list is read again first.
void PrintStatusIcon::show_theme_menu()
{
    reload_theme();

    wxMenu menu;
    for (size_t i = 0; i < m_themes.size(); ++i) {
        wxMenuItem* item = menu.AppendRadioItem(int(i) + 1, from_u8(m_themes[i].name));
        item->Check(m_themes[i].id == m_theme_id);
    }
    menu.AppendSeparator();
    const int settings_id = int(m_themes.size()) + 1;
    menu.Append(settings_id, _L("Print status settings") + dots);

    const int selected = GetPopupMenuSelectionFromUser(menu);
    if (selected >= 1 && selected < settings_id) {
        wxGetApp().app_config->set(kThemeKey, m_themes[selected - 1].id);
        reload_theme();
    } else if (selected == settings_id && m_on_open_settings) {
        m_on_open_settings();
    }
}

}} // namespace Slic3r::GUI
