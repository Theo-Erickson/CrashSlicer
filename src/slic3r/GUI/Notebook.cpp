#include "Notebook.hpp"

//#ifdef _WIN32

#include "GUI_App.hpp"
#include "wxExtensions.hpp"
#include "Widgets/Button.hpp"
#include "TabIconFrames.hpp" // CrashSlicer: animated tab icon frames
#include "Widgets/StateColor.hpp"

//BBS set font size

#include <wx/bookctrl.h>
#include <cmath>
#include <cstddef>
#include <utility>
#include <string>
#include <algorithm>
#include <wx/button.h>
#include <wx/colour.h>
#include <wx/dcclient.h>
#include <wx/event.h>
#include <wx/gdicmn.h>
#include <wx/panel.h>
#include <wx/sizer.h>
#include <wx/window.h>

wxDEFINE_EVENT(wxCUSTOMEVT_NOTEBOOK_SEL_CHANGED, wxCommandEvent);

static constexpr int kAnimTimerMs = 16; // CrashSlicer: tab icon animation tick, about 60 Hz

ButtonsListCtrl::ButtonsListCtrl(wxWindow *parent, wxBoxSizer* side_tools) :
    wxControl(parent, wxID_ANY, wxDefaultPosition, wxDefaultSize, wxBORDER_NONE | wxTAB_TRAVERSAL)
{
#ifdef __WINDOWS__
    SetDoubleBuffered(true);
#endif //__WINDOWS__

    wxColour default_btn_bg;
#ifdef __APPLE__
    default_btn_bg = wxColour("#3B4446"); // Gradient #414B4E
#else
    default_btn_bg = wxColour("#2D2D30"); // Gradient #414B4E
#endif

   
    SetBackgroundColour(default_btn_bg);

    int em = em_unit(this);// Slic3r::GUI::wxGetApp().em_unit();
    // BBS: no gap
    m_btn_margin = 0; // std::lround(0.3 * em);
    m_line_margin = std::lround(0.1 * em);

    m_sizer = new wxBoxSizer(wxHORIZONTAL);

    m_buttons_sizer = new wxFlexGridSizer(1, m_btn_margin, m_btn_margin);
    m_sizer->Add(m_buttons_sizer, 0, wxALIGN_CENTER_VERTICAL | wxLEFT | wxBOTTOM, m_btn_margin);

    if (side_tools != NULL) {
        m_sizer->AddStretchSpacer(1);
        for (size_t idx = 0; idx < side_tools->GetItemCount(); idx++) {
            wxSizerItem* item = side_tools->GetItem(idx);
            wxWindow* item_win = item->GetWindow();
            if (item_win) {
                item_win->Reparent(this);
            }
        }
        m_sizer->Add(side_tools, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT | wxBOTTOM, m_btn_margin);
    }

    m_bottom_border = new wxPanel(this, wxID_ANY, wxDefaultPosition, wxSize(-1,1));
    m_bottom_border->SetBackgroundColour(StateColor::darkModeColorFor(wxColour("#3B4446")).ChangeLightness(70));

    auto* outer = new wxBoxSizer(wxVERTICAL);
    outer->Add(m_sizer, 0, wxEXPAND);
    outer->Add(m_bottom_border, 0, wxEXPAND);
    SetSizer(outer);

    // BBS: disable custom paint
    //this->Bind(wxEVT_PAINT, &ButtonsListCtrl::OnPaint, this);
    Bind(wxEVT_SYS_COLOUR_CHANGED, [](auto& e){
    });

    // CrashSlicer: one timer advances every playing tab icon animation.
    m_anim_timer.SetOwner(this);
    Bind(wxEVT_TIMER, &ButtonsListCtrl::on_anim_timer, this, m_anim_timer.GetId());
    m_anim_mode = Slic3r::GUI::wxGetApp().app_config->get("tab_icon_animation");
}

void ButtonsListCtrl::OnPaint(wxPaintEvent&)
{
    //Slic3r::GUI::wxGetApp().UpdateDarkUI(this);
    const wxSize sz = GetSize();
    wxPaintDC dc(this);

    if (m_selection < 0 || m_selection >= (int)m_pageButtons.size())
        return;

    wxColour selected_btn_bg("#1F8EEA");
    wxColour default_btn_bg("#3B4446"); // Gradient #414B4E
    const wxColour& btn_marker_color = Slic3r::GUI::wxGetApp().get_color_hovered_btn_label();

    // highlight selected notebook button

    for (int idx = 0; idx < int(m_pageButtons.size()); idx++) {
        Button* btn = m_pageButtons[idx];

        btn->SetBackgroundColor(idx == m_selection ? selected_btn_bg : default_btn_bg);

        wxPoint pos = btn->GetPosition();
        wxSize size = btn->GetSize();
        const wxColour& clr = idx == m_selection ? btn_marker_color : default_btn_bg;
        dc.SetPen(clr);
        dc.SetBrush(clr);
        dc.DrawRectangle(pos.x, pos.y + size.y, size.x, sz.y - size.y);
    }
    // Draw orange bottom line

    dc.SetPen(btn_marker_color);
    dc.SetBrush(btn_marker_color);
    dc.DrawRectangle(1, sz.y - m_line_margin, sz.x, m_line_margin);
}

void ButtonsListCtrl::UpdateMode()
{
    //m_mode_sizer->SetMode(Slic3r::GUI::wxGetApp().get_mode());
}

void ButtonsListCtrl::Rescale()
{
    //m_mode_sizer->msw_rescale();
    // CrashSlicer: show the SVG icons while they rescale, then rebuild the frames at the new size.
    for (size_t n = 0; n < m_anims.size(); ++n) {
        set_anim_playing(n, false);
        load_anim(n);
    }

    int em = em_unit(this);
    for (Button* btn : m_pageButtons) {
        //BBS
        btn->SetMinSize({(btn->GetLabel().empty() ? 40 : 132) * em / 10, 36 * em / 10});
        btn->Rescale();
    }
    update_anims();

    // BBS: no gap
    //m_btn_margin = std::lround(0.3 * em);
    //m_line_margin = std::lround(0.1 * em);
    //m_buttons_sizer->SetVGap(m_btn_margin);
    //m_buttons_sizer->SetHGap(m_btn_margin);

    m_bottom_border->SetBackgroundColour(StateColor::darkModeColorFor(wxColour("#3B4446")).ChangeLightness(70));

    m_sizer->Layout();
}

void ButtonsListCtrl::SetSelection(int sel)
{
    if (m_selection == sel && sel >= 0 && sel < static_cast<int>(m_pageButtons.size()))
        return;
    // BBS: change button color
    wxColour selected_btn_bg("#009688");    // Gradient #009688
    if (m_selection >= 0 && m_selection < static_cast<int>(m_pageButtons.size())) {
        StateColor bg_color = StateColor(
        std::pair{wxColour(107, 107, 107), (int) StateColor::Hovered},
        std::pair{wxColour(59, 68, 70), (int) StateColor::Normal});
        m_pageButtons[m_selection]->SetBackgroundColor(bg_color);
        StateColor text_color = StateColor(
        std::pair{wxColour(254,254, 254), (int) StateColor::Normal}
        );
        m_pageButtons[m_selection]->SetTextColor(text_color);
        m_pageButtons[m_selection]->SetSelected(false);
    }

    if (sel < 0 || sel >= static_cast<int>(m_pageButtons.size())) {
        m_selection = -1;
        update_anims();
        Refresh();
        return;
    }

    m_selection = sel;

    StateColor bg_color = StateColor(
        std::pair{wxColour(0, 150, 136), (int) StateColor::Hovered},
        std::pair{wxColour(0,150, 136), (int) StateColor::Normal});
    m_pageButtons[m_selection]->SetBackgroundColor(bg_color);

    StateColor text_color = StateColor(
        std::pair{wxColour(254, 254, 254), (int) StateColor::Normal}
        );
    m_pageButtons[m_selection]->SetTextColor(text_color);
    m_pageButtons[m_selection]->SetSelected(true);

    update_anims();
    Refresh();
}

bool ButtonsListCtrl::InsertPage(size_t n, const wxString &text, bool bSelect /* = false*/, const std::string &bmp_name /* = ""*/, const wxBitmap &bmp /* = wxNullBitmap */)
{
    Button * btn = new Button(this, text, bmp_name, wxNO_BORDER);
    btn->SetCornerRadius(0);

    if (bmp_name.empty() && bmp.IsOk())
        btn->SetIcon(bmp);

    // The label no longer carries a leading space, so widen the icon<->text gap to keep the
    // original spacing between a tab's icon and its caption.
    {
        wxClientDC dc(btn);
        dc.SetFont(btn->GetFont());
        int space_w = 0;
        dc.GetTextExtent(" ", &space_w, nullptr);
        btn->SetIconSpacing(5 + space_w);
    }

    int em = em_unit(this);
    //BBS set size for button
    btn->SetMinSize({(text.empty() ? 40 : 136) * em / 10, 36 * em / 10});

    StateColor bg_color = StateColor(
        std::pair{wxColour(107, 107, 107), (int) StateColor::Hovered},
        std::pair{wxColour(59, 68, 70), (int) StateColor::Normal});

    btn->SetBackgroundColor(bg_color);
    StateColor text_color = StateColor(
        std::pair{wxColour(254,254, 254), (int) StateColor::Normal});
    btn->SetTextColor(text_color);
    btn->SetSelected(false);
    btn->Bind(wxEVT_BUTTON, [this, btn](wxCommandEvent& event) {
        if (auto it = std::find(m_pageButtons.begin(), m_pageButtons.end(), btn); it != m_pageButtons.end()) {
            auto sel = it - m_pageButtons.begin();
            //do it later
            //SetSelection(sel);
            
            wxCommandEvent evt = wxCommandEvent(wxCUSTOMEVT_NOTEBOOK_SEL_CHANGED);
            evt.SetId(sel);
            wxPostEvent(this->GetParent(), evt);
        }
    });
    Slic3r::GUI::wxGetApp().UpdateDarkUI(btn);
    m_pageButtons.insert(m_pageButtons.begin() + n, btn);
    m_pageLabels.insert(m_pageLabels.begin() + n, text); // ORCA
    m_pageIcons.insert(m_pageIcons.begin() + n, bmp_name);
    // CrashSlicer: animate the icon while the tab is hovered.
    m_anims.insert(m_anims.begin() + n, TabAnim());
    load_anim(n);
    m_hovered = -1;
    btn->Bind(wxEVT_ENTER_WINDOW, [this, btn](wxMouseEvent& e) {
        e.Skip();
        if (auto it = std::find(m_pageButtons.begin(), m_pageButtons.end(), btn); it != m_pageButtons.end()) {
            m_hovered = int(it - m_pageButtons.begin());
            update_anims();
        }
    });
    btn->Bind(wxEVT_LEAVE_WINDOW, [this, btn](wxMouseEvent& e) {
        e.Skip();
        if (m_hovered >= 0 && m_hovered < int(m_pageButtons.size()) && m_pageButtons[m_hovered] == btn) {
            m_hovered = -1;
            update_anims();
        }
    });
    m_buttons_sizer->Insert(n, new wxSizerItem(btn));
    m_buttons_sizer->SetCols(m_buttons_sizer->GetCols() + 1);
    m_sizer->Layout();
    return true;
}

void ButtonsListCtrl::RemovePage(size_t n)
{
    if (n >= m_pageButtons.size())
        return;

    if (m_selection == static_cast<int>(n))
        m_selection = -1;
    else if (m_selection > static_cast<int>(n))
        --m_selection;

    Button* btn = m_pageButtons[n];
    m_pageButtons.erase(m_pageButtons.begin() + n);
    m_pageLabels.erase(m_pageLabels.begin() + n); // ORCA
    m_pageIcons.erase(m_pageIcons.begin() + n);
    m_anims.erase(m_anims.begin() + n); // CrashSlicer
    m_hovered = -1;
    m_buttons_sizer->Remove(n);
#if __WXOSX__
    RemoveChild(btn);
#else
    btn->Reparent(nullptr);
#endif
    btn->Destroy();
    m_sizer->Layout();
    update_anims();
}

void ButtonsListCtrl::SetPageInactiveImage(size_t n, const std::string& bmp_name)
{
    if (n < m_pageButtons.size())
        // A tab that is selected when it is added already shows an animation frame, which has no icon size,
        // so give the inactive icon the tab icon size the animation restores to.
        m_pageButtons[n]->SetInactiveIcon(bmp_name, 20);
}

bool ButtonsListCtrl::SetPageImage(size_t n, const std::string& bmp_name) const
{
    if (n >= m_pageButtons.size())
        return false;
     
    // BBS
    //return m_pageButtons[n]->SetBitmap_(bmp_name);
    ScalableBitmap bitmap(NULL, bmp_name);
    //m_pageButtons[n]->SetBitmap_(bitmap);
    return true;
}

void ButtonsListCtrl::SetPageText(size_t n, const wxString& strText)
{
    Button* btn = m_pageButtons[n];
    btn->SetLabel(strText);
    if(!strText.empty())  // ORCA
        m_pageLabels[n] = strText;
}

// ORCA
void ButtonsListCtrl::SetCompact(size_t n, bool compact)
{
    int em = em_unit(this);
    Button* btn = m_pageButtons[n];
    btn->SetMinSize({(compact ? 40 : 136) * em / 10, 36 * em / 10});
    btn->SetLabel(compact ? "" : m_pageLabels[n]);
}

wxString ButtonsListCtrl::GetPageText(size_t n) const
{
    Button* btn = m_pageButtons[n];
    return btn->GetLabel();
}

// ORCA
wxString ButtonsListCtrl::GetPageLabel(size_t n) const
{
    return n < m_pageLabels.size() ? m_pageLabels[n] : wxString();
}

// ORCA
void ButtonsListCtrl::SetOverflowButton(wxWindow* button)
{
    if (m_overflow_button == button)
        return;

    if (m_overflow_button != nullptr)
        m_sizer->Detach(m_overflow_button);

    m_overflow_button = button;

    if (m_overflow_button != nullptr)
        // Right after the tab buttons (index 0), ahead of any stretch spacer / side_tools.
        m_sizer->Insert(1, m_overflow_button, 0, wxALIGN_CENTER_VERTICAL | wxLEFT | wxBOTTOM, m_btn_margin);

    m_sizer->Layout();
}

// CrashSlicer: animated tab icons

void ButtonsListCtrl::RefreshAnimMode()
{
    m_anim_mode = Slic3r::GUI::wxGetApp().app_config->get("tab_icon_animation");
    update_anims();
}

void ButtonsListCtrl::load_anim(size_t n)
{
    TabAnim& anim = m_anims[n];
    anim = TabAnim();
    TabIconData data;
    if (!TabIconFrames_Get(m_pageIcons[n], data))
        return;

    // Draw the frames at the size the tab's SVG icon has on this screen.
    const wxSize size = ScalableBitmap(this, m_pageIcons[n], 20).GetBmpSize();
    for (int i = 0; i < data.nframes; ++i) {
        wxImage img(data.w, data.h);
        img.InitAlpha();
        unsigned char* rgb   = img.GetData();
        unsigned char* alpha = img.GetAlpha();
        const uint8_t* src   = data.frames[i];
        for (int p = 0; p < data.w * data.h; ++p) {
            rgb[3 * p]     = src[4 * p];
            rgb[3 * p + 1] = src[4 * p + 1];
            rgb[3 * p + 2] = src[4 * p + 2];
            alpha[p]       = src[4 * p + 3];
        }
        if (size.x > 0 && size.y > 0 && size != wxSize(data.w, data.h))
            img.Rescale(size.x, size.y, wxIMAGE_QUALITY_HIGH);
        anim.frames.emplace_back(img);
        anim.delays_ms.push_back(data.delays[i] > 0 ? data.delays[i] : 60);
    }
}

void ButtonsListCtrl::update_anims()
{
    // An empty or unknown preference value animates both, as "always" does.
    const bool on_select = m_anim_mode != "never" && m_anim_mode != "hover_only";
    const bool on_hover  = m_anim_mode != "never" && m_anim_mode != "active_only";
    for (size_t n = 0; n < m_anims.size(); ++n)
        set_anim_playing(n, (on_select && int(n) == m_selection) || (on_hover && int(n) == m_hovered));
}

void ButtonsListCtrl::set_anim_playing(size_t n, bool playing)
{
    TabAnim& anim = m_anims[n];
    if (anim.frames.empty() || anim.playing == playing)
        return;
    anim.playing    = playing;
    anim.current    = 0;
    anim.elapsed_ms = 0;
    if (playing) {
        m_pageButtons[n]->SetIcon(anim.frames.front());
        if (!m_anim_timer.IsRunning())
            m_anim_timer.Start(kAnimTimerMs);
    } else
        m_pageButtons[n]->SetIcon(wxString::FromUTF8(m_pageIcons[n]), 20);
}

void ButtonsListCtrl::on_anim_timer(wxTimerEvent&)
{
    bool any_playing = false;
    for (size_t n = 0; n < m_anims.size(); ++n) {
        TabAnim& anim = m_anims[n];
        if (!anim.playing)
            continue;
        any_playing = true;
        anim.elapsed_ms += kAnimTimerMs;
        if (anim.elapsed_ms < anim.delays_ms[anim.current])
            continue;
        anim.elapsed_ms = 0;
        anim.current    = (anim.current + 1) % int(anim.frames.size());
        m_pageButtons[n]->SetIcon(anim.frames[anim.current]);
    }
    if (!any_playing)
        m_anim_timer.Stop();
}

//#endif // _WIN32

void Notebook::Init()
{
    // We don't need any border as we don't have anything to separate the
    // page contents from.
    SetInternalBorder(0);

    // No effects by default.
    m_showEffect = m_hideEffect = wxSHOW_EFFECT_NONE;

    m_showTimeout = m_hideTimeout = 0;

    m_pageNames.clear();

    /* On Linux, Gstreamer wxMediaCtrl does not seem to get along well with
     * 32-bit X11 visuals (the overlay does not work).  Is this a wxWindows
     * bug?  Is this a Gstreamer bug?  No idea, but it is our problem ... 
     * and anyway, this transparency thing just isn't all that interesting,
     * so we just don't do it on Linux. 
     */
#ifndef __WXGTK__
    SetBackgroundStyle(wxBG_STYLE_TRANSPARENT);
#endif
}
