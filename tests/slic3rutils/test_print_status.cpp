#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include "slic3r/GUI/PrintStatus/PrintStatusState.hpp"

#include <algorithm>
#include <string>
#include <tuple>
#include <vector>

using namespace Slic3r::GUI;

// ---------------------------------------------------------------------------
// The printer's state
// ---------------------------------------------------------------------------

TEST_CASE("A printer without a job is idle whatever its stage", "[PrintStatus]")
{
    const std::string job_state = GENERATE("IDLE", "INIT", "");
    // Stage 0 is "Printing" and 2 "Heatbed preheating": neither may show while there is no job.
    const int stage = GENERATE(0, 2, 255);
    CHECK(print_status_from_printer(job_state, stage) == PrintStatus::Idle);
}

TEST_CASE("A finished or failed job is shown whatever its stage", "[PrintStatus]")
{
    CHECK(print_status_from_printer("FINISH", 2) == PrintStatus::Finished);
    CHECK(print_status_from_printer("FAILED", 0) == PrintStatus::Failed);
}

TEST_CASE("A running job shows what its stage stands for", "[PrintStatus]")
{
    auto [stage, expected] = GENERATE(table<int, PrintStatus>({
        {0, PrintStatus::Printing},        // Printing
        {2, PrintStatus::Heating},         // Heatbed preheating
        {1, PrintStatus::Leveling},        // Auto bed leveling
        {8, PrintStatus::Calibrating},     // Calibrating dynamic flow
        {13, PrintStatus::Preparing},      // Homing toolhead
        {24, PrintStatus::FilamentChange}, // Filament loading
    }));
    CHECK(print_status_from_printer("RUNNING", stage) == expected);
}

TEST_CASE("A job with a stage the table does not know shows its job state", "[PrintStatus]")
{
    // 0 is "Printing", but a job that is still preparing reports it before its first real stage.
    CHECK(print_status_from_printer("PREPARE", 0) == PrintStatus::Preparing);
    CHECK(print_status_from_printer("PREPARE", 255) == PrintStatus::Preparing);
    CHECK(print_status_from_printer("RUNNING", 255) == PrintStatus::Printing);
}

TEST_CASE("A paused job keeps a fault or filament change as its reason", "[PrintStatus]")
{
    CHECK(print_status_from_printer("PAUSE", 6) == PrintStatus::ErrorPause);      // filament ran out
    CHECK(print_status_from_printer("PAUSE", 22) == PrintStatus::FilamentChange); // filament unloading
    CHECK(print_status_from_printer("PAUSE", 16) == PrintStatus::Paused);         // paused by the user
    // A stage that is no reason to pause is a plain pause.
    CHECK(print_status_from_printer("PAUSE", 0) == PrintStatus::Paused);
    CHECK(print_status_from_printer("PAUSE", 2) == PrintStatus::Paused);
}

// ---------------------------------------------------------------------------
// Printer and plate together
// ---------------------------------------------------------------------------

TEST_CASE("Slicing shows over everything else", "[PrintStatus]")
{
    const PrintStatus printer = GENERATE(PrintStatus::Offline, PrintStatus::Idle, PrintStatus::Printing, PrintStatus::ErrorPause);
    CHECK(resolve_print_status(printer, PlateSliceState::Slicing) == PrintStatus::Slicing);
}

TEST_CASE("A printer's job shows over a sliced plate", "[PrintStatus]")
{
    CHECK(resolve_print_status(PrintStatus::Printing, PlateSliceState::Sliced) == PrintStatus::Printing);
    CHECK(resolve_print_status(PrintStatus::Paused, PlateSliceState::Sliced) == PrintStatus::Paused);
}

TEST_CASE("A sliced plate shows over a printer without a job", "[PrintStatus]")
{
    const PrintStatus printer = GENERATE(PrintStatus::Offline, PrintStatus::Idle, PrintStatus::Finished, PrintStatus::Failed);
    CHECK(resolve_print_status(printer, PlateSliceState::Sliced) == PrintStatus::Sliced);
    CHECK(resolve_print_status(printer, PlateSliceState::None) == printer);
}

TEST_CASE("Every state has its own icon id", "[PrintStatus]")
{
    std::vector<std::string> ids;
    for (PrintStatus status : all_print_statuses())
        ids.emplace_back(print_status_id(status));
    std::sort(ids.begin(), ids.end());
    CHECK(std::adjacent_find(ids.begin(), ids.end()) == ids.end());
}
