#pragma once
// The animated splash on Windows, smooth while startup blocks the main thread.
//
// GUI_App::on_init_inner() runs before the wx event loop exists and blocks the main thread in long steps (loading
// presets, creating the main frame). No wx window can animate through that, so on Windows the splash is a plain Win32
// window owned by a thread of its own:
//   - The main thread renders one frame per GIF frame through draw_splash() before the thread starts, each shown for
//     the GIF's own delay. Only the main thread ever calls wx.
//   - The thread creates the window, shows the frames from its own message loop, and draws the current
//     loading step and progress bar over each frame, so they stay sharp and up to date.
//
// No <windows.h> here: Win32 handles are kept as void* and cast in the .cpp.

#include <wx/gdicmn.h>
#include <wx/string.h>

#include <atomic>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "SplashGif.hpp"

namespace Slic3r {
namespace GUI {

class NativeSplash
{
public:
    // Plays `gif`, whose frames are SPLASH_W x SPLASH_H. `pos` is a point on the display to show the splash on, or
    // wxDefaultPosition for the primary display.
    NativeSplash(const SplashGif& gif, const wxPoint& pos);
    // Stops the thread, which closes the window.
    ~NativeSplash();

    NativeSplash(const NativeSplash&)            = delete;
    NativeSplash& operator=(const NativeSplash&) = delete;

    // Renders the frames, then starts the thread that shows them. Main thread.
    void Start();

    // Shows `text` as the current loading step and `progress` (0..100) on the progress bar. Progress never goes back.
    // Main thread.
    void SetText(const wxString& text, int progress);

private:
    void render_frames(); // main thread
    void thread_main();   // the splash thread
    void stop();

    SplashGif m_gif; // released once the frames are rendered
    wxPoint   m_pos;

    std::vector<void*> m_frames;         // HBITMAPs, SPLASH_W x SPLASH_H, in play order
    std::vector<long>  m_frame_ms;       // how long each frame stays up
    long               m_loop_ms   = 0;  // their sum

    std::thread       m_thread;
    void*             m_stop_event = nullptr; // HANDLE, a manual-reset event that wakes the thread to quit
    std::atomic<int>  m_progress{ 0 };
    std::mutex        m_status_mutex;         // guards m_status
    std::wstring      m_status;
};

} // namespace GUI
} // namespace Slic3r
