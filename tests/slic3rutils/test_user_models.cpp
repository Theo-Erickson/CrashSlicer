#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include "slic3r/GUI/UserModels.hpp"
#include "test_utils.hpp"
#include "libslic3r/miniz_extension.hpp"

#include <boost/filesystem/operations.hpp>
#include <boost/filesystem/path.hpp>
#include <boost/nowide/fstream.hpp>

#include <ios>
#include <string>
#include <utility>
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

void write_file(const fs::path& file, const std::string& bytes)
{
    fs::create_directories(file.parent_path());
    boost::nowide::ofstream(file.string(), std::ios::binary) << bytes;
}

// A 3MF is a zip: one holding `entries` ({name, bytes}) stands in for a project file with a thumbnail.
void write_zip(const fs::path& file, const std::vector<std::pair<std::string, std::string>>& entries)
{
    mz_zip_archive zip;
    mz_zip_zero_struct(&zip);
    REQUIRE(Slic3r::open_zip_writer(&zip, file.string()));
    for (const auto& [name, bytes] : entries)
        REQUIRE(mz_zip_writer_add_mem(&zip, name.c_str(), bytes.data(), bytes.size(), MZ_DEFAULT_COMPRESSION));
    REQUIRE(mz_zip_writer_finalize_archive(&zip));
    REQUIRE(Slic3r::close_zip_writer(&zip));
}

UserModels::Model model_at(const fs::path& file, const std::string& label) { return {file, label}; }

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

TEST_CASE("A PNG with the model's name is its thumbnail", "[UserModels]")
{
    ScopedTemporaryDir dir;
    touch(dir.path() / "clip.stl");
    write_file(dir.path() / "clip.png", "sidecar png");

    CHECK(UserModels::read_thumbnail(model_at(dir.path() / "clip.stl", "clip")) == "sidecar png");
}

TEST_CASE("A 3MF's own thumbnail is read from the archive, the plate's first", "[UserModels]")
{
    ScopedTemporaryDir dir;
    write_zip(dir.path() / "plate.3mf", {{"Metadata/thumbnail.png", "standard"}, {"Metadata/plate_1.png", "orca plate"}});
    write_zip(dir.path() / "standard.3mf", {{"Metadata/thumbnail.png", "standard"}});

    CHECK(UserModels::read_thumbnail(model_at(dir.path() / "plate.3mf", "plate")) == "orca plate");
    CHECK(UserModels::read_thumbnail(model_at(dir.path() / "standard.3mf", "standard")) == "standard");
}

TEST_CASE("A PNG beside a 3MF wins over the thumbnail inside it", "[UserModels]")
{
    ScopedTemporaryDir dir;
    write_zip(dir.path() / "plate.3mf", {{"Metadata/plate_1.png", "orca plate"}});
    write_file(dir.path() / "plate.png", "sidecar png");

    CHECK(UserModels::read_thumbnail(model_at(dir.path() / "plate.3mf", "plate")) == "sidecar png");
}

TEST_CASE("A model with no PNG beside it and no thumbnail inside has none", "[UserModels]")
{
    ScopedTemporaryDir dir;
    touch(dir.path() / "clip.stl");
    write_zip(dir.path() / "bare.3mf", {{"3D/3dmodel.model", "<model/>"}});

    CHECK(UserModels::read_thumbnail(model_at(dir.path() / "clip.stl", "clip")).empty());
    CHECK(UserModels::read_thumbnail(model_at(dir.path() / "bare.3mf", "bare")).empty());
}
