#include "PrintStatusState.hpp"

#include <optional>

namespace Slic3r { namespace GUI {

const std::vector<PrintStatus>& all_print_statuses()
{
    static const std::vector<PrintStatus> statuses = {
        PrintStatus::Offline,  PrintStatus::Idle,           PrintStatus::Slicing,    PrintStatus::Sliced,
        PrintStatus::Preparing, PrintStatus::Heating,       PrintStatus::Leveling,   PrintStatus::Calibrating,
        PrintStatus::Printing, PrintStatus::Paused,         PrintStatus::FilamentChange, PrintStatus::ErrorPause,
        PrintStatus::Finished, PrintStatus::Failed,
    };
    return statuses;
}

const char* print_status_id(PrintStatus status)
{
    switch (status) {
    case PrintStatus::Offline: return "offline";
    case PrintStatus::Idle: return "idle";
    case PrintStatus::Slicing: return "slicing";
    case PrintStatus::Sliced: return "sliced";
    case PrintStatus::Preparing: return "prepare";
    case PrintStatus::Heating: return "heating";
    case PrintStatus::Leveling: return "leveling";
    case PrintStatus::Calibrating: return "calibrating";
    case PrintStatus::Printing: return "running";
    case PrintStatus::Paused: return "pause";
    case PrintStatus::FilamentChange: return "filament_change";
    case PrintStatus::ErrorPause: return "error_pause";
    case PrintStatus::Finished: return "finish";
    case PrintStatus::Failed: return "failed";
    }
    return "idle";
}

namespace {

// The state a stage of a Bambu printer's job stands for, or none for a stage that only the job state can place
// (0, "Printing", is also what a job reports before its first stage arrives). The stage numbers and their meaning are
// those of get_stage_string() in DeviceManager.cpp.
std::optional<PrintStatus> status_of_stage(int stage)
{
    switch (stage) {
    case 2:  // Heatbed preheating
    case 7:  // Heating nozzle
    case 15: // Checking extruder temperature
    case 49: // Heating chamber
    case 54: // Waiting for heatbed to reach target temperature
    case 58: // Thermal preconditioning
        return PrintStatus::Heating;

    case 1:  // Auto bed leveling
    case 9:  // Scanning bed surface
    case 40: // High temperature auto bed leveling
    case 47: // Auto bed leveling phase 1
    case 48: // Auto bed leveling phase 2
        return PrintStatus::Leveling;

    case 3:  // Vibration compensation
    case 8:  // Calibrating dynamic flow
    case 12: // Calibrating Micro Lidar
    case 18: // Calibrating the micro lidar
    case 19: // Calibrating flow ratio
    case 25: // Motor noise cancellation
    case 31: // Motor noise showoff
    case 36: // Measuring motion precision
    case 37: // Enhancing motion precision
    case 38: // Measure motion accuracy
    case 39: // Nozzle offset calibration
    case 43: // Laser calibration
    case 45: // Confirming BirdsEye Camera location
    case 46: // Calibrating BirdsEye Camera
    case 51: // Printing calibration lines
    case 53: // Live View Camera Calibration
    case 56: // Cutting Module Offset Calibration
    case 65: // Calibrating nozzle clumping detection
        return PrintStatus::Calibrating;

    case 10: // Inspecting first layer
    case 11: // Identifying build plate type
    case 13: // Homing toolhead
    case 14: // Cleaning nozzle tip
    case 29: // Cooling chamber
    case 41: // Auto Check: Quick Release Lever
    case 42: // Auto Check: Door and Upper Cover
    case 44: // Auto Check: Platform
    case 50: // Cooling heatbed
    case 52: // Auto Check: Material
    case 55: // Auto Check: Material Position
    case 57: // Measuring Surface
        return PrintStatus::Preparing;

    case 4:  // Changing filament
    case 22: // Filament unloading
    case 24: // Filament loading
        return PrintStatus::FilamentChange;

    case 5:  // M400 pause
    case 16: // Paused by the user
    case 30: // Pause (G-code inserted by user)
        return PrintStatus::Paused;

    case 6:  // Paused (filament ran out)
    case 17: // Pause (front cover fall off)
    case 20: // Pause (nozzle temperature malfunction)
    case 21: // Pause (heatbed temperature malfunction)
    case 23: // Pause (step loss)
    case 26: // Pause (AMS offline)
    case 27: // Pause (low speed of heatbreak fan)
    case 28: // Pause (chamber temperature control problem)
    case 32: // Pause (nozzle clumping)
    case 33: // Pause (cutter error)
    case 34: // Pause (first layer error)
    case 35: // Pause (nozzle clog)
        return PrintStatus::ErrorPause;

    default: return std::nullopt;
    }
}

} // namespace

PrintStatus print_status_from_printer(const std::string& job_state, int stage)
{
    if (job_state == "FINISH")
        return PrintStatus::Finished;
    if (job_state == "FAILED")
        return PrintStatus::Failed;

    // The job states MachineObject::is_in_printing_status() counts as a job. Anything else (IDLE, INIT, nothing yet)
    // is a printer without one.
    const bool paused  = job_state == "PAUSE";
    const bool in_job  = paused || job_state == "RUNNING" || job_state == "PREPARE" || job_state == "SLICING";
    if (!in_job)
        return PrintStatus::Idle;

    const std::optional<PrintStatus> from_stage = status_of_stage(stage);
    if (paused) {
        // A paused job keeps the reason it paused for when the stage says it; a plain pause otherwise.
        if (from_stage == PrintStatus::ErrorPause || from_stage == PrintStatus::FilamentChange)
            return *from_stage;
        return PrintStatus::Paused;
    }
    if (from_stage)
        return *from_stage;
    return job_state == "PREPARE" ? PrintStatus::Preparing : PrintStatus::Printing;
}

bool is_print_job_active(PrintStatus printer)
{
    switch (printer) {
    case PrintStatus::Preparing:
    case PrintStatus::Heating:
    case PrintStatus::Leveling:
    case PrintStatus::Calibrating:
    case PrintStatus::Printing:
    case PrintStatus::Paused:
    case PrintStatus::FilamentChange:
    case PrintStatus::ErrorPause: return true;
    default: return false;
    }
}

PrintStatus resolve_print_status(PrintStatus printer, PlateSliceState plate)
{
    if (plate == PlateSliceState::Slicing)
        return PrintStatus::Slicing;
    if (is_print_job_active(printer))
        return printer;
    if (plate == PlateSliceState::Sliced)
        return PrintStatus::Sliced;
    return printer;
}

}} // namespace Slic3r::GUI
