#include "AnimatedSplash.hpp"

#ifdef _WIN32
#include "NativeSplash.hpp"
#else
#include "SplashFrame.hpp"
#include <wx/weakref.h>
#endif

namespace Slic3r {
namespace GUI {

#ifdef _WIN32

// Windows: a native window on a thread of its own, which animates smoothly while startup blocks the main thread.
struct AnimatedSplash::Impl
{
    NativeSplash splash;
    Impl(const SplashGif& gif, const wxPoint& pos) : splash(gif, pos) { splash.Start(); }
};

AnimatedSplash::AnimatedSplash(const SplashGif& gif, const wxPoint& pos) : m_impl(std::make_unique<Impl>(gif, pos)) {}

AnimatedSplash::~AnimatedSplash() = default; // NativeSplash's destructor stops its thread and closes the window

void AnimatedSplash::SetText(const wxString& text, int progress) { m_impl->splash.SetText(text, progress); }

#else

// macOS and Linux: a wx frame, which animates while startup yields. A weak reference, like Orca's SplashScreen
// pointer, so the owner never touches a window that is already gone.
struct AnimatedSplash::Impl
{
    wxWeakRef<SplashFrame> frame;
};

AnimatedSplash::AnimatedSplash(const SplashGif& gif, const wxPoint& pos) : m_impl(std::make_unique<Impl>())
{
    m_impl->frame = new SplashFrame(gif, pos);
    m_impl->frame->Show();
}

AnimatedSplash::~AnimatedSplash()
{
    if (m_impl->frame)
        m_impl->frame->Destroy();
}

void AnimatedSplash::SetText(const wxString& text, int progress)
{
    if (m_impl->frame)
        m_impl->frame->SetText(text, progress);
}

#endif

} // namespace GUI
} // namespace Slic3r
