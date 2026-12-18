#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include "slic3r/GUI/UserModels.hpp"
#include "test_utils.hpp"

#include <boost/filesystem/operations.hpp>
#include <boost/filesystem/path.hpp>
#include <boost/nowide/fstream.hpp>

#include <string>
#include <string_view>
#include <vector>

using namespace Slic3r::GUI;
namespace fs = boost::filesystem;

namespace {

const std::vector<std::string_view> extensions = {".stl", ".3mf", ".step", ".zip.amf"};

void touch(const fs::path& file)
{
    fs::create_directories(file.parent_path());
    boost::nowide::ofstream(file.string()) << "solid";
}

std::vector<std::string> labels(const UserModels::Listing& listing)
{
    std::vector<std::string> out;
    for (const UserModels::Model& model : listing.models)
        out.push_back(model.label);
    return out;
}

} // namespace

TEST_CASE("A file is a model when its name ends in a listed extension, ignoring case", "[UserModels]")
{
    const auto [name, expected] = GENERATE(table<std::string, bool>({
        {"bracket.stl", true},
        {"Bracket.STL", true},
        {"plate.3mf", true},
        {"part.Step", true},
        {"old.zip.amf", true},
        {"notes.txt", false},
        {"stl", false},
        {".stl", false},        // only an extension: a hidden file
        {".hidden.stl", false}, // dot files are hidden on macOS and Linux
    }));
    CAPTURE(name);
    CHECK(UserModels::is_model_file(fs::path(name), extensions) == expected);
}

TEST_CASE("A folder lists its model files by name, ignoring case, and skips other files", "[UserModels]")
{
    ScopedTemporaryDir dir;
    touch(dir.path() / "clip.stl");
    touch(dir.path() / "Bracket.3mf");
    touch(dir.path() / "readme.txt");
    touch(dir.path() / ".hidden.stl");

    const UserModels::Listing listing = UserModels::list_folder(dir.path(), extensions);

    CHECK(labels(listing) == std::vector<std::string>{"Bracket", "clip"});
    CHECK(listing.folders.empty());
}

TEST_CASE("A model's label drops its whole extension, multi-part ones included", "[UserModels]")
{
    ScopedTemporaryDir dir;
    touch(dir.path() / "gear.zip.amf");

    const UserModels::Listing listing = UserModels::list_folder(dir.path(), extensions);

    CHECK(labels(listing) == std::vector<std::string>{"gear"});
}

TEST_CASE("Subfolders are listed one level deep and only when they hold a model", "[UserModels]")
{
    ScopedTemporaryDir dir;
    touch(dir.path() / "Spares" / "knob.stl");
    touch(dir.path() / "Spares" / "Deeper" / "hidden_from_menu.stl");
    touch(dir.path() / "Empty" / "readme.txt");
    touch(dir.path() / ".git" / "objects.stl");

    const UserModels::Listing listing = UserModels::list_folder(dir.path(), extensions);

    REQUIRE(listing.folders.size() == 1);
    CHECK(listing.folders.front().label == "Spares");
    CHECK(labels(listing.folders.front()) == std::vector<std::string>{"knob"});
    CHECK(listing.folders.front().folders.empty());
}

TEST_CASE("Subfolders are left out when the caller asks for the folder alone", "[UserModels]")
{
    ScopedTemporaryDir dir;
    touch(dir.path() / "Spares" / "knob.stl");

    CHECK(UserModels::list_folder(dir.path(), extensions, false).folders.empty());
}

TEST_CASE("A folder that does not exist lists nothing", "[UserModels]")
{
    ScopedTemporaryDir dir;
    const UserModels::Listing listing = UserModels::list_folder(dir.path() / "missing", extensions);

    CHECK(listing.models.empty());
    CHECK(listing.folders.empty());
}
