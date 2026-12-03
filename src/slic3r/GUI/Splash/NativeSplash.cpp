#include "NativeSplash.hpp"
#include "SplashCompose.hpp"

#include <wx/bitmap.h>
#include <wx/brush.h>
#include <wx/dcmemory.h>
#include <wx/graphics.h>
#include <wx/image.h>
#include <wx/msw/wrapwin.h> // <windows.h>, included the way wx expects

#include <algorithm>
#include <memory>

#include "../BitmapCache.hpp"
#include "../GUI_App.hpp"

namespace Slic3r {
namespace GUI {

namespace {

constexpr DWORD          FRAME_MS     = 15; // the thread's refresh interval, finer than any GIF frame delay
constexpr const wchar_t* WINDOW_CLASS = L"OrcaSlicerAnimatedSplash";

COLORREF to_colorref(const SplashRGBA& c) { return RGB(c.r, c.g, c.b); }

// A top-down 32-bit DIB section with the pixels of `bmp`. The caller owns the HBITMAP.
HBITMAP to_dib(const wxBitmap& bmp)
{
    const wxImage img = bmp.ConvertToImage();
    if (!img.IsOk())
        return nullptr;
    const int w = img.GetWidth(), h = img.GetHeight();

    BITMAPINFO bi{};
    bi.bmiHeader.biSize        = sizeof(BITMAPINFOHEADER);
    bi.bmiHeader.biWidth       = w;
    bi.bmiHeader.biHeight      = -h; // negative: rows top to bottom, as in wxImage
    bi.bmiHeader.biPlanes      = 1;
    bi.bmiHeader.biBitCount    = 32;
    bi.bmiHeader.biCompression = BI_RGB;

    void*   bits = nullptr;
    HBITMAP dib  = CreateDIBSection(nullptr, &bi, DIB_RGB_COLORS, &bits, nullptr, 0);
    if (dib == nullptr || bits == nullptr)
        return dib;
    const unsigned char* src = img.GetData(); // RGB
    unsigned char*       dst = static_cast<unsigned char*>(bits); // BGRA
    for (int i = 0; i < w * h; ++i) {
        dst[i * 4 + 0] = src[i * 3 + 2];
        dst[i * 4 + 1] = src[i * 3 + 1];
        dst[i * 4 + 2] = src[i * 3 + 0];
        dst[i * 4 + 3] = 255;
    }
    return dib;
}

} // namespace

NativeSplash::NativeSplash(const SplashGif& gif, const wxPoint& pos)
    : m_gif(gif), m_pos(pos), m_stop_event(CreateEventW(nullptr, TRUE, FALSE, nullptr))
{}

NativeSplash::~NativeSplash()
{
    stop();
    for (void* frame : m_frames)
        DeleteObject(static_cast<HBITMAP>(frame));
    if (m_stop_event != nullptr)
        CloseHandle(static_cast<HANDLE>(m_stop_event));
}

void NativeSplash::render_frames()
{
    // The frames are rendered at the logical size and stretched to the window, which keeps the loop small in memory at
    // any DPI. The status line and progress bar, drawn live by the thread, stay sharp.
    wxBitmap    logo;
    BitmapCache cache;
    if (wxBitmap* bmp = cache.load_svg("splash_logo_dark", 160, 160))
        logo = *bmp;

    SplashComposeInput in;
    in.logo          = logo.IsOk() ? &logo : nullptr;
    in.version       = GUI_App::format_display_version();
    in.app_name      = splash_app_name();
    in.font_version  = splash_version_font();
    in.font_app_name = splash_app_name_font();
    in.font_status   = splash_status_font();
    // in.status and in.progress stay empty: the thread draws them.

    m_frames.reserve(m_gif.frame_count());
    for (size_t i = 0; i < m_gif.frame_count(); ++i) {
        wxBitmap bmp(SPLASH_W, SPLASH_H, 24);
        {
            wxMemoryDC dc(bmp);
            dc.SetBackground(*wxBLACK_BRUSH);
            dc.Clear();
            if (std::unique_ptr<wxGraphicsContext> gc{wxGraphicsContext::Create(dc)}) {
                in.background = &m_gif.frame(i);
                draw_splash(gc.get(), in);
            }
        }
        m_frames.push_back(to_dib(bmp));
        m_frame_ms.push_back(m_gif.delay_ms(i));
        m_loop_ms += m_frame_ms.back();
    }
    m_gif = SplashGif(); // the DIBs hold everything the thread shows
}

void NativeSplash::Start()
{
    if (m_thread.joinable())
        return;
    render_frames();
    if (m_frames.empty())
        return;
    m_thread = std::thread(&NativeSplash::thread_main, this);
}

void NativeSplash::SetText(const wxString& text, int progress)
{
    const int p = std::clamp(progress, 0, 100);
    for (int cur = m_progress.load(); p > cur && !m_progress.compare_exchange_weak(cur, p);) {}
    std::lock_guard<std::mutex> lock(m_status_mutex);
    m_status = text.ToStdWstring();
}

void NativeSplash::stop()
{
    if (m_stop_event != nullptr)
        SetEvent(static_cast<HANDLE>(m_stop_event));
    if (m_thread.joinable())
        m_thread.join();
}

void NativeSplash::thread_main()
{
    HINSTANCE   instance = GetModuleHandleW(nullptr);
    WNDCLASSEXW wc{};
    wc.cbSize        = sizeof(wc);
    wc.lpfnWndProc   = DefWindowProcW;
    wc.hInstance     = instance;
    wc.hCursor       = LoadCursor(nullptr, IDC_ARROW);
    wc.lpszClassName = WINDOW_CLASS;
    RegisterClassExW(&wc); // fails harmlessly if the class is registered already

    // The window is the logical splash scaled to the display's DPI, centred in the work area of the display that
    // holds m_pos.
    HDC screen = GetDC(nullptr);
    int dpi    = screen != nullptr ? GetDeviceCaps(screen, LOGPIXELSX) : 96;
    if (screen != nullptr)
        ReleaseDC(nullptr, screen);
    if (dpi <= 0)
        dpi = 96;
    const int win_w = MulDiv(SPLASH_W, dpi, 96);
    const int win_h = MulDiv(SPLASH_H, dpi, 96);

    const POINT anchor  = m_pos == wxDefaultPosition ? POINT{0, 0} : POINT{m_pos.x, m_pos.y};
    HMONITOR    monitor = MonitorFromPoint(anchor, m_pos == wxDefaultPosition ? MONITOR_DEFAULTTOPRIMARY : MONITOR_DEFAULTTONEAREST);
    MONITORINFO mi{};
    mi.cbSize = sizeof(mi);
    int x = 0, y = 0;
    if (GetMonitorInfoW(monitor, &mi)) {
        x = mi.rcWork.left + (mi.rcWork.right - mi.rcWork.left - win_w) / 2;
        y = mi.rcWork.top + (mi.rcWork.bottom - mi.rcWork.top - win_h) / 2;
    }

    // WS_EX_TOOLWINDOW keeps it off the taskbar and Alt+Tab. Not topmost, like Orca's splash on Windows: other windows
    // can cover it.
    HWND hwnd = CreateWindowExW(WS_EX_TOOLWINDOW, WINDOW_CLASS, L"", WS_POPUP, x, y, win_w, win_h, nullptr, nullptr,
                                instance, nullptr);
    if (hwnd == nullptr)
        return;
    ShowWindow(hwnd, SW_SHOWNOACTIVATE);

    // Each frame is composed in a back buffer, then copied to the window in one blit.
    HDC     window_dc = GetDC(hwnd);
    HDC     back_dc   = CreateCompatibleDC(window_dc);
    HBITMAP back      = CreateCompatibleBitmap(window_dc, win_w, win_h);
    HGDIOBJ old_back  = SelectObject(back_dc, back);
    HDC     frame_dc  = CreateCompatibleDC(window_dc);
    SetStretchBltMode(back_dc, HALFTONE);
    SetBrushOrgEx(back_dc, 0, 0, nullptr);

    const double scale   = double(win_h) / SPLASH_H;
    const int    font_px = int(11.0 * scale + 0.5);
    HFONT font = CreateFontW(-font_px, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS,
                             CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, L"Segoe UI");
    // GDI fills have no alpha: the progress bar is drawn in its colours blended over black, close to how the frames
    // look under it.
    auto   over_black  = [](const SplashRGBA& c) { return RGB(c.r * c.a / 255, c.g * c.a / 255, c.b * c.a / 255); };
    HBRUSH track_brush = CreateSolidBrush(over_black(SPLASH_TRACK_COLOR));
    HBRUSH fill_brush  = CreateSolidBrush(over_black(SPLASH_FILL_COLOR));

    const RECT track{LONG((SPLASH_W - SPLASH_PROGRESS_W) / 2 * scale), LONG(SPLASH_PROGRESS_Y * scale),
                     LONG((SPLASH_W + SPLASH_PROGRESS_W) / 2 * scale),
                     LONG(SPLASH_PROGRESS_Y * scale) + std::max(1L, LONG(SPLASH_PROGRESS_H * scale))};

    HANDLE          stop_event = static_cast<HANDLE>(m_stop_event);
    const ULONGLONG start      = GetTickCount64();
    for (;;) {
        // Keep the window responsive. The frame shown depends only on the time, so input cannot speed it up.
        MSG msg;
        while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }

        // The frame due at this point of the loop.
        size_t idx = 0;
        for (long t = long((GetTickCount64() - start) % ULONGLONG(m_loop_ms)); idx + 1 < m_frames.size() && t >= m_frame_ms[idx]; ++idx)
            t -= m_frame_ms[idx];
        if (m_frames[idx] != nullptr) {
            HGDIOBJ old = SelectObject(frame_dc, static_cast<HBITMAP>(m_frames[idx]));
            StretchBlt(back_dc, 0, 0, win_w, win_h, frame_dc, 0, 0, SPLASH_W, SPLASH_H, SRCCOPY);
            SelectObject(frame_dc, old);
        }

        std::wstring status;
        {
            std::lock_guard<std::mutex> lock(m_status_mutex);
            status = m_status;
        }
        if (!status.empty()) {
            HGDIOBJ old_font = SelectObject(back_dc, font);
            SetBkMode(back_dc, TRANSPARENT);
            SetTextColor(back_dc, to_colorref(SPLASH_STATUS_COLOR));
            RECT rc{0, LONG(SPLASH_STATUS_Y * scale), win_w, LONG(SPLASH_STATUS_Y * scale) + font_px * 2};
            DrawTextW(back_dc, status.c_str(), -1, &rc, DT_CENTER | DT_TOP | DT_SINGLELINE | DT_NOPREFIX);
            SelectObject(back_dc, old_font);
        }

        FillRect(back_dc, &track, track_brush);
        RECT fill = track;
        fill.right = track.left + (track.right - track.left) * m_progress.load() / 100;
        if (fill.right > fill.left)
            FillRect(back_dc, &fill, fill_brush);

        BitBlt(window_dc, 0, 0, win_w, win_h, back_dc, 0, 0, SRCCOPY);

        // Sleep one frame, waking early only to quit.
        if (WaitForSingleObject(stop_event, FRAME_MS) != WAIT_TIMEOUT)
            break;
    }

    DeleteObject(fill_brush);
    DeleteObject(track_brush);
    DeleteObject(font);
    SelectObject(back_dc, old_back);
    DeleteObject(back);
    DeleteDC(frame_dc);
    DeleteDC(back_dc);
    ReleaseDC(hwnd, window_dc);
    DestroyWindow(hwnd);
}

} // namespace GUI
} // namespace Slic3r
