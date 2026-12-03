#include "PrintStatusMonitor.hpp"

#include "PrintStatusIcon.hpp"
#include "PrintStatusState.hpp"

#include "slic3r/GUI/DeviceCore/DevManager.h"
#include "slic3r/GUI/DeviceManager.hpp"
#include "slic3r/GUI/GUI.hpp"
#include "slic3r/GUI/GUI_App.hpp"
#include "slic3r/GUI/I18N.hpp"
#include "slic3r/GUI/PartPlate.hpp"
#include "slic3r/GUI/Plater.hpp"
#include "slic3r/GUI/format.hpp"
#include "libslic3r/Utils.hpp"

#include <wx/string.h>

#include <algorithm>
#include <string>

namespace Slic3r { namespace GUI {

namespace {

// Twice a second, as StatusPanel refreshes: quick enough to follow the printer, too seldom to cost anything.
constexpr int kPollIntervalMs = 500;

// The printer's part: its state, its progress where it prints, and the first line of the tooltip.
struct PrinterReading
{
    PrintStatus status   = PrintStatus::Offline;
    int         progress = -1;
    wxString    tooltip;
};

PrinterReading read_printer()
{
    PrinterReading reading;

    DeviceManager* devices = wxGetApp().getDeviceManager();
    MachineObject* printer = devices ? devices->get_selected_machine() : nullptr;
    if (printer == nullptr) {
        reading.tooltip = _L("No printer is selected in the Device tab.");
        return reading;
    }

    const wxString name = from_u8(printer->get_dev_name());
    if (!printer->is_online()) {
        // TRN The print status icon's tooltip. %1% is the printer's name.
        reading.tooltip = format_wxstr(_L("%1% is offline."), name);
        return reading;
    }

    reading.status = print_status_from_printer(printer->print_status, printer->stage_curr);
    switch (reading.status) {
    case PrintStatus::Printing: {
        reading.progress = std::clamp(printer->mc_print_percent, 0, 100);
        if (printer->mc_left_time > 0)
            // TRN The print status icon's tooltip: the printer's name, the percentage printed, the time left ("1h23m").
            reading.tooltip = wxString::Format(_L("%s: printing, %d%% done, %s left."), name, reading.progress,
                                               from_u8(short_time(get_time_dhms(float(printer->mc_left_time)))));
        else
            // TRN The print status icon's tooltip: the printer's name and the percentage printed.
            reading.tooltip = wxString::Format(_L("%s: printing, %d%% done."), name, reading.progress);
        break;
    }
    case PrintStatus::Idle:
        // TRN The print status icon's tooltip. %1% is the printer's name.
        reading.tooltip = format_wxstr(_L("%1% is idle."), name);
        break;
    case PrintStatus::Finished:
        // TRN The print status icon's tooltip. %1% is the printer's name.
        reading.tooltip = format_wxstr(_L("%1%: the print finished."), name);
        break;
    case PrintStatus::Failed:
        // TRN The print status icon's tooltip. %1% is the printer's name.
        reading.tooltip = format_wxstr(_L("%1%: the print failed or was cancelled."), name);
        break;
    default:
        // A job in one of its other stages: the printer's own description of the stage, as the Device tab shows it.
        // TRN The print status icon's tooltip. %1% is the printer's name, %2% what it is doing, such as "Heating nozzle".
        reading.tooltip = format_wxstr(_L("%1%: %2%"), name, get_stage_string(printer->stage_curr));
        break;
    }
    return reading;
}

} // namespace

PrintStatusMonitor::PrintStatusMonitor(PrintStatusIcon* icon) : m_icon(icon)
{
    // A timer without an owner sends its events to itself.
    m_timer.Bind(wxEVT_TIMER, [this](wxTimerEvent&) { update(); });
}

PrintStatusMonitor::~PrintStatusMonitor() { m_timer.Stop(); }

void PrintStatusMonitor::start()
{
    update();
    m_timer.Start(kPollIntervalMs);
}

void PrintStatusMonitor::stop() { m_timer.Stop(); }

void PrintStatusMonitor::update()
{
    const PrinterReading printer = read_printer();

    // The current plate's part. The plater is gone while the app closes.
    PlateSliceState plate         = PlateSliceState::None;
    int             plate_percent = -1;
    if (Plater* plater = wxGetApp().plater()) {
        PartPlate* current = plater->get_partplate_list().get_curr_plate();
        if (plater->is_background_process_slicing()) {
            plate         = PlateSliceState::Slicing;
            plate_percent = current ? std::clamp(int(current->get_slicing_percent()), 0, 100) : -1;
        } else if (current && current->is_slice_result_valid()) {
            plate = PlateSliceState::Sliced;
        }
    }

    const PrintStatus shown = resolve_print_status(printer.status, plate);

    int      progress = -1;
    wxString tooltip  = printer.tooltip;
    if (shown == PrintStatus::Slicing) {
        progress = plate_percent;
        tooltip  = _L("The plate is being sliced.") + "\n" + tooltip;
    } else if (shown == PrintStatus::Sliced) {
        tooltip = _L("The plate is sliced and ready to print.") + "\n" + tooltip;
    } else if (shown == PrintStatus::Printing) {
        progress = printer.progress;
    }
    tooltip += "\n" + _L("Click to open the Device tab. Right-click to change the icon theme.");

    m_icon->set_status(shown, progress, tooltip);
}

}} // namespace Slic3r::GUI
