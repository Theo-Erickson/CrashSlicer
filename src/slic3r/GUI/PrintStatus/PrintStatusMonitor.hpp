#pragma once

#include <wx/timer.h>

namespace Slic3r { namespace GUI {

class PrintStatusIcon;

// Keeps a PrintStatusIcon up to date. Twice a second it reads the printer selected in the Device tab and the current
// plate, works out the state to show (PrintStatusState.hpp) and passes it to the icon with a tooltip that says more.
//
// It polls rather than listens: MachineObject is written by the network thread and raises no event when its state
// changes, and StatusPanel reads it on a timer the same way. The timer runs on the UI thread, so reading the
// MachineObject and the plate is safe. It only runs while the icon is shown.
class PrintStatusMonitor
{
public:
    explicit PrintStatusMonitor(PrintStatusIcon* icon);
    ~PrintStatusMonitor();

    PrintStatusMonitor(const PrintStatusMonitor&)            = delete;
    PrintStatusMonitor& operator=(const PrintStatusMonitor&) = delete;

    // Starts polling, updating the icon at once, or stops it.
    void start();
    void stop();

    // Reads the printer and the plate and updates the icon.
    void update();

private:
    PrintStatusIcon* m_icon;
    wxTimer          m_timer;
};

}} // namespace Slic3r::GUI
