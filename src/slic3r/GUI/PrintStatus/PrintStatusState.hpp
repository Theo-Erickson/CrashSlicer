#pragma once

#include <string>
#include <vector>

// The state the print status icon in the main window's tab bar shows, and the rules that pick it.
//
// The icon has two sources: the printer selected in the Device tab (a MachineObject, which the network thread keeps
// up to date) and the current plate (sliced, being sliced or neither). These functions take plain values rather than
// those objects so the rules can be tested without a printer or a GUI.
namespace Slic3r { namespace GUI {

enum class PrintStatus {
    Offline,        // no printer selected, or the selected printer is not connected
    Idle,           // connected and doing nothing
    Slicing,        // the current plate is being sliced
    Sliced,         // the current plate has a valid slicing result
    Preparing,      // the printer runs its start-of-print routine (homing, cleaning the nozzle, checks)
    Heating,        // the bed, nozzle or chamber is heating up
    Leveling,       // bed leveling or a scan of the bed
    Calibrating,    // a calibration (flow, vibration, motion, camera...)
    Printing,       // printing
    Paused,         // paused by the user or by a pause command in the G-code
    FilamentChange, // loading, unloading or changing filament
    ErrorPause,     // paused by the printer because of a fault (filament run-out, temperature, clog...)
    Finished,       // the last print finished
    Failed,         // the last print failed or was cancelled
};

// Every state, in the order the theme folders and the Preferences list them.
const std::vector<PrintStatus>& all_print_statuses();

// The state's stable id, as in its icon's file name "status_<id>.gif". Never translated.
const char* print_status_id(PrintStatus status);

// The state of a connected printer, from MachineObject's `print_status` (the job state: IDLE, PREPARE, RUNNING, PAUSE,
// FINISH, FAILED...) and `stage_curr` (what the printer is doing within the job). The job state decides first, as
// MachineObject::is_in_printing_status() does, so the stage of a printer that is not printing is never read.
PrintStatus print_status_from_printer(const std::string& job_state, int stage);

// How far the current plate is.
enum class PlateSliceState { None, Slicing, Sliced };

// What the icon shows. Slicing is shown while it runs, as the user just asked for it, then the printer's job while the
// printer has one. Without a job a sliced plate is shown, and failing that whatever the printer last reported (idle,
// offline, finished or failed).
PrintStatus resolve_print_status(PrintStatus printer, PlateSliceState plate);

// Whether the printer is busy with a job: from Preparing to ErrorPause above.
bool is_print_job_active(PrintStatus printer);

}} // namespace Slic3r::GUI
