#pragma once
// The animated startup splash, as GUI_App::on_init_inner() uses it.
//
// One owner object for the platform's animated splash window, with the same two operations as Orca's SplashScreen:
// show a loading step with its progress, and go away (when the object is destroyed). Which window shows the splash is
// a detail of the .cpp.

#include <wx/gdicmn.h>
#include <wx/string.h>

#include <memory>

#include "SplashGif.hpp"

namespace Slic3r {
namespace GUI {

class AnimatedSplash
{
public:
    // Shows the splash playing `gif`, whose frames are SPLASH_W x SPLASH_H, centred on the display that holds `pos`
    // (wxDefaultPosition: the primary display).
    AnimatedSplash(const SplashGif& gif, const wxPoint& pos);
    // Closes the splash.
    ~AnimatedSplash();

    AnimatedSplash(const AnimatedSplash&)            = delete;
    AnimatedSplash& operator=(const AnimatedSplash&) = delete;

    // Shows `text` as the current loading step and `progress` (0..100) on the progress bar. Progress never goes back.
    void SetText(const wxString& text, int progress);

private:
    struct Impl;
    std::unique_ptr<Impl> m_impl;
};

} // namespace GUI
} // namespace Slic3r
