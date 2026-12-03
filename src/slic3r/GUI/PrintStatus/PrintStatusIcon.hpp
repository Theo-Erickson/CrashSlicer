#pragma once

#include "PrintStatusState.hpp"
#include "PrintStatusThemes.hpp"

#include <wx/panel.h>
#include <wx/string.h>

#include <functional>
#include <vector>

class wxAnimationCtrl;
class wxMouseEvent;
class wxStaticText;

namespace Slic3r { namespace GUI {

// The print status icon: an animated GIF of the state from the chosen theme, and the state's name beside it, coloured
// by the kind of state (green for progress, amber for waiting, red for faults). The main window shows it in the tab bar
// after the Print plate button. A click calls the click handler (the main window opens the Device tab), and a
// right-click offers the themes and the Print status preferences.
//
// The icon only shows what it is given: PrintStatusMonitor works out the state. UI thread only.
class PrintStatusIcon : public wxPanel
{
public:
    explicit PrintStatusIcon(wxWindow* parent);

    // Shows `status`. `progress` (0-100) follows the name for slicing and printing, and -1 leaves it out. The GIF only
    // restarts when the state changes, so a progress update does not reset the animation.
    void set_status(PrintStatus status, int progress, const wxString& tooltip);

    // Reads the theme list and the chosen theme ("print_status_theme" in the app config) again, and shows the
    // current state in it. Called when the theme is changed in Preferences or a theme folder may have changed.
    void reload_theme();

    void on_click(std::function<void()> handler) { m_on_click = std::move(handler); }
    void on_open_settings(std::function<void()> handler) { m_on_open_settings = std::move(handler); }

    void msw_rescale();

    // Stops the animation while the icon is hidden, so a hidden icon costs no redraws, and starts it again when shown.
    bool Show(bool show = true) override;

    // Sets the colour behind the GIF and the label too: the GIFs have transparent pixels, drawn in this colour.
    bool SetBackgroundColour(const wxColour& colour) override;

private:
    void show_status_gif();
    void update_label();
    void show_theme_menu();
    void on_mouse(wxMouseEvent& event);

    wxAnimationCtrl* m_anim  = nullptr;
    wxStaticText*    m_label = nullptr;

    std::vector<PrintStatusTheme> m_themes;
    std::string                   m_theme_id;

    PrintStatus m_status   = PrintStatus::Offline;
    int         m_progress = -1;
    bool        m_gif_shown = false; // whether m_anim plays m_status's GIF on screen

    std::function<void()> m_on_click;
    std::function<void()> m_on_open_settings;
};

}} // namespace Slic3r::GUI
