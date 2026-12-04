#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include "slic3r/GUI/Operations/PreferenceOps.hpp"
#include "slic3r/GUI/PrintStatus/PrintStatusState.hpp"
#include "slic3r/GUI/PrintStatus/PrintStatusThemes.hpp"

#include "test_utils.hpp"

#include <boost/filesystem/operations.hpp>
#include <boost/nowide/fstream.hpp>

#include <algorithm>
#include <string>
#include <tuple>
#include <vector>

using namespace Slic3r::GUI;
namespace fs = boost::filesystem;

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

// ---------------------------------------------------------------------------
// Themes
// ---------------------------------------------------------------------------

namespace {

// Writes a theme folder `root`/`id` with a GIF for each of `states` (the bytes do not matter here) and, when `name` is
// not empty, a theme.json naming it.
void write_theme(const fs::path& root, const std::string& id, const std::vector<PrintStatus>& states, const std::string& name = {})
{
    const fs::path dir = root / id;
    fs::create_directories(dir);
    for (PrintStatus status : states)
        boost::nowide::ofstream((dir / (std::string("status_") + print_status_id(status) + ".gif")).string()) << "GIF89a";
    if (!name.empty())
        boost::nowide::ofstream((dir / "theme.json").string()) << R"({"name": ")" << name << R"(", "description": "d"})";
}

std::vector<std::string> ids_of(const std::vector<PrintStatusTheme>& themes)
{
    std::vector<std::string> ids;
    for (const PrintStatusTheme& t : themes)
        ids.push_back(t.id);
    return ids;
}

} // namespace

TEST_CASE("Themes list the default first, then the others by name", "[PrintStatus]")
{
    ScopedTemporaryDir bundled, user;
    const std::string& def = default_print_status_theme();
    write_theme(bundled.path(), "zebra", {PrintStatus::Idle}, "Aardvark");
    write_theme(bundled.path(), def, {PrintStatus::Idle});
    write_theme(user.path(), "mine", {PrintStatus::Idle}, "Mine");

    const auto themes = list_print_status_themes(bundled.path(), user.path());
    CHECK(ids_of(themes) == std::vector<std::string>{def, "zebra", "mine"});
    CHECK(themes[1].name == "Aardvark");
    CHECK(themes[1].bundled);
    CHECK_FALSE(themes[2].bundled);
}

TEST_CASE("A folder without a status GIF is not a theme", "[PrintStatus]")
{
    ScopedTemporaryDir bundled;
    write_theme(bundled.path(), "empty", {}, "Empty");
    CHECK(list_print_status_themes(bundled.path(), bundled.path() / "missing").empty());
}

TEST_CASE("A user theme replaces Orca's theme of the same id", "[PrintStatus]")
{
    ScopedTemporaryDir bundled, user;
    write_theme(bundled.path(), "circuit", {PrintStatus::Idle}, "Circuit");
    write_theme(user.path(), "circuit", {PrintStatus::Idle}, "My circuit");

    const auto themes = list_print_status_themes(bundled.path(), user.path());
    REQUIRE(themes.size() == 1);
    CHECK(themes[0].name == "My circuit");
    CHECK(themes[0].dir == user.path() / "circuit");
}

TEST_CASE("A user theme that replaces one of Orca's shows Orca's icons for the states it leaves out", "[PrintStatus]")
{
    ScopedTemporaryDir bundled, user;
    const std::string& def = default_print_status_theme();
    write_theme(bundled.path(), def, {PrintStatus::Idle, PrintStatus::Sliced});
    write_theme(user.path(), def, {PrintStatus::Sliced}, "My Orca");
    const auto themes = list_print_status_themes(bundled.path(), user.path());

    CHECK(print_status_icon_path(themes, def, PrintStatus::Sliced) == user.path() / def / "status_sliced.gif");
    CHECK(print_status_icon_path(themes, def, PrintStatus::Idle) == bundled.path() / def / "status_idle.gif");
    // Another theme falls back to the replaced default the same way.
    write_theme(user.path(), "mine", {PrintStatus::Printing});
    CHECK(print_status_icon_path(list_print_status_themes(bundled.path(), user.path()), "mine", PrintStatus::Idle) ==
          bundled.path() / def / "status_idle.gif");
}

TEST_CASE("A theme without an icon for a state shows the default theme's", "[PrintStatus]")
{
    ScopedTemporaryDir bundled;
    const std::string& def = default_print_status_theme();
    write_theme(bundled.path(), def, {PrintStatus::Idle, PrintStatus::Printing});
    write_theme(bundled.path(), "partial", {PrintStatus::Idle});
    const auto themes = list_print_status_themes(bundled.path(), {});

    CHECK(print_status_icon_path(themes, "partial", PrintStatus::Idle) == bundled.path() / "partial" / "status_idle.gif");
    CHECK(print_status_icon_path(themes, "partial", PrintStatus::Printing) == bundled.path() / def / "status_running.gif");
    // A theme that is gone shows the default's, and a state no theme has shows nothing.
    CHECK(print_status_icon_path(themes, "gone", PrintStatus::Idle) == bundled.path() / def / "status_idle.gif");
    CHECK(print_status_icon_path(themes, "partial", PrintStatus::Failed).empty());
}

TEST_CASE("Preferences offers every theme Orca ships, and the default theme has every icon", "[PrintStatus]")
{
    // The resources folder of the repository, next to the profiles.
    const fs::path bundled = fs::path(PROFILES_DIR).parent_path() / "images" / "print_status";
    std::vector<std::string> shipped = ids_of(list_print_status_themes(bundled, {}));

    const Slic3r::GUI::Ops::Preference* preference = Slic3r::GUI::Ops::find_preference(Slic3r::GUI::Ops::preferences(), "print_status_theme");
    REQUIRE(preference != nullptr);
    std::vector<std::string> offered;
    for (const auto& [id, name] : preference->choices)
        offered.push_back(id);
    // Nothing stored shows the default theme.
    CHECK(preference->fallback == default_print_status_theme());

    std::sort(shipped.begin(), shipped.end());
    std::sort(offered.begin(), offered.end());
    CHECK(offered == shipped);

    // The other themes may leave states out, as those fall back to the default theme's icons.
    for (PrintStatus status : all_print_statuses()) {
        INFO(print_status_id(status));
        CHECK(fs::is_regular_file(bundled / default_print_status_theme() / (std::string("status_") + print_status_id(status) + ".gif")));
    }
}
